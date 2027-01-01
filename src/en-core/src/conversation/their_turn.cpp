#include "en/core/their_turn.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "en/core/goods_asked.hpp"
#include "en/core/remind.hpp"  // stems_of

namespace en::core {

namespace {

using Words = std::vector<std::string>;

struct Sentence {
  Words words;            // small, without marks; "I've" is one word
  bool question = false;  // it ends with a question mark
};

std::vector<Sentence> sentences_of(std::string_view s) {
  std::vector<Sentence> out(1);
  std::string word;
  const auto end_word = [&] {
    if (!word.empty()) out.back().words.push_back(std::move(word));
    word.clear();
  };
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (s.substr(i).starts_with("\xE2\x80\x99")) {  // the curly apostrophe
      i += 2;
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
               (static_cast<unsigned char>(c) >= 0x80 && !s.substr(i).starts_with("\xE2\x80"))) {
      word += c;
    } else if (c >= 'A' && c <= 'Z') {
      word += static_cast<char>(c - 'A' + 'a');
    } else if (c != '\'') {
      end_word();
      if (c != '.' && c != '!' && c != '?') continue;
      if (out.back().words.empty()) continue;
      out.back().question = c == '?';
      out.emplace_back();
    }
  }
  end_word();
  if (out.back().words.empty()) out.pop_back();
  return out;
}

bool among(std::span<const std::string_view> list, std::string_view w) {
  return std::find(list.begin(), list.end(), w) != list.end();
}

// A sign: words on end anywhere in a sentence. `|` parts what may stand in one place, `^` is the sentence's beginning
// and `$` its end.
bool has_sign(std::span<const std::string> words, std::string_view sign) {
  std::vector<std::string_view> places;
  for (std::size_t from = 0; from <= sign.size();) {
    const std::size_t to = std::min(sign.find(' ', from), sign.size());
    places.push_back(sign.substr(from, to - from));
    from = to + 1;
  }
  const bool first = places.front() == "^", last = places.back() == "$";
  const std::span<const std::string_view> want =
      std::span(places).subspan(first ? 1 : 0, places.size() - (first ? 1 : 0) - (last ? 1 : 0));
  const auto fits = [](std::string_view place, std::string_view word) {
    for (std::size_t from = 0; from <= place.size();) {
      const std::size_t to = std::min(place.find('|', from), place.size());
      if (place.substr(from, to - from) == word) return true;
      from = to + 1;
    }
    return false;
  };
  for (std::size_t at = 0; at + want.size() <= words.size() && (at == 0 || !first); ++at) {
    if (last && at + want.size() != words.size()) continue;
    std::size_t k = 0;
    while (k < want.size() && fits(want[k], words[at + k])) ++k;
    if (k == want.size()) return true;
  }
  return false;
}

// In a question alone: it asks the Tarnished to do, or to take, something.
constexpr auto kAsks = std::to_array<std::string_view>(
    {"would|will|could|can|wont|couldnt you bring|carry|fetch|find|get|give|go|help|lend|look|see|take|throw|do|ask|speak|"
     "tell|win|deal|put|hand|spare|come|think|only|be|buy|have|serve|join|free|lift|kill|slay|hear",
     "might you bring|carry|fetch|find|get|give|go|help|lend|spare|take",
     "you will see|go|do|help|take|bring|think",
     "shall|may|can|could i count|point|show|sell|offer|interest|tempt|trouble|ask|fetch|put|teach|mend",
     "want|need|take|fancy|like one|some|any|a|an|it",
     "one|some|any|it|them for you $",
     "anything you fancy|like|want|need|lack",
     "looking|care|wish|want|like|here|come|out to buy|trade|see|look|learn|take|try",
     "care|looking for a|some|one",
     "whatll|what it|you be|have",
     "what will it|you be|have",
     "will it be",
     "what are you buying|after",
     "interested"});

// In any sentence.
constexpr auto kOffers = std::to_array<std::string_view>(
    {"if youd|youll",
     "if you would|could|can|should|ever|want|need|bring|have|come|find|wish|care|fancy|lack|take|go",
     "if youre short|wanting|after|willing|buying|minded|going|wise",
     "if youve runes|need|a|the|coin",
     "if only|ever you|somebody|someone|anybody|anyone",
     "if somebody|someone|nobody|anybody|anyone",
     "should you need|want|find|come|ever|wish|care|meet|see",
     "should they|it need|want",
     "need of my",
     "youll|youd need|want a|an|some|one",
     "glad|gladly|happy to|put|mend|sell|show|teach my|you|your|it|them",
     "^ bring|fetch|carry|lend|give|hand me|him|her|it|them",
     "^ so|then|now|please|only|do|and bring|fetch|carry|lend|help|buy|take",
     "bring|fetch|hand|carry it|them|him|her back|to",
     "help me",
     "think of me",
     "be grateful|glad|obliged",
     "be so|ever|most|very|much grateful|glad|obliged|so",
     "better|best|must|should|would|could|can|to|ought buy",
     "^ buy",
     "buy a|an|one|some|or|the|from|off|it|them",
     "^ take a|an|one|some|your|it|the|my",
     "take one|some|a along|few|couple|bundle|pair",
     "have|take a look",
     "look all|as|for you|much|yourself",
     "take|have your pick",
     "what youre after",
     "for|to sale|sell",
     "ill|i|ive sell",
     "a few|handful runes",
     "ive|ill|i have|still arrows|throwing|torches|knives|wares|goods|stock|shields|a",
     "ive arrows|wares|goods|knives|torches|throwing|shields|plenty|stock"});

// A seek that names what somebody is to do or bring begins so; the thing itself stands before the first of kEnds.
constexpr auto kHave = std::to_array<std::string_view>({"^ have", "^ be given|brought|fed|handed"});
constexpr auto kEnds = std::to_array<std::string_view>({"to", "from", "out", "in", "of", "at", "so", "that", "who", "should",
                                                        "when", "while", "before", "for", "with"});
// Words of a seek that say nothing of what it is about (stems_of leaves out only the commonest).
constexpr auto kPlain = std::to_array<std::string_view>(
    {"again",   "anyone", "back",    "be",     "bring",  "brought", "capable", "carry",   "come",   "fetch",   "fine",
     "folk",    "friend", "give",    "given",  "good",   "have",    "help",    "holds",   "kind",   "kindly",  "left",
     "lord",    "made",   "make",    "one",    "own",    "passer",  "peace",   "people",  "plain",  "sell",    "should",
     "someone", "somebody", "something", "spare", "stranger", "take", "taken", "tarnished", "thing", "things", "those",
     "traveller", "turn",  "clear",   "keep",  "like",    "whatever", "name", "day",     "road",   "castle",  "house",
     "word",     "want",   "off",     "set",    "safe",   "ease", "use",     "way",    "who",    "whoever", "win",     "wish",    "person", "place",   "company"});

// Two kinds of these in one reply name what is for sale ("Arrows, knives, a shield").
constexpr auto kWares = std::to_array<std::string_view>(
    {"arrow|arrows|bolt|bolts", "knife|knives|dagger|daggers", "torch|torches|lantern|lanterns|lamp|oil", "shield|shields",
     "pot|pots|jar|jars", "kit|kits", "rope|ropes", "charm|charms|talisman|talismans", "cookbook|cookbooks|recipe|recipes",
     "telescope|telescopes", "mail|armour|helm|helms|gloves|boots", "potion|potions|herbs", "cheap|runes|price|bundle"});

// The line asks for what is on offer, or after what they want.
constexpr auto kAsksForIt = std::to_array<std::string_view>(
    {"you want|wanted|need|needed|after|sell|selling|offer|offering|got|ask|asked|asking|do|doing", "what have you",
     "what you have", "what do you have", "have you got|anything|something", "you have anything|something", "help you",
     "for you", "i do|get|bring|fetch|help|carry|find", "tell me $", "who are you", "why are you",
     "buy", "trade", "sell", "price", "prices", "cost", "costs", "how much", "runes", "pay", "offer", "reward", "deal",
     "show me", "your wares|goods|stock|things|trouble|matter"});

bool any_sign(const Sentence& s, std::span<const std::string_view> signs) {
  return std::ranges::any_of(signs, [&](std::string_view sign) { return has_sign(s.words, sign); });
}

std::vector<std::string> plain_stems() {
  std::vector<std::string> out;
  for (const std::string_view w : kPlain) {
    for (std::string& s : stems_of(w)) out.push_back(std::move(s));
  }
  return out;
}

// The stems of what is to be had, out of the persona's seeks.
std::vector<std::string> gains(std::span<const std::string> seeks) {
  const std::vector<std::string> plain = plain_stems();
  std::vector<std::string> out;
  for (const std::string& seek : seeks) {
    const std::vector<Sentence> one = sentences_of(seek);
    if (one.empty() || !any_sign(one.front(), kHave)) continue;
    for (const std::string& word : one.front().words) {
      if (among(kEnds, word)) break;
      for (std::string& s : stems_of(word)) {
        if (std::ranges::find(plain, s) == plain.end()) out.push_back(std::move(s));
      }
    }
  }
  return out;
}

bool shares(std::span<const std::string> a, std::span<const std::string> b) {
  return std::ranges::any_of(a, [&](const std::string& s) { return std::ranges::find(b, s) != b.end(); });
}

}  // namespace

bool offers_or_asks(std::string_view reply, std::span<const std::string> seeks) {
  std::array<bool, kWares.size()> wares{};
  for (const Sentence& s : sentences_of(reply)) {
    if (any_sign(s, kOffers) || (s.question && any_sign(s, kAsks))) return true;
    for (std::size_t i = 0; i < kWares.size(); ++i) wares[i] = wares[i] || has_sign(s.words, kWares[i]);
  }
  if (std::ranges::count(wares, true) >= 2) return true;
  return shares(stems_of(reply), gains(seeks));
}

bool their_turn(std::string_view line, std::string_view last, std::span<const std::string> seeks) {
  if (!offers_or_asks(last, seeks) || goods_asked(line) != GoodsAsked::None) return false;
  for (const Sentence& s : sentences_of(line)) {
    if (any_sign(s, kAsksForIt)) return false;
  }
  // A line that takes up a word of theirs speaks of the offer itself ("What sort of arrows?").
  std::vector<std::string> own = stems_of(line);
  const std::vector<std::string> plain = plain_stems();
  std::erase_if(own, [&](const std::string& s) { return std::ranges::find(plain, s) != plain.end(); });
  return !shares(own, stems_of(last));
}

}  // namespace en::core
