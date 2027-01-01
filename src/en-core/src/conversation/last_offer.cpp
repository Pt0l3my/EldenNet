#include "en/core/last_offer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

#include "en/core/goods_asked.hpp"
#include "en/core/remind.hpp"      // stems_of
#include "en/core/said_again.hpp"  // wants_it_again

namespace en::core {

namespace {

using Words = std::vector<std::string>;

// The words of each sentence, small and without marks; "I've" is one word.
std::vector<Words> sentences_of(std::string_view text) {
  std::vector<Words> out(1);
  std::string word;
  const auto end = [&] {
    if (!word.empty()) out.back().push_back(std::move(word));
    word.clear();
  };
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (text.substr(i).starts_with("\xE2\x80\x99")) {  // the curly apostrophe
      i += 2;
    } else if (c >= 'A' && c <= 'Z') {
      word += static_cast<char>(c - 'A' + 'a');
    } else if (c >= 'a' && c <= 'z') {
      word += c;
    } else if (c != '\'') {
      end();
      if ((c == '.' || c == '!' || c == '?' || c == ';' || c == ':') && !out.back().empty()) out.emplace_back();
    }
  }
  end();
  if (out.back().empty()) out.pop_back();
  return out;
}

bool among(std::span<const std::string_view> list, std::string_view w) {
  return std::ranges::find(list, w) != list.end();
}

constexpr auto kDeeds = std::to_array<std::string_view>(
    {"bring", "fetch", "carry", "take", "get", "win", "find", "buy", "throw", "strike", "march", "help", "free", "lend",
     "give", "deal", "go", "look", "ask", "speak", "sell", "pay", "spare", "deliver", "send", "return", "rescue"});
// "Bring", "buy" and the like begin an errand; "go", "take" and "look" begin any advice.
constexpr auto kErrands = std::to_array<std::string_view>(
    {"bring", "fetch", "buy", "win", "march", "help", "lend", "deliver", "rescue", "return"});
constexpr auto kWares = std::to_array<std::string_view>(
    {"arrow", "arrows", "bolts", "torch", "torches", "lantern", "knife", "knives", "shield", "shields", "pots", "kit",
     "telescope", "rope", "boots", "armour", "mail", "sword", "swords", "dagger", "recipe", "cookbook", "wares", "goods",
     "stock", "buy", "buying", "sell", "sale", "sells", "price", "prices", "cheap", "bargain", "trade", "runes",
     "bundle"});

// One who is asked to do it.
bool somebody(std::string_view w) {
  return w == "you" || w == "somebody" || w == "someone" || w == "anyone" || w == "nobody" || w == "one";
}

// "Would you fetch it", "will somebody go": a word of asking, whom, and a deed within the next four words.
bool asks_a_deed(const Words& s) {
  static constexpr auto kAsking = std::to_array<std::string_view>(
      {"would", "will", "could", "can", "might", "may", "wont", "if", "should", "nobody", "somebody", "someone"});
  static constexpr auto kIf = std::to_array<std::string_view>({"youd", "youll", "youre", "youve"});
  const auto deed_after = [&](std::size_t i) {
    const auto from = s.begin() + static_cast<std::ptrdiff_t>(std::min(i, s.size()));
    const auto to = s.begin() + static_cast<std::ptrdiff_t>(std::min(i + 5, s.size()));
    return std::any_of(from, to, [](const std::string& w) { return among(kDeeds, w); });
  };
  for (std::size_t i = 0; i + 1 < s.size(); ++i) {
    const bool whom = somebody(s[i + 1]) || (s[i] == "if" && among(kIf, s[i + 1]));
    if (among(kAsking, s[i]) && whom && deed_after(i + 2)) return true;
    if (s[i] == "nobody" && s[i + 1] == "to" && deed_after(i + 2)) return true;
  }
  return !s.empty() && among(kErrands, s.front());
}

// "I need", "I want", "I am looking for", "I have need of".
bool tells_a_need(const Words& s) {
  static constexpr auto kNot = std::to_array<std::string_view>(
      {"to", "no", "not", "nothing", "only", "you", "never", "none", "little"});
  for (std::size_t i = 0; i + 2 < s.size(); ++i) {
    if (s[i] != "i" && s[i] != "im") continue;
    const std::string& verb = s[i + 1];
    if ((verb == "need" || verb == "want" || verb == "lack" || verb == "seek") && !among(kNot, s[i + 2])) return true;
    if ((verb == "looking" || verb == "searching" || verb == "asking") && s[i + 2] == "for") return true;
  }
  return false;
}

// "Shall I show you?", "If I had my needle".
bool offers_or_wishes(const Words& s) {
  for (std::size_t i = 0; i + 2 < s.size(); ++i) {
    if (s[i] == "shall" && s[i + 1] == "i" && s[i + 2] != "not") return true;
    if ((s[i] == "if" || s[i] == "had") && s[i + 1] == "i" && (s[i] == "had" || s[i + 2] == "had")) {
      return true;
    }
  }
  return false;
}

// A text's stems without those too general to tell what it is about, sorted, each once.
std::vector<std::string> telling(std::string_view text) {
  static const std::vector<std::string> kGeneral = [] {
    std::vector<std::string> w = stems_of(
        "stranger traveller passer someone somebody anyone whoever whatever whether kind kindly land road way ways after "
        "against alone ahead another again any back be become bear begin break bring buy capable carry clear clever come "
        "do enough every fair far fetch find follow folk friend get give given gone go good great hand hands hear heard "
        "heart himself herself hold keep last learn leave left lies life live lives long look lord make man mean mind "
        "morning name near nearer need new newcomer night other others own part piece place plain prove put quiet reach "
        "right run say see seen set sick since skin something somewhere stand take taken talk teach tell thing things "
        "think through time today treat true trust turn under us use visitor want weary well while whole will woman word "
        "work world worth worthy day people castle house manor church village lake capital little much many more still");
    std::ranges::sort(w);
    return w;
  }();
  std::vector<std::string> w = stems_of(text);
  std::erase_if(w, [](const std::string& x) { return std::ranges::binary_search(kGeneral, x); });
  std::ranges::sort(w);
  w.erase(std::ranges::unique(w).begin(), w.end());
  return w;
}

bool share(const std::vector<std::string>& a, const std::vector<std::string>& b) {
  return std::ranges::any_of(a, [&](const std::string& x) { return std::ranges::binary_search(b, x); });
}

// Whether a want is for somebody else to meet ("Have his fort won back", "Find a pupil"), and not one's own business
// ("Get on with the work").
bool asks_of_others(std::string_view want) {
  static constexpr auto kFirst = std::to_array<std::string_view>({"have", "sell", "teach", "pass", "a", "his", "her"});
  static constexpr auto kDone = std::to_array<std::string_view>({"given", "told", "set", "brought", "knocked", "handed"});
  static constexpr auto kWhom = std::to_array<std::string_view>(
      {"tarnished", "stranger", "someone", "somebody", "visitor", "traveller", "passer", "pupil", "folk", "newcomer"});
  for (const Words& s : sentences_of(want)) {
    if (among(kFirst, s.front()) || (s.size() > 1 && s[0] == "be" && among(kDone, s[1]))) return true;
    if (std::ranges::any_of(s, [](const std::string& w) { return among(kWhom, w); })) return true;
  }
  return false;
}

// What follows an "it" that stands for no word of the speaker's: "it gets cold", "is it all right", "it's quiet".
constexpr auto kAfterIt = std::to_array<std::string_view>(
    {"get", "gets", "rain", "rains", "raining", "snow", "cold", "quiet", "dark", "hot", "late", "early", "always", "ever",
     "all", "ok", "okay", "alright", "here", "out", "up", "in", "looks", "feels", "is", "was", "night", "day"});

// "It's quiet today."
bool of_the_day(const Words& s) { return s.size() > 1 && s[0] == "its" && among(kAfterIt, s[1]); }

// What a sentence points at with "it", "that" or "there", or nothing: "It's quiet today", "up there" and "that bird"
// point at no word of the speaker's.
bool points(const Words& s, bool first, bool question) {
  static constexpr auto kPeople = std::to_array<std::string_view>({"he", "hes", "him", "his", "she", "shes", "her",
                                                                   "they", "theyre", "them", "their"});
  static constexpr auto kThat = std::to_array<std::string_view>({"that", "thats", "this", "these", "those"});
  static constexpr auto kAfterThat = std::to_array<std::string_view>(
      {"is", "was", "s", "sounds", "seems", "would", "will", "could", "can", "does", "did", "means", "much", "so", "far",
       "true", "all", "one", "for", "to", "in", "from", "then", "or", "and", "now", "way"});
  static constexpr auto kPlace = std::to_array<std::string_view>({"up", "out", "down", "over", "in", "hello", "hi", "hey"});
  for (std::size_t i = 0; i < s.size(); ++i) {
    const std::string_view before = i > 0 ? std::string_view(s[i - 1]) : std::string_view();
    const std::string_view next = i + 1 < s.size() ? std::string_view(s[i + 1]) : std::string_view();
    if (first && among(kPeople, s[i])) return true;
    if (s[i] == "thats" || (among(kThat, s[i]) && (next.empty() || among(kAfterThat, next)))) return true;
    if (s[i] == "it" && !among(kAfterIt, next) && (question || i > 0)) return true;
    if (question && s[i] == "there" && i > 0 && !among(kPlace, before) && before != "is" && before != "are" &&
        before != "have") {
      return true;
    }
  }
  return false;
}

}  // namespace

Want want_of(std::span<const std::string> seeks, std::string_view road) {
  static const std::vector<std::string> kTrading = stems_of("sell selling trade trading deal price");
  const auto trades = [](const std::string& w) { return std::ranges::find(kTrading, w) != kTrading.end(); };
  Want out;
  for (const std::string& s : seeks) {
    const std::vector<std::string> words = telling(s);
    out.sells = out.sells || std::ranges::any_of(stems_of(s), trades);
    if (asks_of_others(s)) out.words.insert(out.words.end(), words.begin(), words.end());
  }
  out.sells = out.sells || std::ranges::any_of(stems_of(road), trades);
  std::ranges::sort(out.words);
  out.words.erase(std::ranges::unique(out.words).begin(), out.words.end());
  return out;
}

bool offers_or_asks(std::string_view reply, const Want& want) {
  for (const Words& s : sentences_of(reply)) {
    if (asks_a_deed(s) || tells_a_need(s) || offers_or_wishes(s)) return true;
    if (want.sells && std::ranges::any_of(s, [](const std::string& w) { return among(kWares, w); })) return true;
  }
  return share(telling(reply), want.words);
}

bool takes_it_up(std::string_view line, const Want& want) {
  static constexpr auto kSelf = std::to_array<std::string_view>({"i", "im", "ive", "id", "my", "mine"});
  static constexpr auto kGreets = std::to_array<std::string_view>({"hello", "hi", "hey", "good", "greetings", "nice"});
  static constexpr auto kAnswers = std::to_array<std::string_view>(
      {"yes", "no", "yeah", "aye", "nay", "sure", "ok", "okay", "fine", "maybe", "perhaps", "deal", "agreed", "gladly",
       "never", "alright", "ill", "wont", "later"});
  static constexpr auto kOfYou = std::to_array<std::array<std::string_view, 2>>(
      {{"you", "want"}, {"you", "need"}, {"help", "you"}, {"for", "you"}, {"you", "mean"}, {"you", "meant"},
       {"you", "say"}, {"you", "said"}, {"you", "told"}, {"told", "you"}, {"you", "ask"}, {"you", "asked"},
       {"you", "sure"}, {"i", "will"}, {"i", "would"}});
  // "So how do I get in?", "What should I do?"
  static constexpr auto kWhatToDo = std::to_array<std::string_view>({"do", "should", "must", "could", "would"});
  static constexpr auto kTag = std::to_array<std::string_view>(
      {"does", "doesnt", "is", "isnt", "was", "wasnt", "has", "hasnt", "will", "wont", "do", "dont", "are", "arent"});
  if (wants_it_again(line) || goods_asked(line) != GoodsAsked::None || share(telling(line), want.words)) return true;
  bool first = true;
  for (std::size_t from = 0; from < line.size();) {
    const std::size_t to = std::min(line.find_first_of(".?!", from), line.size());
    const bool question = to < line.size() && line[to] == '?';
    for (Words& s : sentences_of(line.substr(from, to - from))) {
      // "The fog never lifts here, does it?" asks nothing of what was said.
      if (question && s.size() > 4 && among(kTag, s[s.size() - 2])) s.resize(s.size() - 2);
      const bool greets = among(kGreets, s.front());
      if (first && s.size() <= 3 && !among(kSelf, s.front()) && !greets && !of_the_day(s)) return true;
      if (first && among(kAnswers, s.front())) return true;
      if (points(s, first, question)) return true;
      for (std::size_t i = 0; i + 1 < s.size(); ++i) {
        if (std::ranges::any_of(kOfYou, [&](const auto& two) { return s[i] == two[0] && s[i + 1] == two[1]; })) return true;
        if (question && s[i + 1] == "i" && among(kWhatToDo, s[i])) return true;
      }
      first = first && greets;
    }
    from = to + 1;
  }
  return false;
}

bool offer_left_lying(std::span<const Turn> history, std::span<const std::string> newest, const Want& want) {
  if (newest.empty() || history.empty() || history.back().who != Turn::Who::Persona) return false;
  const std::string& reply = history.back().text;
  if (!offers_or_asks(reply, want)) return false;
  // A line that takes a word of the reply's own ("Are the boots any good?") stays with it too.
  const std::vector<std::string> said = telling(reply);
  return std::ranges::none_of(
      newest, [&](const std::string& line) { return takes_it_up(line, want) || share(telling(line), said); });
}

}  // namespace en::core
