// Block 7's knowledge lines for a turn, block 3's later truths, and a unit's text by id (MEM §5.4, §5.5; proposals
// 0006 §5 and 0010 §2.2). Pure. Nothing here opens a unit: open_units() says what is open, and the talk and the
// situation only choose among it.
#include "en/core/knowledge.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <utility>

#include "word_forms.hpp"
#include "en/core/own_harm.hpp"
#include "en/core/speech_lint.hpp"  // lint_words: accents folded, lower case, cut at anything but letters and digits

namespace en::core {

namespace {

bool same_phrase(std::span<const std::string> a, std::span<const std::string> b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (!same_word(a[i], b[i])) return false;
  }
  return true;
}

// Whether "giant" at `at` only describes what comes after it (Lore's B147): "that giant crab" speaks of a crab. It names
// a giant where nothing follows, or a word that cannot be the thing described: a small word, a man, or the giant's own
// ("a giant with a staff", "a giant man", "the giant's fire"), or a doing and not a thing ("a giant pulling the
// carriage", "the giant blocks my way").
bool only_describes(std::span<const std::string> words, std::size_t at) {
  if (words[at] != "giant" || at + 1 == words.size()) return false;
  static constexpr auto kNoThing = std::to_array<std::string_view>(
      {"a", "again", "all", "an", "and", "are", "as", "at", "attack", "attacks", "before", "behind", "but", "by",
       "came", "can", "come", "comes", "did", "do", "does", "down", "dude", "fell", "fire", "flame", "flames",
       "for", "forge", "from", "guy", "had", "has", "have", "he", "here", "him", "his", "hit", "i", "in", "inside",
       "is", "it", "just", "keep", "keeps", "kill", "kills", "like", "live", "lives", "man", "me", "men", "my",
       "near", "now", "of", "off", "on", "or", "out", "outside", "over", "so", "stand", "stands", "that",
       "the", "then", "there", "they", "this", "threw", "to", "too", "troll", "under", "up", "was", "when", "where",
       "which", "while", "who", "why", "will", "with", "without", "would", "you", "your"});
  static constexpr auto kObject = std::to_array<std::string_view>(
      {"a", "an", "her", "him", "his", "it", "me", "my", "our", "the", "them", "us", "you", "your"});
  const auto in = [&](std::span<const std::string_view> list, std::size_t k) {
    return std::find(list.begin(), list.end(), words[k]) != list.end();
  };
  if (in(kNoThing, at + 1)) return false;
  const std::string& next = words[at + 1];
  const bool last = at + 2 == words.size();
  if (next.ends_with("ing")) return !last && !in(kNoThing, at + 2);
  if (next.ends_with("ed")) return !last && !in(kObject, at + 2);
  return last || !next.ends_with("s") || !in(kObject, at + 2);
}

// Whether `phrase` stands in `words` as contiguous words.
bool phrase_in(std::span<const std::string> phrase, std::span<const std::string> words) {
  if (phrase.empty() || phrase.size() > words.size()) return false;
  // "fire giant" and "hill giant" are names whatever follows them; "a giant" and "those giants" may only describe.
  const bool a_name = phrase.size() > 1 && (phrase[phrase.size() - 2] == "fire" || phrase[phrase.size() - 2] == "hill");
  for (std::size_t at = 0; at + phrase.size() <= words.size(); ++at) {
    if (!same_phrase(phrase, words.subspan(at, phrase.size()))) continue;
    if (a_name || !only_describes(words, at + phrase.size() - 1)) return true;
  }
  return false;
}

// Words that join others and are no thing one could point at.
bool joins(std::string_view w) {
  static constexpr auto kJoining = std::to_array<std::string_view>(
      {"a", "all", "an", "and", "any", "are", "as", "at", "be", "but", "by", "can", "could", "did", "do", "does",
       "each", "every", "for", "from", "had", "has", "have", "he", "her", "his", "i", "if", "in", "is", "it", "its",
       "my", "no", "not", "of", "on", "or", "our", "she", "so", "some", "that", "the", "their", "there", "these",
       "they", "this", "those", "to", "was", "we", "were", "what", "where", "which", "who", "will", "with", "would",
       "you", "your"});
  return std::find(kJoining.begin(), kJoining.end(), w) != kJoining.end();
}

// The things a line points at (Lore's B158): "that castle", "those old ruins", "the bridge up ahead", "a church near
// here". Each word of such a thing, "old" too. No thing with a name in it ("that Stormveil gate"), and none that the
// line says was spoken of ("that castle you told me of").
std::vector<std::string> pointed_things(std::span<const std::string> words, const NameSpelling& names) {
  static constexpr std::size_t kLong = 3;  // "that big broken bridge"
  static constexpr auto kAbout = std::to_array<std::array<std::string_view, 3>>({{"over", "there", ""},
                                                                                 {"up", "there", ""},
                                                                                 {"down", "there", ""},
                                                                                 {"out", "there", ""},
                                                                                 {"in", "the", "distance"},
                                                                                 {"near", "here", ""},
                                                                                 {"around", "here", ""},
                                                                                 {"close", "by", ""},
                                                                                 {"ahead", "", ""},
                                                                                 {"nearby", "", ""},
                                                                                 {"yonder", "", ""}});
  static constexpr auto kTold = std::to_array<std::string_view>(
      {"call", "hear", "heard", "keep", "mean", "meant", "mention", "mentioned", "named", "said", "speak", "spoke",
       "talk", "talked", "tell", "told"});
  static constexpr auto kSaying = std::to_array<std::string_view>(
      {"afraid", "believe", "fear", "hear", "heard", "hope", "means", "said", "say", "says", "sure", "think", "thought",
       "told", "true"});
  std::vector<std::string> out;
  const auto take = [&](std::size_t from, std::size_t to) {
    const auto group = words.subspan(from, to - from);
    if (std::any_of(group.begin(), group.end(), [&](const std::string& w) { return names.is_name(w); })) return;
    out.insert(out.end(), group.begin(), group.end());
  };
  for (std::size_t at = 0; at < words.size(); ++at) {
    const std::string& w = words[at];
    if (w == "that" || w == "this" || w == "those" || w == "these") {
      const bool asks = at > 0 && (words[at - 1] == "is" || words[at - 1] == "are");
      std::size_t begin = at + 1;  // "is that a castle?" points as "that castle" does
      if (asks && begin < words.size()) {
        const std::string& next = words[begin];
        if (next == "a" || next == "an" || next == "the") ++begin;
      }
      std::size_t end = begin;
      while (end < words.size() && end - begin < kLong && !joins(words[end])) ++end;
      const bool there = end == begin || (end == begin + 1 && words[begin] == "over");
      if (asks && begin == at + 1 && there) {  // "what castle is that?", "whose camp is that over there?"
        std::size_t from = at - 1;
        while (from > 0 && at - 1 - from < kLong && !joins(words[from - 1])) --from;
        take(from, at - 1);
      }
      if (end == begin) continue;
      // "I heard that soldiers hold it" points at nobody.
      if (w == "that" && at > 0 && std::find(kSaying.begin(), kSaying.end(), words[at - 1]) != kSaying.end()) continue;
      const bool told = end + 1 < words.size() && joins(words[end]) &&
                        std::find(kTold.begin(), kTold.end(), words[end + 1]) != kTold.end();
      if (!told) take(begin, end);
      continue;
    }
    const bool about = std::any_of(kAbout.begin(), kAbout.end(), [&](const auto& phrase) {
      for (std::size_t k = 0; k < phrase.size() && !phrase[k].empty(); ++k) {
        if (at + k >= words.size() || words[at + k] != phrase[k]) return false;
      }
      return true;
    });
    if (!about) continue;
    std::size_t from = at;
    while (from > 0 && at - from < kLong && !joins(words[from - 1])) --from;
    take(from, at);
  }
  return out;
}

// Whether a line goes back to what the speaker told of: "the castle you spoke of", "which gate did you mention?". Not
// so "Can you tell me who guards the gate?", which asks.
bool told_before(std::span<const std::string> words) {
  static constexpr auto kTold = std::to_array<std::string_view>(
      {"meant", "mentioned", "said", "spoke", "talked", "told"});
  static constexpr auto kDidTell = std::to_array<std::string_view>({"mean", "mention", "say", "speak", "talk", "tell"});
  const auto one_of = [](const auto& list, const std::string& w) {
    return std::find(list.begin(), list.end(), w) != list.end();
  };
  for (std::size_t at = 0; at + 1 < words.size(); ++at) {
    if (words[at] != "you") continue;
    if (one_of(kTold, words[at + 1])) return true;
    if (at > 0 && words[at - 1] == "did" && one_of(kDidTell, words[at + 1])) return true;
  }
  return false;
}

// A record's title within a sentence.
std::string sentence_title(std::string title) {
  if (title.rfind("The ", 0) == 0) title[0] = 't';
  return title;
}

// Whether what stands after a comma asks: "The hooded sellers with donkeys, what's their deal", "I'm hurt, can you help
// me". "The knight, who was dead" and "the gate, where he fell" ask nothing, and a "who" or a "where" does so only of
// somebody or something pointed at ("who is he").
bool asks_after_comma(std::span<const std::string> words) {
  static constexpr auto kOfWhat = std::to_array<std::string_view>({"what", "whats", "why", "how", "hows"});
  static constexpr auto kOfWhom = std::to_array<std::string_view>({"who", "where", "whos", "wheres"});
  static constexpr auto kDoes = std::to_array<std::string_view>(
      {"is", "are", "was", "were", "do", "does", "did", "can", "could", "will", "would", "should", "have", "has"});
  static constexpr auto kPointed = std::to_array<std::string_view>(
      {"i", "you", "he", "she", "it", "we", "they", "this", "that", "these", "those", "there"});
  const auto among = [&](const auto& list, std::size_t k) {
    return k < words.size() && std::ranges::find(list, words[k]) != list.end();
  };
  if (among(kOfWhat, 0)) return words.size() == 1 || (words[1] != "a" && words[1] != "an");
  if (among(kOfWhom, 0)) return words.size() == 1 || among(kPointed, 1) || (among(kDoes, 1) && among(kPointed, 2));
  return among(kDoes, 0) && among(kPointed, 1);
}

// Whether a line asks: it holds a question mark, or a sentence of it opens with a word that opens a question, or what
// stands after a comma does. Who types in a hurry leaves the mark out.
bool is_question(std::string_view line, const std::vector<std::string>& words) {
  static constexpr std::array<std::string_view, 33> kFirst = {
      "who", "whom", "whose", "what", "which", "when", "where", "why", "how", "do", "does",
      "did", "is", "are", "was", "were", "am", "have", "has", "had", "can", "could",
      "will", "would", "shall", "should", "may", "might", "must", "whats", "whos", "hows", "wheres"};
  const auto opens = [](const std::vector<std::string>& said) {
    return !said.empty() && std::ranges::find(kFirst, said.front()) != kFirst.end();
  };
  if (line.find('?') != std::string_view::npos || opens(words)) return true;
  for (std::size_t from = 0; from < line.size();) {
    const std::size_t to = std::min(line.find_first_of(".!,;:\n", from), line.size());
    const std::vector<std::string> said = topic_words(line.substr(from, to - from));
    if (from > 0 && line[from - 1] == ',' ? asks_after_comma(said) : opens(said)) return true;
    from = to + 1;
  }
  return false;
}

// Whether a line is put to the speaker's own person: it says "you", and one of `words` stands in it, once the phrases of
// `aside` are taken out. `nothing_named`: the line names no topic, so that "you" is all it speaks of; a phrase set aside
// is named too ("What do you want from me?").
bool of_yourself(std::vector<std::string> line, const std::vector<std::vector<std::string>>& words,
                 const std::vector<std::vector<std::string>>& aside, bool nothing_named) {
  for (const std::vector<std::string>& p : aside) {
    for (std::size_t at = 0; !p.empty() && at + p.size() <= line.size(); ++at) {
      if (!same_phrase(p, std::span(line).subspan(at, p.size()))) continue;
      nothing_named = false;
      for (std::size_t k = at; k < at + p.size(); ++k) line[k].clear();  // a gap, so that no phrase forms across it
    }
  }
  static constexpr std::array<std::string_view, 8> kYou = {"you", "your", "yours", "yourself",
                                                           "youre", "youve", "youd", "youll"};
  if (std::none_of(line.begin(), line.end(),
                   [](const std::string& w) { return std::find(kYou.begin(), kYou.end(), w) != kYou.end(); })) {
    return false;
  }
  return nothing_named || std::any_of(words.begin(), words.end(), [&](const auto& p) { return phrase_in(p, line); });
}

// Whether `held` has one of an alias's own phrases: of those that end in a full stop (B199), or of the others.
template <typename Held>
bool one_said(const TopicAlias& a, bool stopped, const Held& held) {
  const bool split = a.says_words.size() == a.says.size();  // at load (TopicAlias); not in an alias built by hand
  for (std::size_t i = 0; i < a.says.size(); ++i) {
    if (a.says[i].ends_with('.') != stopped) continue;
    if (split ? held(a.says_words[i]) : held(topic_words(a.says[i]))) return true;
  }
  return false;
}

// Whether what follows "the king" at `after` says that another one is meant than the land's own: "the king of the
// giants", and not "the king of these lands" (Lore's B248).
bool of_others(std::span<const std::string> words, std::size_t after) {
  static constexpr auto kOfWhat = std::to_array<std::string_view>(
      {"all", "capital", "golden", "kings", "land", "lands", "leyndell", "realm", "world"});
  static constexpr auto kSmall =
      std::to_array<std::string_view>({"my", "our", "the", "these", "this", "those", "your"});
  if (after + 1 >= words.size() || words[after] != "of") return false;
  std::size_t of = after + 1;
  while (of + 1 < words.size() && std::find(kSmall.begin(), kSmall.end(), words[of]) != kSmall.end()) ++of;
  return std::find(kOfWhat.begin(), kOfWhat.end(), words[of]) == kOfWhat.end();
}

// Whether one of an alias's own words stands in `words`. A phrase with a full stop never does: it wants the end of a
// sentence, which words alone don't show (Spoken::ends_in). One that ends in "king" means the land's own.
bool alias_in(const TopicAlias& a, std::span<const std::string> words) {
  return one_said(a, false, [&](const std::vector<std::string>& says) {
    if (says.empty() || says.back() != "king") return phrase_in(says, words);
    for (std::size_t at = 0; at + says.size() <= words.size(); ++at) {
      if (same_phrase(says, words.subspan(at, says.size())) && !of_others(words, at + says.size())) return true;
    }
    return false;
  });
}

// Whether a `[[both]]` holds in `words` (Lore's B254): a phrase of each of its lists, at most kBetween words apart, in
// any order, and nothing that says another thing is meant.
bool both_in(const BothWords& b, std::span<const std::string> words) {
  static constexpr std::size_t kBetween = 6;
  const auto stands_at = [&](const std::vector<std::string>& p, std::size_t at) {
    return at + p.size() <= words.size() && same_phrase(p, words.subspan(at, p.size()));
  };
  const auto near_by = [&](std::size_t from, std::size_t to) {
    return std::any_of(b.with.begin(), b.with.end(), [&](const std::vector<std::string>& w) {
      const std::size_t first = from - std::min(from, kBetween + w.size());
      for (std::size_t at = first; at <= to + kBetween && at < words.size(); ++at) {
        if ((at + w.size() <= from || at >= to) && stands_at(w, at)) return true;
      }
      return false;
    });
  };
  for (const std::vector<std::string>& s : b.says) {
    for (std::size_t at = 0; at < words.size(); ++at) {
      if (!stands_at(s, at) || !near_by(at, at + s.size())) continue;
      return std::none_of(b.unless.begin(), b.unless.end(),
                          [&](const std::vector<std::string>& u) { return phrase_in(u, words); });
    }
  }
  return false;
}

// How many words at the end of what is said may follow a question and leave it what it was: "Any news today?", "any
// news for me lol", "any news around here", or a name the two call each other by (`names`), typed with no comma before
// it: "any news kale". The first word is never one of them.
std::size_t trailing(std::span<const std::string> said, std::span<const std::string> names) {
  static constexpr std::size_t kLongest = 3;
  static constexpr auto kTrailing = std::to_array<std::string_view>(
      {"again", "anyway", "around", "around these parts", "at all", "bro", "btw", "buddy", "dude", "eh", "for",
       "friend", "from around here", "from here", "haha", "here", "huh", "in general", "in the land",
       "in these lands", "in these parts", "in this land", "lately", "lol", "man", "mate", "me", "merchant",
       "my friend", "my lady", "my lord", "now", "of late", "out there", "pal", "please", "pls", "plz", "recently",
       "right now", "sir", "so far", "stranger", "tell me", "then", "these days", "though", "to share", "to tell",
       "today", "tonight", "traveler", "traveller", "with", "yet", "you"});
  const auto one_of = [](const auto& among, std::string_view w) {
    return std::find(among.begin(), among.end(), w) != among.end();
  };
  std::size_t kept = said.size();
  for (bool cut = true; cut && kept > 1;) {
    cut = false;
    for (std::size_t n = std::min(kLongest, kept - 1); n > 0 && !cut; --n) {  // the longest first: "my friend"
      std::string tail = said[kept - n];
      for (std::size_t k = kept - n + 1; k < kept; ++k) tail += " " + said[k];
      cut = one_of(kTrailing, tail) || (n == 1 && tail != "of" && tail != "the" && one_of(names, tail));
      if (cut) kept -= n;
    }
  }
  return said.size() - kept;
}

// Whom a word that points may mean (Lore's B138): "he" and "she" a person, "it" none, "they" a person or what is many.
enum class Points { Nobody, He, She, It, They };

Points points_at(std::string_view word) {
  if (word == "he" || word == "him" || word == "his") return Points::He;
  if (word == "she" || word == "her" || word == "hers") return Points::She;
  if (word == "it" || word == "its") return Points::It;
  if (word == "they" || word == "them" || word == "their" || word == "theirs") return Points::They;
  return Points::Nobody;
}

// What a line of the Tarnished's is read with: the names, the search words, and every word that is no slip of either.
struct Reading {
  const NameSpelling& names;
  const WordSlips& slips;
  const WordsHeld& held;
  std::span<const std::vector<std::string>> idioms;
  std::span<const std::vector<std::string>> own_life{};
  std::span<const std::vector<std::string>> own_thing{};
  std::span<const std::vector<std::string>> titles{};  // the encyclopedia's: a name may be made of everyday words
  std::span<const std::vector<std::string>> whole{};   // `whole_names`, such as "great rune"
  std::span<const BothWords> both{};                   // topics that two words tell of together

  // What the Tarnished tells of their own life asks for nothing of the land (Lore's B225): of "My mother was a tailor"
  // nothing is left but the names in it, and of "I had a dog, and we fought a troll" the dog alone is taken out. What
  // is asked stays whole: "My mother is sick, where can I find a healer?" keeps its second half. And where the question
  // points back at what was told ("I grew up on tales of dragons. Are there any left?"), `meant` gets that (B239);
  // `back` says that it points back, at this line or at the one before it (B244).
  [[nodiscard]] std::string of_the_land(std::string_view line, std::string* meant = nullptr,
                                        bool* back = nullptr) const {
    std::string out, told;
    for (std::size_t from = 0; from < line.size();) {
      const std::size_t to = std::min(line.find_first_of(".?!;\n", from), line.size());
      const bool asked = to < line.size() && line[to] == '?';
      const std::string_view said = line.substr(from, to - from);
      const bool life = tells_of(topic_words(said), own_life);
      for (std::size_t at = 0; at <= said.size();) {
        const std::size_t comma = std::min(said.find(',', at), said.size());
        const std::string_view clause = said.substr(at, comma - at);
        if (asks(clause) || (asked && comma == said.size())) {
          if (meant != nullptr && points_back(topic_words(clause))) {
            *meant = told;
            if (back != nullptr) *back = true;
          }
          out += clause;
        } else {
          const std::string left = names_of(clause, life);
          if (topic_words(left).size() < topic_words(clause).size()) told += std::string(clause) + ".";
          out += left;
        }
        if (comma < said.size()) out += ',';
        at = comma + 1;
      }
      if (to < line.size()) out += line[to];
      from = to + 1;
    }
    return out;
  }

  // "The gates have been shut for years" and "Every morning I hear a bell" are of the land, and so is what somebody
  // "used to think" or "learned to fear" (B244).
  static bool tells_of(const std::vector<std::string>& words, std::span<const std::vector<std::string>> phrases) {
    static constexpr auto kOwn = std::to_array<std::string_view>({"i", "me", "my", "our", "us", "we"});
    static constexpr auto kSensed = std::to_array<std::string_view>({"hear", "see"});
    static constexpr auto kThought = std::to_array<std::string_view>({"believe", "fear", "think"});
    const auto among = [](const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); };
    const bool of_self = std::ranges::any_of(words, [&](const std::string& w) { return among(kOwn, w); }) &&
                         std::ranges::none_of(words, [&](const std::string& w) { return among(kSensed, w); });
    return std::any_of(phrases.begin(), phrases.end(), [&](const std::vector<std::string>& p) {
      if (p.empty()) return false;
      const auto at = std::search(words.begin(), words.end(), p.begin(), p.end());
      if (at == words.end()) return false;
      const auto next = at + static_cast<std::ptrdiff_t>(p.size());
      if (p.back() == "to" && next != words.end() && among(kThought, *next)) return false;
      return of_self || (p.front() != "for" && p.front() != "every");
    });
  }

  // Players leave the question mark out: a clause asks where it begins as a question does, or says what is wanted.
  static bool asks(std::string_view clause) {
    using Words = std::array<std::string_view, 3>;
    static constexpr auto kWanting = std::to_array<Words>({{"looking", "for", ""},
                                                           {"search", "of", ""},
                                                           {"searching", "for", ""},
                                                           {"i", "need", ""},
                                                           {"i", "seek", ""},
                                                           {"help", "me", ""},
                                                           {"i", "wonder", ""},
                                                           {"want", "to", "cure"},
                                                           {"want", "to", "find"},
                                                           {"want", "to", "heal"},
                                                           {"want", "to", "know"},
                                                           {"want", "to", "learn"}});
    static constexpr auto kAsking = std::to_array<std::string_view>(
        {"who", "whose", "what", "where", "when", "why", "how", "which", "is", "are", "was", "were", "do", "does",
         "did", "can", "could", "will", "would", "should", "shall", "may", "have", "has", "any", "tell", "show",
         "know"});
    const std::vector<std::string> words = topic_words(clause);
    const auto said = [&](const Words& p) {
      const auto end = std::find(p.begin(), p.end(), std::string_view());
      return std::search(words.begin(), words.end(), p.begin(), end) != words.end();
    };
    return std::any_of(kWanting.begin(), kWanting.end(), said) ||
           (!words.empty() && std::find(kAsking.begin(), kAsking.end(), words.front()) != kAsking.end());
  }

  // Whether a question means what stands before it: "Can it be cured?", "Who is that?", "Are there any left?". "He" and
  // "she" are the people of that life, of whom nobody here knows anything; nor does anybody know what a dog of it was
  // called. "Is it far?" and "Is it cold tonight?" mean nothing that was told (B244).
  static bool points_back(const std::vector<std::string>& words) {
    static constexpr auto kThat = std::to_array<std::string_view>({"that", "this", "those", "these"});
    static constexpr auto kIs = std::to_array<std::string_view>(
        {"is", "was", "are", "were", "can", "could", "will", "would", "true", "so", "real", "right", "things", "mean",
         "means"});
    static constexpr auto kAny = std::to_array<std::string_view>({"any", "one", "ones", "some"});
    static constexpr auto kLeft = std::to_array<std::string_view>(
        {"left", "more", "here", "there", "around", "near", "nearby", "myself"});
    static constexpr auto kKnown = std::to_array<std::string_view>({"know", "seen", "heard", "met", "fought"});
    static constexpr auto kHangs = std::to_array<std::string_view>({"cure", "remedy", "such"});
    static constexpr auto kNoThing = std::to_array<std::string_view>(
        {"cold", "far", "late", "outside", "rain", "raining", "that", "time", "tonight"});
    const auto among = [](const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); };
    // "Do you like them?" asks about the one spoken to, and "Have you seen one?" about the thing.
    bool known = std::ranges::any_of(words, [&](const std::string& w) { return among(kKnown, w); });
    for (std::size_t k = 1; k < words.size(); ++k) known = known || (words[k - 1] == "tell" && words[k] == "me");
    if (among(words, "you") && !known) return false;
    if (among(words, "was") && among(words, "called")) return false;
    const bool no_thing = std::ranges::any_of(words, [&](const std::string& w) { return among(kNoThing, w); });
    for (std::size_t k = 0; k < words.size(); ++k) {
      const Points to = points_at(words[k]);
      const bool last = k + 1 == words.size();
      if (to == Points::They || (to == Points::It && !no_thing) || among(kHangs, words[k])) return true;
      if (known && last && words[k] == "more") return true;
      if (k > 0 && words[k - 1] == "which" && (words[k] == "one" || words[k] == "ones")) return true;
      if (among(kThat, words[k]) && (last || among(kIs, words[k + 1]))) return true;
      if (among(kAny, words[k]) && (last || among(kLeft, words[k + 1]))) return true;
    }
    return false;
  }

  // The clause without what is of their own life: all but its names, or the two words after a phrase of `own_thing`.
  [[nodiscard]] std::string names_of(std::string_view clause, bool life) const {
    std::vector<std::string_view> pieces;
    std::vector<std::string> words;
    std::vector<std::size_t> of;  // each word's piece
    for (std::size_t i = 0; i < clause.size();) {
      const std::size_t start = clause.find_first_not_of(" \t", i);
      if (start == std::string_view::npos) break;
      const std::size_t end = std::min(clause.find_first_of(" \t", start), clause.size());
      pieces.push_back(clause.substr(start, end - start));
      for (std::string& w : topic_words(pieces.back())) {
        words.push_back(std::move(w));
        of.push_back(pieces.size() - 1);
      }
      i = end;
    }
    std::vector<bool> out_of(pieces.size(), life);
    // "I had a troll chase me just now!" is no troll of one's own (B244).
    const auto now_or_me = [&] {
      static constexpr auto kOfMe = std::to_array<std::string_view>({"for", "like", "of", "to", "with"});
      for (std::size_t k = 0; k < words.size(); ++k) {
        if (k > 0 && words[k] == "now" && words[k - 1] == "just") return true;
        if (k > 0 && words[k] == "me" && std::ranges::find(kOfMe, words[k - 1]) == kOfMe.end()) return true;
      }
      return false;
    };
    if (!life && !now_or_me()) {
      for (const std::vector<std::string>& p : own_thing) {
        if (p.empty()) continue;
        for (auto at = words.begin(); (at = std::search(at, words.end(), p.begin(), p.end())) != words.end();) {
          at += static_cast<std::ptrdiff_t>(p.size());
          // And so on after "and a": "I had a wife and a dog." (B246).
          for (bool more = true; more;) {
            const auto first = static_cast<std::size_t>(at - words.begin());
            for (std::size_t n = first; n < std::min(first + 2, words.size()); ++n) out_of[of[n]] = true;
            more = false;
            for (std::size_t n = first + 1; n < first + 3 && n + 2 < words.size() && !more; ++n) {
              static constexpr auto kOne = std::to_array<std::string_view>({"a", "an", "my", "two"});
              more = (words[n] == "and" || words[n] == "or") && std::ranges::find(kOne, words[n + 1]) != kOne.end();
              if (more) at = words.begin() + static_cast<std::ptrdiff_t>(n + 2);
            }
          }
        }
      }
    }
    for (std::size_t i = 0; i < words.size(); ++i) {
      if (names.is_name(words[i])) out_of[of[i]] = false;
    }
    // "We used to pray to the Two Fingers": a name of several words stays as "Godrick" does (B239).
    for (const auto& list : {titles, whole}) {
      for (const std::vector<std::string>& name : list) {
        if (name.size() < 2) continue;
        for (std::size_t i = 0; i + name.size() <= words.size(); ++i) {
          if (!same_phrase(name, std::span<const std::string>(words).subspan(i, name.size()))) continue;
          for (std::size_t n = 0; n < name.size(); ++n) out_of[of[i + n]] = false;
        }
      }
    }
    std::string left;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
      if (!out_of[i]) left += " " + std::string(pieces[i]);
    }
    return left;
  }

  // Takes what is only a manner of speaking out of a line's words (Lore's B222): "I can't bear it" asks after no bear.
  // Word for word: "I have heard of mines" holds no "of mine".
  void leave_idioms_out(std::vector<std::string>& words) const {
    for (const std::vector<std::string>& p : idioms) {
      if (p.empty()) continue;
      for (auto at = words.begin(); (at = std::search(at, words.end(), p.begin(), p.end())) != words.end();) {
        at = words.erase(at, at + static_cast<std::ptrdiff_t>(p.size()));
      }
    }
  }

  // The line's words with the short forms written out, the names spelled right, and each slip of the fingers read as
  // the search word it is one of (B200). No slip is read in a line of which half the words or more are strange to us:
  // that is another language ("Quién gobierna este castillo?" asks for no queen).
  [[nodiscard]] LineRead plainly(std::string_view text, std::span<const std::string> leave) const {
    LineRead out{written_out(text), {}, {}};
    if (!names.empty()) {
      NameSpelling::Line line = names.read(out.words, leave);
      out.words = std::move(line.words);
      out.names = std::move(line.read);
    }
    std::vector<std::pair<std::size_t, std::string_view>> meant;
    std::size_t strange = 0;
    for (std::size_t i = 0; i < out.words.size(); ++i) {
      const std::string& w = out.words[i];
      if (held.holds(w) || std::find(leave.begin(), leave.end(), w) != leave.end()) continue;
      const std::string_view as = slips.meant(w);
      if (as.empty()) {
        ++strange;
      } else {
        meant.emplace_back(i, as);
      }
    }
    if (2 * strange < out.words.size()) {
      for (const auto& [i, as] : meant) {
        out.slips.push_back({std::exchange(out.words[i], std::string(as)), std::string(as)});
      }
    }
    return out;
  }
};

// A line of the talk, ready to be asked for many terms: its words, and the topics whose aliases it holds. A turn asks
// some hundreds of terms of up to four lines, and going through every alias for each was nearly all of its time; the
// answer is topic_words_in's.
struct Spoken {
  std::vector<std::string> words;
  std::vector<std::string> typed;  // as they were typed, where another word or name was read in one; else none
  std::vector<NameReading> read;                 // the names read (spelling.hpp)
  std::vector<NameReading> slips;                // the other words read (word_slips.hpp)
  std::vector<std::vector<std::string>> stands;  // each a topic's words
  std::vector<std::vector<std::string>> closes;  // each sentence's words, without what may trail after a question

  // `reading`: for the Tarnished's own lines, whose words may be misspelled; `leave`, the words never read as another,
  // those of the two who speak and of whoever is near.
  Spoken(std::string_view text, std::span<const TopicAlias> aliases, const Reading* reading = nullptr,
         std::span<const std::string> leave = {})
      : words(topic_words(text)) {
    if (words.empty()) return;
    for (std::size_t from = 0; from < text.size();) {
      const std::size_t to = std::min(text.find_first_of(".?!,;:\n", from), text.size());
      const std::vector<std::string> said = topic_words(text.substr(from, to - from));
      const auto close = [&](std::vector<std::string> s) {
        s.resize(s.size() - trailing(s, leave));
        if (!s.empty()) closes.push_back(std::move(s));
      };
      close(said);
      if (reading != nullptr) {
        std::vector<std::string> plain = reading->plainly(text.substr(from, to - from), leave).words;
        if (plain != said) close(std::move(plain));
      }
      from = to + 1;
    }
    if (reading != nullptr) {
      LineRead plain = reading->plainly(text, leave);
      read = std::move(plain.names);
      slips = std::move(plain.slips);
      if (plain.words != words) {
        typed = std::move(words);
        words = std::move(plain.words);
      }
      reading->leave_idioms_out(words);
      reading->leave_idioms_out(typed);
      for (std::vector<std::string>& s : closes) reading->leave_idioms_out(s);
      std::erase_if(closes, [](const std::vector<std::string>& s) { return s.empty(); });
    }
    for (const TopicAlias& a : aliases) {
      if (alias_in(a, words) || (!typed.empty() && alias_in(a, typed)) ||
          one_said(a, true, [&](const std::vector<std::string>& says) { return ends_in(says); })) {
        stands.push_back(a.topic_words.empty() ? topic_words(a.topic) : a.topic_words);
      }
    }
    if (reading == nullptr) return;
    for (const BothWords& b : reading->both) {
      if (both_in(b, words) || both_in(b, typed)) stands.push_back(b.topic);
    }
  }
  [[nodiscard]] bool holds(std::span<const std::string> term) const {
    if (phrase_in(term, words) || phrase_in(term, typed)) return true;
    return std::any_of(stands.begin(), stands.end(), [&](const std::vector<std::string>& t) { return same_phrase(t, term); });
  }
  // A search word that ends in a full stop ("any news."; Lore's B196) holds where a sentence ends in it: "Any news,
  // friend?" and "any news around here pls" (B199), and not "Any news of the castle?", which asks for the castle.
  [[nodiscard]] bool ends_in(std::span<const std::string> term) const {
    return std::any_of(closes.begin(), closes.end(), [&](const std::vector<std::string>& s) {
      return s.size() >= term.size() && same_phrase(term, std::span(s).last(term.size()));
    });
  }
};

// The names of places a line says whole (Lore's B155), and what it says besides them. "The Old Altus Tunnel" is not the
// Altus Tunnel, and what is told of catacombs at large says nothing of the one that was named. A line that speaks of
// such places at large as well ("Are there many tombs like the Unsightly Catacombs?") has none.
struct WholeNames {
  std::vector<std::vector<std::string>> names;  // the longest where one stands within another
  std::vector<Spoken> rest;                     // the line's pieces between them
  std::vector<std::vector<std::string>> meant;  // the search words that an alias gives for one of them (B233)

  WholeNames(std::vector<std::vector<std::string>> said, std::span<const std::string> words,
             std::span<const std::vector<std::string>> kinds, std::span<const TopicAlias> aliases) {
    for (const std::vector<std::string>& n : said) {
      const bool within = std::any_of(said.begin(), said.end(), [&](const std::vector<std::string>& o) {
        return o.size() > n.size() && phrase_in(n, o);
      });
      if (!within) names.push_back(n);
    }
    if (names.empty()) return;
    for (const TopicAlias& a : aliases) {
      const bool of_one = std::any_of(a.says_words.begin(), a.says_words.end(), [&](const std::vector<std::string>& s) {
        return std::any_of(names.begin(), names.end(), [&](const auto& n) { return phrase_in(n, s); });
      });
      if (of_one) meant.push_back(a.topic_words);
    }
    std::string piece;
    const auto cut = [&] {
      if (!piece.empty()) rest.emplace_back(piece, aliases);
      piece.clear();
    };
    for (std::size_t at = 0; at < words.size();) {
      const auto here = std::find_if(names.begin(), names.end(), [&](const std::vector<std::string>& n) {
        return at + n.size() <= words.size() && same_phrase(n, words.subspan(at, n.size()));
      });
      if (here == names.end()) {
        if (words[at].ends_with('s') && std::any_of(kinds.begin(), kinds.end(), [&](const std::vector<std::string>& k) {
              return k.size() == 1 && same_word(k.front(), words[at]);
            })) {
          names.clear();
          rest.clear();
          meant.clear();
          return;
        }
        piece += words[at++] + " ";
      } else {
        cut();
        at += here->size();
      }
    }
    cut();
  }
  // Whether the line says `term` only by such a name: as a part of it, by a word that stands for it, or running into it
  // ("the road" in "the Road's End Catacombs"). What it says as it was typed, before a name was read in it, counts.
  [[nodiscard]] bool only_within(std::span<const std::string> term, const Spoken& line) const {
    if (names.empty() || is_one(term)) return false;
    if (std::any_of(rest.begin(), rest.end(), [&](const Spoken& s) { return s.holds(term); })) return false;
    return phrase_in(term, line.words) || !phrase_in(term, line.typed);
  }
  // A search word is such a name, or holds one whole ("the shore of the Lake of Rot"), or an alias says it is meant by
  // the name ("the Flame of Ruin", the giants' flame).
  [[nodiscard]] bool is_one(std::span<const std::string> term) const {
    return std::any_of(names.begin(), names.end(),
                       [&](const std::vector<std::string>& n) { return phrase_in(n, term); }) ||
           std::any_of(meant.begin(), meant.end(),
                       [&](const std::vector<std::string>& m) { return same_phrase(m, term); });
  }
};

// The words for the one spoken to.
constexpr auto kYou = std::to_array<std::string_view>(
    {"you", "your", "yours", "yourself", "yourselves", "youre", "youve", "youll", "youd"});

std::size_t first_pointing(std::span<const std::string> words) {
  std::size_t k = 0;
  while (k < words.size() && points_at(words[k]) == Points::Nobody) ++k;
  return k;
}

// What a speaker says without what they only compare a thing with: "He should die in battle, and not like a dog" speaks
// of no dogs, and "sooner than a rat would" of no rats (B234). "I'd like a torch" compares nothing. And these speak of
// the thing itself (Engine Support's finding, B238): "It looked like a dragon", "something like a dog", "Nothing is
// worse than a bear", and whatever is called "the".
std::string without_likes(std::string_view said) {
  static constexpr auto kWants = std::to_array<std::string_view>(
      {"i", "you", "we", "they", "would", "id", "youd", "wed", "theyd", "hed", "shed", "to", "dont", "didnt"});
  static constexpr auto kSeems =
      std::to_array<std::string_view>({"look", "looks", "looked", "sound", "sounds", "sounded", "seem", "seems",
                                       "seemed", "smell", "smells", "smelled", "feel", "feels", "felt"});
  static constexpr auto kOfIt = std::to_array<std::string_view>({"it", "this", "that"});
  static constexpr auto kSort = std::to_array<std::string_view>({"something", "more"});
  static constexpr auto kNone =
      std::to_array<std::string_view>({"nothing", "none", "nobody", "no", "never", "neither"});
  static constexpr auto kArticles = std::to_array<std::string_view>({"a", "an", "any"});
  constexpr int kCompared = 2;  // words after the article: "a dead rat"
  const auto among = [](const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); };
  const auto plain = [](std::string_view w) {
    const std::vector<std::string> one = topic_words(w);
    return one.size() == 1 ? one.front() : std::string();
  };
  std::vector<std::string_view> words;
  for (std::size_t at = 0; at < said.size();) {
    const std::size_t from = said.find_first_not_of(" \t\n", at);
    if (from == std::string_view::npos) break;
    at = std::min(said.find_first_of(" \t\n", from), said.size());
    words.push_back(said.substr(from, at - from));
  }
  const auto first = [&](std::size_t k) {  // of its sentence
    return k == 0 || std::string_view(".;:!?").find(words[k - 1].back()) != std::string_view::npos;
  };
  // "It looked like a dragon", "Sounds like a troll"; but "a school that looks like a castle" is no castle.
  const auto seems = [&](std::size_t k) {
    if (!among(kSeems, plain(words[k]))) return false;
    if (first(k)) return true;
    const std::string of = plain(words[k - 1]);
    return among(kOfIt, of) && (of != "that" || first(k - 1));
  };
  std::string out;
  bool none = false;  // whether the sentence has said "nothing" or "never" so far
  for (std::size_t k = 0; k < words.size(); ++k) {
    const std::string w = plain(words[k]);
    none = (none && !first(k)) || (among(kNone, w) && words[k].back() != ',');  // "No, he's louder than a dog"
    const std::string last = k > 0 ? plain(words[k - 1]) : std::string();
    const bool likened =
        w == "than" ? !none : w == "like" && !among(kWants, last) && !among(kSort, last) && (k == 0 || !seems(k - 1));
    const std::string next = likened && k + 1 < words.size() ? plain(words[k + 1]) : std::string();
    if (likened && among(kArticles, next)) {
      ++k;
      for (int n = 0; n < kCompared && k + 1 < words.size(); ++n) {
        ++k;
        if (std::string_view(".,;:!?").find(words[k].back()) != std::string_view::npos) break;
      }
      out += " ;";
      continue;
    }
    out += (out.empty() ? "" : " ") + std::string(words[k]);
  }
  return out;
}

// Whether a line hangs on what the speaker has just said: it points there ("How far is it?", "Is that so?"), asks for
// more, asks the speaker what they want or meant, or is too short to say much by itself ("Why?", "Go on then"), unless
// it tells of the Tarnished ("I miss home"). Only then do the speaker's own words count beside the Tarnished's: in
// small talk they would bring back what the speaker spoke of last, and he would speak of nothing else (V117 to V119: a
// merchant's "I've arrows" found his stock again under "I had a dream").
bool hangs_on_reply(std::span<const std::string> words) {
  static constexpr auto kHangs = std::to_array<std::string_view>(
      {"that", "this", "these", "those", "there", "one", "ones", "more", "else", "other", "others", "another", "then",
       "again"});
  static constexpr auto kOfYou = std::to_array<std::array<std::string_view, 2>>(
      {{"you", "want"}, {"you", "need"}, {"help", "you"}, {"for", "you"}, {"you", "mean"}, {"you", "meant"},
       {"you", "say"}, {"you", "said"}, {"you", "told"}, {"told", "you"}, {"you", "ask"}, {"you", "asked"},
       {"you", "sure"}});
  static constexpr auto kTimes = std::to_array<std::string_view>(
      {"morning", "evening", "night", "day", "week", "winter", "summer", "year", "time"});  // "this morning"
  static constexpr auto kSelf = std::to_array<std::string_view>({"i", "im", "ive", "id", "my", "mine"});
  static constexpr auto kNobody = std::to_array<std::string_view>({"no", "any", "some", "every"});  // "no one"
  static constexpr auto kOfThem = std::to_array<std::string_view>(
      {"who", "whom", "what", "where", "when", "why", "how", "are", "were", "do", "did", "have"});
  // What is left out of "Why would you?", "Do you remember?" and "Are you certain?" stands in what they said (B238).
  static constexpr auto kHelps = std::to_array<std::string_view>(
      {"do", "did", "have", "would", "could", "should", "will", "wouldnt", "dont", "didnt"});
  static constexpr auto kLeftOut = std::to_array<std::string_view>(
      {"certain", "serious", "joking",  "lying", "know",    "see",        "seen",  "hear", "heard", "remember",
       "regret",  "agree",   "promise", "swear", "believe", "understand", "tried", "any",  "some",  "many"});
  constexpr std::size_t kShort = 3;
  const auto among = [](const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); };
  if (words.empty() || first_pointing(words) < words.size()) return true;
  // "Who taught you?" and "Are you hungry?" ask about the speaker, whatever they spoke of last (B234); "Can you help?"
  // means it.
  const bool left_out = among(kLeftOut, words.back()) ||
                        (words.size() > 1 && among(kYou, words.back()) && among(kHelps, words.end()[-2]));
  const bool of_them = words.size() == kShort && among(kOfThem, words.front()) && !left_out &&
                       std::ranges::any_of(words, [&](const std::string& w) { return among(kYou, w); });
  if (words.size() <= kShort && !among(kSelf, words.front()) && !of_them) return true;
  for (std::size_t k = 0; k < words.size(); ++k) {
    const std::string_view next = k + 1 < words.size() ? std::string_view(words[k + 1]) : std::string_view();
    const bool other = (words[k] == "this" && among(kTimes, next)) ||
                       (words[k] == "one" && k > 0 && among(kNobody, words[k - 1]));
    if (among(kHangs, words[k]) && !other) return true;
    if (std::ranges::any_of(kOfYou, [&](const auto& two) { return words[k] == two[0] && next == two[1]; })) return true;
  }
  return false;
}

// Whether a line that names something turns to it from what was spoken of ("And Stormveil?", "Is the road to the south
// safe?"), and doesn't ask on ("Poisoned by whom?", "Is the gate there guarded?"). After "and" and "what about" a few
// words are enough, unless they point.
bool turns_away(std::span<const std::string> words) {
  constexpr std::size_t kFew = 3;
  const bool what_about = words.size() > 2 && (words[0] == "what" || words[0] == "how") && words[1] == "about";
  const std::span<const std::string> rest =
      what_about ? words.subspan(2) : words.size() > 1 && words[0] == "and" ? words.subspan(1) : words;
  if (rest.size() == words.size() || rest.size() > kFew) return !hangs_on_reply(rest);
  static constexpr auto kPointing = std::to_array<std::string_view>(
      {"that", "this", "those", "these", "there", "here", "then", "one", "ones", "other", "others"});
  return std::ranges::none_of(
      rest, [](const std::string& w) { return std::ranges::find(kPointing, w) != kPointing.end(); });
}

// Whether a line is a bare question ("Why?", "Against whom?", "Hunt what?"; Lore's B232): it asks on and names nothing,
// for every word of it is a small one or the speaker's own last. What is asked of the speaker ("And you?") is none, nor
// what points at somebody ("Who is he?"), though nearly every reply has such a word in it.
bool bare_question(std::string_view line, std::span<const std::string> words, std::span<const std::string> reply) {
  static constexpr auto kAsking = std::to_array<std::string_view>(
      {"who", "whom", "whose", "what", "which", "when", "where", "why", "how"});
  static constexpr auto kSmall = std::to_array<std::string_view>(
      {"is", "are", "was", "were", "be", "been", "do", "does", "did", "done", "has", "have", "had", "can", "could",
       "will", "would", "should", "may", "might", "must", "a", "an", "the", "of", "to", "for", "from", "by",
       "with", "without", "against", "about", "in", "on", "at", "into", "out", "up", "over", "and", "or", "but",
       "so", "if", "then", "than", "that", "this", "those", "these", "there", "one", "ones", "not", "no", "never",
       "ever", "always", "once", "twice", "again", "too", "also", "still", "yet", "already", "now", "since", "ago",
       "before", "after", "long", "far", "many", "much", "more", "some", "any", "all", "both", "other", "others",
       "another", "else", "only", "just", "even", "really", "exactly", "same", "like", "kind", "sort", "come",
       "came", "go", "get", "got", "way", "next", "make", "made", "give", "given", "say", "said", "mean", "happen",
       "happened", "i", "me", "we", "us", "between", "among", "under", "through", "off", "down", "until", "while",
       "because", "yes", "oh", "well"});
  const auto among = [](const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); };
  const auto asking = [&](const std::string& w) { return among(kAsking, w); };
  const auto is_small = [&](const std::string& w) {
    if (asking(w) || among(kSmall, w)) return true;
    return !among(kYou, w) && points_at(w) == Points::Nobody && phrase_in(std::span(&w, 1), reply);
  };
  const std::size_t end = line.find_last_not_of(" \t\n");
  const bool asks = (end != std::string_view::npos && line[end] == '?') || std::ranges::any_of(words, asking);
  return asks && !words.empty() && std::ranges::all_of(words, is_small);
}

// Whether a line goes on about what was asked just before it (Lore's B265): it asks whether the speaker is sure, or who
// would know ("Not even a rumour?"; false), or it points at the thing ("Who rules there?", "Is he still alive?", "I was
// born there."; true). Nothing where it does neither.
std::optional<bool> goes_on(std::span<const std::string> words) {
  static constexpr auto kStays = std::to_array<std::string_view>(
      {"are you sure", "you sure", "you certain", "sure about that", "nothing at all", "not even", "any rumour",
       "any rumours", "any rumor", "any rumors", "a rumour", "a rumor", "would know", "might know", "could know",
       "may know", "who knows", "does know", "know someone", "know anyone", "know somebody", "can tell me",
       "could tell me", "might tell me", "never heard", "not heard", "havent heard", "ring a bell", "rings no bell",
       "ring any bell", "never been", "any stories", "anything about", "nobody knows", "no one knows", "nobody here",
       "sound familiar", "think harder", "think hard", "try to remember", "another name", "other name"});
  // The same where nothing but small words stands beside them: "Nothing at all?", and not "Nothing beats a good rest."
  static constexpr auto kAlone = std::to_array<std::string_view>(
      {"nothing", "at all", "any idea", "no idea", "any clue", "a clue", "a guess", "guess", "why not", "how come"});
  static constexpr auto kSmall = std::to_array<std::string_view>(
      {"a", "all", "an", "and", "any", "anything", "as", "at", "be", "but", "clue", "come", "could", "do", "ever",
       "give", "got", "guess", "have", "her", "him", "his", "how", "idea", "is", "it", "its", "just", "know", "least",
       "make", "me", "might", "nah", "no", "none", "not", "nothing", "of", "oh", "ok", "or", "really", "so", "some",
       "still", "take", "that", "the", "their", "them", "then", "they", "this", "to", "was", "well", "what", "where",
       "who", "why", "wild", "would", "you", "your"});
  // What the line itself brings in, before it points: "My sister died. She was nine."
  static constexpr auto kBrings = std::to_array<std::string_view>(
      {"my", "our", "a", "an", "some", "someone", "somebody"});
  // What only looks as if it pointed: "is it raining", "what time is it", "they say", "that's a shame".
  static constexpr auto kOfItself = std::to_array<std::string_view>(
      {"rain", "raining", "rains", "snow", "snowing", "cold", "warm", "hot", "dark", "late", "early", "morning",
       "evening", "time", "weather", "going", "here", "worth", "ok", "okay", "alright", "fine", "feel", "matter",
       "shame", "pity", "bad", "sad", "true", "funny", "sell", "buy", "thanks", "thank", "cheers"});
  static constexpr auto kOfYou = std::to_array<std::string_view>(
      {"do you know", "do you think", "do you suppose", "do you reckon", "have you", "did you", "you know", "you ever",
       "you never", "you think", "you must", "you mean", "surely you", "you joking", "youre joking", "you lie"});
  // "there" in "over there", "is there a smith", "who goes there"
  static constexpr auto kThen = std::to_array<std::string_view>(
      {"over", "up", "out", "down", "back", "in", "goes", "hey", "hello", "hi", "is", "are", "was", "were", "isnt",
       "arent", "be", "been", "and"});
  static constexpr auto kIs = std::to_array<std::string_view>({"is", "are", "was", "were", "isnt", "arent", "has"});
  static constexpr auto kPlace = std::to_array<std::string_view>(
      {"place", "castle", "town", "city", "village", "person", "man", "woman", "name", "lord", "lady", "thing", "one",
       "ruin", "ruins", "tower", "fort", "king", "queen", "sword", "weapon", "land"});
  const auto among = [](const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); };
  std::string said = " ";
  for (const std::string& w : words) said += w + " ";
  const auto holds = [&said](std::string_view p) { return said.find(" " + std::string(p) + " ") != std::string::npos; };
  constexpr std::size_t kShort = 12;
  if (words.size() <= kShort && std::ranges::any_of(kStays, holds)) return false;
  const auto small = [&](const std::string& w) { return among(kSmall, w); };
  if (std::ranges::any_of(kAlone, holds) && std::ranges::all_of(words, small)) return false;
  const bool of_one = std::ranges::any_of(words, [](const std::string& w) {
    return points_at(w) == Points::He || points_at(w) == Points::She;  // "Did he ever come through here?"
  });
  const auto of_itself = [&](const std::string& w) { return among(kOfItself, w) && !(of_one && w == "here"); };
  if (std::ranges::any_of(words, of_itself)) return std::nullopt;
  // What is asked of the speaker's own person is no more of it, unless it asks what they know of it.
  const auto of_them = [&](const std::string& w) { return among(kYou, w); };
  const bool first = !words.empty() && points_at(words.front()) != Points::Nobody;  // "She said she was your cousin."
  if (!first && std::ranges::any_of(words, of_them) && std::ranges::none_of(kOfYou, holds)) return std::nullopt;
  const std::size_t from = holds("they say") || holds("they said") ? 2 : 0;
  for (std::size_t k = from; k < words.size(); ++k) {
    const std::string_view w = words[k];
    const std::string_view next = k + 1 < words.size() ? std::string_view(words[k + 1]) : std::string_view();
    if (among(kBrings, w)) return std::nullopt;
    if (points_at(w) != Points::Nobody) return true;
    if (w == "there" && next != "we" && (k == 0 || !among(kThen, words[k - 1])) && !among(kIs, next)) return true;
    if ((w == "that" || w == "those") && among(kPlace, next)) return true;  // "this" is what both can see
  }
  return std::nullopt;
}

// Whether a reply names something that was not asked of ("Try Kale the merchant."): a capital within a sentence.
bool names_another(std::string_view reply, std::span<const std::string> asked) {
  static constexpr auto kNone = std::to_array<std::string_view>({"tarnished", "lands", "between", "i"});
  bool opens = true;
  for (std::size_t from = 0; from < reply.size();) {
    const std::size_t to = std::min(reply.find(' ', from), reply.size());
    const std::string_view raw = reply.substr(from, to - from);
    const std::vector<std::string> word = topic_words(raw);
    if (!opens && !word.empty() && raw.front() >= 'A' && raw.front() <= 'Z' &&
        std::ranges::find(kNone, word.front()) == kNone.end() && !word.front().starts_with("i'") &&
        word.front() != "im" && word.front() != "ive" && word.front() != "id" && word.front() != "ill" &&
        std::ranges::find(asked, word.front()) == asked.end()) {
      return true;
    }
    if (!raw.empty()) opens = raw.find_first_of(".!?:\xE2") != std::string_view::npos;
    from = to + 1;
  }
  return false;
}

// The last sentence of a line that ends in a question mark ("That's horrible. Why?", "Hunt what...?"), or the whole
// line without one.
std::string_view last_asked(std::string_view line) {
  const std::size_t to = line.rfind('?');
  const std::size_t word = to == std::string_view::npos || to == 0 ? to : line.find_last_not_of(" .!?;\n", to - 1);
  if (word == std::string_view::npos || to == 0) return line;
  const std::size_t before = line.find_last_of(".!?;\n", word);
  return before == std::string_view::npos ? line.substr(0, to + 1) : line.substr(before + 1, to - before);
}

// Someone named by what they are to another ("Radahn's mother"): whether that makes them a woman or a man.
enum class Kin { None, Woman, Man, Either };

Kin kin_of(std::string_view word) {
  static constexpr auto kWoman = std::to_array<std::string_view>(
      {"mother", "sister", "wife", "daughter", "queen", "lady", "mistress", "widow", "bride", "maiden"});
  static constexpr auto kMan = std::to_array<std::string_view>({"father", "brother", "husband", "son", "king"});
  static constexpr auto kEither = std::to_array<std::string_view>(
      {"parent",  "child",  "children", "twin",   "sibling", "spouse", "consort", "lover",     "heir",
       "lord",    "master", "teacher",  "tutor",  "pupil",   "student", "servant", "knight",   "friend",
       "companion", "foe",  "enemy",    "rival",  "killer",  "maker",  "ruler",   "leader"});
  const auto in = [&](std::span<const std::string_view> list) {
    return std::any_of(list.begin(), list.end(), [&](std::string_view w) { return same_word(w, word); });
  };
  return in(kWoman) ? Kin::Woman : in(kMan) ? Kin::Man : in(kEither) ? Kin::Either : Kin::None;
}

// What stands as somebody's, whose name or "his" ends before `at`: "mother", or "old teacher".
Kin kin_at(std::span<const std::string> words, std::size_t at) {
  static constexpr std::array<std::string_view, 20> kNoneOf = {"a",   "an",   "the", "is",  "was", "are", "were",
                                                               "be",  "and",  "or",  "to",  "of",  "your", "my",
                                                               "our", "his",  "her", "their", "its", "not"};
  if (at >= words.size()) return Kin::None;
  if (const Kin k = kin_of(words[at]); k != Kin::None) return k;
  if (at + 1 >= words.size() || std::find(kNoneOf.begin(), kNoneOf.end(), words[at]) != kNoneOf.end()) return Kin::None;
  return kin_of(words[at + 1]);
}

// A name in a line, by its place there, and what it may name: both where no page of the book says.
struct NameAt {
  std::size_t from;
  std::size_t to;
  bool person;
  bool thing;
  bool many;  // a people, a kind of beast, or a name spoken in the plural

  [[nodiscard]] bool fits(Points p) const {
    switch (p) {
      case Points::Nobody: return false;
      case Points::It: return thing;
      case Points::They: return person || many;
      default: return person;
    }
  }
};

// The newest line with a name in the place of the word at `at`.
struct NamedLine {
  std::vector<std::string> words;
  std::size_t from;  // where the name stands
  std::size_t to;

  NamedLine(std::span<const std::string> line, std::size_t at, std::span<const std::string> name)
      : words(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(at)), from(at), to(at + name.size()) {
    words.insert(words.end(), name.begin(), name.end());
    words.insert(words.end(), line.begin() + static_cast<std::ptrdiff_t>(at) + 1, line.end());
  }
  // Whether it holds a phrase across the name's edge: the name and something of the line itself. What stands within
  // the name alone was said before, and counts as that.
  [[nodiscard]] bool holds_across(std::span<const std::string> term) const {
    if (term.empty()) return false;
    const std::size_t first = from + 1 > term.size() ? from + 1 - term.size() : 0;
    for (std::size_t k = first; k < to && k + term.size() <= words.size(); ++k) {
      if (k >= from && k + term.size() <= to) continue;
      if (same_phrase(term, std::span(words).subspan(k, term.size()))) return true;
    }
    return false;
  }
};

// The words of a question that say what it asks: those of four letters and more, without the ones any question has.
std::vector<std::string> asking_words(std::span<const std::string> words) {
  static constexpr std::array<std::string_view, 61> kAny = {
      "what", "when", "where", "which", "whom", "whose", "that", "this", "these", "those", "there", "here", "them",
      "they", "their", "your", "yours", "with", "from", "about", "have", "does", "been", "were", "will", "would",
      "could", "should", "know", "tell", "think", "hear", "heard", "said", "just", "than", "then", "some", "more",
      "most", "much", "many", "such", "very", "like", "want", "ever", "even", "also", "only", "still", "into",
      "over", "please", "anything", "something", "anyone", "someone", "really", "going", "mean"};
  std::vector<std::string> out;
  for (const std::string& w : words) {
    if (w.size() < 4 || std::find(kAny.begin(), kAny.end(), w) != kAny.end()) continue;
    if (std::none_of(out.begin(), out.end(), [&](const std::string& have) { return same_word(have, w); })) out.push_back(w);
  }
  return out;
}

// The words a text writes small, as topic_words gives them: a name never is.
void small_words(std::string_view text, NameSpelling& into) {
  const auto letter = [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || static_cast<unsigned char>(c) >= 0x80 || c == '\'';
  };
  for (std::size_t i = 0; i < text.size();) {
    std::size_t end = i;
    while (end < text.size() && letter(text[end])) ++end;
    if (end > i && text[i] >= 'a' && text[i] <= 'z') {
      for (const std::string& w : topic_words(text.substr(i, end - i))) into.add_known(w);
    }
    i = end + 1;
  }
}

// The words of names, each apart: a name of two words is left alone in both.
std::vector<std::string> words_of(std::span<const std::string> names) {
  std::vector<std::string> out;
  for (const std::string& n : names) {
    for (std::string& w : topic_words(n)) out.push_back(std::move(w));
  }
  return out;
}

std::size_t words_in(std::string_view text) {
  std::size_t n = 0;
  bool in = false;
  for (const char c : text) {
    const bool space = c == ' ' || c == '\t' || c == '\n';
    if (!space && !in) ++n;
    in = !space;
  }
  return n;
}

// Whether a page of the encyclopedia is about the speaker, or is their own.
bool is_about(const KnowledgeFiles::BookRecord& page, const KnowledgePersona& who, std::span<const LoreEntry> entries) {
  return std::string_view(page.id).substr(page.id.find('.') + 1) == who.id ||
         std::ranges::any_of(page.entries, [&](std::size_t e) { return entries[e].about == who.id; });
}

// Whether the speaker holds anything of what a page is about: one of its own lines, a line with its name among the
// topics, or one that only names it. Their own road and those named as others in their life count too (B131): a prompt
// that said they know nothing of it would go against itself (V18, 2026-12-24).
bool holds_of(const KnowledgePersona& who, std::size_t stage, std::span<const OpenUnit> open,
              const KnowledgeFiles::BookRecord& page, const std::vector<std::string>& name,
              std::span<const LoreEntry> entries) {
  if (is_about(page, who, entries)) return true;
  const auto names_it = [&name](const std::string& text) { return phrase_in(name, topic_words(text)); };
  if (stage < who.stages.size() && names_it(who.stages[stage].road)) return true;
  if (std::ranges::any_of(who.others, names_it)) return true;
  return std::ranges::any_of(open, [&](const OpenUnit& u) {
    for (const std::size_t e : page.entries) {
      const std::string& id = entries[e].id;
      if (u.library && std::string_view(u.id).substr(0, u.id.find('#')) == id) return true;
      if (std::ranges::find(u.subjects, id) != u.subjects.end()) return true;
    }
    return std::ranges::any_of(u.topics,
                               [&](const std::string& topic) {
                                 const std::vector<std::string> words = topic_words(topic);
                                 return phrase_in(words, name) || phrase_in(name, words);
                               }) ||
           names_it(u.text);
  });
}

// The first name in a question's words, by aliases.toml's list, that none of what the speaker holds has. What
// everybody's prompt may name is none, nor is one that somebody has told of before in the talk: a name that the
// Tarnished has only asked for is not told of by that, nor by the answer that takes it up.
std::optional<std::string> strange_name(const KnowledgePersona& who, std::size_t stage, std::span<const OpenUnit> open,
                                        std::span<const std::string> words, std::span<const SaidBefore> before,
                                        std::span<const std::string> leave, const WordsHeld& held,
                                        std::span<const std::string> everybodys) {
  const auto is_name = [&](const std::string& w) {
    return w.size() >= 4 && held.listed(w) && std::ranges::find(leave, w) == leave.end() &&
           std::ranges::find(who.called.words, w) == who.called.words.end() &&
           std::ranges::none_of(everybodys, [&w](const std::string& p) {
             const std::vector<std::string> in = topic_words(p);
             return std::ranges::find(in, w) != in.end();
           });
  };
  for (std::size_t at = 0; at < words.size(); ++at) {
    if (!is_name(words[at])) continue;
    std::size_t end = at + 1;
    while (end < words.size() && is_name(words[end])) ++end;
    const std::span<const std::string> name = words.subspan(at, end - at);
    const auto has_it = [&name](const std::string& text) {
      const std::vector<std::string> in = topic_words(text);
      return std::ranges::any_of(name, [&in](const std::string& w) { return std::ranges::find(in, w) != in.end(); });
    };
    bool asked = false, told = false;
    for (const SaidBefore& b : before) {
      if (!has_it(std::string(b.text))) continue;
      asked = asked || (b.tarnished && is_question(b.text, topic_words(b.text)));
      told = told || !asked;
    }
    const bool known = told ||
        (stage < who.stages.size() && (has_it(who.stages[stage].road) || has_it(who.stages[stage].where))) ||
        std::ranges::any_of(who.others, has_it) || std::ranges::any_of(open, [&](const OpenUnit& u) {
          return has_it(u.text) || has_it(u.named) || std::ranges::any_of(u.topics, has_it);
        });
    if (!known) {
      std::string out;
      for (std::string w : name) {
        if (w.front() >= 'a' && w.front() <= 'z') w.front() = static_cast<char>(w.front() - 'a' + 'A');
        out += (out.empty() ? "" : " ") + w;
      }
      return out;
    }
    at = end;
  }
  return std::nullopt;
}

}  // namespace

std::vector<std::string> topic_words(std::string_view text) {
  std::vector<std::string> words = lint_words(text);
  for (std::string& w : words) {
    // A possessive's ending, and any apostrophe left inside ("o'clock" reads as one word).
    if (w.size() > 2 && w.compare(w.size() - 2, 2, "'s") == 0) w.resize(w.size() - 2);
    std::erase(w, '\'');
  }
  std::erase_if(words, [](const std::string& w) { return w.empty(); });
  return words;
}

bool same_topic(std::string_view a, std::string_view b) {
  const std::vector<std::string> x = topic_words(a);
  return !x.empty() && same_phrase(x, topic_words(b));
}

bool topic_in(std::string_view term, std::span<const std::string> words, std::span<const TopicAlias> aliases) {
  return topic_words_in(topic_words(term), words, aliases);
}

bool topic_words_in(std::span<const std::string> term, std::span<const std::string> words,
                    std::span<const TopicAlias> aliases) {
  if (term.empty()) return false;
  if (phrase_in(term, words)) return true;
  return std::any_of(aliases.begin(), aliases.end(), [&](const TopicAlias& a) {
    const bool same = a.topic_words.empty() ? same_phrase(topic_words(a.topic), term) : same_phrase(a.topic_words, term);
    return same && alias_in(a, words);
  });
}

std::span<const std::string> Knowledge::topics_of(std::string_view item) const {
  if (item.substr(0, 2) != "w:") return {};
  for (const WorldStage& w : stages_) {
    if (w.id == item.substr(2)) return w.topics;
  }
  return {};
}

std::string_view Knowledge::boss_of(std::int32_t name_id) const noexcept {
  for (const auto& [id, boss] : files_.bars) {
    if (id == name_id) return boss;
  }
  return {};
}

const KnowledgeFiles::Foe* Knowledge::foe_of(std::span<const std::int32_t> bars, std::string_view region) const noexcept {
  const KnowledgeFiles::Foe* first = nullptr;
  for (const KnowledgeFiles::Foe& foe : files_.foes) {
    const bool named = std::any_of(bars.begin(), bars.end(), [&](std::int32_t id) {
      return std::find(foe.bars.begin(), foe.bars.end(), id) != foe.bars.end() ||
             (!foe.boss.empty() && boss_of(id) == foe.boss);
    });
    if (!named) continue;
    if (!foe.region.empty() && foe.region == region) return &foe;
    if (foe.region.empty() && first == nullptr) first = &foe;
  }
  return first;
}

std::vector<KnowledgeLine> Knowledge::knowledge_lines(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                      const TurnTalk& talk, std::span<const Seen> seen,
                                                      const Recall& recall) const {
  return pick_turn(subject, fs, view, talk, seen, recall, nullptr, nullptr);
}

std::vector<std::string> Knowledge::turn_keys(std::size_t subject, const FlagState& fs, const WorldView& view,
                                              const TurnTalk& talk, std::span<const Seen> seen,
                                              const Recall& recall, std::vector<std::string>* spoken) const {
  std::vector<std::string> keys;
  (void)pick_turn(subject, fs, view, talk, seen, recall, &keys, spoken);
  return keys;
}

std::vector<std::string> Knowledge::event_keys(std::string_view self, std::string_view subject, std::string_view object,
                                               std::string_view region, std::span<const std::int32_t> bars) const {
  std::vector<std::string> out;
  const auto add = [&](std::string k) {
    if (std::find(out.begin(), out.end(), k) == out.end()) out.push_back(std::move(k));
  };
  constexpr std::string_view persona = "persona:";
  for (const std::string_view actor : {subject, object}) {
    if (actor.substr(0, persona.size()) != persona || actor.substr(persona.size()) == self) continue;
    add("npc:" + std::string(actor.substr(persona.size())));
  }
  if (!region.empty()) add("region:" + std::string(region));
  for (const std::int32_t id : bars) {
    if (const std::string_view boss = boss_of(id); !boss.empty()) add("boss:" + std::string(boss));
  }
  return out;
}

std::vector<std::string> Knowledge::context_keys(std::string_view npc, std::string_view ref) const {
  const std::string_view id = ref.size() > 2 ? ref.substr(2) : std::string_view();
  if (ref.substr(0, 2) == "i:") {
    if (id.substr(0, 2) == "w:") return {std::string(id)};
    if (id.substr(0, 2) == "q:") return {std::string(id.substr(0, id.find('.')))};
    return {};
  }
  if (ref.substr(0, 2) != "u:") return {};
  const std::size_t hash = id.find('#');
  const std::string_view head = id.substr(0, hash);
  const std::string_view part = hash == std::string_view::npos ? std::string_view("base") : id.substr(hash + 1);
  if (head.rfind("lore.", 0) == 0) {
    const LoreEntry* e = files_.entry(head);
    const KnPart* p = e != nullptr ? e->part(part) : nullptr;
    return p != nullptr ? unit_subjects(*e, *p) : std::vector<std::string>();
  }
  // The NPC's own text: about what it stands for, when it stands for something.
  std::vector<std::string> out;
  const NpcKnowledge* file = files_.npc(npc);
  if (file == nullptr || part != "base") return out;
  for (const Segment& s : file->segments) {
    if (s.id != head) continue;
    for (const auto& [entry, lore_part] : s.hides) {
      for (std::string& key : unit_subjects(files_.entries[entry], files_.entries[entry].parts[lore_part])) {
        if (std::find(out.begin(), out.end(), key) == out.end()) out.push_back(std::move(key));
      }
    }
  }
  return out;
}

std::string Knowledge::said_to(std::size_t subject, std::string_view line) const {
  const KnowledgePersona* who = subject_at(subject);
  return without_address(line, who != nullptr ? who->called : CalledBy{}, &spelling_);
}

LineRead Knowledge::line_read(std::string_view line, std::span<const std::string> leave) const {
  return Reading{spelling_, slips_, held_, idioms_}.plainly(line, leave);
}

TurnAsked Knowledge::turn_asked(std::size_t subject, const FlagState& fs, const WorldView& view, std::string_view newest,
                                std::span<const Seen> seen, const Recall& recall,
                                std::span<const std::string> leave, std::span<const SaidBefore> before,
                                const std::vector<KnowledgeLine>* picked) const {
  TurnAsked out;
  const KnowledgePersona* who = subject_at(subject);
  const NpcKnowledge* file = who != nullptr ? files_.npc(who->id) : nullptr;
  if (file == nullptr) return out;
  const std::vector<std::string> left = words_of(leave);
  const Reading reading{spelling_, slips_, held_, idioms_};
  const std::string plain = said_to(subject, newest);  // "Have you been to Halverne, friend?" ends in the name
  const Spoken line(plain, aliases_, &reading, left);
  out.read = line.read;
  out.slips = line.slips;
  OwnHarm harm;
  for (const SaidBefore& b : before) {
    if (b.tarnished) harm.next(b.text);
  }
  if (files_.records.empty() || harm.next(newest)) return out;
  // "Tell me of the bridge" asks as much as "What is the bridge?"
  static constexpr std::array<std::string_view, 4> kTell = {"tell", "speak", "explain", "describe"};
  const bool asks = is_question(plain, line.words) ||
                    (!line.words.empty() && std::find(kTell.begin(), kTell.end(), line.words.front()) != kTell.end());
  // Somebody told of by a look alone ("the pale girl") is not named to whoever doesn't know them (Lore's B251); a name
  // typed otherwise is one ("melania", a word of its own that begins as the name does).
  const auto by_name = [&](const std::vector<std::string>& name) {
    return Spoken(plain, {}, &reading, left).holds(name) ||
           std::any_of(aliases_.begin(), aliases_.end(), [&](const TopicAlias& a) {
             return a.topic_words == name &&
                    std::any_of(a.says_words.begin(), a.says_words.end(), [&](const std::vector<std::string>& says) {
                      return says.size() == 1 && says.front().front() == name.front().front() &&
                             std::find(line.words.begin(), line.words.end(), says.front()) != line.words.end();
                    });
           });
  };
  std::optional<std::vector<OpenUnit>> open;  // worked out only when a record is named, which few lines do
  for (std::size_t r = 0; r < files_.records.size(); ++r) {
    const std::vector<std::string>& name = book_names_[r];
    if (name.empty() || !line.holds(name)) continue;
    const KnowledgeFiles::BookRecord& record = files_.records[r];
    if (is_about(record, *who, files_.entries)) continue;
    if (!open) open = open_units(subject, fs, view, seen, recall);
    const std::size_t stage = subject < view.personas.size() ? view.personas[subject] : 0;
    const bool held = holds_of(*who, stage, *open, record, name, files_.entries);
    if (!held && (record.kind == "person" || record.kind == "beast") && !by_name(name)) continue;
    if (!held && out.unknown.size() < kAskedMax) out.unknown.push_back(sentence_title(record.title));
    if (held && asks && out.told.size() < kToldMax) out.told.push_back(record.id);
  }
  // "The Shrieking Bat Lady", where a line on bats was found: a player's own words for what the speaker may well know.
  const auto found_by = [&](const std::string& w) {
    if (w == "of" || w == "the" || w == "and") return false;
    const std::vector<std::string> as = stems(w);
    const auto same = [&](const std::string& s) { return std::ranges::find(as, s) != as.end(); };
    const auto names = [&](const std::string& m) { return std::ranges::any_of(stems(m), same); };
    return picked != nullptr && std::ranges::any_of(*picked, [&](const KnowledgeLine& l) {
      return l.topic && l.score >= kPickNewest && std::ranges::any_of(topic_words(l.text), names);
    });
  };
  // A name that is no record's, and that no text of the content holds: nobody has a word on it (V94, V95).
  if (out.unknown.size() < kAskedMax) {
    if (auto name = name_asked(plain, held_, left, before)) {
      const std::vector<std::string> words = topic_words(*name);
      const bool told = words.size() > 2 && words.front() == "the" &&
                        std::ranges::any_of(words.begin() + 1, words.end(), found_by);
      if (!told) {
        out.unknown.push_back(std::move(*name));
      }
    }
  }
  // "What is Farum Azula?" A name that the content holds and this speaker has no word on, where no record goes by it
  // as it was typed (Lore's B262). Without the fact the prompt says nothing of it at all, and a model that knows the
  // game answers from that.
  if (asks && out.unknown.empty() && out.told.empty()) {
    if (!open) open = open_units(subject, fs, view, seen, recall);
    const std::size_t stage = subject < view.personas.size() ? view.personas[subject] : 0;
    if (auto name = strange_name(*who, stage, *open, line.words, before, left, held_, public_lexicon_)) {
      out.unknown.push_back(std::move(*name));
    }
  }
  // "Who lives in the castle in the marsh?" The news of another castle's lord is no answer (V133).
  if (picked != nullptr && out.unknown.empty() && out.told.empty()) {
    std::vector<std::string> found, own;
    bool a_place = false;  // a line on any place at all may be the one that is meant ("the village in the snow")
    for (const KnowledgeLine& l : *picked) {
      if (!l.topic || l.score < kPickNewest) continue;
      found.push_back(l.text);
      a_place = a_place || l.id.starts_with("lore.places.");
    }
    const std::size_t stage = subject < view.personas.size() ? view.personas[subject] : 0;
    // A phrase of the content's own for another place ("castle in the marsh") is not the speaker's castle.
    const bool known = std::any_of(whole_names_.begin(), whole_names_.end(),
                                   [&line](const std::vector<std::string>& p) { return line.holds(p); });
    if (!known && stage < who->stages.size()) {
      own = {who->stages[stage].road, who->stages[stage].where};
      for (const auto& [region, text] : who->stages[stage].where_in) own.push_back(text);
    }
    if (auto place = a_place ? std::nullopt : place_asked(plain, found, own, before)) {
      out.unknown.push_back(std::move(*place));
    }
    // "Who is the Ashen Widow?" Nothing found, by its name or by its look (a described line has no score).
    const bool nothing = std::none_of(picked->begin(), picked->end(), [](const KnowledgeLine& l) {
      return l.topic && (l.score >= kPickNewest || l.score == 0);
    });
    if (out.unknown.empty() && nothing) {
      // A word by which our own lines tell a look may be a player's for one of these ("the Turtle Pope").
      const auto look = [this](const std::string& w) {
        return std::ranges::any_of(stems(w), [this](const std::string& s) {
          const auto at = std::ranges::lower_bound(looks_with_, s, {}, &decltype(looks_with_)::value_type::first);
          return at != looks_with_.end() && at->first == s;
        });
      };
      if (auto title = title_asked(plain, held_, left, before);
          title && std::ranges::none_of(topic_words(*title), look)) {
        out.unknown.push_back(std::move(*title));
      }
    }
  }
  // "Who rules there?", asked after a castle that the speaker has never heard of: it is still that castle (Lore's
  // B265). Without the fact 60 replies of 200 told of another thing as the answer; with it kept, 10 (V139).
  if (out.unknown.empty() && out.told.empty()) {
    const auto last = std::find_if(before.rbegin(), before.rend(), [](const SaidBefore& b) { return b.tarnished; });
    const std::optional<bool> on = last == before.rend() ? std::nullopt : goes_on(line.words);
    if (on) {
      const std::size_t at = static_cast<std::size_t>(before.rend() - last) - 1;
      const std::vector<std::string> asked_words = topic_words(last->text);
      // Where the answer named something else, "there" may be that.
      const bool turned = *on && std::any_of(before.begin() + static_cast<std::ptrdiff_t>(at) + 1, before.end(),
                                             [&](const SaidBefore& b) {
        const std::vector<std::string> in = topic_words(b.text);
        return names_another(b.text, asked_words) ||
               std::any_of(book_names_.begin(), book_names_.end(), [&](const std::vector<std::string>& name) {
                 return !name.empty() && phrase_in(name, in) && !phrase_in(name, asked_words);
               });
      });
      if (!turned) {
        std::vector<std::string> lines;
        for (const SaidBefore& b : before.first(at + 1)) {
          if (b.tarnished) lines.emplace_back(b.text);
        }
        constexpr std::size_t kLines = 3;
        if (lines.size() > kLines) lines.erase(lines.begin(), lines.end() - kLines);
        TurnTalk talk;
        talk.player = lines;
        talk.leave = leave;
        const std::vector<KnowledgeLine> then =
            picked == nullptr ? std::vector<KnowledgeLine>{} : knowledge_lines(subject, fs, view, talk, seen, recall);
        out.unknown = turn_asked(subject, fs, view, last->text, seen, recall, leave, before.first(at),
                                 picked == nullptr ? nullptr : &then).unknown;
      }
    }
  }
  return out;
}

std::string Knowledge::record_title(std::string_view id) const {
  for (const KnowledgeFiles::BookRecord& r : files_.records) {
    if (r.id == id) return sentence_title(r.title);
  }
  return {};
}

void Knowledge::index_names() {
  const auto words = [&](std::string_view text) {
    for (const std::string& w : topic_words(text)) spelling_.add_known(w);
  };
  for (const LoreEntry& e : files_.entries) {
    for (const std::string& t : e.topics) words(t);
    for (const KnPart& p : e.parts) {
      for (const std::string& t : p.topics) words(t);
      for (const auto& v : p.versions) {
        small_words(v.text, spelling_);
        small_words(v.inside, spelling_);
        for (const std::string& tale : v.tales) small_words(tale, spelling_);
        for (const std::string& other : v.said) small_words(other, spelling_);
      }
    }
  }
  for (const TopicAlias& a : aliases_) {
    for (const std::vector<std::string>& says : a.says_words) {
      for (const std::string& w : says) spelling_.add_known(w);
    }
    words(a.topic);
  }
  const auto known = [&](const std::vector<std::vector<std::string>>& phrases) {
    for (const std::vector<std::string>& p : phrases) {
      for (const std::string& w : p) spelling_.add_known(w);
    }
  };
  for (const auto* phrases : {&here_, &here_words_, &self_words_, &self_not_, &kin_, &back_, &every_land_, &idioms_}) {
    known(*phrases);
  }
  for (const BothWords& b : both_) {
    known(b.says);
    known(b.with);
    known(b.unless);
  }
  for (const ToldLand& land : told_lands_) {
    for (const std::vector<std::string>& says : land.says) {
      for (const std::string& w : says) spelling_.add_known(w);
    }
  }
  for (const std::string& n : persona_names_) words(n);
  for (const KnowledgeFiles::BookRecord& r : files_.records) words(r.title);
  spelling_.settle();
}

void Knowledge::index_words(const ContentPack& pack) {
  // What anybody may be told: the library, the characters' own files, the news, and their records. No criterion and no
  // id, which write every name small.
  const auto parts = [&](const std::vector<KnPart>& of) {
    for (const KnPart& p : of) {
      for (const std::string& t : p.topics) held_.add_name(t);
      for (const KnVersion& v : p.versions) {
        held_.add_text(v.text);
        held_.add_text(v.inside);
        for (const auto* more : {&v.tales, &v.said}) {
          for (const std::string& t : *more) held_.add_text(t);
        }
      }
    }
  };
  for (const LoreEntry& e : files_.entries) {
    for (const std::string& t : e.topics) held_.add_name(t);
    for (const std::string& t : e.at_hand) held_.add_name(t);
    parts(e.parts);
  }
  for (const NpcKnowledge& n : files_.npcs) {
    for (const auto& s : n.segments) parts(s.parts);
  }
  for (const auto& s : stages_) held_.add_text(s.line);
  for (const Track& t : tracks_) {
    for (const TrackStep& s : t.steps) held_.add_text(s.heard);
  }
  for (const TopicAlias& a : aliases_) {
    for (const std::string& s : a.says) held_.add_name(s);
    held_.add_name(a.topic);
  }
  const auto add = [&](const auto& self, const nlohmann::json& j) -> void {
    if (j.is_string()) {
      const std::string& s = j.get_ref<const std::string&>();
      const bool words = s.find(' ') != std::string::npos ? s.find("('") == std::string::npos
                                                          : !s.empty() && (s[0] < 'a' || s[0] > 'z');
      if (words) held_.add_text(s);
    }
    if (j.is_structured()) {
      for (const nlohmann::json& one : j) self(self, one);
    }
  };
  for (const Persona& p : pack.personas) {
    add(add, p.record);
    if (p.layer) add(add, p.layer->fields);
  }
  for (const PersonaLayer& l : pack.layers) add(add, l.fields);  // not merged yet
  held_.add_text(pack.tarnished_seen);
  for (const std::string& n : persona_names_) held_.add_name(n);
  for (const KnowledgeFiles::BookRecord& r : files_.records) held_.add_name(r.title);
  held_.settle();

  // The words the library is searched by, for the slips in a line (word_slips.hpp): those that somebody is described by
  // among them. A name is read by its own rules.
  const auto searched = [&](std::string_view phrase) {
    for (const std::string& w : topic_words(phrase)) {
      if (!spelling_.is_name(w)) slips_.add_word(w);
    }
  };
  for (const LoreEntry& e : files_.entries) {
    for (const std::string& t : e.topics) searched(t);
    for (const std::string& t : e.at_hand) searched(t);
    for (const KnPart& p : e.parts) {
      for (const std::string& t : p.topics) searched(t);
      for (const std::string& t : p.at_hand) searched(t);
      for (const std::string& t : p.looks) searched(t);
    }
  }
  for (const NpcKnowledge& n : files_.npcs) {
    for (const Segment& s : n.segments) {
      for (const std::string& w : s.wares) searched(w);
    }
  }
  for (const TopicAlias& a : aliases_) {
    for (const std::string& s : a.says) searched(s);
    searched(a.topic);
  }
  slips_.settle();
}

namespace {

// Whom a question asks for: "Who is the man with the donkey?", "I met a girl by the lake. Who is she?" (Lore's B251).
// "Who are the soldiers by the gate?" asks for no one person.
struct AskedFor {
  bool somebody = false;
  bool he = false;  // the one asked for is a man, or a woman; neither where the question leaves it open
  bool she = false;
};
AskedFor asked_for(std::span<const std::string> words) {
  static constexpr auto kHe = std::to_array<std::string_view>(
      {"boy", "bloke", "brother", "chap", "father", "fellow", "gentleman", "guy", "he", "king", "lad", "man", "men",
       "nobleman", "prince", "son"});
  static constexpr auto kShe = std::to_array<std::string_view>(
      {"daughter", "girl", "lady", "lass", "maid", "maiden", "mother", "noblewoman", "princess", "queen", "she",
       "sister", "witch", "woman", "women"});
  static constexpr auto kIs = std::to_array<std::string_view>({"is", "s", "was"});
  static constexpr auto kOne = std::to_array<std::string_view>({"he", "she", "that", "the", "this"});
  const auto in = [](const auto& list, const std::string& w) {
    return std::find(list.begin(), list.end(), w) != list.end();
  };
  AskedFor out;
  for (std::size_t i = 0; i + 1 < words.size() && !out.somebody; ++i) {
    std::size_t at = i + 1;
    if (words[i] == "who" && in(kIs, words[at])) ++at;
    else if (words[i] != "whos") continue;
    out.somebody = at < words.size() && in(kOne, words[at]);
    // The first of these words says it: "the girl with the man's sword".
    for (std::size_t k = at; out.somebody && k < words.size() && !out.he && !out.she; ++k) {
      out.he = in(kHe, words[k]);
      out.she = in(kShe, words[k]);
    }
  }
  return out;
}

// How often a line calls somebody he, and how often she; each counts for `weight`.
void count_called(const std::string& text, std::size_t weight, std::size_t& he, std::size_t& she) {
  static constexpr auto kHe = std::to_array<std::string_view>({"he", "him", "himself", "his", "man", "nobleman"});
  static constexpr auto kShe = std::to_array<std::string_view>(
      {"girl", "her", "hers", "herself", "lady", "noblewoman", "she", "woman"});
  for (const std::string& w : topic_words(text)) {
    he += std::find(kHe.begin(), kHe.end(), w) != kHe.end() ? weight : 0;
    she += std::find(kShe.begin(), kShe.end(), w) != kShe.end() ? weight : 0;
  }
}

}  // namespace

void Knowledge::index_texts() {
  if (described_ == 0) return;
  std::map<std::string, std::map<std::size_t, bool>> people_with;  // by stem, by person: whether it is a look of theirs
  std::vector<std::pair<std::size_t, std::size_t>> called;         // by person: he, she
  std::map<std::string, std::vector<std::size_t>> with;
  std::map<std::string, std::vector<std::size_t>> looks_with;
  std::map<std::string, std::size_t> first;
  std::size_t unit = 0;
  for (const LoreEntry& e : files_.entries) {
    if (e.by_name) continue;
    std::size_t person = kNoPart;
    if (e.id.starts_with("lore.figures.")) {
      const std::string& whose = e.about.empty() ? e.id : e.about;
      const auto known = std::find_if(people_.begin(), people_.end(), [&](const Person& q) { return q.id == whose; });
      person = static_cast<std::size_t>(known - people_.begin());
      if (known == people_.end()) {
        people_.push_back(Person{.id = whose});
        called.emplace_back();
      }
    }
    const auto tells = [&](const std::vector<std::string>& words, bool look) {
      for (const std::string& w : words) {
        for (std::string& s : stems(w)) people_with[std::move(s)][person] |= look;
      }
    };
    for (const KnPart& p : e.parts) {
      const std::string id = p.id == "base" ? e.id : e.id + "#" + p.id;
      person_of_.push_back(person);
      // The search words it brings: a part its own, and the entry's stand with its first text alone, not with every part.
      std::vector<std::string> topical;
      for (const std::vector<std::string>* topics : {&p.topics, p.id == "base" ? &e.topics : nullptr}) {
        if (topics == nullptr) continue;
        for (const std::string& t : *topics) {
          for (std::string& w : topic_words(t)) topical.push_back(std::move(w));
        }
      }
      if (person != kNoPart) {
        tells(topical, false);
        tells(p.looks, true);
        // "man" among the looks says it outright, whoever else the lines speak of.
        for (const std::string& look : p.looks) count_called(look, 100, called[person].first, called[person].second);
      }
      for (const std::string& look : p.looks) {
        for (std::string& s : stems(look)) {
          std::vector<std::size_t>& in = looks_with[std::move(s)];
          if (in.empty() || in.back() != unit) in.push_back(unit);
        }
      }
      for (std::size_t v = 0; v < p.versions.size(); ++v) {
        for (const bool inside : {false, true}) {
          const std::string& text = inside ? p.versions[v].inside : p.versions[v].text;
          if (text.empty()) continue;
          std::vector<std::string> words = topic_words(text);
          for (const std::string& tale : p.versions[v].tales) {  // whichever of them the speaker holds
            if (inside) break;
            for (std::string& w : topic_words(tale)) words.push_back(std::move(w));
          }
          for (const std::string& other : p.versions[v].said) {  // and whichever wording
            if (inside) break;
            for (std::string& w : topic_words(other)) words.push_back(std::move(w));
          }
          if (person != kNoPart) {
            tells(words, false);
            count_called(text, 1, called[person].first, called[person].second);
          }
          words.insert(words.end(), topical.begin(), topical.end());
          for (const std::string& w : words) {
            for (std::string& s : stems(w)) {
              std::vector<std::size_t>& in = with[std::move(s)];
              if (in.empty() || in.back() != texts_.size()) in.push_back(texts_.size());
            }
          }
          first.try_emplace(id, texts_.size());
          texts_.push_back(LibraryText{unit, p.versioned ? static_cast<int>(v) : -1, inside});
        }
      }
      ++unit;
    }
  }
  texts_with_.assign(std::make_move_iterator(with.begin()), std::make_move_iterator(with.end()));
  text_of_.assign(first.begin(), first.end());
  looks_with_.assign(std::make_move_iterator(looks_with.begin()), std::make_move_iterator(looks_with.end()));
  for (std::size_t i = 0; i < people_.size(); ++i) {
    // Others are spoken of in somebody's lines too ("the champion who left her"): three times as often says it.
    people_[i].he = called[i].first > 0 && called[i].first >= 3 * called[i].second;
    people_[i].she = called[i].second > 0 && called[i].second >= 3 * called[i].first;
  }
  for (const auto& [stem, whose] : people_with) {
    std::vector<TellsOf>& list = people_with_.emplace_back(stem, std::vector<TellsOf>{}).second;
    for (const auto& [person, look] : whose) list.push_back({person, look});
  }
}

namespace {

// The value a sorted list of pairs holds under `key`; null without one.
template <typename T>
const T* under(const std::vector<std::pair<std::string, T>>& list, std::string_view key) {
  const auto at = std::lower_bound(list.begin(), list.end(), key, [](const auto& p, std::string_view k) { return p.first < k; });
  return at != list.end() && at->first == key ? &at->second : nullptr;
}

// The lines before the newest, as their words: the Tarnished's, oldest first, then the speaker's last.
std::vector<std::span<const std::string>> older_words(std::span<const Spoken> older) {
  std::vector<std::span<const std::string>> out;
  for (const Spoken& s : older) out.emplace_back(s.words);
  return out;
}

// What the talk may name: the book's pages by their titles' words, and the words of aliases.toml's `names`.
struct Names {
  std::span<const std::vector<std::string>> titles;  // by page
  std::span<const KnowledgeFiles::BookRecord> records;
  const NameSpelling& spelling;
};

// Whether a line asks who somebody else is ("Who did Radahn fight?"), and not who the one it names is.
bool asks_for_another(std::span<const std::string> words, const NameAt& name) {
  static constexpr std::array<std::string_view, 5> kIs = {"is", "was", "are", "were", "s"};
  const auto is = [&](std::size_t k) {
    return k < words.size() && std::find(kIs.begin(), kIs.end(), words[k]) != kIs.end();
  };
  std::size_t who = 0;
  while (who < words.size() && words[who] != "who" && words[who] != "whom" && words[who] != "whose") ++who;
  if (who == words.size()) return false;
  const std::size_t from = name.from - (name.from > 0 && words[name.from - 1] == "the" ? 1 : 0);
  const bool who_is_x = is(who + 1) && from == who + 2 && name.to == words.size();
  const bool who_x_is = from == who + 1 && is(name.to) && name.to + 1 == words.size();
  return !who_is_x && !who_x_is;
}

// Whether a text speaks of somebody: by what they are ("its lord", "the queen's sons"), or by the name of a person who
// has a page in the book.
bool tells_of_somebody(std::string_view text, const Names& names) {
  static constexpr auto kSomebody = std::to_array<std::string_view>(
      {"he",     "him",     "his",      "she",    "her",      "who",     "whom",   "whose",  "lord",  "lady",
       "king",   "queen",   "prince",   "god",    "goddess",  "demigod", "son",    "daughter", "father", "mother",
       "brother", "sister", "twin",     "husband", "wife",    "consort", "child",  "man",    "woman", "knight",
       "general", "warrior", "champion", "smith", "sorcerer", "sorceress", "witch", "maiden", "merchant", "prophet",
       "hunter", "giant",   "servant",  "captain", "headmaster", "someone", "somebody", "nobody"});
  const std::vector<std::string> words = topic_words(text);
  return std::ranges::any_of(words, [&](const std::string& w) {
    if (std::ranges::find(kSomebody, w) != kSomebody.end()) return true;
    if (!names.spelling.is_name(w)) return false;
    for (std::size_t r = 0; r < names.titles.size(); ++r) {
      if (names.records[r].kind == "person" && phrase_in(std::span(&w, 1), names.titles[r])) return true;
    }
    return false;
  });
}

// The one name that the newest line points at, its article with it; empty where it points at nothing, or where two
// could be meant: a guess would put lines on somebody else before the speaker.
std::vector<std::string> pointed_at(std::span<const std::string> newest,
                                    std::span<const std::span<const std::string>> older, const Names& names) {
  const std::size_t at = first_pointing(newest);
  if (at == newest.size() || older.empty()) return {};
  const Points to = points_at(newest[at]);
  using Words = std::vector<std::string>;
  const auto plural = [](const std::string& w) {
    return w.size() > 2 && w.back() == 's' && w[w.size() - 2] != 's';
  };
  // Every name of a line, by its place.
  const auto names_at = [&](std::span<const std::string> words) {
    std::vector<NameAt> all;
    const auto add = [&](NameAt n) {
      for (NameAt& have : all) {
        if (n.to <= have.from || n.from >= have.to) continue;
        if (n.to - n.from > have.to - have.from) have = n;  // the longer of two that overlap
        return;
      }
      all.push_back(n);
    };
    for (std::size_t r = 0; r < names.titles.size(); ++r) {
      const Words& title = names.titles[r];
      if (title.empty() || std::find(title.begin(), title.end(), "and") != title.end()) continue;  // a page of two
      for (std::size_t k = 0; k + title.size() <= words.size(); ++k) {
        if (!same_phrase(title, words.subspan(k, title.size()))) continue;
        const std::string& kind = names.records[r].kind;
        const bool person = kind == "person";
        add(NameAt{k, k + title.size(), person, !person,
                   kind == "people" || kind == "beast" || plural(words[k + title.size() - 1])});
      }
    }
    for (std::size_t k = 0; k < words.size(); ++k) {
      if (!names.spelling.is_name(words[k])) continue;
      bool person = false, thing = false;
      for (std::size_t r = 0; r < names.titles.size() && !person; ++r) {
        if (!phrase_in(words.subspan(k, 1), names.titles[r])) continue;
        (names.records[r].kind == "person" ? person : thing) = true;
      }
      add(NameAt{k, k + 1, person || !thing, !person, plural(words[k])});
    }
    return all;
  };
  // Those that `to` fits, each once.
  using Line = std::span<const std::string>;
  const auto fit = [&](Line words) {
    std::vector<NameAt> out;
    for (const NameAt& n : names_at(words)) {
      const Line name = words.subspan(n.from, n.to - n.from);
      const bool again = std::any_of(out.begin(), out.end(), [&](const NameAt& have) {
        return phrase_in(name, words.subspan(have.from, have.to - have.from));
      });
      if (n.fits(to) && !again) out.push_back(n);
    }
    return out;
  };
  const auto only = [](Line words, const std::vector<NameAt>& them) {
    if (them.size() != 1) return Words();
    const std::size_t from = them[0].from - (them[0].from > 0 && words[them[0].from - 1] == "the" ? 1 : 0);
    return Words(words.begin() + static_cast<std::ptrdiff_t>(from),
                 words.begin() + static_cast<std::ptrdiff_t>(them[0].to));
  };
  // Whom a line asks after by what they are to somebody: "Radahn's mother", "the mother of Radahn", "his mother".
  const auto kin_in = [&](Line words) {
    for (const NameAt& n : names_at(words)) {
      if (const Kin k = kin_at(words, n.to); k != Kin::None) return k;
      const std::size_t of = n.from - (n.from > 0 && words[n.from - 1] == "the" ? 1 : 0);
      if (of < 2 || words[of - 1] != "of") continue;
      if (const Kin k = kin_of(words[of - 2]); k != Kin::None) return k;
    }
    for (std::size_t k = 0; k < words.size(); ++k) {
      const std::string& w = words[k];
      if (w != "his" && w != "her" && w != "their" && w != "its" && w != "your" && w != "my") continue;
      if (const Kin kin = kin_at(words, k + 1); kin != Kin::None) return kin;
    }
    return Kin::None;
  };
  // Whether the pointing word means that one, and not the one whose they are: after "Radahn's mother" it is "she", and
  // "he" is Radahn still.
  const auto means_kin = [&](Kin k) {
    if (k == Kin::None || to == Points::It) return false;
    return k == Kin::Either || to == Points::They || (k == Kin::Woman) == (to == Points::She);
  };
  // What the line itself names before it points is what is meant; of someone's kin nobody has said yet who they are.
  const Line head = newest.first(at);
  if (const std::vector<NameAt> own = fit(head); !own.empty()) {
    return means_kin(kin_in(head)) ? Words() : only(head, own);
  }
  const std::size_t lines = older.size() - 1;
  const Line last = lines > 0 ? older[lines - 1] : Line(), before = lines > 1 ? older[0] : Line(), reply = older.back();
  const Kin kin = kin_in(last);
  // Whom the speaker has named since, those left out whom the Tarnished had named.
  const std::vector<NameAt> since = [&] {
    std::vector<NameAt> out = fit(reply);
    std::erase_if(out, [&](const NameAt& n) {
      const Line name = reply.subspan(n.from, n.to - n.from);
      return phrase_in(name, last) || phrase_in(name, before);
    });
    return out;
  }();
  // Then what the Tarnished's line before names. "Who is Radahn's mother?" asks after another, and the speaker has said
  // who; so may "Who did Radahn fight?", where nothing tells which of the two is meant.
  if (const std::vector<NameAt> named = fit(last); !named.empty()) {
    if (means_kin(kin)) return only(reply, since);
    if (kin == Kin::None && !since.empty() && named.size() == 1 && asks_for_another(last, named[0])) return {};
    return only(last, named);
  }
  // That line named nobody. After "Who is his mother?" it goes by the same rule. A line that points with the same word
  // goes on about the one named before it, with another word about someone the speaker has named since. One that points
  // at nobody leaves both open.
  const std::vector<NameAt> first = fit(before);
  if (means_kin(kin)) return only(reply, since);
  const std::size_t pointed = first_pointing(last);
  const bool on = kin != Kin::None || (pointed < last.size() && points_at(last[pointed]) == to);
  if (!first.empty() && (on || (pointed == last.size() && since.empty()))) return only(before, first);
  return first.empty() || pointed < last.size() ? only(reply, since) : Words();
}

}  // namespace

std::vector<KnowledgeLine> Knowledge::pick_turn(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                const TurnTalk& given, std::span<const Seen> seen, const Recall& recall,
                                                std::vector<std::string>* turn_keys,
                                                std::vector<std::string>* spoken) const {
  std::vector<KnowledgeLine> out;
  const std::vector<OpenUnit> open = open_units(subject, fs, view, seen, recall);
  std::vector<std::string> player;
  // Somebody who speaks of ending or hurting themselves asks nothing of the land (own_harm.hpp; Lore's B257): "What
  // happens when I die?" would be told that a Tarnished wakes again. Such a line finds nothing, in its own turn or in
  // those after it, nor does one that goes on with it, and its own turn holds the standing lines alone.
  OwnHarm harm;
  bool in_trouble = false;  // the last one read
  for (const std::string& line : given.player) {
    in_trouble = harm.next(line);
    player.push_back(in_trouble ? std::string() : said_to(subject, line));
  }
  TurnTalk talk = given;
  talk.player = player;

  // A character's own bio first (NPC §4.5): what it knows at every state, then the last of its later truths that hold.
  std::vector<const OpenUnit*> always, later;
  std::vector<const OpenUnit*> bio;
  for (const OpenUnit& u : open) {
    if (u.block != UnitBlock::Known || u.mode != UnitMode::Always || !u.certainty) continue;
    (!u.bio ? always : u.via == kBioKnows ? bio : later).push_back(&u);
  }
  if (later.size() > kKnowsWhenMax) later.erase(later.begin(), later.end() - kKnowsWhenMax);
  bio.insert(bio.end(), later.begin(), later.end());
  // The `always` units: by priority, then the file's order.
  std::stable_sort(always.begin(), always.end(),
                   [](const OpenUnit* a, const OpenUnit* b) { return a->priority > b->priority; });
  if (always.size() > kAlwaysLinesMax) always.resize(kAlwaysLinesMax);
  always.insert(always.begin(), bio.begin(), bio.end());
  for (const OpenUnit* u : always) {
    out.push_back(KnowledgeLine{u->id, *u->certainty, u->text, false, false, u->version, 0});
  }

  // The talk: the Tarnished's newest line, and what was said just before it.
  const std::size_t n = talk.player.size();
  const std::vector<std::string> leave = words_of(talk.leave);
  const Reading reading{spelling_, slips_, held_, idioms_, own_life_, own_thing_, book_names_, whole_names_,
                        both_};
  std::string meant;  // what the newest line tells of the Tarnished's own life, where its question points back at it
  bool back = false;  // the newest line asks about what was told before it
  const std::string line = n > 0 ? reading.of_the_land(talk.player[n - 1], &meant, &back) : std::string();
  const Spoken newest(line, aliases_, &reading, leave);
  std::vector<Spoken> older;
  for (std::size_t i = n > 3 ? n - 3 : 0; i + 1 < n; ++i) {
    // "My sister has the rot." - "Is that so?" - "Can it be cured?": the line before tells what is meant (B244).
    const bool told = back && meant.empty() && i + 2 == n;
    older.emplace_back(told ? talk.player[i] : reading.of_the_land(talk.player[i]), aliases_, &reading, leave);
  }
  if (!meant.empty()) older.emplace_back(meant, aliases_, &reading, leave);
  Reading replied = reading;
  replied.both = {};  // B254: two words near each other are read in the Tarnished's own lines alone
  older.emplace_back(without_likes(talk.npc_last), aliases_, &replied, leave);
  // The lines whose words count: the speaker's own last one stands at the end, and only where the newest hangs on it,
  // as it was said: "I had a dream about my mother" is no short line, though nothing of it is left to search by.
  std::vector<std::string> as_said;
  if (n > 0) {
    as_said = reading.plainly(talk.player[n - 1], leave).words;
    reading.leave_idioms_out(as_said);
  }
  const std::span<const Spoken> before =
      std::span<const Spoken>(older).first(older.size() - (hangs_on_reply(as_said) ? 0 : 1));
  // The places of the kinds `whole` that a line names, of those the speaker can tell of: the words within such a name
  // count for nothing else. Of a place the speaker can't tell of, what is told of its kind is still the answer.
  const auto a_place = [](const OpenUnit& u) { return u.library && u.id.starts_with("lore.places."); };
  const auto whole_in = [&](const Spoken& line) {
    // What several lines answer to ("the old ruins") is the name of none.
    std::vector<std::vector<std::string>> places;
    std::vector<std::vector<std::string>> shared;
    const bool of_places = std::any_of(whole_.begin(), whole_.end(), [&](const std::vector<std::string>& kind) {
      return phrase_in(kind, line.words);
    });
    for (const OpenUnit& u : open) {
      if (!of_places) break;
      if (!a_place(u) || u.mode != UnitMode::Topic || !u.certainty) continue;
      const std::size_t others = places.size();
      for (const std::string& t : u.topics) {
        std::vector<std::string> name = topic_words(t);
        const bool kind = std::any_of(whole_.begin(), whole_.end(), [&](const std::vector<std::string>& k) {
          return name.size() > k.size() && same_phrase(k, std::span(name).last(k.size()));
        });
        if (!kind || !phrase_in(name, line.words)) continue;
        const auto theirs = places.begin() + static_cast<std::ptrdiff_t>(others);
        const auto same = [&](const std::vector<std::string>& other) { return same_phrase(other, name); };
        if (std::any_of(places.begin(), theirs, same)) shared.push_back(name);
        places.push_back(std::move(name));
      }
    }
    std::erase_if(places, [&](const std::vector<std::string>& name) {
      return std::any_of(shared.begin(), shared.end(), [&](const auto& o) { return same_phrase(o, name); });
    });
    // And the names made of everyday words, whoever is asked (B228): "a Great Rune" isn't the rune one pays with, nor
    // "the Lake of Rot" Caelid's swamp.
    for (const std::vector<std::string>& name : whole_names_) {
      if (phrase_in(name, line.words)) places.push_back(name);
    }
    return WholeNames(std::move(places), line.words, whole_, aliases_);
  };
  const WholeNames whole = whole_in(newest);
  // So in the lines before: after "What is a Great Rune?" and "Who made them?" the coin is still not meant (B233).
  std::vector<WholeNames> whole_before;
  for (const Spoken& line : before) whole_before.push_back(whole_in(line));
  // What the talk gives one term; a term many units share is asked once a turn.
  struct Term {
    std::vector<std::string> words;
    int score = 0;
  };
  std::map<std::string_view, Term> terms;  // by the topic as it is written, in the units and the stages
  const auto term_in = [&](std::map<std::string_view, Term>& known, const std::string& topic) -> const Term& {
    const auto [it, fresh] = known.try_emplace(topic);
    if (fresh) {
      Term& t = it->second;
      t.words = topic_words(topic);
      if (t.words.empty()) return t;
      const auto in = [&, ends = topic.ends_with('.')](const Spoken& line) {
        return ends ? line.ends_in(t.words) : line.holds(t.words);
      };
      if (in(newest) && !whole.only_within(t.words, newest)) {
        t.score = kPickNewest;
      } else {
        for (std::size_t i = 0; i < before.size() && t.score == 0; ++i) {
          if (in(before[i]) && !whole_before[i].only_within(t.words, before[i])) t.score = kPickOlder;
        }
      }
    }
    return it->second;
  };
  const auto term_of = [&](const std::string& topic) -> const Term& { return term_in(terms, topic); };
  // The words of the lands' places, kept apart: `terms` also says what the talk names (`asked`), and what stands
  // around here isn't named by being looked up.
  std::map<std::string_view, Term> land_terms;
  const auto land_term = [&](const std::string& topic) -> const Term& { return term_in(land_terms, topic); };
  // "Who is his mother?" (Lore's B138): no line alone holds a search word that pairs a name with a matter ("radahn's
  // mother") once the talk says "he" for the name. So the newest line is read once more, with the name it points at in
  // the place of the word that points, and a phrase that reaches over the name counts as if the line had named it.
  // The bare name counts as it did: said before.
  // Without the list of such words (`back`) the pick is as it was.
  if (const std::vector<std::string> name =
          back_.empty() ? std::vector<std::string>()
                        : pointed_at(newest.words, older_words(older), Names{book_names_, files_.records, spelling_});
      !name.empty()) {
    for (const OpenUnit& u : open) {
      if (u.block != UnitBlock::Known || u.mode != UnitMode::Topic || !u.certainty) continue;
      for (const std::string& t : u.topics) term_of(t);
    }
    const Points to = points_at(newest.words[first_pointing(newest.words)]);
    for (std::size_t at = 0; at < newest.words.size(); ++at) {
      if (points_at(newest.words[at]) != to) continue;
      const NamedLine line(newest.words, at, name);
      for (auto& [topic, term] : terms) {
        if (term.words.size() > 1 && line.holds_across(term.words)) term.score = kPickNewest;
      }
    }
  }
  // What the talk gives a set of topics: each distinct term once. `of_before` adds up what only the lines before gave.
  int of_before = 0;
  const auto count_in = [&](const Term& term) {
    if (term.score == kPickOlder) of_before += term.score;
    return term.score;
  };
  const auto said = [&](std::span<const std::string> topics, const auto& leave_out) {
    int s = 0;
    std::vector<const Term*> counted;  // distinct terms the talk holds; the others add nothing
    for (const std::string& t : topics) {
      const Term& term = term_of(t);
      if (term.score == 0 || leave_out(term)) continue;
      const bool again = std::any_of(counted.begin(), counted.end(),
                                     [&](const Term* c) { return same_phrase(c->words, term.words); });
      if (again) continue;
      counted.push_back(&term);
      s += count_in(term);
    }
    return s;
  };
  const auto none_out = [](const Term&) { return false; };
  const auto named_now = [&](std::span<const std::string> topics) {
    return std::any_of(topics.begin(), topics.end(),
                       [&](const std::string& t) { return term_of(t).score >= kPickNewest; });
  };
  // "What is this place?" holds no word of any topic (Lore's e357). Once the newest line asks of the place itself, the
  // words of the active stage's `where` count for what is about its region: a little less than what the line names, and,
  // as all that merely stands around, bringing no neighbours.
  const auto asks = [&](const std::vector<std::vector<std::string>>& phrases) {
    return std::any_of(phrases.begin(), phrases.end(), [&](const auto& p) { return phrase_in(p, newest.words); });
  };
  std::optional<Spoken> where;
  std::string here;
  const KnowledgePersona::StageInfo* const met =
      subject < personas_.size() && subject < view.personas.size() &&
              view.personas[subject] < personas_[subject].stages.size()
          ? &personas_[subject].stages[view.personas[subject]]
          : nullptr;
  // One who goes where the Tarnished goes (Lore's B100), and isn't shut off from it all, as in a stone. Only of them do
  // bare words such as "here" ask of the place: who stands in one place has much to say of it, and it would fill the
  // turn at "Do you get many visitors here?".
  const bool along = met != nullptr && met->at == "here" && met->hears != "none";
  if (met != nullptr && (talk.of_ground || asks(here_) || (along && asks(here_words_) && !asks(here_not_)))) {
    const KnowledgePersona::StageInfo& stage = *met;
    // "here" is the ground of the meeting (NPC §3.1): the Tarnished's region, else the last one its stages gave.
    const std::string region = stage.at != "here" ? stage.at : fs.region.value_or(stage.named);
    // Met on other ground than its stage's (O219's guard, a later stage unread): its `where` tells of another place.
    if (!region.empty() && (stage.at == "here" || fs.region.value_or(region) == region)) {
      std::string stands = stage.where.empty() ? std::string() : std::string(stage.where_at(region));
      // Such a one has no place of their own to name ("in the small doll"), so the land's own name says where they are,
      // and finds the line that tells of the land.
      if (along) {
        for (const Region& r : regions_) {
          if (r.key == region) stands += " " + r.name;
        }
      }
      if (!stands.empty()) {
        where.emplace(stands, aliases_);
        here = "region:" + region;
      }
    }
  }
  // "What is that castle?" means the one at hand (Lore's B140). A place's `near` words find it only while the two stand
  // in its land; and a word that this land's places answer to, one of those or a search word of one word, finds no
  // place of another land. Of all the land's places, those the speaker can't tell of too: "that castle" is still not
  // the one they know elsewhere. The talk goes before the ground: once a line names a place of another land, "that
  // castle" may be there. And where the land isn't known for certain, no land's lines lose or gain a word.
  const std::string ground = [&] {
    if (met == nullptr || !fs.region || (met->at == "here" ? !fs.beside.empty() : met->at != *fs.region)) {
      return std::string();
    }
    return "region:" + *fs.region;
  }();
  const auto in_land = [&](const std::vector<std::string>& subjects) {
    return !ground.empty() && std::find(subjects.begin(), subjects.end(), ground) != subjects.end();
  };
  // The places by land: `use(topics, near words, whether they are this land's)`, an entry's own words with its text.
  const auto each_place = [&](const auto& use) {
    for (const LoreEntry& e : files_.entries) {
      if (e.category != "places") continue;
      const bool all_here = "region:" + e.subcategory == ground || in_land(e.subjects);
      for (const KnPart& p : e.parts) {
        const bool here_too = all_here || in_land(p.subjects);
        if (&p == &e.parts.front() || all_here != here_too) use(e.topics, e.at_hand, here_too);
        use(p.topics, p.at_hand, here_too);
      }
    }
  };
  // A common word pointed at is never a thing of another land, whether or not this one has a line for it (Lore's B158):
  // "that castle over there" is a castle that both can see. The same two conditions hold for it.
  std::vector<Spoken> pointed;
  if (!ground.empty()) {
    for (const std::string& w : pointed_things(newest.words, spelling_)) pointed.emplace_back(w, aliases_);
  }
  const auto is_pointed = [&](const Term& t) {
    if (pointed.empty() || t.score == 0) return false;
    std::vector<std::string> thing;  // "the road" and "that road" are the road
    std::copy_if(t.words.begin(), t.words.end(), std::back_inserter(thing), [](const auto& w) { return !joins(w); });
    return thing.size() == 1 && !spelling_.is_name(thing.front()) &&
           std::any_of(pointed.begin(), pointed.end(), [&](const Spoken& p) { return p.holds(thing); });
  };
  // "The gate" and "the bridge" stand in every land (Lore's B220): one who is asked about them in a land whose own the
  // library doesn't tell of has nothing to say of them, and never speaks of another land's. `every_land_but` names the
  // regions that this leaves out.
  const auto is_said = [&](const std::vector<std::string>& p) {
    return newest.holds(p) ||
           std::any_of(before.begin(), before.end(), [&p](const Spoken& o) { return o.holds(p); });
  };
  const bool left_out =
      !fs.region || std::find(every_land_but_.begin(), every_land_but_.end(), *fs.region) != every_land_but_.end();
  const bool of_every = !ground.empty() && !left_out && !told_before(newest.words) &&
                        std::any_of(every_land_.begin(), every_land_.end(), is_said);
  const auto is_every = [&](const Term& t) {
    return of_every && std::any_of(every_land_.begin(), every_land_.end(),
                                   [&t](const std::vector<std::string>& p) { return same_phrase(p, t.words); });
  };
  std::vector<const Term*> at_hand;
  if (!ground.empty()) {
    each_place([&](const std::vector<std::string>& topics, const std::vector<std::string>& near_words, bool here_too) {
      if (!here_too) return;
      for (const std::string& t : topics) {
        if (const Term& term = land_term(t); term.score != 0 && term.words.size() == 1) at_hand.push_back(&term);
      }
      for (const std::string& t : near_words) {
        if (const Term& term = land_term(t); term.score != 0) at_hand.push_back(&term);
      }
    });
  }
  static constexpr auto kInSight =
      std::to_array<std::string_view>({"ahead", "distance", "here", "nearby", "see", "there", "yonder"});
  bool in_sight = false;  // the line is on what both can see: "that manor up there"
  // "Is there food?", "there's a village in the snow" and "is the manor still there?" show nothing (B248).
  static constexpr auto kIsThere =
      std::to_array<std::string_view>({"are", "arent", "is", "isnt", "still", "was", "wasnt", "were", "werent"});
  static constexpr auto kThereIs = std::to_array<std::string_view>({"a", "an", "are", "is", "no", "was", "were"});
  for (std::size_t k = 0; k < newest.words.size() && !in_sight; ++k) {
    const bool is_there =
        (k > 0 && std::find(kIsThere.begin(), kIsThere.end(), newest.words[k - 1]) != kIsThere.end()) ||
        (newest.words[k] == "there" && k + 1 < newest.words.size() &&
         std::find(kThereIs.begin(), kThereIs.end(), newest.words[k + 1]) != kThereIs.end());
    in_sight = !is_there && std::find(kInSight.begin(), kInSight.end(), newest.words[k]) != kInSight.end();
  }
  // "The village in the snow" and "any caves on the plateau" are of the land that looks so, and of none at hand (Lore's
  // B246): its places are found by their `near` words, and this land's are not. What merely happened there says nothing
  // of what is asked ("I spent a night in the snow. Who rules this land?"): the phrase stands in a question or in the
  // last sentence. In a land that looks so itself it means that one.
  std::vector<std::string_view> told_lands;
  if (!ground.empty() && !in_sight && !told_lands_.empty()) {
    static constexpr auto kThing = std::to_array<std::string_view>(
        {"a", "an", "any", "that", "the", "there", "these", "this", "those", "what", "which"});
    for (std::size_t from = 0; from < line.size();) {
      const std::size_t end = std::min(line.find_first_of(".?!", from), line.size());
      const std::vector<std::string> words = topic_words(std::string_view(line).substr(from, end - from));
      const bool asked = end < line.size() && line[end] == '?';
      from = end + 1;
      if (!asked && line.find_first_not_of(".?! ", from) != std::string::npos) continue;
      const auto said_so = [&](const std::vector<std::string>& p) {
        const auto at = std::search(words.begin(), words.end(), p.begin(), p.end());
        if (p.empty() || at == words.end()) return false;
        const auto first = at - std::min<std::ptrdiff_t>(4, at - words.begin());
        return at - first > 1 && std::any_of(first, at - 1, [](const std::string& w) {
          return std::find(kThing.begin(), kThing.end(), w) != kThing.end();
        });
      };
      for (const ToldLand& land : told_lands_) {
        const auto is_this = [&](const std::string& r) { return ground == "region:" + r; };
        if (std::none_of(land.says.begin(), land.says.end(), said_so) ||
            std::any_of(land.regions.begin(), land.regions.end(), is_this) ||
            std::any_of(land.here.begin(), land.here.end(), is_this)) {
          continue;
        }
        told_lands.insert(told_lands.end(), land.regions.begin(), land.regions.end());
      }
    }
  }
  // A speaker whose own standing line names a place of another land means that one by the bare word, wherever the two
  // stand (Lore's B243): Rya has just asked the Tarnished to the Volcano Manor, and "How do I get to the manor?" is no
  // question about the manor on the lake. The ground keeps the word where its own place is named too ("Caria Manor"),
  // where the line is on what both can see ("that manor up there"), and where it is no known one ("a manor").
  if (!at_hand.empty() || !pointed.empty()) {
    std::vector<Spoken> standing;
    for (const OpenUnit& u : open) {
      if (!in_sight && u.block == UnitBlock::Self && !u.text.empty()) standing.emplace_back(u.text, aliases_);
    }
    std::vector<std::string_view> theirs, ours;  // "manor", of the Volcano Manor and of Caria Manor
    const auto among = [](const std::vector<std::string_view>& list, std::string_view w) {
      return std::find(list.begin(), list.end(), w) != list.end();
    };
    if (!standing.empty()) {
      each_place([&](const std::vector<std::string>& topics, const std::vector<std::string>&, bool here_too) {
        for (const std::string& t : topics) {
          const Term& term = land_term(t);
          if (term.words.size() < 2 || std::none_of(term.words.begin(), term.words.end(), [&](const std::string& w) {
                return spelling_.is_name(w);
              })) {
            continue;
          }
          if (!(here_too && term.score != 0) && std::none_of(standing.begin(), standing.end(), [&](const Spoken& s) {
                return s.holds(term.words);
              })) {
            continue;
          }
          for (const std::string& w : term.words) {
            if (!joins(w) && !spelling_.is_name(w)) (here_too ? ours : theirs).push_back(w);
          }
        }
      });
    }
    if (!theirs.empty()) {
      const auto some = [&](std::string_view w) {
        for (std::size_t k = 1; k < newest.words.size(); ++k) {
          const std::string& before_it = newest.words[k - 1];
          if (newest.words[k] == w && (before_it == "a" || before_it == "any" || before_it == "another")) return true;
        }
        return false;
      };
      const auto means_theirs = [&](const std::vector<std::string>& words) {
        return std::any_of(words.begin(), words.end(),
                           [&](const std::string& w) { return among(theirs, w) && !among(ours, w) && !some(w); });
      };
      std::erase_if(at_hand, [&](const Term* h) { return means_theirs(h->words); });
      std::erase_if(pointed, [&](const Spoken& p) { return means_theirs(p.words); });
    }
  }
  // "Who else is around here?" asks for those of this land who are there still (Lore's B167). A line on a person tells
  // of a place where they were found, and holds for good; its `near` words count while that place is in the land at
  // hand and the person's own stage has them alive in it. One whose stages name no place is where the line says: so is
  // every character without a persona file.
  const auto still_there = [&](const OpenUnit& u) {
    if (a_place(u) || u.at_hand.empty() || !in_land(u.subjects)) return false;
    for (std::size_t p = 0; p < personas_.size() && p < view.personas.size(); ++p) {
      const std::string& id = personas_[p].id;
      const bool this_one = std::any_of(u.subjects.begin(), u.subjects.end(), [&id](const std::string& s) {
        return s.starts_with("npc:") && std::string_view(s).substr(4) == id;
      });
      if (!this_one) continue;
      const auto& stages = personas_[p].stages;
      if (stages.empty()) return true;
      const KnowledgePersona::StageInfo& now = stages[std::min(view.personas[p], stages.size() - 1)];
      const std::string& at = now.at == "here" ? now.named : now.at;
      if (now.dead || at.empty()) return !now.dead;
      return std::find(u.subjects.begin(), u.subjects.end(), "region:" + at) != u.subjects.end();
    }
    return true;
  };
  const auto of_person = [&](const OpenUnit& u) {
    if (!still_there(u)) return 0;
    int most = 0;
    for (const std::string& t : u.at_hand) most = std::max(most, land_term(t).score);
    return most;
  };
  // Most talk names nothing that stands in the land, and nobody there: then no words count otherwise than they did.
  bool on_ground = !at_hand.empty() || !pointed.empty() || of_every;
  const bool of_people = std::any_of(open.begin(), open.end(), [&](const OpenUnit& u) { return of_person(u) > 0; });
  bool elsewhere = false;  // the talk is of another land
  if (on_ground || of_people) {
    std::vector<std::string_view> spoken;  // the names said, in the lines this pick reads
    const auto names_of = [&](const Spoken& line) {
      for (const std::string& w : line.words) {
        if (spelling_.is_name(w)) spoken.push_back(w);
      }
    };
    names_of(newest);
    for (const Spoken& o : older) names_of(o);
    enum : std::uint8_t { kNobody = 0, kThere = 1, kHere = 2 };
    std::vector<std::uint8_t> answers(spoken.size(), kNobody);  // whether a place of this land or another has the name
    std::vector<const Term*> longer;  // phrases of other lands' places that the talk holds
    each_place([&](const std::vector<std::string>& topics, const std::vector<std::string>&, bool here_too) {
      for (const std::string& t : topics) {
        const Term& term = land_term(t);
        for (std::size_t n = 0; n < spoken.size(); ++n) {
          const auto is_it = [&](const std::string& w) { return same_word(w, spoken[n]); };
          if (std::any_of(term.words.begin(), term.words.end(), is_it)) {
            answers[n] = std::max(answers[n], here_too ? std::uint8_t{kHere} : std::uint8_t{kThere});
          }
        }
        if (term.score != 0 && !here_too && term.words.size() > 1) longer.push_back(&term);
      }
    });
    // A name that places of another land answer to, and none of this one: the talk is of that land.
    elsewhere = std::find(answers.begin(), answers.end(), kThere) != answers.end() || !told_lands.empty();
    // So is a question on a place told by its land alone: the lord of this land doesn't rule "the castle in the snow"
    // (B245).
    for (const std::vector<std::string>& name : whole_names_) {
      if (elsewhere || !phrase_in(name, newest.words)) continue;
      std::string told;
      for (const std::string& w : name) told += w + " ";
      const Spoken alone(told, aliases_);
      bool there = false;
      bool ours = false;
      each_place([&](const std::vector<std::string>& topics, const std::vector<std::string>& near_words, bool here_too) {
        const auto named = [&](const std::string& topic) {
          const std::vector<std::string>& words = land_term(topic).words;
          return words.size() > 1 && alone.holds(words);
        };
        if (std::any_of(topics.begin(), topics.end(), named)) (here_too ? ours : there) = true;
        // In Caelid "the Lake of Rot" may be its swamp: a `near` phrase says so.
        if (here_too && std::any_of(near_words.begin(), near_words.end(), named)) ours = true;
      });
      elsewhere = there && !ours;
    }
    on_ground = on_ground && !elsewhere;
    // A longer phrase takes its word with it, whether or not the speaker can tell of the place: "the Witchbane Ruins"
    // are not the ruins at hand. One that is a word of this land too ("the manor") takes nothing.
    const auto same = [](const Term* a) { return [a](const Term* b) { return same_phrase(a->words, b->words); }; };
    std::erase_if(longer, [&](const Term* t) { return std::any_of(at_hand.begin(), at_hand.end(), same(t)); });
    std::erase_if(at_hand, [&](const Term* h) {
      return std::any_of(longer.begin(), longer.end(), [&](const Term* t) {
        return t->words.size() > h->words.size() && phrase_in(h->words, t->words);
      });
    });
  }
  // A land that the talk names is as good as at hand (B232): "Is the gate guarded?", once Stormveil is spoken of, asks
  // for Stormveil's, whatever gates stand around here.
  std::vector<std::string_view> named_lands;
  if (!where) {
    const auto names_in = [&](const Spoken& line) {
      for (const std::string& w : line.words) {
        if (spelling_.is_name(w)) named_lands.push_back(w);
      }
    };
    names_in(newest);
    for (const Spoken& o : older) names_in(o);
  }
  const auto of_named_land = [&](const OpenUnit& u) {
    if (std::any_of(told_lands.begin(), told_lands.end(), [&u](std::string_view land) {
          return std::find(u.subjects.begin(), u.subjects.end(), "region:" + std::string(land)) != u.subjects.end();
        })) {
      return true;
    }
    return !named_lands.empty() && std::any_of(u.subjects.begin(), u.subjects.end(), [&](const std::string& s) {
      if (!s.starts_with("region:")) return false;
      const std::vector<std::string> land = topic_words(std::string_view(s).substr(7));
      return std::any_of(named_lands.begin(), named_lands.end(), [&](std::string_view n) {
        return std::find(land.begin(), land.end(), n) != land.end();
      });
    });
  };
  const auto touched = [&](const OpenUnit& u) {
    if (!a_place(u)) return said(u.topics, none_out) + (elsewhere ? 0 : of_person(u));
    if (!in_land(u.subjects) && of_named_land(u)) {
      int by_land = 0;
      for (const std::string& t : u.at_hand) by_land = std::max(by_land, land_term(t).score);
      if (by_land == kPickOlder) of_before += by_land;
      return said(u.topics, none_out) + by_land;
    }
    // Where a land is told by its look, a bare word finds nothing of another land's: "the fort in the red land" is no
    // fort of Limgrave's (B249). What other words stand for it may be its name: "Stormveil", for the castle.
    if (!told_lands.empty()) {
      const auto by_name = [](const Spoken& line, const Term& t) {
        return std::any_of(line.stands.begin(), line.stands.end(),
                           [&t](const std::vector<std::string>& s) { return same_phrase(s, t.words); });
      };
      return said(u.topics, [&](const Term& t) {
        return t.words.size() == 1 && !spelling_.is_name(t.words.front()) && !by_name(newest, t) &&
               std::none_of(before.begin(), before.end(), [&](const Spoken& line) { return by_name(line, t); });
      });
    }
    if (!on_ground) return said(u.topics, none_out);
    if (!in_land(u.subjects)) {
      return said(u.topics, [&](const Term& t) {
        const auto within = [&](const Term* h) { return phrase_in(t.words, h->words); };
        return std::any_of(at_hand.begin(), at_hand.end(), within) || is_pointed(t) || is_every(t);
      });
    }
    int s = said(u.topics, none_out);
    std::vector<const Term*> counted;
    for (const std::string& t : u.at_hand) {
      const Term* const term = &land_term(t);
      if (std::find(at_hand.begin(), at_hand.end(), term) == at_hand.end()) continue;
      if (std::any_of(counted.begin(), counted.end(), [&](const Term* c) {
            return phrase_in(c->words, term->words) || phrase_in(term->words, c->words);
          })) {
        continue;  // "manor" and "the manor" are one word said
      }
      counted.push_back(term);
      s += count_in(*term);
    }
    return s;
  };
  const auto of_here = [&](const OpenUnit& u) {
    if (!where || std::find(u.subjects.begin(), u.subjects.end(), here) == u.subjects.end()) return 0;
    std::vector<const Term*> counted;
    for (const std::string& t : u.topics) {
      const Term& term = term_of(t);
      if (term.score != 0 || term.words.empty() || !where->holds(term.words)) continue;  // named: counted by the talk
      const bool again = std::any_of(counted.begin(), counted.end(),
                                     [&](const Term* c) { return same_phrase(c->words, term.words); });
      if (!again) counted.push_back(&term);
    }
    return std::min(static_cast<int>(counted.size()) * kPickHere, kPickHereMost);
  };
  // "What happened to your people?" names nobody either (Lore's e406): for the one who is asked it names whatever they
  // hold from inside, and nothing that others hold of the same people.
  const bool of_kin = asks(kin_);
  const auto shown = [&](std::string_view id) {
    return std::find(talk.shown_last.begin(), talk.shown_last.end(), id) != talk.shown_last.end();
  };

  // The situation as subject keys (proposal 0010 §2.2 point 1, §2.3), each with the most any of its sources gives.
  // The speaker and the Tarnished are left out of those an event or the place names: a line is not about the moment
  // because the speaker is in it. A key is of the moment when the event that prompted the line or an affair newly
  // learned gives it; those near, what happened lately and the place are what stands around the moment.
  const std::string_view own = subject_id(subject);
  struct Key {
    std::string key;
    int weight;
    bool moment;
  };
  std::vector<Key> keys;
  const auto key = [&](std::string k, int weight) {
    const bool moment = weight == kPickPrompt || weight == kPickLearned;
    for (Key& have : keys) {
      if (have.key != k) continue;
      if (weight > have.weight) {
        have.weight = weight;
        have.moment = moment;
      }
      return;
    }
    keys.push_back(Key{std::move(k), weight, moment});
  };
  const auto someone = [&](std::string_view actor, int weight) {
    constexpr std::string_view persona = "persona:";
    if (actor.substr(0, persona.size()) != persona || actor.substr(persona.size()) == own) return;
    key("npc:" + std::string(actor.substr(persona.size())), weight);
  };
  const auto affair_of = [](std::string_view item) {  // "w:<id>" as it stands; "q:<track>.<step>" as its track
    return item.substr(0, 2) == "q:" ? item.substr(0, item.find('.')) : item;
  };
  const auto affair = [&](std::string_view item) {
    if (!item.empty()) key(std::string(affair_of(item)), kPickLearned);
  };
  // A fight's bosses, by the bars' name ids (knowledge/bosses.toml): a bar no row names is no key.
  const auto fought = [&](const SituationEvent& e, int weight) {
    for (const std::int32_t id : e.bosses) {
      if (const std::string_view boss = boss_of(id); !boss.empty()) key("boss:" + std::string(boss), weight);
    }
  };
  if (talk.situation != nullptr) {
    const TurnSituation& now = *talk.situation;
    if (now.prompt) {
      someone(now.prompt->subject, kPickPrompt);
      someone(now.prompt->object, kPickPrompt);
      fought(*now.prompt, kPickPrompt);
    }
    for (const SituationEvent& e : now.recent) {
      someone(e.subject, kPickRecent);
      someone(e.object, kPickRecent);
      fought(e, kPickRecent);
    }
    for (const std::string& id : now.nearby) {
      if (id != own) key("npc:" + id, kPickNear);
    }
    if (!now.region.empty()) key("region:" + now.region, kPickPlace);
  }
  for (const std::string& item : talk.since) affair(item);
  affair(talk.cued);
  // The turn's keys (turn_keys): the situation's, then what the talk touched is about.
  const auto keep = [&](std::string_view k, bool said = true) {
    if (k.empty()) return;
    for (auto* list : {turn_keys, said ? spoken : nullptr}) {
      if (list != nullptr && std::find(list->begin(), list->end(), k) == list->end()) list->emplace_back(k);
    }
  };
  const std::string_view cue = affair_of(talk.cued);
  for (const Key& k : keys) keep(k.key, k.weight == kPickPrompt || (!cue.empty() && k.key == cue));
  struct Met {
    int moment = 0;  // by the event that prompted the line and by what was newly learned
    int around = 0;  // by those near, by what happened lately and by the place
    int place = 0;   // of which by the region the two stand in
  };
  const auto meets = [&](const OpenUnit& u) {
    Met m;
    for (const Key& k : keys) {
      if (std::find(u.subjects.begin(), u.subjects.end(), k.key) == u.subjects.end()) continue;
      (k.moment ? m.moment : m.around) += k.weight;
      if (k.weight == kPickPlace) m.place += k.weight;
    }
    return m;
  };

  // The look-up (proposal 0015 §6): a record of the encyclopedia the newest line names by its title gives the lines of
  // its entries what a named search word gives, and those of the records it leads to what a related line has. Of the
  // speaker's own lines alone, as all the rest of the pick: nobody is given more to know.
  // A name of which the speaker holds nothing leads nowhere: the prompt says that they know nothing of it, and what
  // stands beside it would tell what it is. "Who is Morgott?" brought the capital and its unseen king (B236).
  std::vector<char> named(files_.records.size(), 0), led(files_.records.size(), 0);
  const KnowledgePersona* const speaker = subject_at(subject);
  const std::size_t at_stage = subject < view.personas.size() ? view.personas[subject] : 0;
  for (std::size_t r = 0; r < named.size(); ++r) {
    if (book_names_[r].empty() || !newest.holds(book_names_[r]) || whole.only_within(book_names_[r], newest)) continue;
    named[r] = 1;
    if (speaker == nullptr ||
        !holds_of(*speaker, at_stage, open, files_.records[r], book_names_[r], files_.entries)) {
      continue;
    }
    for (const std::size_t to : files_.records[r].see) led[to] = 1;
  }
  const auto in_book = [&](const OpenUnit& u, const std::vector<char>& which) {
    if (!u.library || files_.records.empty()) return false;
    const LoreEntry* e = files_.entry(std::string_view(u.id).substr(0, u.id.find('#')));
    if (e == nullptr) return false;
    const std::size_t r = book_of_[static_cast<std::size_t>(e - files_.entries.data())];
    return r != kNoPart && which[r] != 0;
  };

  // The units the pick may choose, each with what the talk and the situation give it; then the entries of those the
  // moment itself is about (kPickStrong by the talk, the prompting event and what was newly learned: what merely
  // stands around brings no neighbours), whose neighbours take kPickRelated.
  struct Scored {
    const OpenUnit* unit;
    int talk;
    Met met;
    bool now = false;  // the newest line names what it is about, and not only the lines before it
    int before = 0;    // how much of `talk` only the lines before gave
    [[nodiscard]] bool strong() const { return talk + met.moment >= kPickStrong; }
  };
  const auto entry_of = [](std::string_view id) { return id.substr(0, id.find('#')); };
  std::vector<Scored> scored;
  std::vector<std::string_view> strong;   // entries with a line that scored kPickStrong
  std::vector<std::string_view> beside;   // the entries their `see` names
  // The same two for places of another land. A line in general that answers for a thing pointed at brings none of them
  // ("What is that church?", Lore's B159); a place at hand does, and so does what the line names besides.
  std::vector<std::string_view> strong_far;
  std::vector<std::string_view> beside_far;
  bool points = false;  // whether a line has the thing pointed at among its topics
  std::vector<std::string_view> alone;    // those with a place named whole: their other parts are no answer about it
  for (const OpenUnit& u : open) {
    if (u.block != UnitBlock::Known || u.mode != UnitMode::Topic || !u.certainty) continue;
    of_before = 0;
    Scored s{&u, touched(u), meets(u)};
    s.before = of_before;
    const bool titled = in_book(u, named) || (of_kin && u.library && u.inside);
    if (titled) {
      s.talk = std::max(s.talk, kPickNewest);
      s.before = std::min(s.before, s.talk - kPickNewest);
    }
    // "How much for the telescope?" (Lore's B212): what the newest line asks of a seller's list. The lines before it
    // don't count, so no list stays in the turn because of a word once said.
    const bool ware = named_now(u.wares);
    if (ware) s.talk += kPickNewest;
    s.now = titled || ware || (s.talk >= kPickNewest && (named_now(u.topics) || named_now(u.at_hand)));
    s.met.around += of_here(u);
    scored.push_back(s);
  }
  const bool names_none = std::ranges::none_of(scored, &Scored::now);
  // "He" and "she" are no beast, no thing and no custom. Where the newest line names nothing besides, a word of the
  // lines before it finds none of those: "He broke more swords than I can count" brings no smithing at "What ails him?"
  // (B234). What is told of a land, a people or the rot stays, for it may be what ails him. A beast that the Tarnished
  // named themselves stays as well: "Do you know of the runebears?", "Is he dangerous?" (B238).
  const Names of{book_names_, files_.records, spelling_};
  const auto they_named = [&](const OpenUnit& u) {
    const std::span<const Spoken> theirs = std::span<const Spoken>(older).first(older.size() - 1);
    return std::ranges::any_of(u.topics, [&](const std::string& t) {
      const Term& term = term_of(t);
      return !term.words.empty() &&
             std::ranges::any_of(theirs, [&](const Spoken& line) { return line.holds(term.words); });
    });
  };
  const auto no_person = [&](const OpenUnit& u) {
    if (!u.library) return false;
    if (u.id.starts_with("lore.beasts.")) return !they_named(u);
    return (u.id.starts_with("lore.things.") || u.id.starts_with("lore.customs.")) && !tells_of_somebody(u.text, of);
  };
  const std::size_t to_whom = first_pointing(newest.words);
  const Points whom = to_whom < newest.words.size() ? points_at(newest.words[to_whom]) : Points::Nobody;
  const bool of_a_place = std::ranges::any_of(
      newest.words, [](const std::string& w) { return w == "where" || w == "there" || w == "here"; });
  if (names_none && !back_.empty() && (whom == Points::He || whom == Points::She) && !of_a_place) {
    for (Scored& s : scored) {
      if (s.talk > 0 && no_person(*s.unit)) s.talk = s.before = 0;
    }
  }
  // How many of the question's own words a line or its topics hold.
  const std::vector<std::string> asking = asking_words(newest.words);
  const auto asked = [&](std::string_view text, std::span<const std::string> topics) {
    if (asking.empty()) return 0;
    std::vector<std::string> words = topic_words(text);
    for (const std::string& t : topics) {
      const Term& term = term_of(t);
      words.insert(words.end(), term.words.begin(), term.words.end());
    }
    return static_cast<int>(std::count_if(asking.begin(), asking.end(), [&](const std::string& w) {
      return std::any_of(words.begin(), words.end(), [&](const std::string& have) { return same_word(have, w); });
    }));
  };
  // A line that turns to something else and points at nothing leaves what was spoken of before (B235), but for what
  // speaks of the new thing as well: after "Who was Rennala's husband?" the question "And Marika's?" finds Radagon.
  if (!names_none && whom == Points::Nobody && turns_away(as_said)) {
    for (Scored& s : scored) {
      if (s.talk > 0 && !s.now && asked(s.unit->text, {}) == 0) s.talk = s.before = 0;
    }
  }
  for (const Scored& s : scored) {
    const OpenUnit& u = *s.unit;
    if (s.talk > 0) {
      for (const std::string& k : u.subjects) keep(k);
    }
    // Counted anew even where the book named the line: "church" is a title there too.
    const int unpointed = s.talk > 0 && on_ground && !pointed.empty() ? said(u.topics, is_pointed) : s.talk;
    points = points || unpointed < s.talk;
    if (!u.library || !s.strong()) continue;
    strong.push_back(entry_of(u.id));
    if ((a_place(u) && in_land(u.subjects)) || unpointed + s.met.moment >= kPickStrong) {
      strong_far.push_back(entry_of(u.id));
      for (const std::string& r : u.related) beside_far.push_back(entry_of(r));
    }
    if (!whole.names.empty() && a_place(u) && std::any_of(u.topics.begin(), u.topics.end(), [&](const std::string& t) {
          return whole.is_one(term_of(t).words);
        })) {
      alone.push_back(entry_of(u.id));
    }
    for (const std::string& r : u.related) beside.push_back(entry_of(r));
  }
  // "Does it hurt?" points back at what was spoken of (Lore's B79). The lines before say what is meant, for two turns;
  // after that nothing does, and the talk lost its subject. So once the talk gives nothing to any line of the turn
  // before, those lines stay chosen: they make no line strong and bring nothing beside them. A line that names a thing
  // and then points means that thing ("Who is the king, is he old?"), and keeps nothing.
  std::size_t at = newest.words.size();
  for (const auto& p : back_) {
    for (std::size_t k = 0; k + p.size() <= newest.words.size() && k < at; ++k) {
      if (same_phrase(p, std::span(newest.words).subspan(k, p.size()))) at = k;
    }
  }
  // "Against whom?" points back as well, though it holds no such word (B232).
  if (!back_.empty() && names_none && n > 0) {
    const std::string_view asked = last_asked(talk.player[n - 1]);
    if (bare_question(asked, reading.plainly(asked, leave).words, older.back().words)) at = 0;
  }
  const bool asks_on = names_none && at < newest.words.size() && !of_kin && !where && n > 0 &&
                       is_question(talk.player[n - 1], newest.words);
  if (at < newest.words.size() && !of_kin && !where) {
    std::string head;
    for (std::size_t k = 0; k < at; ++k) head += newest.words[k] + " ";
    const Spoken before(head, aliases_);
    const bool held = std::any_of(scored.begin(), scored.end(), [&](const Scored& s) {
      return (s.talk > 0 && shown(s.unit->id)) ||
             std::any_of(s.unit->topics.begin(), s.unit->topics.end(), [&](const std::string& topic) {
               const Term& term = term_of(topic);
               return term.score == kPickNewest && before.holds(term.words);
             });
    });
    // "He" and "she" mean somebody: of what was told of food nothing stays (B232).
    const Points to = at < newest.words.size() ? points_at(newest.words[at]) : Points::Nobody;
    const bool somebody = to == Points::He || to == Points::She;
    for (Scored& s : scored) {
      if (held || s.talk != 0 || !shown(s.unit->id)) continue;
      if (!somebody || tells_of_somebody(s.unit->text, of)) s.talk = kPickOlder;
    }
  }
  const auto among = [](const std::vector<std::string_view>& set, std::string_view id) {
    return std::find(set.begin(), set.end(), id) != set.end();
  };
  const auto related = [&](const Scored& s) {
    const OpenUnit& u = *s.unit;
    if (!u.library || s.strong()) return false;
    const std::string_view entry = entry_of(u.id);
    if (among(alone, entry) && entry != u.id) return false;
    const bool far = points && a_place(u) && !in_land(u.subjects);
    const std::vector<std::string_view>& by = far ? strong_far : strong;
    if (among(by, entry) || among(far ? beside_far : beside, entry) || (!far && in_book(u, led))) return true;
    return std::any_of(u.related.begin(), u.related.end(),
                       [&](const std::string& r) { return among(by, entry_of(r)); });
  };

  // The library's texts that hold a word, given by its stems, and how many lines they belong to.
  const auto holding = [&](const std::vector<std::string>& stems_of) {
    std::vector<std::size_t> in;
    for (const std::string& s : stems_of) {
      if (const std::vector<std::size_t>* at = under(texts_with_, s)) in.insert(in.end(), at->begin(), at->end());
    }
    std::sort(in.begin(), in.end());
    in.erase(std::unique(in.begin(), in.end()), in.end());
    std::size_t units = 0;
    for (std::size_t i = 0; i < in.size(); ++i) units += i == 0 || texts_[in[i]].unit != texts_[in[i - 1]].unit ? 1 : 0;
    return std::pair{std::move(in), units};
  };

  // A line that holds the words of a question which names nothing, and how many of its looks are among them.
  struct Described {
    const Scored* line = nullptr;
    double sum = 0.0;
    std::size_t looks = 0;
    std::vector<bool> words{};  // of the question: which it holds, in its text or its looks
    bool asked_for = false;     // the person whom the question asks for (B251)
  };
  // The people who fit what a question says of somebody ("Who is the man with the donkey?"), the best first, each with
  // the open line that holds most of it (Lore's B251). A word gives one by the square root of the people whose lines or
  // looks hold it, and one of the words at least must be a look of theirs: "the one who broke the Ring" is not whoever
  // has a line that speaks of the Ring. Where the newest line has found a person, they are the one. `meant`: somebody
  // of the library fits, whether the speaker has heard of them or not.
  const auto people_told = [&](std::span<const std::string> question, const AskedFor& who,
                               const std::vector<Scored>& among_these, bool& meant) {
    std::vector<Described> found;
    struct Fits {
      double sum = 0.0;
      std::size_t looks = 0;
    };
    std::vector<Fits> fits(people_.size());
    std::vector<std::vector<std::size_t>> units_of;  // by word
    for (const std::vector<std::string>& stems_of : describing_words(question)) {
      std::map<std::size_t, bool> whose;
      std::vector<std::size_t>& units = units_of.emplace_back();
      for (const std::string& s : stems_of) {
        if (const std::vector<TellsOf>* at = under(people_with_, s)) {
          for (const TellsOf& t : *at) whose[t.person] |= t.look;
        }
        if (const std::vector<std::size_t>* at = under(looks_with_, s)) {
          units.insert(units.end(), at->begin(), at->end());
        }
      }
      for (const std::size_t t : holding(stems_of).first) units.push_back(texts_[t].unit);
      for (const auto& [person, look] : whose) {
        fits[person].sum += 1.0 / std::sqrt(static_cast<double>(whose.size()));
        fits[person].looks += look ? 1 : 0;
      }
    }
    // Whoever fits best of all the library's people, known to the speaker or not: for the blind girl who wants grapes
    // nobody is told of another blind lady.
    double most = 0.0;
    for (std::size_t person = 0; person < people_.size(); ++person) {
      const Person& p = people_[person];
      if ((who.he && p.she) || (who.she && p.he) || fits[person].looks == 0) continue;
      most = std::max(most, fits[person].sum);
    }
    meant = most >= kWhoSum;
    std::map<std::size_t, std::pair<std::size_t, Described>> best;  // by person: how many of the words the line holds
    for (const Scored& s : among_these) {
      const OpenUnit& u = *s.unit;
      if (!u.library || !u.id.starts_with("lore.figures.")) continue;
      const std::size_t* const first = under(text_of_, u.id);
      const std::size_t person = first == nullptr ? kNoPart : person_of_[texts_[*first].unit];
      if (person == kNoPart) continue;
      const Person& p = people_[person];
      if ((who.he && p.she) || (who.she && p.he)) continue;
      if (s.talk >= kPickNewest) return std::vector<Described>{};
      const Fits& f = fits[person];
      if (f.sum < kWhoSum || f.looks == 0 || f.sum < kWhoNear * most) continue;
      std::size_t holds = 0;
      for (const std::vector<std::size_t>& units : units_of) {
        holds += std::find(units.begin(), units.end(), texts_[*first].unit) != units.end() ? 1 : 0;
      }
      const auto had = best.find(person);
      if (had != best.end() && had->second.first >= holds) continue;
      best[person] = {holds, Described{.line = &s, .sum = f.sum, .looks = f.looks, .asked_for = true}};
    }
    for (auto& [person, d] : best) found.push_back(std::move(d.second));
    std::sort(found.begin(), found.end(), [&](const Described& a, const Described& b) {
      if (a.sum != b.sum) return a.sum > b.sum;
      const bool near_a = in_land(a.line->unit->subjects);  // of two who fit alike, the one of the land at hand
      const bool near_b = in_land(b.line->unit->subjects);
      return near_a != near_b ? near_a : a.line->unit->id < b.line->unit->id;
    });
    while (found.size() > 1 && found.back().sum < kWhoNear * found.front().sum) found.pop_back();
    std::erase_if(found, [](const Described& d) { return d.line->talk > 0; });
    return found;
  };
  // The open library lines that hold kDescribedWords or more of a question's own words, the words coming to
  // kDescribedSum in it; the most first. None of them named: a line the talk gives anything is left out. A word may
  // stand in the line's text, its search words or, where the words come to kLooksSum, its looks (Lore's B142). Once the
  // talk's newest line has found somebody, they are the one asked about, and nobody else comes by their looks.
  const auto describes = [&](std::span<const std::string> question, const std::vector<Scored>& among_these) {
    std::vector<Described> found;
    if (described_ == 0) return found;
    bool meant = false;  // somebody the speaker has never heard of: nobody else comes by their looks
    if (const AskedFor who = asked_for(question); who.somebody) {
      found = people_told(question, who, among_these, meant);
      if (!found.empty()) return found;
    }
    const std::vector<std::vector<std::string>> words = describing_words(question);
    if (words.size() < kDescribedWords) return found;
    std::vector<std::size_t> shared(texts_.size(), 0);  // by text: how many of the words it holds
    std::vector<double> sums(texts_.size(), 0.0);
    std::vector<std::vector<std::size_t>> units_of;  // by word: the units whose text or search words hold it
    std::vector<std::vector<std::size_t>> looks_of;  // and those whose looks do
    for (const std::vector<std::string>& stems_of : words) {
      const auto [in, units] = holding(stems_of);
      std::vector<std::size_t>& theirs = units_of.emplace_back();
      for (const std::size_t t : in) {
        ++shared[t];
        sums[t] += 1.0 / std::sqrt(static_cast<double>(units));
        if (theirs.empty() || theirs.back() != texts_[t].unit) theirs.push_back(texts_[t].unit);
      }
      std::vector<std::size_t>& seen = looks_of.emplace_back();
      for (const std::string& s : stems_of) {
        if (const std::vector<std::size_t>* at = under(looks_with_, s)) seen.insert(seen.end(), at->begin(), at->end());
      }
      std::sort(seen.begin(), seen.end());
      seen.erase(std::unique(seen.begin(), seen.end()), seen.end());
    }
    const auto among = [](const std::vector<std::size_t>& units, std::size_t unit) {
      return std::binary_search(units.begin(), units.end(), unit);
    };
    // What a word gives a line by its looks alone: as in a text, by all the units that hold it either way.
    std::vector<double> gives;
    for (std::size_t w = 0; w < words.size(); ++w) {
      const std::size_t both = units_of[w].size() + static_cast<std::size_t>(std::count_if(
          looks_of[w].begin(), looks_of[w].end(), [&](std::size_t unit) { return !among(units_of[w], unit); }));
      gives.push_back(both > 0 ? 1.0 / std::sqrt(static_cast<double>(both)) : 0.0);
    }
    const auto a_person = [](const OpenUnit& u) { return u.library && u.id.starts_with("lore.figures."); };
    const bool somebody = meant || std::any_of(among_these.begin(), among_these.end(), [&](const Scored& s) {
      return s.talk >= kPickNewest && a_person(*s.unit);
    });
    for (const Scored& s : among_these) {
      const OpenUnit& u = *s.unit;
      if (!u.library || s.talk > 0) continue;
      if (entry_of(u.id) != u.id && std::find(alone.begin(), alone.end(), entry_of(u.id)) != alone.end()) continue;
      const std::size_t* const first = under(text_of_, u.id);
      if (first == nullptr) continue;
      for (std::size_t t = *first; t < texts_.size() && texts_[t].unit == texts_[*first].unit; ++t) {
        if (texts_[t].version != u.version || texts_[t].inside != u.inside) continue;
        Described d{.line = &s, .sum = sums[t]};
        std::size_t holds = shared[t];
        const bool by_text = holds >= kDescribedWords && d.sum >= kDescribedSum;
        for (std::size_t w = 0; w < words.size(); ++w) {
          const bool text = among(units_of[w], texts_[t].unit);
          const bool look = among(looks_of[w], texts_[t].unit);
          d.looks += look ? 1 : 0;
          d.words.push_back(text || look);
          if (text || !look) continue;
          ++holds;
          d.sum += gives[w];
        }
        if (!by_text && somebody && a_person(u)) continue;
        if (by_text || (holds >= kDescribedWords && d.sum >= kLooksSum)) found.push_back(std::move(d));
      }
    }
    std::sort(found.begin(), found.end(), [](const Described& a, const Described& b) {
      return a.sum != b.sum ? a.sum > b.sum : a.line->unit->id < b.line->unit->id;
    });
    // Of two that hold the very same words, one by its looks, the one of the land at hand goes first.
    for (std::size_t i = 0; i < found.size(); ++i) {
      if (in_land(found[i].line->unit->subjects)) continue;
      for (std::size_t j = i + 1; j < found.size(); ++j) {
        if (found[j].words != found[i].words || found[i].looks + found[j].looks == 0) continue;
        if (!in_land(found[j].line->unit->subjects)) continue;
        std::rotate(found.begin() + static_cast<std::ptrdiff_t>(i), found.begin() + static_cast<std::ptrdiff_t>(j),
                    found.begin() + static_cast<std::ptrdiff_t>(j) + 1);
        break;
      }
    }
    return found;
  };

  struct Candidate {
    KnowledgeLine line;
    bool own = false;  // the NPC's own text: before the library's and the land's at an equal score
    int priority = 0;
    int asked = 0;     // `asked` of it
    int place = 0;     // what being about the region gave it, for a line that merely stands beside another
    bool named = false;  // the newest line names what it is about
    bool first = false;  // so it does, or the moment is about it: it goes before what only the lines before found
    bool found = true;  // the talk or the moment gave it something; not only what stands around, or a line beside it
    int fresh = 0;      // its score without what the lines before gave, and without having been shown last turn
  };
  std::vector<Candidate> topic;
  for (const Scored& s : scored) {
    const OpenUnit& u = *s.unit;
    // A line that merely stands beside another one takes nothing for the place: it went before a neighbour that answers
    // the question better (Lore's e464). Among such lines the place decides only where the question's words do not.
    const bool beside_one = related(s);
    const int aside = beside_one && s.talk <= 0 && s.met.moment <= 0 ? s.met.place : 0;
    const int beyond = s.met.moment + s.met.around - aside + (beside_one ? kPickRelated : 0);
    if (s.talk <= 0 && beyond < kPickFloor) continue;
    const int sum = s.talk + beyond + (shown(u.id) ? kPickShown : 0);
    // The NPC's own text, and a library text told from inside, go before the library's and the land's.
    topic.push_back(
        Candidate{KnowledgeLine{u.id, *u.certainty, u.text, true, false, u.version, sum}, !u.library || u.inside, u.priority,
                  asked(u.text, u.topics), aside, s.now, s.now || s.met.moment > 0, s.talk > 0 || s.met.moment > 0,
                  s.talk + beyond - s.before});
  }
  // The world topic offers (MEM §12.6): known items block 5b does not show, each with its own line; by the talk alone.
  if (!talk.offered.empty()) {
    for (const KnownLine& l : known_lines(subject, fs, view, seen)) {
      if (l.line.empty() || l.known.item == talk.cued) continue;
      if (std::find(talk.offered.begin(), talk.offered.end(), l.known.item) == talk.offered.end()) continue;
      const int s = said(topics_of(l.known.item), none_out);
      if (s <= 0) continue;
      keep(affair_of(l.known.item));
      const int sum = s + (shown(l.known.item) ? kPickShown : 0);
      const bool now = named_now(topics_of(l.known.item));
      topic.push_back(Candidate{KnowledgeLine{l.known.item, l.known.certainty, l.line, true, true, -1, sum}, false, l.rank,
                                asked(l.line, topics_of(l.known.item)), 0, now, now, true, now ? kPickNewest : 0});
    }
  }
  // What the newest line names goes first: after three questions about the caves of a land, the lines on that land held
  // more of the talk's words than the one that answers the fourth, and filled the turn without it (B208).
  // At an equal score, the line that holds more of the question's own words: a name brings every line that leads to it
  // alike, and "What was stolen on that night?" asks for the one on the theft.
  // Among those that the newest line names, what was said before counts only after what it says itself: "Are Radahn and
  // Malenia kin?" is about the two, though Radahn alone was spoken of before (B233).
  std::stable_sort(topic.begin(), topic.end(), [](const Candidate& a, const Candidate& b) {
    if (a.first != b.first) return a.first;
    if (a.first && a.fresh != b.fresh) return a.fresh > b.fresh;
    if (a.line.score != b.line.score) return a.line.score > b.line.score;
    if (a.own != b.own) return a.own;
    if (a.priority != b.priority) return a.priority > b.priority;
    if (a.asked != b.asked) return a.asked > b.asked;
    if (a.place != b.place) return a.place > b.place;
    return a.line.id < b.line.id;
  });
  // The setting `knowledge.lines` holds the whole turn, the standing lines within it (proposal 0010 §2.2 point 3); a
  // place the caller took from the talk's (the cue's own line) comes off the room.
  const std::size_t taken = kTopicLinesMax - std::min(talk.topic_slots, kTopicLinesMax);
  const std::size_t held = out.size() + taken;
  const std::size_t room = talk.lines > held && !in_trouble ? talk.lines - held : 0;
  if (topic.size() > room) topic.erase(topic.begin() + static_cast<std::ptrdiff_t>(room), topic.end());
  // What neither the talk nor the moment found only fills a short turn up (kPickFill): the last of it goes first. A
  // line that holds a rare word of the question's stays ("Who was the queen's husband?"; "road" and "castle" stand in too
  // many to say anything), and nothing is cut where the Tarnished asks of the place or of who is there: what stands
  // around is the answer then.
  if (held + topic.size() > kPickFill && !(asks(here_) || (asks(here_words_) && !asks(here_not_)))) {
    constexpr std::size_t kRare = 12;  // a word that at most so many library lines hold
    std::vector<std::size_t> rare;     // the library's lines that hold one
    for (const std::vector<std::string>& stems_of : describing_words(newest.words)) {
      const auto [in, units] = holding(stems_of);
      if (units > kRare) continue;
      for (const std::size_t t : in) rare.push_back(texts_[t].unit);
    }
    const auto stays = [&](const Candidate& c) {
      if (c.found) return true;
      const std::size_t* const first = under(text_of_, c.line.id);
      return first != nullptr && std::find(rare.begin(), rare.end(), texts_[*first].unit) != rare.end();
    };
    for (std::size_t i = topic.size(); i-- > 0 && held + topic.size() > kPickFill;) {
      if (!stays(topic[i])) topic.erase(topic.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
  // The turn's lines go out best first, and the prompt prints the best nearest the Tarnished's words: what answers a
  // question that names nothing goes behind the lines on what it does name, and before all the rest.
  std::ptrdiff_t answered = 0;
  const auto answers = [&](const OpenUnit& u, int score) {
    const auto at = std::find_if(topic.begin(), topic.end(), [](const Candidate& c) { return !c.named; });
    topic.insert(at + answered++, Candidate{.line = {u.id, *u.certainty, u.text, true, false, u.version, score}});
  };
  // A thing described and not named ("What is that burning snake in the graveyard?"): the library's lines
  // that hold most of a question's own words, a rare word giving more than a common one. Where the lines are full, each
  // takes the place of the last one that neither the talk nor the moment found: what merely stands beside another line,
  // or around. It makes no line strong, brings nothing beside it and gives the turn no key: its words were not a name.
  std::vector<Described> described;
  if (n > 0 && is_question(talk.player[n - 1], newest.words)) {
    std::vector<std::string> besides;  // a name said whole describes nothing else either
    for (const Spoken& piece : whole.rest) besides.insert(besides.end(), piece.words.begin(), piece.words.end());
    described = describes(whole.names.empty() ? newest.words : besides, scored);
  }
  std::erase_if(described, [&](const Described& d) {
    return std::any_of(topic.begin(), topic.end(), [&](const Candidate& c) { return c.line.id == d.line->unit->id; });
  });
  if (described.size() > described_) described.resize(described_);
  for (std::size_t over = topic.size() + described.size() - std::min(topic.size() + described.size(), room); over > 0; --over) {
    const auto beside_only = std::find_if(topic.rbegin(), topic.rend(), [](const Candidate& c) { return !c.found; });
    if (beside_only == topic.rend()) {
      // All that is left was found by the talk or the moment. One line gives way, the last, and only to somebody or
      // something whose looks the question tells. (Nothing is left where the standing lines alone fill the turn.)
      const bool sure = !topic.empty() && over == described.size() && !topic.back().own &&
                        (described.front().asked_for || described.front().looks >= kLooksSure);
      if (sure) topic.pop_back();
      described.resize(described.size() - over + (sure ? 1 : 0));
      break;
    }
    topic.erase(std::next(beside_only).base());
  }
  for (const Described& d : described) answers(*d.line->unit, d.line->met.moment + d.line->met.around);
  // What the speaker says of themselves when asked (Lore's B106): it takes the room that is left, and the place of a
  // line that neither the talk nor the moment found, and never of what the line named.
  std::vector<const OpenUnit*> about;
  for (const OpenUnit& u : open) {
    if (u.block == UnitBlock::Known && u.mode == UnitMode::Asked && u.certainty) about.push_back(&u);
  }
  // A line with nothing named in it is about them only when it asks: "You were right." is not (Lore's e563).
  const bool nothing_named =
      !where && !of_kin && n > 0 && is_question(talk.player[n - 1], newest.words) &&
      std::none_of(terms.begin(), terms.end(), [](const auto& t) { return t.second.score == kPickNewest; });
  // "By whom?" asks on after what they have just told of themselves, and keeps it (B232).
  if (!of_yourself(newest.words, self_words_, self_not_, nothing_named)) {
    std::erase_if(about, [&](const OpenUnit* u) { return !asks_on || !shown(u->id); });
  }
  std::stable_sort(about.begin(), about.end(),
                   [](const OpenUnit* a, const OpenUnit* b) { return a->priority > b->priority; });
  if (about.size() > kAskedLinesMax) about.resize(kAskedLinesMax);
  for (const OpenUnit* u : about) {
    if (held + topic.size() >= talk.lines) {
      const auto beside_only = std::find_if(topic.rbegin(), topic.rend(), [](const Candidate& c) { return !c.found; });
      if (beside_only == topic.rend()) break;
      topic.erase(std::next(beside_only).base());
    }
    answers(*u, 0);
  }
  for (Candidate& c : topic) out.push_back(std::move(c.line));
  // A line that describes somebody and leaves out the name is lost on a smaller model when they are asked for by it
  // (WHY 2073). Once the Tarnished has said the name in this talk, the line says whose it is, and never before.
  for (KnowledgeLine& l : out) {
    const auto u = std::find_if(open.begin(), open.end(), [&](const OpenUnit& o) { return o.id == l.id; });
    if (u == open.end() || u->named.empty()) continue;
    const std::vector<std::string> name = topic_words(u->named);
    const bool said = phrase_in(name, newest.words) ||  // where a misspelled name was read as this one
                      std::any_of(talk.player.begin(), talk.player.end(),
                                  [&name](const std::string& line) { return phrase_in(name, topic_words(line)); });
    // "Yura is there no longer." alone is read as a second person beside the one the line describes (V113, V114).
    if (said) l.text += u->left ? " That was " + u->named + ", who is there no longer." : " That is " + u->named + ".";
  }
  return out;
}

std::vector<std::string> Knowledge::self_lines(std::size_t subject, const FlagState& fs, const WorldView& view,
                                               std::span<const Seen> seen, const Recall& recall) const {
  std::vector<std::string> out;
  std::size_t words = 0;
  for (OpenUnit& u : open_units(subject, fs, view, seen, recall)) {
    if (u.block != UnitBlock::Self || u.text.empty()) continue;
    words += words_in(u.text);
    if (words > kSelfWordsMax) break;
    out.push_back(std::move(u.text));
  }
  return out;
}

std::string Knowledge::unit_text(std::string_view npc, std::string_view id, int version) const {
  const auto text_of = [&](const KnPart* part) -> std::string {
    if (part == nullptr || part->versions.empty()) return {};
    const std::size_t v = part->versioned ? static_cast<std::size_t>(std::max(version, 0)) : 0;
    return v < part->versions.size() ? part->versions[v].text : std::string();
  };
  const std::size_t hash = id.find('#');
  const std::string_view head = id.substr(0, hash);
  const std::string_view part = hash == std::string_view::npos ? std::string_view("base") : id.substr(hash + 1);
  const NpcKnowledge* file = files_.npc(npc);
  if (head.rfind("lore.", 0) == 0) {
    const LoreEntry* e = files_.entry(head);
    const KnPart* p = e != nullptr ? e->part(part) : nullptr;
    if (p == nullptr || p->versions.empty()) return {};
    // One who holds it by an involvement from inside is given its `inside` text, as open_units gives it.
    const std::size_t v = p->versioned ? static_cast<std::size_t>(std::max(version, 0)) : 0;
    if (file != nullptr && v < p->versions.size() && !p->versions[v].inside.empty()) {
      for (const LinkedUnit& l : file->linked) {
        if (file->segments[l.segment].inside && &files_.entries[l.entry] == e && &e->parts[l.lore_part] == p) {
          return p->versions[v].inside;
        }
      }
    }
    return v < p->versions.size() ? told_to(p->versions[v], npc, id) : std::string();
  }
  if (file == nullptr) return {};
  for (const Segment& s : file->segments) {
    if (s.id != head) continue;
    for (const KnPart& p : s.parts) {
      if (p.id == part) return text_of(&p);
    }
  }
  return {};
}

}  // namespace en::core
