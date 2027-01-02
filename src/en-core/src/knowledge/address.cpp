// What of a line is only said to somebody (address.hpp). English words, each list a closed one.
#include "en/core/address.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "en/core/courtesy.hpp"
#include "en/core/knowledge.hpp"    // topic_words
#include "en/core/speech_lint.hpp"  // lint_words
#include "en/core/spelling.hpp"

namespace en::core {
namespace {

using Words = std::span<const std::string>;

constexpr std::size_t kLongest = 4;  // words of one of these
constexpr auto kSaid = std::to_array<std::string_view>({"all right",
                                                        "alright",
                                                        "bro",
                                                        "buddy",
                                                        "by the way",
                                                        "dear friend",
                                                        "dude",
                                                        "excuse me",
                                                        "fair enough",
                                                        "forgive me",
                                                        "friend",
                                                        "friends",
                                                        "good",
                                                        "good day",
                                                        "good evening",
                                                        "good friend",
                                                        "good morning",
                                                        "good sir",
                                                        "greetings",
                                                        "hail",
                                                        "hello",
                                                        "hello there",
                                                        "hey",
                                                        "hey there",
                                                        "hi",
                                                        "hi there",
                                                        "i see",
                                                        "if i may",
                                                        "if i may ask",
                                                        "if you please",
                                                        "interesting",
                                                        "listen",
                                                        "look",
                                                        "look here",
                                                        "madam",
                                                        "man",
                                                        "many thanks",
                                                        "mate",
                                                        "merchant",
                                                        "mister",
                                                        "my dear",
                                                        "my friend",
                                                        "my friends",
                                                        "my good friend",
                                                        "my good sir",
                                                        "my lady",
                                                        "my lord",
                                                        "now",
                                                        "oh",
                                                        "ok",
                                                        "okay",
                                                        "old friend",
                                                        "old man",
                                                        "old woman",
                                                        "one last thing",
                                                        "one more thing",
                                                        "pal",
                                                        "pardon",
                                                        "pardon me",
                                                        "please",
                                                        "quick question",
                                                        "right",
                                                        "right then",
                                                        "say",
                                                        "ser",
                                                        "sir",
                                                        "so",
                                                        "sorry",
                                                        "stranger",
                                                        "tell me",
                                                        "thank you",
                                                        "thank you kindly",
                                                        "thank you very much",
                                                        "thanks",
                                                        "thanks a lot",
                                                        "then",
                                                        "traveler",
                                                        "traveller",
                                                        "very good",
                                                        "very well",
                                                        "wait",
                                                        "well",
                                                        "well met",
                                                        "well then",
                                                        "well well"});
// What stands beside one of them: "Oh, good sir", "Hey there, friend", "And thank you".
constexpr auto kBeside = std::to_array<std::string_view>(
    {"ah", "and", "but", "dear", "hm", "no", "now", "oh", "ok", "okay", "please", "so", "then", "there", "yes"});
constexpr auto kHungOn = std::to_array<std::string_view>(
    {"do you know", "if you would", "will you", "would you", "would you know", "you know"});
// After a name, what goes on about them: "Kalé is dead", "Kalé the merchant", "Kalé doesn't know me any more". "Kalé is
// there a smith" asks him.
constexpr auto kTells = std::to_array<std::string_view>({"and", "didnt", "doesnt", "had", "has", "hasnt", "is", "isnt",
                                                         "of", "or", "said", "says", "the", "told", "was", "wasnt"});
constexpr auto kAsked = std::to_array<std::string_view>(
    {"anybody", "anyone", "anything", "he", "it", "she", "that", "there", "they", "this", "your"});
// Before a name, what asks after them or tells of them: "Who is Kalé?", "I'm looking for Kalé".
constexpr auto kOfThem = std::to_array<std::string_view>(
    {"about", "am",   "and",  "are",  "as",  "be",   "by",   "call",  "called", "find", "for",
     "from",  "is",   "know", "like", "met", "my",   "name", "named", "not",    "of",   "or",
     "s",     "seek", "than", "that", "the", "this", "to",   "was",   "with",   "your"});
// And an address with no mark after it, where a question or a wish follows: "my friend what do you sell". "My friend
// died" tells of one.
constexpr auto kOpens =
    std::to_array<std::string_view>({"friend", "good sir", "merchant", "my friend", "my good friend", "my lady",
                                     "my lord", "old friend", "old man", "ser", "sir", "stranger"});
constexpr auto kWishes = std::to_array<std::string_view>(
    {"buy",   "give", "help", "how",   "hows", "let",   "lets",   "please", "sell", "show", "take",
     "teach", "tell", "what", "whats", "when", "where", "wheres", "which",  "who",  "whos", "why"});
constexpr auto kAskOne = std::to_array<std::string_view>(
    {"are", "can", "could", "did", "do", "have", "is", "may", "was", "were", "will", "would"});
constexpr auto kOne = std::to_array<std::string_view>(
    {"any", "anyone", "anything", "i", "it", "that", "there", "these", "this", "we", "you", "your"});
// One that ends a line with no mark before it: "What do you sell friend". "Is he a friend" asks of one.
constexpr auto kCloses = std::to_array<std::string_view>(
    {"friend", "good sir", "merchant", "old friend", "old man", "ser", "sir", "stranger"});
constexpr auto kOneOf = std::to_array<std::string_view>(
    {"an", "another", "any", "bad",  "best", "dear", "every", "false", "good",  "her",  "his",
     "no", "old",     "one", "only", "our",  "some", "their", "true",  "which", "whose"});
constexpr auto kSmall = std::to_array<std::string_view>({"a", "an", "and", "at", "by", "in", "of", "the", "to"});
constexpr auto kWhen = std::to_array<std::string_view>({"all", "for", "next", "that", "the"});
constexpr std::string_view kMarks = ".?!,;:\n";
constexpr std::string_view kStops = ".?!\n";

bool among(const auto& list, std::string_view w) { return std::ranges::find(list, w) != list.end(); }

std::string joined(Words words) {
  std::string out;
  for (const std::string& w : words) out += (out.empty() ? "" : " ") + w;
  return out;
}

// What stands between two marks.
struct Clause {
  std::vector<std::string> words;  // as topic_words gives them
  std::vector<std::string> raw;    // and as they stand: "kalé's", "let's"
  std::string_view text;           // as it was typed

  explicit Clause(std::string_view typed) : words(topic_words(typed)), raw(lint_words(typed)), text(typed) {
    if (raw.size() != words.size()) raw = words;  // a mark that stood for a word
  }
  [[nodiscard]] bool owns(std::size_t k) const { return raw[k].ends_with("'s"); }  // "Kalé's"

  // The words from `first` to before `past` as they were typed: a name that is asked after shows by its capital.
  [[nodiscard]] std::string typed(std::size_t first, std::size_t past) const {
    std::size_t at = 0, from = text.size(), to = 0;
    for (std::size_t b = text.find_first_not_of(' '); b < text.size();) {
      const std::size_t e = std::min(text.find(' ', b), text.size());
      const std::size_t n = topic_words(text.substr(b, e - b)).size();
      if (n > 0 && at == first) from = b;
      at += n;
      if (n > 0 && at == past) to = e;
      b = text.find_first_not_of(' ', e);
    }
    if (at == words.size() && from < to) return std::string(text.substr(from, to - from));
    return joined(Words(raw).subspan(first, past - first));  // "Kalé-what": no space stands there
  }
};

// Whether the words are only such things, one after the other ("hey kalé my friend"), or a courtesy as a reply's rules
// know it ("Good to see you again"). "That night, who came by?" is none: it says when.
bool only_said(const Clause& c, const CalledBy& who) {
  if (!c.words.empty() && !among(kWhen, c.words.front()) && only_courtesy(c.text, joined(who.words))) return true;
  bool some = false;
  for (std::size_t k = 0; k < c.words.size();) {
    std::size_t took = among(kBeside, c.words[k]) ? 1 : 0;
    for (std::size_t n = std::min(kLongest, c.words.size() - k); n > 0; --n) {
      const std::string said = joined(Words(c.words).subspan(k, n));
      if (!among(kSaid, said) && !(n == 1 && !c.owns(k) && among(who.words, said))) continue;
      took = n;
      some = true;
      break;
    }
    if (took == 0) return false;
    k += took;
  }
  return some;
}

// How many of the words are their name, at the beginning or the end: the whole of it, or a part that is a name.
std::size_t name_at(Words words, bool end, const CalledBy& who, const NameSpelling* names) {
  std::size_t most = 0;
  for (const std::vector<std::string>& n : who.whole) {
    if (n.size() > words.size() || n.size() <= most) continue;
    if (std::ranges::equal(n, end ? words.last(n.size()) : words.first(n.size()))) most = n.size();
  }
  const std::string& w = end ? words.back() : words.front();
  return most == 0 && names != nullptr && among(who.words, w) && names->is_name(w) ? 1 : most;
}

// How many words at the beginning are an address that a question or a wish follows.
std::size_t opener(Words words) {
  const bool hailed = !words.empty() && (among(kBeside, words[0]) || among(kSaid, words[0]));
  const std::size_t from = hailed && !among(kOpens, words[0]) ? 1 : 0;  // "hey friend what do you sell"
  for (std::size_t n = 3; n > 0; --n) {
    const std::size_t at = from + n;
    if (at >= words.size() || !among(kOpens, joined(words.subspan(from, n)))) continue;
    if (among(kWishes, words[at])) return at;
    if (at + 1 < words.size() && among(kAskOne, words[at]) && among(kOne, words[at + 1])) return at;
  }
  return 0;
}

// Where the clause begins and ends without an address that opens it, and a name that opens it or ends it.
std::pair<std::size_t, std::size_t> without_name(const Clause& c, const CalledBy& who, const NameSpelling* names) {
  const Words all = c.words;
  std::size_t first = 0, past = all.size();
  if (all.empty()) return {first, past};
  if (const std::size_t n = opener(all); n > 0) {
    first = n;
  } else if (const std::size_t m = name_at(all, false, who, names); m > 0 && m < all.size() && !c.owns(m - 1)) {
    const bool asks = m + 2 < all.size() && among(kAsked, all[m + 1]);
    if (!among(kTells, all[m]) || asks) first = m;
  }
  const Words rest = all.subspan(first);
  const std::size_t last = name_at(rest, true, who, names);
  for (std::size_t n = 2; n > 0 && last == 0; --n) {
    if (rest.size() < n + 2 || !among(kCloses, joined(rest.last(n)))) continue;
    const std::string& before = rest[rest.size() - n - 1];
    if (!among(kOfThem, before) && !among(kOneOf, before) && before != "a") return {first, past - n};
  }
  if (last == 0 || last == rest.size() || c.owns(past - 1)) return {first, past};
  // "Are you Kalé?" and "Is it Kalé?", and not "How are you Kalé?"
  const std::string& before = rest[rest.size() - last - 1];
  const bool is_them = (before == "you" || before == "it") && rest.size() - last < 3;
  if (!among(kOfThem, before) && !is_them) past -= last;
  return {first, past};
}

}  // namespace

CalledBy called_by(std::span<const std::string> names) {
  CalledBy out;
  for (const std::string& name : names) {
    for (const std::string& typed : {name, plain_letters(name)}) {
      std::vector<std::string> words = topic_words(typed);
      for (const std::string& w : words) {
        if (!among(kSmall, w) && !among(out.words, w)) out.words.push_back(w);
      }
      if (!words.empty() && words.front() != "the") out.whole.push_back(std::move(words));
    }
  }
  return out;
}

std::string without_address(std::string_view line, const CalledBy& who, const NameSpelling* names) {
  std::string out, greeting;
  bool any = false;
  for (std::size_t from = 0; from < line.size();) {
    const std::size_t at = std::min(line.find_first_of(kMarks, from), line.size());
    const std::size_t to = std::min(line.find_first_not_of(kMarks, at), line.size());  // "Well...", "what?!"
    const std::string_view text = line.substr(from, at - from), marks = line.substr(at, to - at);
    from = to;
    const Clause clause(text);
    const bool hangs = !out.empty() && out.back() == ',' && among(kHungOn, joined(clause.words));
    if (hangs || only_said(clause, who)) {
      const std::size_t stop = marks.find_first_of(kStops);  // takes the place of the comma: "Who rules here?"
      if (stop != std::string_view::npos && !out.empty() && kStops.find(out.back()) == std::string_view::npos) {
        out.back() = marks[stop];
      }
      for (const std::string& w : clause.words) {
        if (!among(who.words, w)) greeting += w + " ";
      }
      continue;
    }
    const auto [first, past] = without_name(clause, who, names);
    const bool whole = first == 0 && past == clause.words.size();
    out += whole ? std::string(text) : " " + clause.typed(first, past);
    out.append(marks);
    any = any || !clause.words.empty();
  }
  if (!any) return greeting.empty() ? std::string(line) : greeting;
  out.erase(0, out.find_first_not_of(' '));
  return out;
}

}  // namespace en::core
