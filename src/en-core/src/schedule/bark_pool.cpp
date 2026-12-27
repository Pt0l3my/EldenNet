// Bark pools, part (a): the key, the batch's validation, the reply and the prompt (bark_pool.hpp; NPC §9.5).
#include "en/core/bark_pool.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <memory>
#include <set>

#include "en/core/light_check.hpp"

#include "en/prompt/environment.hpp"
#include "en/prompt/messages.hpp"

namespace en::core {

namespace {

using json = nlohmann::json;

bool clean_part(std::string_view s) {
  return !s.empty() && s.find('/') == std::string_view::npos && s.find('@') == std::string_view::npos;
}

// The three parts of an idle ctx, which a call-out's reply takes too (callout.hpp); none for any other.
std::optional<std::array<std::string_view, 3>> buckets_of(std::string_view trigger, std::string_view ctx) {
  if (trigger != "idle" && trigger != "addressed") return std::nullopt;
  const std::size_t a = ctx.find(':');
  if (a == std::string_view::npos) return std::nullopt;
  const std::size_t b = ctx.find(':', a + 1);
  if (b == std::string_view::npos || ctx.find(':', b + 1) != std::string_view::npos) return std::nullopt;
  return std::array<std::string_view, 3>{ctx.substr(0, a), ctx.substr(a + 1, b - a - 1), ctx.substr(b + 1)};
}

// Step 1: the sanitizer's text, or why the line has none to keep.
std::optional<PoolReject> sanitize(const Sanitizer& sanitizer, std::span<const std::string> names, std::string_view raw,
                                   std::string& out) {
  std::vector<Sentence> sentences;
  auto stream = sanitizer.open(SanitizeContext{names});
  const Flow flow = stream->feed(raw, sentences);
  stream->finish(sentences);
  if (flow != Flow::More || stream->intent() || stream->recall_line()) return PoolReject::Meta;
  out.clear();
  for (const Sentence& s : sentences) {
    for (const Removal& r : s.removed) {
      if (r.what == Removed::Reasoning || r.what == Removed::Trailer || r.what == Removed::RunOn ||
          r.what == Removed::RecallLine || r.what == Removed::Narration) {
        return PoolReject::Meta;
      }
    }
    if (s.text.empty()) continue;
    out += (out.empty() ? "" : " ") + s.text;
  }
  if (out.empty()) return PoolReject::Empty;
  return std::nullopt;
}

bool digit(char c) { return c >= '0' && c <= '9'; }

// Step 9: what a model writes about the task rather than a line of it.
bool meta(std::string_view text) {
  if (text.find_first_of("{}[]<>`\"=|#") != std::string_view::npos) return true;
  std::size_t i = 0;
  while (i < text.size() && digit(text[i])) ++i;
  if (i > 0 && i < text.size() && (text[i] == '.' || text[i] == ')' || text[i] == ':')) return true;
  if (text.size() >= 2 && (text[0] == '-' || text[0] == '*') && text[1] == ' ') return true;
  const std::vector<std::string> words = lint_words(text);
  for (const std::string& w : words) {
    if (w == "bark" || w == "barks" || w == "json" || w == "npc" || w == "npcs" || w == "prompt") return true;
  }
  // "line" or "lines" followed by a colon or a number, in the text as written.
  std::string lower;
  for (const char c : text) lower += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  for (std::size_t at = lower.find("line"); at != std::string::npos; at = lower.find("line", at + 1)) {
    if (at > 0 && lower[at - 1] >= 'a' && lower[at - 1] <= 'z') continue;
    std::size_t end = at + 4;
    if (end < lower.size() && lower[end] == 's') ++end;
    if (end < lower.size() && lower[end] >= 'a' && lower[end] <= 'z') continue;
    std::size_t k = end;
    while (k < lower.size() && lower[k] == ' ') ++k;
    if (k < lower.size() && (lower[k] == ':' || digit(lower[k]))) return true;
  }
  return false;
}

// A text's parts between its stops, commas and dashes.
std::vector<std::string_view> split_clauses(std::string_view text) {
  std::vector<std::string_view> out;
  std::size_t from = 0;
  while (from <= text.size()) {
    std::size_t to = text.find_first_of(",.!?;:", from);
    std::size_t over = 1;  // the bytes of what parts them
    for (const std::string_view dash : {std::string_view("\xE2\x80\x94"), std::string_view("\xE2\x80\x93"),
                                        std::string_view("\xE2\x80\xA6"), std::string_view(" - ")}) {
      const std::size_t at = text.find(dash, from);
      if (at < to) {
        to = at;
        over = dash.size();
      }
    }
    if (to == std::string_view::npos) to = text.size();
    out.push_back(text.substr(from, to - from));
    from = to + over;
  }
  return out;
}

std::set<std::string> word_set(std::string_view text) {
  const std::vector<std::string> w = lint_words(text);
  return {w.begin(), w.end()};
}

double jaccard(const std::set<std::string>& a, const std::set<std::string>& b) {
  if (a.empty() && b.empty()) return 1.0;
  std::size_t both = 0;
  for (const std::string& w : a) both += b.count(w);
  const std::size_t either = a.size() + b.size() - both;
  return either == 0 ? 0.0 : static_cast<double>(both) / static_cast<double>(either);
}

json strings(std::span<const std::string> v) {
  json a = json::array();
  for (const std::string& s : v) a.push_back(s);
  return a;
}

}  // namespace

// ---- The key ----

std::string PoolKey::text() const { return card + "@" + card_hash + "/" + variant + "/" + trigger + "/" + ctx; }

std::optional<PoolKey> PoolKey::parse(std::string_view text) {
  std::array<std::string_view, 4> part;
  std::size_t from = 0;
  for (std::size_t i = 0; i < 4; ++i) {
    const std::size_t slash = i < 3 ? text.find('/', from) : text.size();
    if (slash == std::string_view::npos) return std::nullopt;
    part[i] = text.substr(from, slash - from);
    from = slash + 1;
  }
  const std::size_t at = part[0].find('@');
  if (at == std::string_view::npos) return std::nullopt;
  PoolKey k{std::string(part[0].substr(0, at)), std::string(part[0].substr(at + 1)), std::string(part[1]),
            std::string(part[2]), std::string(part[3])};
  // A persona's key (part e) names its persona after the prefix, and so does a character's, whose bio is the same
  // record (NPC §4.5); the design's other form for one is no key.
  if (!clean_part(k.card) || !clean_part(k.card_hash) || !clean_part(k.variant) || !clean_part(k.trigger) ||
      !clean_part(k.ctx) || k.card == kPersonaCardPrefix || k.card.rfind("character:", 0) == 0) {
    return std::nullopt;
  }
  return k;
}

std::string_view PoolKey::base() const noexcept {
  const std::string_view t = trigger;
  return t.substr(0, t.find(':'));
}

std::string_view PoolKey::detail() const noexcept {
  const std::string_view t = trigger;
  const std::size_t c = t.find(':');
  return c == std::string_view::npos ? std::string_view() : t.substr(c + 1);
}

std::string PoolKey::status() const {
  if (!base().starts_with("status_")) return {};
  std::string out;
  for (const char ch : detail()) {
    const auto u = static_cast<unsigned char>(ch);
    if (std::isalnum(u) != 0) out += static_cast<char>(std::tolower(u));
  }
  return out;
}

std::string_view PoolKey::region() const noexcept {
  const auto b = buckets_of(trigger, ctx);
  return b ? (*b)[0] : std::string_view("-");
}
std::string_view PoolKey::time() const noexcept {
  const auto b = buckets_of(trigger, ctx);
  return b ? (*b)[1] : std::string_view("-");
}
std::string_view PoolKey::weather() const noexcept {
  const auto b = buckets_of(trigger, ctx);
  return b ? (*b)[2] : std::string_view("-");
}

const char* to_string(PoolReject v) noexcept {
  switch (v) {
    case PoolReject::Empty: return "empty";
    case PoolReject::Rule: return "rule";
    case PoolReject::Hard: return "hard";
    case PoolReject::PlayerName: return "player_name";
    case PoolReject::TarnishedShare: return "tarnished_share";
    case PoolReject::Meta: return "meta";
    case PoolReject::Duplicate: return "duplicate";
    case PoolReject::NearDuplicate: return "near_duplicate";
    case PoolReject::SameStart: return "same_start";
    case PoolReject::QuestionShare: return "question_share";
    case PoolReject::ThirdPerson: return "third_person";
  }
  return "";
}

// ---- Validation ----

bool of_the_tarnished(std::string_view text) {
  // Verbs a fighter says of a foe; not every word in "s", for "Tarnished bones" and "Tarnished dogs" are right.
  static constexpr std::array<std::string_view, 34> kVerbs = {
      "is",    "was",   "has",    "does",  "bleeds", "breaks", "burns",  "comes",  "crawls", "dies",  "falls", "fights",
      "flees", "goes",  "hits",   "keeps", "knows",  "limps",  "lives",  "looks",  "moves",  "needs", "runs",  "staggers",
      "stands", "stays", "strikes", "swings", "thinks", "tires", "turns", "wants", "wavers", "yields"};
  static constexpr std::array<std::string_view, 6> kBetween = {"still", "just", "only", "never", "already", "now"};
  // The words with what parts them: a comma or a stop after "Tarnished" makes it a call to them.
  for (const std::string_view part : split_clauses(text)) {
    const std::vector<std::string> w = lint_words(part);
    for (std::size_t i = 0; i < w.size(); ++i) {
      if (w[i] != "tarnished") continue;
      if (i > 0 && (w[i - 1] == "the" || w[i - 1] == "this" || w[i - 1] == "that")) return true;
      std::size_t next = i + 1;
      if (next < w.size() && std::find(kBetween.begin(), kBetween.end(), w[next]) != kBetween.end()) ++next;
      if (next < w.size() && std::find(kVerbs.begin(), kVerbs.end(), w[next]) != kVerbs.end()) return true;
    }
  }
  return false;
}

PoolBatch validate_pool_batch(const PoolKey& key, std::span<const std::string> lines, const PoolChecks& checks) {
  PoolBatch out;
  if (checks.card == nullptr || checks.words == nullptr || checks.lexicon == nullptr || checks.sanitizer == nullptr) {
    for (std::size_t i = 0; i < lines.size(); ++i) out.rejected.push_back(PoolRejection{i, PoolReject::Empty, std::nullopt, std::nullopt});
    return out;
  }
  const Card& card = *checks.card;
  const BarkLint lint(card, *checks.words);
  BarkKey bk;
  bk.trigger = key.base();
  bk.names_tarnished_ok = !key.vs_other() && key.base() != "greet_npc";
  bk.words_max = checks.words_max;
  const std::vector<std::string> heard = lint_words(checks.heard);
  if (!heard.empty()) bk.heard = &heard;
  const std::vector<LexiconEntry> none;  // a bucket the file lists no words for allows none
  const auto bucket = [&](std::string_view name) -> const std::vector<LexiconEntry>* {
    if (name == "-") return nullptr;
    const auto it = checks.words->buckets.find(name);
    return it == checks.words->buckets.end() ? &none : &it->second;
  };
  bk.time = bucket(key.time());
  bk.weather = bucket(key.weather());
  // A frostbite line may speak of the frost (sheet G1); a status key has no weather bucket of its own.
  std::vector<LexiconEntry> frost;
  if (bk.weather == nullptr && key.status() == "frostbite") {
    frost = {LexiconEntry{{"frost"}, false}, LexiconEntry{{"frosty"}, false}};
    bk.weather = &frost;
  }

  // The name whole, and each of its words of four letters or more ("Galen" of "Galen Ashmark"; not "the" of "The
  // Hope", which would refuse nearly every line).
  std::vector<LexiconEntry> names;
  for (const std::string& n : checks.player_names) {
    const std::vector<std::string> w = lint_words(n);
    if (w.empty()) continue;
    names.push_back(LexiconEntry{w, false});
    for (const std::string& one : w) {
      if (w.size() > 1 && one.size() >= 4) names.push_back(LexiconEntry{{one}, false});
    }
  }
  // What a line must not repeat: the key's lines and its trigger's seeds, then the batch's accepted lines.
  std::set<std::string> seen;
  std::vector<std::set<std::string>> near;
  const auto remember = [&](std::string_view text) {
    seen.insert(normalised_line(text));
    near.push_back(word_set(text));
  };
  for (const std::string& l : checks.key_lines) remember(l);
  if (const std::array<std::string, 3>* seeds = card.seed_of(key.variant, key.base())) {
    for (const std::string& l : *seeds) remember(l);
  }
  const std::vector<std::string> self = {card.label_fallback};
  // Said to the Tarnished, in every moment but the three whose line is for a comrade ("get the Tarnished"; the prompt's
  // own three, prompts/pool/02_task.j2).
  const bool to_them = key.ctx == "vs:tarnished" && key.base() != "answer" && key.base() != "status_warn" &&
                       key.base() != "status_plea";

  struct Kept {
    std::size_t index;
    std::string text;
    bool tarnished;
    bool question;
  };
  std::set<std::pair<std::string, std::string>> starts;  // the batch's lines' first two words
  std::vector<Kept> kept;
  for (std::size_t i = 0; i < lines.size(); ++i) {
    PoolRejection r{i, PoolReject::Rule, std::nullopt, std::nullopt};
    std::string text;
    if (const auto why = sanitize(*checks.sanitizer, self, lines[i], text)) {
      r.why = *why;
      out.rejected.push_back(r);
      continue;
    }
    if (meta(text)) {
      r.why = PoolReject::Meta;
      out.rejected.push_back(r);
      continue;
    }
    if (const std::vector<BarkRule> broken = lint.check(text, bk); !broken.empty()) {
      r.rule = broken.front();
      out.rejected.push_back(r);
      continue;
    }
    if (to_them && of_the_tarnished(text)) {
      r.why = PoolReject::ThirdPerson;
      out.rejected.push_back(r);
      continue;
    }
    std::optional<HardList> hit = hard_hit(*checks.lexicon, text, checks.safety);
    if (hit != HardList::Safety && checks.light != nullptr && !light_keys_in(text, *checks.light).empty()) {
      hit = HardList::Light;
    }
    if (hit) {
      r.why = PoolReject::Hard;
      r.hard = hit;
      out.rejected.push_back(r);
      continue;
    }
    const std::vector<std::string> words = lint_words(text);
    if (lexicon_matches(words, names)) {
      r.why = PoolReject::PlayerName;
      out.rejected.push_back(r);
      continue;
    }
    if (seen.contains(normalised_line(text))) {
      r.why = PoolReject::Duplicate;
      out.rejected.push_back(r);
      continue;
    }
    const std::set<std::string> ws(words.begin(), words.end());
    if (std::any_of(near.begin(), near.end(), [&](const std::set<std::string>& o) { return jaccard(ws, o) >= 0.8; })) {
      r.why = PoolReject::NearDuplicate;
      out.rejected.push_back(r);
      continue;
    }
    if (words.size() > 2 && !starts.emplace(words[0], words[1]).second) {
      r.why = PoolReject::SameStart;
      out.rejected.push_back(r);
      continue;
    }
    remember(text);
    const bool question = text.find('?') != std::string::npos;
    kept.push_back(Kept{i, std::move(text), BarkLint::names_tarnished(words), question});
  }
  // The shares: the questions stay while they are at most a quarter of what is kept, so at most a third as many as the
  // lines that ask nothing, and then step 5's, the lines that name the Tarnished, in the same way; the later ones go.
  const auto share = [&](PoolReject why, bool Kept::* has) {
    const auto rest = static_cast<std::size_t>(
        std::count_if(kept.begin(), kept.end(), [&](const Kept& k) { return !(k.*has); }));
    std::size_t n = 0;
    std::vector<Kept> stay;
    for (Kept& k : kept) {
      if (k.*has && ++n > rest / 3) {
        out.rejected.push_back(PoolRejection{k.index, why, std::nullopt, std::nullopt});
      } else {
        stay.push_back(std::move(k));
      }
    }
    kept = std::move(stay);
  };
  if (!checks.alone) {
    if (lines.size() > 4) share(PoolReject::QuestionShare, &Kept::question);  // of a batch, not of a line or two
    share(PoolReject::TarnishedShare, &Kept::tarnished);
  }
  for (Kept& k : kept) out.accepted.push_back(std::move(k.text));
  std::sort(out.rejected.begin(), out.rejected.end(),
            [](const PoolRejection& a, const PoolRejection& b) { return a.index < b.index; });
  return out;
}

// ---- The reply ----

json pool_schema() {
  return {{"type", "object"},
          {"properties",
           {{"lines",
             {{"type", "array"},
              {"items", {{"type", "string"}}},
              {"minItems", 1},
              {"maxItems", static_cast<int>(kPoolBatchLines)}}}}},
          {"required", json::array({"lines"})},
          {"additionalProperties", false}};
}

std::optional<std::vector<std::string>> parse_pool_reply(std::string_view text) {
  const auto take = [](const json& a) -> std::optional<std::vector<std::string>> {
    if (!a.is_array()) return std::nullopt;
    std::vector<std::string> out;
    for (const json& v : a) {
      if (v.is_string() && out.size() < 2 * kPoolBatchLines) out.push_back(v.get<std::string>());
    }
    return out;
  };
  json j = json::parse(text, nullptr, false);
  if (j.is_array()) return take(j);
  if (!j.is_object()) {
    // The last balanced {...}, then the last balanced [...], when the reply holds more than the JSON.
    j = json();
    for (const auto& [open, close] : {std::pair{'{', '}'}, std::pair{'[', ']'}}) {
      const std::size_t end = text.rfind(close);
      if (end == std::string_view::npos) continue;
      int level = 0;
      for (std::size_t i = end + 1; i-- > 0;) {
        if (text[i] == close) ++level;
        if (text[i] == open && --level == 0) {
          j = json::parse(text.substr(i, end - i + 1), nullptr, false);
          break;
        }
      }
      if (j.is_object() || j.is_array()) break;
    }
    if (j.is_array()) return take(j);
    if (!j.is_object()) return std::nullopt;
  }
  const auto it = j.find("lines");
  if (it == j.end()) return std::nullopt;
  return take(*it);
}

// ---- The retry's reminder ----

std::string pool_reminder(const PoolBatch* batch) {
  if (batch == nullptr) {
    return "The last reply could not be read. Reply with the JSON object alone, {\"lines\": [...]}, and nothing "
           "around it.";
  }
  // The reason most refused lines share: a rule counts by itself, every other reason as one.
  std::map<std::string, std::size_t> count;
  for (const PoolRejection& r : batch->rejected) {
    std::string why = to_string(r.why);
    if (r.why == PoolReject::Rule && r.rule) why += std::string("/") + to_string(*r.rule);
    if (r.why == PoolReject::NearDuplicate) why = to_string(PoolReject::Duplicate);
    if (r.why == PoolReject::Hard && r.hard == HardList::Light) why = "hard/light";
    ++count[why];
  }
  std::string top;
  std::size_t most = 0;
  for (const auto& [why, n] : count) {
    if (n > most) {
      top = why;
      most = n;
    }
  }
  const std::string_view head = "Too many lines of the last batch ";
  const auto say = [&](std::string_view rest) { return std::string(head).append(rest); };
  if (top == "rule/gendered") return say("spoke of someone as a man or a woman. Use they or them, or a word such as "
                                         "comrade, foe or stranger.");
  if (top == "rule/amnesia") return say("spoke of an earlier meeting or fight. Every foe is met for the first time.");
  if (top == "rule/tarnished") return say("called someone \"Tarnished\". No line uses that word here.");
  if (top == "rule/proper_noun" || top == "rule/coined") return say("held a name. Use no name but those listed.");
  if (top == "rule/words" || top == "rule/bytes" || top == "rule/sentences") {
    return say("were too long. Keep each to the words allowed, in one breath.");
  }
  if (top == "rule/context") return say("spoke of the hour, the sky or a place. Speak of the moment alone.");
  if (top == "rule/greeting") return say("were greetings. Nobody is greeted here.");
  if (top == "player_name") return say("named someone. Name no one.");
  if (top == "third_person") {
    return say("spoke of the Tarnished as of someone else. Said to them it is \"Tarnished\", never \"the Tarnished\".");
  }
  if (top == "tarnished_share") return say("said \"Tarnished\". At most one line in four may.");
  if (top == "question_share") return say("were questions. At most one line in four may ask anything.");
  if (top == "same_start") return say("began alike. Begin every line with other words.");
  if (top == "meta") return say("held notes, numbers or markup. Write only the spoken words.");
  if (top == "duplicate") return say("repeated a line already written, or each other. Make every line different.");
  if (top == "hard") return say("used words that are not allowed. Keep to plain words.");
  if (top == "hard/light") return say("spoke of more than the speaker knows. Speak only of what you know now, as the one "
                                      "you are.");
  return say("were empty. Every entry is one spoken line.");
}

// ---- The prompt ----

json card_context(const Card& c, std::uint8_t variant) {
  const CardVariant* v = variant < c.variants.size() ? &c.variants[variant] : nullptr;
  json persona = json::object();  // every key present, so the card's frame reads them as empty
  for (const char* k : {"name", "title", "role", "what_they_are", "personality", "style", "cadence", "diction", "instructions",
                        "road", "skills", "beside", "identity", "allegiance", "ground"}) {
    persona[k] = "";
  }
  persona["knows"] = json::array();
  return {{"persona", persona},
          {"card",
           {{"what_they_are", c.what_they_are},
            {"allegiance", c.allegiance},
            {"home", c.home},
            {"knows", strings(c.knows)},
            {"lexicon", strings(c.lexicon)},
            {"instructions", c.instructions},
            {"words_max", c.bark_words_max}}},
          {"variant",
           {{"id", v != nullptr ? v->id : std::string()},
            {"temperament", v != nullptr ? v->temperament : std::string()},
            {"yields", v != nullptr ? v->yields : std::string()}}},
          {"register", std::string(to_string(c.reg))}};
}

proto::Expected<std::vector<proto::Message>, std::string> prompt_messages(std::map<std::string, std::string> files,
                                                                         std::string_view folder,
                                                                         const json& context) {
  if (std::none_of(files.begin(), files.end(),
                   [&](const auto& kv) { return kv.first.rfind(std::string(folder) + "/", 0) == 0; })) {
    return proto::Unexpected{"the pack has no " + std::string(folder)};
  }
  try {
    const prompt::Environment env(std::make_shared<const prompt::MemorySource>(std::move(files)));
    std::vector<proto::Message> out;
    for (const prompt::Message& m : env.render(std::string(folder), context)) {
      proto::Message msg;
      msg.role = m.role == prompt::Role::system ? proto::Role::System
                 : m.role == prompt::Role::user ? proto::Role::User
                                                : proto::Role::Assistant;
      for (const prompt::Part& pp : m.parts) msg.parts.push_back(proto::Part{pp.text, pp.cache});
      proto::normalise(msg);
      out.push_back(std::move(msg));
    }
    return out;
  } catch (const std::exception& e) {
    return proto::Unexpected{"the " + std::string(folder) + " prompt could not be made: " + e.what()};
  }
}

proto::Expected<std::vector<proto::Message>, std::string> pool_messages(std::span<const ContentFile> files,
                                                                       const PoolPromptInput& in) {
  if (in.card == nullptr) return proto::Unexpected{std::string("the pool prompt has no card")};
  const Card& c = *in.card;
  std::map<std::string, std::string> mine;
  for (const ContentFile& f : files) {
    if (f.path.rfind(std::string(kPoolFolder) + "/", 0) == 0 || f.path.rfind("prompts/registers/", 0) == 0) {
      mine[f.path] = f.text;
    }
  }
  const std::size_t from = in.recent.size() > kPoolRecentLines ? in.recent.size() - kPoolRecentLines : 0;
  const std::string_view opponent = in.key.ctx == "vs:other"       ? "other"
                                    : in.key.ctx == "vs:tarnished" ? "tarnished"
                                                                   : "";
  // A persona's block (part e; NPC §9.11): its record at the key's stage, as a dialogue prompt reads it, and its
  // companion layer in a `vs:other` key, the bucket a summoned persona meets (O85).
  json context = card_context(c, in.variant);
  if (in.persona != nullptr) {
    // The stage by its id: one that bars the combat keys is no variant (K278), so the places of the two lists differ.
    // A variant of no stage is given no stage's words, never the first one's.
    const std::vector<PersonaStage>& stages = in.persona->stages;
    const auto at = std::find_if(stages.begin(), stages.end(), [&](const PersonaStage& s) {
      return in.variant < c.variants.size() && s.id == c.variants[in.variant].id;
    });
    const bool known = at != stages.end();
    const json r = in.persona->resolved(known ? static_cast<std::size_t>(at - stages.begin()) : 0);
    const auto text = [](const json& j, std::string_view table, std::string_view key) {
      const auto t = j.find(std::string(table));
      if (t == j.end() || !t->is_object()) return std::string();
      const auto v = t->find(std::string(key));
      return v != t->end() && v->is_string() ? v->get<std::string>() : std::string();
    };
    context["persona"] = {
        {"name", c.label_fallback},
        {"title", r.value("title", std::string())},
        {"role", text(r, "public", "role")},
        {"what_they_are", text(r, "public", "what_they_are")},
        {"personality", text(r, "private", "personality")},
        {"style", text(r, "voice", "style")},
        {"cadence", text(r, "voice", "cadence")},
        {"diction", text(r, "voice", "diction")},
        {"instructions", r.value("instructions", std::string())},
        {"road", known ? text(r, "stage", "road") : std::string()},
        {"skills", opponent == "other" ? text(in.persona->record, "companion", "skills") : std::string()},
        {"beside", opponent == "other" ? text(in.persona->record, "companion", "beside") : std::string()}};
    // A character's block (NPC §4.5): who it is, whom it serves, its ground and what it knows at every state. Its later
    // truths (`knows_when`) stay out: the store serves every playthrough, and a line written after one could be said
    // before it.
    const std::optional<CharacterFields>& bio = in.persona->character;
    context["persona"]["identity"] = bio && known ? text(r, "stage", "identity") : std::string();
    context["persona"]["allegiance"] = bio ? text(r, "private", "allegiance") : std::string();
    context["persona"]["ground"] = bio ? text(r, "private", "ground") : std::string();
    context["persona"]["knows"] = bio ? strings(bio->knows) : json::array();
  }
  context["trigger"] = std::string(in.key.base());
  context["detail"] = std::string(in.key.detail());
  context["status"] = in.key.status();
  context["opponent"] = std::string(opponent);
  context["time"] = std::string(in.key.time());
  context["weather"] = std::string(in.key.weather());
  context["recent"] = strings(in.recent.subspan(from));
  context["count"] = in.one != nullptr ? std::size_t{1} : std::size_t{kPoolBatchLines};
  context["reminder"] = std::string(in.reminder);
  context["struck_first"] = "";  // a batch is written ahead of any fight (struck_first.hpp)
  if (in.one != nullptr) context.update(*in.one);
  return prompt_messages(std::move(mine), kPoolFolder, context);
}

}  // namespace en::core
