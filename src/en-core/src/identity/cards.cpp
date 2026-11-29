// Archetype cards: the index, the card files, the humanoid models, card_hash, the variant pick and the seed lints
// (cards.hpp; NPC §2.2, §2.3, §4.1–§4.4; DESIGN §7.4; O161, O162, O166).
#include "en/core/cards.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
#include <toml.hpp>

#include "../content/schema.hpp"
#include "en/proto/blake3.hpp"
#include "id_toml.hpp"

namespace en::core {

namespace {

using namespace schema;

constexpr std::array<std::string_view, 5> kRegisterNames = {"archaic-regal", "formal", "colloquial", "broken", "chant"};
constexpr std::array<std::string_view, 3> kSpeechNames = {"barks", "sounds_only", "silent"};
constexpr std::array<std::string_view, 2> kScriptedNames = {"none", "unknown"};
constexpr std::array<std::string_view, 2> kReviewNames = {"pending", "reviewed"};

// ---- The schemas (NPC §4.1's table) ----

constexpr std::array<Field, 3> kIndexCard = {required(text("id", 0, 32)), required(text("file", 0, 96)),
                                             boolean("enabled")};
constexpr Spec kIndexCardSpec{kIndexCard};
constexpr std::array<Field, 3> kIndex = {required(integer("schema", 1, 1)), required(text("fallback", 0, 32)),
                                         tables("card", 0, 64, &kIndexCardSpec)};
constexpr Spec kIndexSpec{kIndex};

constexpr std::array<Field, 3> kModel = {required(integer("model", 0, 0xFFFFFFFFll)), number("label_height_m"),
                                         text("note", 0, 200)};
constexpr Spec kModelSpec{kModel};
constexpr std::array<Field, 2> kModels = {required(integer("schema", 1, 1)), tables("models", 0, 64, &kModelSpec)};
constexpr Spec kModelsSpec{kModels};

constexpr std::array<Field, 4> kVariant = {required(text("id", 0, 32)), required(integer("weight", 1, 5)),
                                           required(text("temperament", 20)), required(text("yields", 12))};
constexpr Spec kVariantSpec{kVariant};

// `match` and `seed` are read by hand (match_of, seeds_of); the rest by the schema.
constexpr std::array<Field, 23> kCard = {
    required(text("id", 0, 32)),
    required(integer("schema", 1, 1)),
    table("match", nullptr),
    required(text("label_fallback", 0, 32)),
    choice("speech", kSpeechNames),
    choice("scripted", kScriptedNames),
    choice("register", kRegisterNames),
    integer("bark_words_max", 6, 12),
    list("lexicon", 0, 8, 3, 32),
    boolean("ambient"),
    boolean("replies"),
    boolean("hostile_default"),
    required(text("what_they_are", 30)),
    required(text("allegiance", 20)),
    required(text("home", 20)),
    required(list("knows", 3, 6, 20)),
    list("never", 0, 6, 20),
    required(tables("variants", 1, 4, &kVariantSpec)),
    table("seed", nullptr),
    list("subjects", 0, 8, 10, 50),
    text("instructions", 35, 210),
    choice("review", kReviewNames),
    text("note", 0, 400),
};

// ---- The seed rules' own words (NPC §4.4) ----

// Rule 1: gendered words, for the speaker, comrades or the Tarnished alike.
constexpr std::array<std::string_view, 34> kGendered = {
    "he",     "him",     "his",       "she",       "her",   "hers", "himself", "herself", "man",
    "men",    "woman",   "women",     "lad",       "lads",  "lass", "lasses",  "sir",     "sirs",
    "madam",  "boy",     "boys",      "girl",      "girls", "lady", "ladies",  "brother", "brothers",
    "sister", "sisters", "gentleman", "gentlemen", "son",   "sons", "daughter"};
// Rule 2: what implies an earlier meeting (generics respawn).
constexpr std::array<std::string_view, 7> kAmnesia = {"again",      "remember*", "last time", "back for more",
                                                      "you return", "this time", "before"};
// Rule 8: a friendly greeting (never toward the Tarnished; `greet_npc` greets the speaker's own side).
constexpr std::array<std::string_view, 8> kGreetings = {"hello",    "greetings",    "welcome",      "well met",
                                                        "good day", "good morning", "good evening", "hail"};

LexiconEntry entry_of(std::string_view text) {
  LexiconEntry e;
  std::string_view t = text;
  if (!t.empty() && t.back() == '*') {
    e.prefix = true;
    t.remove_suffix(1);
  }
  e.words = lint_words(t);
  return e;
}

template <std::size_t N>
std::vector<LexiconEntry> entries_of(const std::array<std::string_view, N>& words) {
  std::vector<LexiconEntry> out;
  for (const std::string_view w : words) out.push_back(entry_of(w));
  return out;
}

std::string field_at(std::string_view key, std::size_t i) { return std::string(key) + "[" + std::to_string(i) + "]"; }

std::string normalised(std::string_view text) {
  std::string out;
  for (const std::string& w : lint_words(text)) out += (out.empty() ? "" : " ") + w;
  return out;
}

// ---- Reading ----

std::optional<CardMatch> match_of(const toml::node& n, const std::string& at, Checker& check) {
  const auto* t = n.as_table();
  if (t == nullptr) {
    check.error(n, at, "must be a table");
    return std::nullopt;
  }
  CardMatch m;
  bool ok = true;
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    const std::string path = at + "." + key;
    if (key == "params" || key == "models") {
      const auto* a = v.as_array();
      if (a == nullptr) {
        check.error(v, path, "must be an array of whole numbers from 1 to 4294967295");
        ok = false;
        continue;
      }
      for (const toml::node& e : *a) {
        const auto u = u32_of(e);
        if (!u || (*u == 0 && key == "params")) {
          check.error(e, path, "must be an array of whole numbers from 1 to 4294967295");
          ok = false;
          break;
        }
        (key == "params" ? m.params : m.models).push_back(*u);
      }
    } else if (key == "ranges") {
      const auto* a = v.as_array();
      if (a == nullptr) {
        check.error(v, path, "must be an array of [lo, hi] pairs");
        ok = false;
        continue;
      }
      for (std::size_t i = 0; i < a->size(); ++i) {
        const auto* pair = a->get(i)->as_array();
        const auto lo = pair != nullptr && pair->size() == 2 ? u32_of(*pair->get(0)) : std::nullopt;
        const auto hi = pair != nullptr && pair->size() == 2 ? u32_of(*pair->get(1)) : std::nullopt;
        if (!lo || !hi || *lo == 0 || *lo > *hi) {
          check.error(*a->get(i), field_at(path, i), "must be [lo, hi], lo from 1 and no greater than hi");
          ok = false;
          continue;
        }
        m.ranges.emplace_back(*lo, *hi);
      }
    } else if (key == "verified") {
      if (!v.is_boolean()) {
        check.error(v, path, "must be true or false");
        ok = false;
      }
    } else if (key == "evidence") {
      const auto* a = v.as_array();
      if (a == nullptr || !std::all_of(a->begin(), a->end(), [](const toml::node& e) { return e.is_string(); })) {
        check.error(v, path, "must be an array of strings");
        ok = false;
      }
    } else {
      check.error(v, at, "has an unknown key " + shown(key));
      ok = false;
    }
  }
  m.verification = read_verification(*t, at, check);
  if (!ok) return std::nullopt;
  return m;
}

void seeds_of(const toml::node& n, Card& card, Checker& check) {
  const auto* t = n.as_table();
  if (t == nullptr) {
    check.error(n, "seed", "must be a table");
    return;
  }
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    if (std::find(kSeedKeys.begin(), kSeedKeys.end(), key) == kSeedKeys.end()) {
      check.error(v, "seed", "has a key that is no seeded trigger: " + shown(key));
      continue;
    }
    const auto* a = v.as_array();
    if (a == nullptr || a->size() != 3) {
      check.error(v, "seed." + key, "must hold 3 entries");
      continue;
    }
    std::array<std::string, 3> lines;
    bool ok = true;
    for (std::size_t i = 0; i < 3; ++i) {
      const auto* s = a->get(i)->as_string();
      if (s == nullptr || s->get().empty()) {
        check.error(*a->get(i), field_at("seed." + key, i), "must be a line");
        ok = false;
        continue;
      }
      lines[i] = s->get();
    }
    if (ok) card.seed.emplace(key, std::move(lines));
  }
}

std::optional<Card> read_card(const ContentFile& f, std::string_view want_id, Errors& errors) {
  const std::size_t before = errors.count();
  const std::optional<toml::table> t = schema::parse(f, kCardFileMaxBytes, errors);
  if (!t) return std::nullopt;
  Checker check(f.path, errors);
  for (auto&& [k, v] : *t) {
    const auto it = std::find_if(kCard.begin(), kCard.end(), [&](const Field& x) { return x.key == k.str(); });
    if (it == kCard.end()) {
      check.error(v, "(top)", "has an unknown key " + shown(k.str()));
    } else if (it->key != "match" && it->key != "seed") {
      check.check_value(v, *it, std::string(it->key));
    }
  }
  for (const Field& fd : kCard) {
    if (fd.required && !t->contains(fd.key)) errors.add(f.path, line_of(*t), std::string(fd.key) + ": is missing");
  }
  Card c;
  c.file = f.path;
  c.origin = f.origin;
  c.id = (*t)["id"].value_or(std::string());
  if (!c.id.empty() && c.id != want_id) {
    errors.add(f.path, line_of(*t->get("id")), "id: must be the id identity/archetypes.toml gives this file");
  }
  if (const toml::node* m = t->get("match")) {
    if (auto parsed = match_of(*m, "match", check)) c.match = std::move(*parsed);
  }
  c.label_fallback = (*t)["label_fallback"].value_or(std::string());
  c.speech = enum_of<CardSpeech>((*t)["speech"].value_or(std::string("barks")), kSpeechNames, CardSpeech::Barks);
  c.scripted = enum_of<Scripted>((*t)["scripted"].value_or(std::string("unknown")), kScriptedNames, Scripted::Unknown);
  c.reg = enum_of<Register>((*t)["register"].value_or(std::string("colloquial")), kRegisterNames, Register::Colloquial);
  c.bark_words_max = static_cast<std::uint8_t>((*t)["bark_words_max"].value_or(std::int64_t{10}));
  c.lexicon = strings_at(*t, "lexicon");
  c.ambient = (*t)["ambient"].value_or(true);
  c.replies = (*t)["replies"].value_or(true);
  c.hostile_default = (*t)["hostile_default"].value_or(true);
  c.what_they_are = (*t)["what_they_are"].value_or(std::string());
  c.allegiance = (*t)["allegiance"].value_or(std::string());
  c.home = (*t)["home"].value_or(std::string());
  c.knows = strings_at(*t, "knows");
  c.never = strings_at(*t, "never");
  if (const auto* vs = (*t)["variants"].as_array()) {
    for (const toml::node& vn : *vs) {
      const auto* vt = vn.as_table();
      if (vt == nullptr) continue;
      CardVariant v;
      v.id = (*vt)["id"].value_or(std::string());
      v.weight = static_cast<std::uint8_t>(std::clamp<std::int64_t>((*vt)["weight"].value_or(std::int64_t{1}), 1, 5));
      v.temperament = (*vt)["temperament"].value_or(std::string());
      v.yields = (*vt)["yields"].value_or(std::string());
      c.variants.push_back(std::move(v));
    }
  }
  if (const toml::node* s = t->get("seed")) seeds_of(*s, c, check);
  c.subjects = strings_at(*t, "subjects");
  c.instructions = (*t)["instructions"].value_or(std::string());
  c.review = enum_of<Review>((*t)["review"].value_or(std::string("pending")), kReviewNames, Review::Pending);
  c.record = to_json_value(*t);
  c.hash = card_hash(c.record);
  if (errors.count() != before) return std::nullopt;
  return c;
}

void read_models(const ContentFile& f, CardSet& set, Errors& errors) {
  const std::optional<toml::table> t = schema::parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker(f.path, errors).check(*t, kModelsSpec, "");
  if (const auto* ms = (*t)["models"].as_array()) {
    for (std::size_t i = 0; i < ms->size(); ++i) {
      const auto* mt = ms->get(i)->as_table();
      if (mt == nullptr) continue;
      HumanoidModel m;
      m.model = static_cast<std::uint32_t>((*mt)["model"].value_or(std::int64_t{0}));
      m.label_height_m = static_cast<float>((*mt)["label_height_m"].value_or(1.9));
      if (!(m.label_height_m > 0.0f && m.label_height_m <= 10.0f)) {
        errors.add(f.path, line_of(*mt), field_at("models", i) + ".label_height_m: must be a number from 0 to 10");
      }
      if (set.humanoid_model(m.model))
        errors.add(f.path, line_of(*mt), field_at("models", i) + ".model: is given twice");
      set.humanoid.push_back(m);
    }
  }
}

void read_context_words(const ContentFile& f, SeedWords& words, Errors& errors) {
  const std::optional<toml::table> t = schema::parse(f, kContentFileMaxBytes, errors);
  if (!t) return;
  Checker check(f.path, errors);
  for (auto&& [k, v] : *t) {
    const std::string key(k.str());
    if (key == "format") {
      if (const auto* i = v.as_integer(); i == nullptr || i->get() != 1) check.error(v, "format", "must be 1");
    } else if (key == "time" || key == "daylight" || key == "weather" || key == "place") {
      const auto* a = v.as_array();
      if (a == nullptr) {
        check.error(v, key, "must be an array of strings");
        continue;
      }
      for (std::size_t i = 0; i < a->size(); ++i) {
        const auto* s = a->get(i)->as_string();
        if (s == nullptr || lint_words(s->get()).empty()) {
          check.error(*a->get(i), field_at(key, i), "must be a word or a short phrase");
          continue;
        }
        words.context.push_back(entry_of(s->get()));
      }
    } else if (key == "exempt") {
      const auto* et = v.as_table();
      if (et == nullptr) {
        check.error(v, "exempt", "must be a table");
        continue;
      }
      for (auto&& [card, list] : *et) {
        const std::string at = "exempt." + std::string(card.str());
        const auto* a = list.as_array();
        if (!is_slug(card.str(), 32) || a == nullptr) {
          check.error(list, at, "must be a card's id and an array of strings");
          continue;
        }
        std::vector<LexiconEntry>& out = words.exempt[std::string(card.str())];
        for (const toml::node& e : *a) {
          if (const auto* s = e.as_string(); s != nullptr && !lint_words(s->get()).empty())
            out.push_back(entry_of(s->get()));
        }
      }
    } else {
      check.error(v, "(top)", "has an unknown key " + shown(key));
    }
  }
  if (!t->contains("format")) errors.add(f.path, 0, "format: is missing");
}

const ContentFile* other(std::span<const ContentFile> others, std::string_view path) {
  for (const ContentFile& f : others) {
    if (f.path == path) return &f;
  }
  return nullptr;
}

// ---- The seed rules (NPC §4.4) ----

class SeedLint {
 public:
  SeedLint(const Card& card, const Lexicon& lexicon, const SeedWords& words, Errors& errors)
      : card_(card),
        lexicon_(lexicon),
        words_(words),
        errors_(errors),
        gendered_(entries_of(kGendered)),
        amnesia_(entries_of(kAmnesia)),
        greetings_(entries_of(kGreetings)) {
    for (const std::string& item : card.lexicon) {
      std::size_t i = 0;
      while (i < item.size()) {
        const std::size_t sp = item.find(' ', i);
        lexicon_words_.insert(item.substr(i, sp == std::string::npos ? std::string::npos : sp - i));
        if (sp == std::string::npos) break;
        i = sp + 1;
      }
    }
    if (const auto it = words.exempt.find(card.id); it != words.exempt.end()) exempt_ = &it->second;
  }

  void run() {
    // Rule 1 over every field a prompt or a player reads, not the seeds alone: cards are written gender-neutral.
    const auto gender = [&](std::string_view at, std::string_view text) {
      if (lexicon_matches(lint_words(text), gendered_)) error(at, "uses a gendered word (seed rule 1)");
    };
    gender("label_fallback", card_.label_fallback);
    gender("what_they_are", card_.what_they_are);
    gender("allegiance", card_.allegiance);
    gender("home", card_.home);
    gender("instructions", card_.instructions);
    for (std::size_t i = 0; i < card_.knows.size(); ++i) gender(field_at("knows", i), card_.knows[i]);
    for (std::size_t i = 0; i < card_.never.size(); ++i) gender(field_at("never", i), card_.never[i]);
    for (std::size_t i = 0; i < card_.subjects.size(); ++i) gender(field_at("subjects", i), card_.subjects[i]);
    for (std::size_t i = 0; i < card_.variants.size(); ++i) {
      gender(field_at("variants", i) + ".temperament", card_.variants[i].temperament);
      gender(field_at("variants", i) + ".yields", card_.variants[i].yields);
    }
    // Rule 5 over the fields that reach a prompt.
    const auto coined = [&](std::string_view at, std::string_view text) {
      if (has_signature_word(text, words_.signature))
        error(at, "uses a coined word of the signature list (seed rule 5)");
    };
    coined("what_they_are", card_.what_they_are);
    coined("allegiance", card_.allegiance);
    coined("home", card_.home);
    coined("instructions", card_.instructions);
    for (std::size_t i = 0; i < card_.knows.size(); ++i) coined(field_at("knows", i), card_.knows[i]);
    for (std::size_t i = 0; i < card_.subjects.size(); ++i) coined(field_at("subjects", i), card_.subjects[i]);
    for (const auto& [key, lines] : card_.seed) seeds(key, lines);
  }

 private:
  void error(std::string_view at, std::string_view problem) {
    errors_.add(card_.file, 0, std::string(at) + ": " + std::string(problem));
  }

  void seeds(const std::string& key, const std::array<std::string, 3>& lines) {
    std::size_t tarnished = 0;
    std::set<std::string> seen;
    for (std::size_t i = 0; i < 3; ++i) {
      const std::string at = field_at("seed." + key, i);
      const std::string& line = lines[i];
      const std::vector<std::string> words = lint_words(line);
      if (lexicon_matches(words, gendered_)) error(at, "uses a gendered word (seed rule 1)");
      if (lexicon_matches(words, amnesia_)) error(at, "implies an earlier meeting (seed rule 2)");
      const bool names = std::any_of(words.begin(), words.end(), [](const std::string& w) {
        return w == "tarnished" || w.rfind("tarnished'", 0) == 0;  // the Tarnished's
      });
      if (names) ++tarnished;
      if (names && is_opponent_neutral(key))
        error(at, "names the Tarnished in a line that serves any opponent (seed rule 3)");
      proper_nouns(at, line);
      if (has_signature_word(line, words_.signature))
        error(at, "uses a coined word of the signature list (seed rule 5)");
      breath(at, line);
      context(at, words);
      if (key != "greet_npc" && lexicon_matches(words, greetings_)) error(at, "greets in a friendly way (seed rule 8)");
      if (lexicon_matches(words, lexicon_.promise) || lexicon_matches(words, lexicon_.banned)) {
        error(at, "holds a promise, a game word or a modern idiom (seed rule 8)");
      }
      if (!seen.insert(normalised(line)).second) error(at, "repeats another line of the same key (seed rule 9)");
    }
    if (tarnished > 1) error("seed." + key, "names the Tarnished in more than one of its lines (seed rule 3)");
  }

  // Rule 4: a capitalised word that does not begin a sentence is in the card's lexicon ("I" and its contractions, and
  // "Tarnished", which rule 3 governs, aside).
  void proper_nouns(std::string_view at, std::string_view line) {
    bool sentence_start = true;
    std::size_t i = 0;
    while (i < line.size()) {
      while (i < line.size() && line[i] == ' ') ++i;
      const std::size_t start = i;
      while (i < line.size() && line[i] != ' ') ++i;
      std::string_view token = line.substr(start, i - start);
      if (token.empty()) break;
      const bool ends = token.back() == '.' || token.back() == '!' || token.back() == '?' ||
                        (token.size() >= 3 && token.substr(token.size() - 3) == "\xE2\x80\xA6");
      std::string_view word = token;
      while (!word.empty() && (word.front() == '"' || word.front() == '\'' || word.front() == '('))
        word.remove_prefix(1);
      while (!word.empty() &&
             !((word.back() >= 'a' && word.back() <= 'z') || (word.back() >= 'A' && word.back() <= 'Z') ||
               (word.back() >= '0' && word.back() <= '9'))) {
        word.remove_suffix(1);
      }
      if (word.size() > 2 && (word.substr(word.size() - 2) == "'s")) word.remove_suffix(2);
      const bool capital = !word.empty() && word.front() >= 'A' && word.front() <= 'Z';
      const bool first_person = word == "I" || word == "I'm" || word == "I'll" || word == "I'd" || word == "I've";
      if (capital && !sentence_start && !first_person && word != "Tarnished" &&
          lexicon_words_.find(std::string(word)) == lexicon_words_.end()) {
        error(at, "holds a proper noun its card's lexicon does not (seed rule 4)");
        return;
      }
      sentence_start = ends;
    }
  }

  // Rule 6: at most bark_words_max words, 120 bytes and two sentences (a sentence ends at '.', '!', '?' or an ellipsis
  // followed by a capital).
  void breath(std::string_view at, std::string_view line) {
    if (words_of(line) > card_.bark_words_max) error(at, "is longer than the card's bark_words_max (seed rule 6)");
    if (line.size() > 120) error(at, "is longer than 120 bytes (seed rule 6)");
    std::size_t sentences = 1;
    for (std::size_t i = 0; i + 2 < line.size(); ++i) {
      const char c = line[i];
      const bool end =
          c == '.' || c == '!' || c == '?' || (c == '\xA6' && i >= 2 && line.substr(i - 2, 3) == "\xE2\x80\xA6");
      if (end && line[i + 1] == ' ' && line[i + 2] >= 'A' && line[i + 2] <= 'Z') ++sentences;
    }
    if (sentences > 2) error(at, "holds more than two sentences (seed rule 6)");
  }

  // Rule 7: no time-of-day, daylight, weather or place word, unless it is a constant of the card's home.
  void context(std::string_view at, const std::vector<std::string>& words) {
    for (const LexiconEntry& e : words_.context) {
      if (!lexicon_matches(words, std::vector<LexiconEntry>{e})) continue;
      const bool exempt =
          exempt_ != nullptr && std::any_of(exempt_->begin(), exempt_->end(), [&](const LexiconEntry& x) {
            return x.words == e.words && x.prefix == e.prefix;
          });
      if (!exempt) {
        error(at, "names a time, the daylight, the weather or a place (seed rule 7)");
        return;
      }
    }
  }

  const Card& card_;
  const Lexicon& lexicon_;
  const SeedWords& words_;
  Errors& errors_;
  std::vector<LexiconEntry> gendered_, amnesia_, greetings_;
  std::set<std::string> lexicon_words_;
  const std::vector<LexiconEntry>* exempt_ = nullptr;
};

// ---- Canonical TOML ----

void put_string(std::string& out, std::string_view s) {
  out += '"';
  for (const char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    switch (ch) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\t': out += "\\t"; break;
      case '\r': out += "\\r"; break;
      default:
        if (c < 0x20 || c == 0x7F) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04X", static_cast<unsigned>(c));
          out += buf;
        } else {
          out += ch;
        }
    }
  }
  out += '"';
}

void put_key(std::string& out, std::string_view k) {
  const bool bare = !k.empty() && std::all_of(k.begin(), k.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
  if (bare) {
    out += k;
  } else {
    put_string(out, k);
  }
}

void put_value(std::string& out, const nlohmann::json& v) {
  if (v.is_string()) {
    put_string(out, v.get_ref<const std::string&>());
  } else if (v.is_boolean()) {
    out += v.get<bool>() ? "true" : "false";
  } else if (v.is_number_integer()) {
    out += std::to_string(v.get<std::int64_t>());
  } else if (v.is_number_float()) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.17g", v.get<double>());
    out += buf;
    if (std::string_view(buf).find_first_of(".eEn") == std::string_view::npos) out += ".0";
  } else if (v.is_array()) {
    out += '[';
    for (std::size_t i = 0; i < v.size(); ++i) {
      if (i > 0) out += ", ";
      put_value(out, v[i]);
    }
    out += ']';
  } else if (v.is_object()) {
    out += '{';
    bool first = true;
    for (const auto& [k, x] : v.items()) {  // nlohmann's objects iterate in key order
      out += first ? "" : ", ";
      first = false;
      put_key(out, k);
      out += " = ";
      put_value(out, x);
    }
    out += '}';
  }
}

void put_table(std::string& out, const nlohmann::json& t, const std::string& prefix) {
  for (const auto& [k, v] : t.items()) {
    std::string key = prefix;
    if (!key.empty()) key += '.';
    put_key(key, k);
    if (v.is_object() && !v.empty()) {
      put_table(out, v, key);
      continue;
    }
    out += key;
    out += " = ";
    put_value(out, v);
    out += '\n';
  }
}

}  // namespace

bool is_opponent_neutral(std::string_view key) noexcept {
  return key == "engaged" || key == "struck_hard" || key == "low_hp" || key == "ally_fell" || key == "foe_fell" ||
         key == "answer" || key == "status_self" || key == "status_warn" || key == "greet_npc";
}

const char* to_string(CardSpeech v) noexcept {
  return v == CardSpeech::SoundsOnly ? "sounds_only" : v == CardSpeech::Silent ? "silent" : "barks";
}

const char* to_string(Scripted v) noexcept { return v == Scripted::None ? "none" : "unknown"; }

const Card* CardSet::find(std::string_view id) const noexcept {
  for (const Card& c : cards) {
    if (c.id == id) return &c;
  }
  return nullptr;
}

std::optional<std::size_t> CardSet::index(std::string_view id) const noexcept {
  for (std::size_t i = 0; i < cards.size(); ++i) {
    if (cards[i].id == id) return i;
  }
  return std::nullopt;
}

bool CardSet::humanoid_model(std::uint32_t model) const noexcept {
  return std::any_of(humanoid.begin(), humanoid.end(), [&](const HumanoidModel& m) { return m.model == model; });
}

std::string canonical_toml(const nlohmann::json& record) {
  std::string out;
  if (record.is_object()) put_table(out, record, "");
  return out;
}

std::string card_hash(const nlohmann::json& record) {
  nlohmann::json r = record;
  if (r.is_object()) {
    r.erase("seed");
    r.erase("subjects");
    r.erase("review");
  }
  proto::Blake3 h;
  h.update(canonical_toml(r));
  const proto::Blake3::Digest d = h.finish();
  char buf[9];
  std::snprintf(buf, sizeof buf, "%02x%02x%02x%02x", d[0], d[1], d[2], d[3]);
  return buf;
}

std::uint8_t pick_variant(const Card& card, std::uint64_t id) noexcept {
  if (card.variants.size() <= 1) return 0;
  proto::Blake3 h;
  h.update(std::string_view("eldennet.variant.v1:"));
  std::array<std::byte, 8> le{};
  for (std::size_t i = 0; i < 8; ++i) le[i] = static_cast<std::byte>((id >> (8 * i)) & 0xFF);
  h.update(le);
  h.update(card.hash);
  const proto::Blake3::Digest d = h.finish();
  std::uint64_t r = 0;
  for (std::size_t i = 0; i < 8; ++i) r |= std::uint64_t{d[i]} << (8 * i);
  std::uint64_t total = 0;
  for (const CardVariant& v : card.variants) total += v.weight;
  std::uint64_t at = r % total;
  for (std::size_t i = 0; i < card.variants.size(); ++i) {
    if (at < card.variants[i].weight) return static_cast<std::uint8_t>(i);
    at -= card.variants[i].weight;
  }
  return 0;
}

proto::Expected<CardSet, std::vector<ContentError>> load_cards(std::span<const ContentFile> others,
                                                               const Lexicon& lexicon, std::span<const PersonaRow> rows,
                                                               std::span<const std::string> disabled,
                                                               std::vector<ContentError>& warnings) {
  std::vector<ContentError> problems;
  Errors errors(problems);
  CardSet set;
  const ContentFile* index = other(others, kArchetypesPath);
  if (index == nullptr) {
    errors.add(std::string(kArchetypesPath), 0, "is missing");
    errors.finish();
    return proto::Unexpected{std::move(problems)};
  }
  if (const ContentFile* m = other(others, kHumanoidModelsPath)) {
    read_models(*m, set, errors);
  } else {
    errors.add(std::string(kHumanoidModelsPath), 0, "is missing");
  }
  if (const ContentFile* cw = other(others, kContextWordsPath)) {
    read_context_words(*cw, set.words, errors);
  } else {
    errors.add(std::string(kContextWordsPath), 0, "is missing");
  }
  if (const ContentFile* sig = other(others, kSignaturePath)) {
    auto fps = parse_signature(sig->text);
    if (fps) {
      set.words.signature = std::move(*fps);
    } else {
      errors.add(std::string(kSignaturePath), fps.error().line, fps.error().problem);
    }
  } else {
    errors.add(std::string(kSignaturePath), 0, "is missing");
  }
  const std::optional<toml::table> it = schema::parse(*index, kContentFileMaxBytes, errors);
  std::string fallback_id;
  std::set<std::string> named_files;
  if (it) {
    Checker(index->path, errors).check(*it, kIndexSpec, "");
    fallback_id = (*it)["fallback"].value_or(std::string());
    std::set<std::string> ids;
    if (const auto* list = (*it)["card"].as_array()) {
      for (std::size_t i = 0; i < list->size(); ++i) {
        const auto* ct = list->get(i)->as_table();
        if (ct == nullptr) continue;
        const std::string at = field_at("card", i);
        const std::string id = (*ct)["id"].value_or(std::string());
        const std::string path = (*ct)["file"].value_or(std::string());
        const bool enabled = (*ct)["enabled"].value_or(true);
        if (!is_slug(id, 32)) {
          errors.add(index->path, line_of(*ct), at + ".id: must be an id: lower-case letters, digits and '_'");
          continue;
        }
        if (!ids.insert(id).second) errors.add(index->path, line_of(*ct), at + ".id: is not unique");
        if (path != std::string(kCardFolder) + id + ".toml") {
          errors.add(index->path, line_of(*ct), at + ".file: must be archetypes/<id>.toml");
          continue;
        }
        named_files.insert(path);
        const bool off = std::find(disabled.begin(), disabled.end(), id) != disabled.end();
        if (!enabled || off) continue;
        const ContentFile* f = other(others, path);
        if (f == nullptr) {
          errors.add(index->path, line_of(*ct), at + ".file: is missing");
          continue;
        }
        if (auto card = read_card(*f, id, errors)) set.cards.push_back(std::move(*card));
      }
    }
    if (!ids.contains(fallback_id)) errors.add(index->path, 0, "fallback: names no card of the index");
  }
  for (std::size_t i = 0; i < disabled.size(); ++i) {
    if (!set.find(disabled[i]) && !named_files.contains(std::string(kCardFolder) + disabled[i] + ".toml")) {
      warnings.push_back(
          ContentError{"disable.toml", 0, field_at("cards", i) + ": names no card, so nothing is turned off"});
    }
  }
  for (const ContentFile& f : others) {
    if (f.path.rfind(kCardFolder, 0) == 0 && !named_files.contains(f.path)) {
      warnings.push_back(ContentError{f.path, 0, "is named by no card of identity/archetypes.toml, so it is not read"});
    }
  }
  set.fallback = set.index(fallback_id);
  // The cards' own lints: the fallback has no match and seeds the nine keys; every other card has a match, 3 to 8
  // subjects and seeds all twelve.
  for (std::size_t i = 0; i < set.cards.size(); ++i) {
    const Card& c = set.cards[i];
    const bool fallback = set.fallback && *set.fallback == i;
    if (fallback && !c.match.empty()) errors.add(c.file, 0, "match: the fallback card is never matched, so has none");
    if (!fallback && c.match.empty()) errors.add(c.file, 0, "match: needs a param, a range or a model");
    if (!fallback && c.subjects.size() < 3) errors.add(c.file, 0, "subjects: must hold 3 to 8 entries");
    if (fallback && !c.subjects.empty()) errors.add(c.file, 0, "subjects: the fallback card has none (NPC §4.6)");
    const std::size_t want = fallback ? kFallbackSeedKeys : kSeedKeys.size();
    for (std::size_t k = 0; k < kSeedKeys.size(); ++k) {
      const bool has = c.seed.contains(kSeedKeys[k]);
      if (k < want && !has) errors.add(c.file, 0, "seed." + std::string(kSeedKeys[k]) + ": is missing");
      if (k >= want && has) errors.add(c.file, 0, "seed." + std::string(kSeedKeys[k]) + ": the fallback card has none");
    }
    if (!c.ambient && c.seed.contains("idle")) errors.add(c.file, 0, "seed.idle: a card with ambient = false has none");
    if (!c.replies && c.seed.contains("addressed")) {
      errors.add(c.file, 0, "seed.addressed: a card with replies = false has none");
    }
    SeedLint(c, lexicon, set.words, errors).run();
  }
  // No two cards share a seed, and no line of a card stands under two of its keys (rule 9; the same key's own repeats
  // are SeedLint's).
  std::map<std::string, std::pair<std::string, std::string>> owner;  // a normalised line: its card and key
  for (const Card& c : set.cards) {
    for (const auto& [key, lines] : c.seed) {
      std::set<std::string> in_key;
      for (std::size_t i = 0; i < 3; ++i) {
        const std::string n = normalised(lines[i]);
        if (!in_key.insert(n).second) continue;
        const auto [at, fresh] = owner.emplace(n, std::make_pair(c.id, key));
        if (fresh) continue;
        errors.add(
            c.file, 0,
            field_at("seed." + key, i) + (at->second.first != c.id ? ": is a seed of another card (seed rule 9)"
                                                                   : ": repeats a line of another key (seed rule 9)"));
      }
    }
  }
  // Card ranges never overlap, and no persona's row lies inside a card's row or range (§2.2).
  struct Span {
    std::uint32_t lo, hi;
    const Card* card;
  };
  std::vector<Span> spans;
  for (const Card& c : set.cards) {
    for (const auto& [lo, hi] : c.match.ranges) spans.push_back(Span{lo, hi, &c});
  }
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });
  for (std::size_t i = 1; i < spans.size(); ++i) {
    if (spans[i].lo <= spans[i - 1].hi)
      errors.add(spans[i].card->file, 0, "match.ranges: overlaps another card's range");
  }
  for (const PersonaRow& r : rows) {
    if (!r.enabled) continue;
    for (const NpcParamRow& p : r.npc_params) {
      for (const Card& c : set.cards) {
        const bool in_range = std::any_of(c.match.ranges.begin(), c.match.ranges.end(),
                                          [&](const auto& rg) { return p.param >= rg.first && p.param <= rg.second; });
        const bool listed = std::find(c.match.params.begin(), c.match.params.end(), p.param) != c.match.params.end();
        if (in_range || listed)
          errors.add(c.file, 0, "match: holds a row of the persona " + shown(r.id) + " (NPC §2.2)");
      }
    }
  }
  errors.finish();
  if (!problems.empty()) return proto::Unexpected{std::move(problems)};
  return set;
}

}  // namespace en::core
