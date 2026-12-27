// The rules one bark line of a card is held to (bark_lint.hpp; NPC §4.4, §9.5).
#include "en/core/bark_lint.hpp"

#include <algorithm>
#include <array>

namespace en::core {

namespace {

// Rule 1: gendered words, for the speaker, comrades or the Tarnished alike, and in a prepared line for a foe too: a
// batch is written before anybody knows who it will be said of (NPC §9.5).
constexpr std::array<std::string_view, 34> kGendered = {
    "he",     "him",     "his",       "she",       "her",   "hers", "himself", "herself", "man",
    "men",    "woman",   "women",     "lad",       "lads",  "lass", "lasses",  "sir",     "sirs",
    "madam",  "boy",     "boys",      "girl",      "girls", "lady", "ladies",  "brother", "brothers",
    "sister", "sisters", "gentleman", "gentlemen", "son",   "sons", "daughter"};
// Rule 2: what implies an earlier meeting (generics respawn). "Before" does so where it says "earlier" (`said_before`).
constexpr std::array<std::string_view, 6> kAmnesia = {"again",         "remember*",  "last time",
                                                      "back for more", "you return", "this time"};
// The words that "before" opens a clause or a place with ("before I unlock this gate", "before my mount trips"): there
// it speaks of what comes, or of where, never of an earlier meeting (Q9's second run).
constexpr std::array<std::string_view, 24> kBeforeOpens = {
    "i",  "i'm", "i'd",  "i've", "i'll", "you",   "you're", "you've", "your", "my", "we",  "our",
    "us", "the", "they", "they're", "their", "it", "it's",  "its",    "a",    "an", "any", "me"};
// Rule 8: a friendly greeting (never toward the Tarnished; `greet_npc` greets the speaker's own side).
constexpr std::array<std::string_view, 10> kGreetings = {
    "hello",        "greetings",    "welcome", "well met", "good day",
    "good morning", "good evening", "hail",    "we meet",  "pleasure to"};

template <std::size_t N>
std::vector<LexiconEntry> entries_of(const std::array<std::string_view, N>& words) {
  std::vector<LexiconEntry> out;
  for (const std::string_view w : words) out.push_back(lexicon_entry(w));
  return out;
}

// "Before" as "earlier": wherever it opens no clause.
bool said_before(const std::vector<std::string>& words) {
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (words[i] != "before") continue;
    if (i + 1 == words.size()) return true;
    if (std::find(kBeforeOpens.begin(), kBeforeOpens.end(), words[i + 1]) == kBeforeOpens.end()) return true;
  }
  return false;
}

// The words without what an apostrophe ties to them: "he's" and "he'll" say "he", and "the man's" says "man" (V31).
std::vector<std::string> stems(std::vector<std::string> words) {
  for (std::string& w : words) w.erase(std::min(w.find('\''), w.size()));
  return words;
}

bool same(const LexiconEntry& a, const LexiconEntry& b) { return a.words == b.words && a.prefix == b.prefix; }

bool listed(const std::vector<LexiconEntry>& list, const LexiconEntry& e) {
  return std::any_of(list.begin(), list.end(), [&](const LexiconEntry& x) { return same(x, e); });
}

}  // namespace

const char* seed_message(BarkRule r) noexcept {
  switch (r) {
    case BarkRule::Gendered: return "uses a gendered word (seed rule 1)";
    case BarkRule::Amnesia: return "implies an earlier meeting (seed rule 2)";
    case BarkRule::Tarnished: return "names the Tarnished in a line that serves any opponent (seed rule 3)";
    case BarkRule::ProperNoun: return "holds a proper noun its card's lexicon does not (seed rule 4)";
    case BarkRule::Coined: return "uses a coined word of the signature list (seed rule 5)";
    case BarkRule::Words: return "is longer than the card's bark_words_max (seed rule 6)";
    case BarkRule::Bytes: return "is longer than 120 bytes (seed rule 6)";
    case BarkRule::Sentences: return "holds more than two sentences, or four scraps in the broken register (seed rule 6)";
    case BarkRule::Context: return "names a time, the daylight, the weather or a place (seed rule 7)";
    case BarkRule::Greeting: return "greets in a friendly way (seed rule 8)";
  }
  return "";
}

const char* to_string(BarkRule r) noexcept {
  switch (r) {
    case BarkRule::Gendered: return "gendered";
    case BarkRule::Amnesia: return "amnesia";
    case BarkRule::Tarnished: return "tarnished";
    case BarkRule::ProperNoun: return "proper_noun";
    case BarkRule::Coined: return "coined";
    case BarkRule::Words: return "words";
    case BarkRule::Bytes: return "bytes";
    case BarkRule::Sentences: return "sentences";
    case BarkRule::Context: return "context";
    case BarkRule::Greeting: return "greeting";
  }
  return "";
}

LexiconEntry lexicon_entry(std::string_view text) {
  LexiconEntry e;
  std::string_view t = text;
  if (!t.empty() && t.back() == '*') {
    e.prefix = true;
    t.remove_suffix(1);
  }
  e.words = lint_words(t);
  return e;
}

std::string normalised_line(std::string_view text) {
  std::string out;
  for (const std::string& w : lint_words(text)) out += (out.empty() ? "" : " ") + w;
  return out;
}

std::size_t bark_sentences(std::string_view line) {
  std::size_t sentences = 1, last = 0;  // where the last one begins
  bool cry = false;
  const auto cried = [](std::string_view s) {
    return s.size() > 1 && s.back() == '!' && s.find(' ') == std::string_view::npos;
  };
  for (std::size_t i = 0; i + 2 < line.size(); ++i) {
    const char c = line[i];
    const bool end =
        c == '.' || c == '!' || c == '?' || (c == '\xA6' && i >= 2 && line.substr(i - 2, 3) == "\xE2\x80\xA6");
    if (!end || line[i + 1] != ' ' || line[i + 2] < 'A' || line[i + 2] > 'Z') continue;
    if (sentences == 1) cry = cried(line.substr(0, i + 1));
    ++sentences;
    last = i + 2;
  }
  return sentences > 1 && (cry || cried(line.substr(last))) ? sentences - 1 : sentences;
}

std::size_t bark_words(std::string_view line) {
  std::size_t n = 0;
  bool in_word = false;
  for (const char c : line) {
    const bool space = c == ' ' || c == '\t' || c == '\n' || c == '\r';
    if (!space && !in_word) ++n;
    in_word = !space;
  }
  return n;
}

BarkLint::BarkLint(const Card& card, const SeedWords& words)
    : card_(card),
      words_(words),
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
  // A character's (NPC §4.5): its base card's constants, whose lines it may speak, and the words of its own ground.
  if (persona_of(card).empty()) return;
  if (const auto it = words.exempt.find(card.base); it != words.exempt.end()) base_exempt_ = &it->second;
  ground_ = lint_words(card.home);
}

bool BarkLint::gendered(std::string_view text) const { return lexicon_matches(stems(lint_words(text)), gendered_); }

bool BarkLint::names_tarnished(const std::vector<std::string>& words) {
  return std::any_of(words.begin(), words.end(), [](const std::string& w) {
    return w == "tarnished" || w.rfind("tarnished'", 0) == 0;  // the Tarnished's
  });
}

std::vector<BarkRule> BarkLint::check(std::string_view line, const BarkKey& key) const {
  std::vector<BarkRule> out;
  const std::vector<std::string> words = lint_words(line);
  if (lexicon_matches(stems(words), gendered_)) out.push_back(BarkRule::Gendered);
  if (lexicon_matches(words, amnesia_) || said_before(words)) out.push_back(BarkRule::Amnesia);
  if (!key.names_tarnished_ok && names_tarnished(words)) out.push_back(BarkRule::Tarnished);
  if (!proper_nouns_ok(line)) out.push_back(BarkRule::ProperNoun);
  if (has_signature_word(line, words_.signature)) out.push_back(BarkRule::Coined);
  const std::size_t n = bark_words(line);
  if (n > (key.words_max != 0 ? key.words_max : card_.bark_words_max)) out.push_back(BarkRule::Words);
  if (line.size() > kBarkLineMaxBytes) out.push_back(BarkRule::Bytes);
  if (bark_sentences(line) > (card_.reg == Register::Broken ? kBarkScrapsMax : kBarkSentencesMax)) {
    out.push_back(BarkRule::Sentences);
  }
  if (!context_ok(words, key)) out.push_back(BarkRule::Context);
  if (key.trigger != "greet_npc" && lexicon_matches(words, greetings_)) out.push_back(BarkRule::Greeting);
  return out;
}

// Rule 4: a capitalised word that does not begin a sentence is in the card's lexicon ("I" and its contractions, and
// "Tarnished", which rule 3 governs, aside).
bool BarkLint::proper_nouns_ok(std::string_view line) const {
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
    while (!word.empty() && (word.front() == '"' || word.front() == '\'' || word.front() == '(')) word.remove_prefix(1);
    while (!word.empty() &&
           !((word.back() >= 'a' && word.back() <= 'z') || (word.back() >= 'A' && word.back() <= 'Z') ||
             (word.back() >= '0' && word.back() <= '9'))) {
      word.remove_suffix(1);
    }
    if (word.size() > 2 && (word.substr(word.size() - 2) == "'s")) word.remove_suffix(2);
    const bool capital = !word.empty() && word.front() >= 'A' && word.front() <= 'Z';
    const bool first_person = word == "I" || word == "I'm" || word == "I'll" || word == "I'd" || word == "I've";
    if (capital && !sentence_start && !first_person && word != "Tarnished" &&
        lexicon_words_.find(word) == lexicon_words_.end()) {
      return false;
    }
    sentence_start = ends;
  }
  return true;
}

// Rule 7: no time-of-day, daylight, weather or place word, unless it is a constant of the card's home, or (a generated
// line's key) a time or daylight word of the key's time bucket or a weather word of its weather bucket, or (a reply's)
// a place word of the line it answers.
bool BarkLint::context_ok(const std::vector<std::string>& words, const BarkKey& key) const {
  for (const ContextWord& c : words_.context) {
    if (!lexicon_matches(words, std::vector<LexiconEntry>{c.entry})) continue;
    if (exempt_ != nullptr && listed(*exempt_, c.entry)) continue;
    if (base_exempt_ != nullptr && listed(*base_exempt_, c.entry)) continue;
    if (lexicon_matches(ground_, std::vector<LexiconEntry>{c.entry})) continue;
    const bool timed = c.kind == ContextKind::Time || c.kind == ContextKind::Daylight;
    if (timed && key.time != nullptr && listed(*key.time, c.entry)) continue;
    if (c.kind == ContextKind::Weather && key.weather != nullptr && listed(*key.weather, c.entry)) continue;
    if (c.kind == ContextKind::Place && key.heard != nullptr &&
        lexicon_matches(*key.heard, std::vector<LexiconEntry>{c.entry})) {
      continue;
    }
    return false;
  }
  return true;
}

}  // namespace en::core
