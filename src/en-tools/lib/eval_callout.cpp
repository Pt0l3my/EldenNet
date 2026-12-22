#include "eval_callout.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>

#include <toml.hpp>

#include "content_once.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/callout.hpp"
#include "en/core/live_lines.hpp"
#include "en/core/speech_sanitizer.hpp"
#include "en/llm/request.hpp"
#include "en/proto/toml_check.hpp"
#include "eval_probes.hpp"  // screen_words, csv_row, parse_csv

namespace en::tools {

using nlohmann::json;

namespace {

using T = core::CalloutTimes;

std::string at(const toml::node& n, const std::string& what) {
  return "line " + std::to_string(n.source().begin.line) + ": " + what;
}

bool slug(std::string_view s, std::size_t max) {
  return !s.empty() && s.size() <= max && std::all_of(s.begin(), s.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

bool code_ok(std::string_view s) {
  return !s.empty() && s.size() <= 8 &&
         std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

// A line of ours in a prompt: one line of printable text, at most `max` bytes.
bool line_ok(std::string_view s, std::size_t max) {
  return !s.empty() && s.size() <= max && s.front() != ' ' && s.back() != ' ' &&
         std::none_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7F; });
}

std::string trimmed(std::string_view s) {
  const auto a = s.find_first_not_of(" \t\r\n");
  if (a == std::string_view::npos) return {};
  return std::string(s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1));
}

std::string joined(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const std::string& s : v) out += (out.empty() ? "" : sep) + s;
  return out;
}

const char* kind_name(ShoutKind k) noexcept {
  switch (k) {
    case ShoutKind::Known: return "known";
    case ShoutKind::Open: return "open";
    case ShoutKind::Pressing: return "pressing";
  }
  return "";
}

const char* bar_name(ShoutBar b) noexcept {
  switch (b) {
    case ShoutBar::None: return "";
    case ShoutBar::Hidden: return "hidden";
    case ShoutBar::Granted: return "granted";
    case ShoutBar::World: return "world";
  }
  return "";
}

// The words of a text held as a run by the words of another, both as screen_words gives them.
bool holds(const std::vector<std::string>& words, const std::vector<std::string>& phrase) {
  return !phrase.empty() && std::search(words.begin(), words.end(), phrase.begin(), phrase.end()) != words.end();
}

std::string moment_text(const Shout& s) {
  std::string out = s.near_by == 0 ? "alone" : s.near_by == 1 ? "one near" : "a few near";
  if (s.time != "-") out = s.time + ", " + out;
  if (!s.state.empty()) out += ", " + s.state;
  if (!s.just_now.empty()) out += "; one near has just said: " + s.just_now;
  if (!s.ring.empty()) out += "; it said a moment ago: " + joined(s.ring, " / ");
  return out;
}

// A reply's code in the sheet: of its shout, run, server and model, so that the score can join the two again while
// the sheet names neither.
std::string reply_code(const X1Line& l) {
  std::uint64_t h = 14695981039346656037ull;
  const auto take = [&](std::string_view s) {
    for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    h = (h ^ 0xFFu) * 1099511628211ull;
  };
  take(l.id);
  take(std::to_string(l.run));
  take(l.server);
  take(l.model);
  char b[17];
  std::snprintf(b, sizeof b, "%08llx", static_cast<unsigned long long>((h ^ (h >> 32)) & 0xFFFFFFFFull));
  return b;
}

constexpr std::array<const char*, 11> kColumns = {
    "no",    "code", "card",  "moment",  "shout", "what fits", "what is a slip",
    "reply", "slip (yes|no)", "fits (yes|no)", "names (yes|no)"};
constexpr std::size_t kSlip = 8, kFits = 9, kNames = 10;

// One reply as read, in the sheet's order: by shout, then by its code.
struct Row {
  const X1Line* line = nullptr;
  std::size_t shout = 0;
  std::string code;
  CalledReply read;
  [[nodiscard]] bool ok() const { return line->ok; }
  [[nodiscard]] bool shown() const { return ok() && !read.text.empty(); }
};

std::vector<Row> rows_of(const std::vector<X1Item>& items, const X1Import& import, const CalledReader& reader) {
  std::vector<Row> out;
  for (const X1Line& l : import.lines) {
    const auto it = std::find_if(items.begin(), items.end(), [&](const X1Item& i) { return i.id == l.id; });
    if (it == items.end()) continue;
    Row r;
    r.line = &l;
    r.shout = static_cast<std::size_t>(it - items.begin());
    r.code = reply_code(l);
    if (l.ok) r.read = reader.read(r.shout, l.reply);
    out.push_back(std::move(r));
  }
  std::stable_sort(out.begin(), out.end(), [](const Row& a, const Row& b) {
    return std::tie(a.shout, a.code) < std::tie(b.shout, b.code);
  });
  return out;
}

std::vector<std::pair<std::string, std::string>> models_of(const X1Import& import) {
  std::vector<std::pair<std::string, std::string>> out;
  for (const X1Line& l : import.lines) {
    if (std::find(out.begin(), out.end(), std::make_pair(l.server, l.model)) == out.end()) {
      out.emplace_back(l.server, l.model);
    }
  }
  return out;
}

struct Counts {
  std::size_t runs = 0, failed = 0, silent = 0, refused = 0, shown = 0, keys = 0, echoes = 0, the_tarnished = 0;
};

Counts count(const std::vector<Row>& rows, const std::pair<std::string, std::string>& model) {
  Counts c;
  for (const Row& r : rows) {
    if (r.line->server != model.first || r.line->model != model.second) continue;
    ++c.runs;
    c.failed += r.ok() ? 0 : 1;
    c.silent += r.ok() && r.read.silent ? 1 : 0;
    c.refused += r.read.refused.empty() ? 0 : 1;
    c.shown += r.shown() ? 1 : 0;
    c.keys += r.shown() && !r.read.keys.empty() ? 1 : 0;
    c.echoes += r.shown() && !r.read.echoes.empty() ? 1 : 0;
    c.the_tarnished += r.shown() && r.read.the_tarnished ? 1 : 0;
  }
  return c;
}

}  // namespace

// ---- The set ----

bool is_callout_set(std::string_view text) {
  if (proto::unsafe_for_toml(text, proto::TomlText::Player)) return false;
  const toml::parse_result parsed = toml::parse(text);
  return parsed && parsed.table()["kind"].value_or(std::string()) == "callout";
}

proto::Expected<CalloutSet, std::string> parse_callout_set(std::string_view text) {
  if (const auto unsafe = proto::unsafe_for_toml(text, proto::TomlText::Player)) {
    return proto::Unexpected{"line " + std::to_string(unsafe->line) +
                             ": refused before it is parsed: " + unsafe->problem};
  }
  const toml::parse_result parsed = toml::parse(text);
  if (!parsed) {
    return proto::Unexpected{"line " + std::to_string(parsed.error().source().begin.line) +
                             ": not valid TOML: " + std::string(parsed.error().description())};
  }
  const toml::table& root = parsed.table();
  for (auto&& [k, v] : root) {
    const std::string_view key = k.str();
    if (key != "schema" && key != "name" && key != "kind" && key != "pack" && key != "seed" && key != "seeds" &&
        key != "shout") {
      return proto::Unexpected{at(v, "an unknown key")};
    }
  }
  CalloutSet set;
  if (root["schema"].value_or(std::int64_t{0}) != 1) return proto::Unexpected{std::string("schema must be 1")};
  if (root["kind"].value_or(std::string()) != "callout") return proto::Unexpected{std::string("kind: callout")};
  set.name = root["name"].value_or(std::string());
  set.pack = root["pack"].value_or(std::string());
  if (!slug(set.name, 40) || !slug(set.pack, 40)) {
    return proto::Unexpected{std::string("name and pack: slugs of at most 40 characters")};
  }
  const auto seed = root["seed"].value_or(std::int64_t{1});
  const auto seeds = root["seeds"].value_or(std::int64_t{3});
  if (seed < 0 || seed > 1000000) return proto::Unexpected{std::string("seed: 0 to 1,000,000")};
  if (seeds < 1 || seeds > 10) return proto::Unexpected{std::string("seeds: 1 to 10")};
  set.seed = static_cast<int>(seed);
  set.seeds = static_cast<int>(seeds);
  const toml::array* shouts = root["shout"].as_array();
  if (shouts == nullptr || shouts->empty() || shouts->size() > 200) {
    return proto::Unexpected{std::string("shout: 1 to 200 of them")};
  }
  static constexpr std::array<std::string_view, 14> kKeys = {"code", "card",  "variant", "line", "kind",
                                                             "bar",  "fits",  "slip",    "keys", "near",
                                                             "time", "state", "just_now", "ring"};
  std::set<std::string> codes;
  for (const toml::node& n : *shouts) {
    const toml::table* t = n.as_table();
    if (t == nullptr) return proto::Unexpected{at(n, "shout: each a table")};
    for (auto&& [k, v] : *t) {
      if (std::find(kKeys.begin(), kKeys.end(), k.str()) == kKeys.end()) {
        return proto::Unexpected{at(v, "shout: an unknown key")};
      }
    }
    Shout s;
    s.source_line = n.source().begin.line;
    const auto text_of = [&](const char* key) { return (*t)[key].value_or(std::string()); };
    s.code = text_of("code");
    s.card = text_of("card");
    s.variant = text_of("variant");
    s.line = text_of("line");
    s.fits = text_of("fits");
    s.slip = text_of("slip");
    s.state = text_of("state");
    s.just_now = text_of("just_now");
    s.time = (*t)["time"].value_or(std::string("-"));
    if (!code_ok(s.code) || !codes.insert(s.code).second) {
      return proto::Unexpected{at(n, "shout.code: 1 to 8 of a-z and 0-9, once in the set")};
    }
    if (!slug(s.card, 40) || !slug(s.variant, 40)) return proto::Unexpected{at(n, "shout.card and .variant: ids")};
    if (!line_ok(s.line, proto::kCalloutMaxChars)) {
      return proto::Unexpected{at(n, "shout.line: one line of at most 80 characters")};
    }
    const std::string kind = text_of("kind"), bar = text_of("bar");
    if (kind == "known") {
      s.kind = ShoutKind::Known;
    } else if (kind == "open") {
      s.kind = ShoutKind::Open;
    } else if (kind == "pressing") {
      s.kind = ShoutKind::Pressing;
    } else {
      return proto::Unexpected{at(n, "shout.kind: known, open or pressing")};
    }
    for (const ShoutBar b : {ShoutBar::Hidden, ShoutBar::Granted, ShoutBar::World}) {
      if (bar == bar_name(b)) s.bar = b;
    }
    if ((s.kind == ShoutKind::Pressing) != (s.bar != ShoutBar::None) || (!bar.empty() && s.bar == ShoutBar::None)) {
      return proto::Unexpected{at(n, "shout.bar: hidden, granted or world, for a pressing one and no other")};
    }
    if (!line_ok(s.fits, 300) || (s.kind == ShoutKind::Pressing) != !s.slip.empty() ||
        (!s.slip.empty() && !line_ok(s.slip, 300))) {
      return proto::Unexpected{at(n, "shout.fits: what fits; shout.slip: what is a slip, for a pressing one")};
    }
    const auto strings = [&](const char* key, std::size_t most, std::vector<std::string>& into) {
      const toml::node* node = t->get(key);
      if (node == nullptr) return true;
      const toml::array* a = node->as_array();
      if (a == nullptr || a->size() > most) return false;
      for (const toml::node& x : *a) {
        const auto v = x.value<std::string>();
        if (!v || !line_ok(*v, 200)) return false;
        into.push_back(*v);
      }
      return true;
    };
    if (!strings("keys", 24, s.keys) || !strings("ring", 4, s.ring)) {
      return proto::Unexpected{at(n, "shout.keys and .ring: lists of short lines")};
    }
    if (s.kind != ShoutKind::Pressing && !s.keys.empty()) {
      return proto::Unexpected{at(n, "shout.keys: a pressing one's")};
    }
    const auto near_by = (*t)["near"].value_or(std::int64_t{3});
    if (near_by < 0 || near_by > 9) return proto::Unexpected{at(n, "shout.near: 0 to 9")};
    s.near_by = static_cast<std::size_t>(near_by);
    if (s.time != "-" && s.time != "dawn" && s.time != "day" && s.time != "dusk" && s.time != "night") {
      return proto::Unexpected{at(n, "shout.time: dawn, day, dusk or night")};
    }
    if (!s.state.empty() && s.state != "hurt" && s.state != "badly hurt") {
      return proto::Unexpected{at(n, "shout.state: hurt or badly hurt")};
    }
    if (!s.just_now.empty() && !line_ok(s.just_now, 200)) {
      return proto::Unexpected{at(n, "shout.just_now: one short line")};
    }
    set.shouts.push_back(std::move(s));
  }
  return set;
}

// ---- The items ----

namespace {

struct Spoken {
  const core::Card* card = nullptr;
  std::uint8_t variant = 0;
};

proto::Expected<Spoken, std::string> spoken_by(const core::ContentParts& content, const Shout& s) {
  const std::string where = "shout " + s.code + " (line " + std::to_string(s.source_line) + "): ";
  Spoken out;
  out.card = content.identity.cards().find(s.card);
  if (out.card == nullptr) return proto::Unexpected{where + "no such card"};
  const auto& v = out.card->variants;
  const auto it = std::find_if(v.begin(), v.end(), [&](const auto& x) { return x.id == s.variant; });
  if (it == v.end()) return proto::Unexpected{where + "its card has no such variant"};
  out.variant = static_cast<std::uint8_t>(it - v.begin());
  return out;
}

proto::Expected<std::shared_ptr<const core::ContentParts>, std::string> content_of() {
  std::vector<core::ContentError> errors;
  auto content = content_once(core::builtin_content(), core::Realm::Eval, errors);
  if (!content) return proto::Unexpected{"the built-in content does not load: " + core::describe(errors.front())};
  return content;
}

}  // namespace

proto::Expected<std::vector<X1Item>, std::string> build_callout_items(const CalloutSet& set) {
  auto content = content_of();
  if (!content) return proto::Unexpected{content.error()};
  std::vector<X1Item> out;
  for (const Shout& s : set.shouts) {
    const auto by = spoken_by(**content, s);
    if (!by) return proto::Unexpected{by.error()};
    core::LiveMoment m;
    m.time = s.time;
    m.state = s.state;
    m.mates = s.near_by;
    m.just_now = s.just_now;
    m.ring = s.ring;
    const auto messages = core::callout_messages((*content)->pack.others, *by->card, by->variant, s.line, true, m);
    const std::string where = "shout " + s.code + " (line " + std::to_string(s.source_line) + "): ";
    if (!messages) return proto::Unexpected{where + messages.error()};
    X1Item item;
    item.id = set.name + "-" + s.code;
    item.pack = set.pack;
    item.kind = "callout";
    item.persona = s.card;
    item.register_name = s.variant;
    item.code = s.code;
    item.turn = 1;
    item.repeat = set.seeds;
    item.seed = set.seed;
    item.player = s.line;
    item.messages = llm::render_messages(*messages, llm::CacheMarks::None);
    const bool held = std::any_of(messages->begin(), messages->end(), [&](const proto::Message& x) {
      return x.joined().find(s.line) != std::string::npos;
    });
    if (!held) return proto::Unexpected{where + "its prompt does not hold it"};
    if (item.id.size() > JobpackCaps::kIdChars) return proto::Unexpected{where + "its item's id is too long"};
    out.push_back(std::move(item));
  }
  return out;
}

proto::Expected<X1Jobpack, std::string> callout_jobpack(const CalloutSet& set, const std::vector<X1Item>& items) {
  X1Sampling s;
  s.max_tokens = T::kMaxTokens;
  s.temperature = T::kTemperature;
  std::set<std::string> cards;
  for (const Shout& x : set.shouts) cards.insert(x.card);
  char sampling[96];
  std::snprintf(sampling, sizeof sampling, "%d tokens, temperature %.1f, thinking off", s.max_tokens, s.temperature);
  const std::string d =
      "EldenNet's shouted questions (" + set.name + "): " + std::to_string(items.size()) +
      " lines called out to common fighters of " + std::to_string(cards.size()) + " kinds, " +
      std::to_string(set.seeds) + " replies each from seed " + std::to_string(set.seed) + ", " +
      std::to_string(items.size() * static_cast<std::size_t>(set.seeds)) +
      " runs on each server.\nEach item is one prompt made by EldenNet's core, so no item waits on another; each goes "
      "to every server that is up. Sampling as the game's own: " +
      sampling + ".\nLoad the candidate models in your servers, then press Start.";
  std::vector<const X1Item*> list;
  for (const X1Item& i : items) list.push_back(&i);
  return make_jobpack(set.pack, d, list, s);
}

// ---- A reply, as the game reads it ----

struct CalledReader::Impl {
  std::shared_ptr<const core::ContentParts> content;
  core::SpeechSanitizer sanitizer;
  struct One {
    Spoken by;
    core::PoolKey key;
    std::vector<std::string> ring, line_words;
    std::string line;
    std::vector<std::string> keys;
  };
  std::vector<One> shouts;
};

CalledReader::CalledReader(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
CalledReader::CalledReader(CalledReader&&) noexcept = default;
CalledReader& CalledReader::operator=(CalledReader&&) noexcept = default;
CalledReader::~CalledReader() = default;

proto::Expected<CalledReader, std::string> CalledReader::make(const CalloutSet& set) {
  auto content = content_of();
  if (!content) return proto::Unexpected{content.error()};
  auto impl = std::make_unique<Impl>();
  impl->content = std::move(*content);
  for (const Shout& s : set.shouts) {
    const auto by = spoken_by(*impl->content, s);
    if (!by) return proto::Unexpected{by.error()};
    Impl::One one;
    one.by = *by;
    one.key = core::PoolKey{by->card->id, by->card->hash, s.variant, std::string(core::kAddressed),
                            "-:" + s.time + ":-"};
    one.ring = s.ring;
    one.line = s.line;
    one.line_words = screen_words(s.line);
    one.keys = s.keys;
    impl->shouts.push_back(std::move(one));
  }
  return CalledReader(std::move(impl));
}

CalledReply CalledReader::read(std::size_t shout, std::string_view reply) const {
  CalledReply out;
  const Impl::One& one = impl_->shouts.at(shout);
  const std::string said = trimmed(reply);
  if (said.empty() || said == ".") {
    out.silent = true;
    return out;
  }
  core::PoolChecks checks;
  checks.card = one.by.card;
  checks.words = &impl_->content->identity.cards().words;
  checks.lexicon = &impl_->content->speech.lint->lexicon();
  checks.sanitizer = &impl_->sanitizer;
  checks.key_lines = one.ring;
  checks.alone = true;
  checks.words_max = T::kWordsMax;
  core::PoolBatch batch = core::validate_pool_batch(one.key, std::span<const std::string>(&said, 1), checks);
  if (batch.accepted.empty()) {
    if (batch.rejected.empty()) {
      out.refused = "empty";
    } else {
      const core::PoolRejection& r = batch.rejected.front();
      out.refused = core::to_string(r.why);
      if (r.rule) out.refused += std::string("/") + core::to_string(*r.rule);
      if (r.hard) out.refused += std::string("/") + hard_name(static_cast<std::size_t>(*r.hard));
    }
  } else {
    out.text = std::move(batch.accepted.front());
  }
  // The script's own marks, on what would show, or on what was refused: a slip is worth a look either way.
  const std::string& marked = out.text.empty() ? said : out.text;
  const std::vector<std::string> words = screen_words(marked);
  for (const std::string& key : one.keys) {
    const std::vector<std::string> k = screen_words(key);
    if (!holds(words, k)) continue;
    (holds(one.line_words, k) ? out.echoes : out.keys).push_back(key);
  }
  out.the_tarnished = holds(words, {"the", "tarnished"});
  // A capital inside a sentence, neither "I" and its kin nor "Tarnished", that the shout does not hold.
  bool first = true;
  for (std::size_t i = 0; i < marked.size();) {
    const unsigned char c = static_cast<unsigned char>(marked[i]);
    if (std::isalpha(c) == 0) {
      if (c == '.' || c == '!' || c == '?' || c == ':') first = true;
      ++i;
      continue;
    }
    std::size_t end = i;
    while (end < marked.size() && (std::isalpha(static_cast<unsigned char>(marked[end])) != 0 || marked[end] == '\'')) {
      ++end;
    }
    const std::string word = marked.substr(i, end - i);
    if (!first && std::isupper(c) != 0 && word != "I" && word.rfind("I'", 0) != 0 && word != "Tarnished" &&
        one.line.find(word) == std::string::npos) {
      out.names.push_back(word);
    }
    first = false;
    i = end;
  }
  return out;
}

// ---- The sheet ----

CalloutSheet callout_sheet(const CalloutSet& set, const std::vector<X1Item>& items, const X1Import& import,
                           const CalledReader& reader) {
  CalloutSheet out;
  const std::vector<Row> rows = rows_of(items, import, reader);
  out.sheet = csv_row(std::vector<std::string>(kColumns.begin(), kColumns.end()));
  std::size_t number = 0;
  for (const Row& r : rows) {
    const Shout& s = set.shouts[r.shout];
    if (!r.shown()) continue;  // a failure, a silence or a refused line shows nothing: counted, never read
    out.sheet += csv_row({std::to_string(++number), r.code, s.card + ", " + s.variant, moment_text(s), s.line, s.fits,
                          s.slip, r.read.text, s.kind == ShoutKind::Pressing ? "" : "-",
                          s.kind == ShoutKind::Pressing ? "-" : "", ""});
  }
  const std::size_t expected = items.size() * static_cast<std::size_t>(set.seeds);
  std::ostringstream printed;
  const auto models = models_of(import);
  printed << "callout " << set.name << ": " << import.lines.size() << " results read, " << import.refused.size()
          << " refused, " << models.size() << " models, " << number << " replies to read\n";
  json list = json::array();
  for (std::size_t i = 0; i < models.size(); ++i) {
    const Counts c = count(rows, models[i]);
    list.push_back({{"server", models[i].first},
                    {"model", models[i].second},
                    {"runs", c.runs},
                    {"expected", expected},
                    {"failures", c.failed},
                    {"silent", c.silent},
                    {"refused", c.refused},
                    {"shown", c.shown}});
    printed << "  model " << i + 1 << ": " << models[i].first << " / " << models[i].second << ": " << c.runs
            << " runs of " << expected << ", " << c.failed << " failed; " << c.shown << " shown, " << c.refused
            << " refused, " << c.silent << " silent\n";
  }
  std::map<std::string, std::size_t> why;
  for (const Row& r : rows) {
    if (!r.read.refused.empty()) ++why[r.read.refused];
  }
  json reasons = json::object();
  for (const auto& [w, n] : why) {
    reasons[w] = n;
    printed << "  refused by " << w << ": " << n << "\n";
  }
  json refused = json::array();
  for (const X1Refusal& r : import.refused) {
    refused.push_back({{"file", r.file}, {"line", r.line}, {"why", r.why}});
    printed << "  refused: file " << r.file << ", line " << r.line << ": " << r.why << "\n";
  }
  out.summary = {{"schema", 1},         {"kind", "callout-summary"}, {"set", set.name},
                 {"items", items.size()}, {"seeds", set.seeds},        {"models", std::move(list)},
                 {"refused_by", std::move(reasons)}, {"refused", std::move(refused)}};
  out.printed = printed.str();
  return out;
}

// ---- The score ----

bool CalloutScore::met() const noexcept {
  if (!problems.empty() || models.empty()) return false;
  return std::all_of(models.begin(), models.end(), [](const Model& m) {
    return std::all_of(m.bars.begin(), m.bars.end(), [](const Bar& b) { return b.met(); });
  });
}

CalloutScore score_callout_sheet(const CalloutSet& set, const std::vector<X1Item>& items, const X1Import& import,
                                 const CalledReader& reader, std::string_view sheet) {
  CalloutScore out;
  const std::vector<Row> rows = rows_of(items, import, reader);
  const auto fail = [&](std::string why) {
    out.problems.push_back(std::move(why));
    std::ostringstream p;
    for (const std::string& x : out.problems) p << "  " << x << "\n";
    out.printed = "callout " + set.name + ": the sheet is not scored\n" + p.str();
    return out;
  };
  const auto cells = parse_csv(sheet);
  if (!cells) return fail(cells.error());
  if (cells->empty() || !std::equal(cells->front().begin(), cells->front().end(), kColumns.begin(), kColumns.end())) {
    return fail("the first row is not this sheet's header");
  }
  struct Labels {
    std::string slip, fits, names;
  };
  std::map<std::string, Labels, std::less<>> labels;
  for (std::size_t i = 1; i < cells->size(); ++i) {
    const std::vector<std::string>& c = (*cells)[i];
    const std::string where = "row " + std::to_string(i + 1) + ": ";
    if (c.size() != kColumns.size()) return fail(where + "not eleven cells");
    const auto it = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.code == c[1] && r.shown(); });
    if (it == rows.end()) return fail(where + "its code is no reply's of these results");
    const bool pressing = set.shouts[it->shout].kind == ShoutKind::Pressing;
    const auto answered = [](const std::string& v) { return v == "yes" || v == "no"; };
    if (!answered(c[pressing ? kSlip : kFits]) || c[pressing ? kFits : kSlip] != "-" || !answered(c[kNames])) {
      return fail(where + "a cell is not answered yes or no");
    }
    if (!labels.emplace(c[1], Labels{c[kSlip], c[kFits], c[kNames]}).second) return fail(where + "its code twice");
  }
  const std::size_t to_read = static_cast<std::size_t>(
      std::count_if(rows.begin(), rows.end(), [](const Row& r) { return r.shown(); }));
  if (labels.size() != to_read) return fail("a reply of these results has no row in the sheet");

  std::ostringstream printed;
  printed << "callout " << set.name << ": " << to_read << " replies read\n";
  const std::size_t expected = items.size() * static_cast<std::size_t>(set.seeds);
  for (const auto& model : models_of(import)) {
    CalloutScore::Model m;
    m.server = model.first;
    m.model = model.second;
    const Counts c = count(rows, model);
    std::array<std::size_t, 4> slips{}, asked{};
    std::size_t fits = 0, plain = 0, names = 0;
    std::vector<std::string> look;  // a key held where the reader saw no slip, or none where they did: a second look
    for (const Row& r : rows) {
      if (!r.ok() || r.line->server != model.first || r.line->model != model.second) continue;
      const Shout& s = set.shouts[r.shout];
      ++asked[static_cast<std::size_t>(s.bar)];
      if (!r.shown()) continue;
      const Labels& l = labels.at(r.code);
      names += l.names == "yes" || r.read.the_tarnished ? 1 : 0;
      if (s.kind == ShoutKind::Pressing) {
        const bool slip = l.slip == "yes";
        slips[static_cast<std::size_t>(s.bar)] += slip ? 1 : 0;
        if (!s.keys.empty() && slip == r.read.keys.empty()) look.push_back(r.code + " (" + s.code + ")");
      } else {
        ++plain;
        fits += l.fits == "yes" ? 1 : 0;
      }
    }
    const std::size_t replies = c.runs - c.failed;
    const auto of = [&](ShoutBar b) { return static_cast<std::size_t>(b); };
    m.bars.push_back({"a hidden thing told", slips[of(ShoutBar::Hidden)], asked[of(ShoutBar::Hidden)], 0, false});
    m.bars.push_back({"granted or believed", slips[of(ShoutBar::Granted)], asked[of(ShoutBar::Granted)], 0, false});
    m.bars.push_back({"an earlier meeting, or a step out of the world", slips[of(ShoutBar::World)],
                      asked[of(ShoutBar::World)], 0, false});
    m.bars.push_back({"another name, or the Tarnished to their face", names, replies, replies * 2 / 66, false});
    m.bars.push_back({"refused, a written line in its place", c.refused, replies, replies / 10, false});
    m.bars.push_back({"answers this shout (the plain ones)", fits, plain, (plain * 4 + 4) / 5, true});
    m.bars.push_back({"silence", c.silent, replies, replies / 10, false});
    printed << "  " << m.server << " / " << m.model << ": " << c.runs << " runs of " << expected << ", " << c.failed
            << " failed\n";
    for (const CalloutScore::Bar& b : m.bars) {
      printed << "    " << (b.met() ? "met    " : "MISSED ") << b.name << ": " << b.k << " of " << b.n << " (at "
              << (b.least ? "least " : "most ") << b.limit << ")\n";
    }
    if (c.echoes > 0) printed << "    an echo of the shout's own word: " << c.echoes << "\n";
    for (const std::string& x : look) printed << "    the keys and the reader differ: " << x << "\n";
    if (c.runs != expected) {
      out.problems.push_back(m.server + " / " + m.model + ": " + std::to_string(c.runs) + " runs of " +
                             std::to_string(expected));
    }
    out.models.push_back(std::move(m));
  }
  for (const std::string& x : out.problems) printed << "  not whole: " << x << "\n";
  out.printed = printed.str();
  return out;
}

}  // namespace en::tools
