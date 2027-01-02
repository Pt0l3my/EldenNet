#include "en/core/name_asked.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

#include "en/core/knowledge.hpp"
#include "en/core/spelling.hpp"

namespace en::core {
namespace {

using Words = std::vector<std::string>;

template <std::size_t N>
bool in(const std::array<std::string_view, N>& list, std::string_view w) {
  return std::find(list.begin(), list.end(), w) != list.end();
}

// What leads to a name. A word is one of the parts between `|` ("ever_heard" is two); the longest lead that fits a
// piece's beginning counts, once the courtesies are off. `lower`: a name may follow in small letters, and hardly
// anything else ("what is ..." asks as often for a thing or an idea).
struct Lead {
  std::string_view words;
  bool lower = false;
};
constexpr auto kLeads = std::to_array<Lead>({
    {"who is|was", true}, {"whos", true}, {"who are|were"}, {"where is|was", true}, {"wheres", true},
    {"where lies|stands|are|were"}, {"where can|do|could|might|would|may i|we|one find|meet|see"},
    {"how do|can|could|would|may i|we|one get|go|travel to"}, {"how do|can|could|would|may i|we|one reach|find"},
    {"how far is"}, {"which|what way is"}, {"which|what way to"}, {"what is|was the way|road to"},
    {"whats the way to"}, {"what is|was"}, {"whats"}, {"what are|were"},
    {"do|did you know", true}, {"do you know of|about", true}, {"do you know who|where is", true},
    {"what do|did you know of|about"}, {"you know of|about"}, {"have you met|ever_met", true},
    {"have you seen|ever_seen"}, {"have you heard|ever_heard of", true}, {"have you heard|ever_heard about"},
    {"did|do you ever hear of"}, {"did|do you ever meet|see"}, {"did you see|meet"}, {"ever heard|hear of", true},
    {"heard of", true}, {"tell|speak me|us of|about"}, {"tell|speak of|about"}, {"what|how about"},
    {"can|could|will|would you tell me of|about"}, {"what can you tell me of|about"},
    {"can|could|will|would you tell me who|where|what is"}, {"i am looking|searching for"},
    {"im looking|searching for"}, {"i seek"}, {"what happened at|in|to", true},
    {"have you been|ever_been to", true}, {"who rules|ruled|owns|built|founded", true},
    {"do|did you know anything|something of|about", true}, {"do|did you know the way|road to", true},
    {"know|heard|hear anything|something|much of|about|on", true}, {"know of|about"}, {"what do you know on"},
    {"know|you_know|do_you_know where|who"}, {"seen or heard of", true}, {"tell me more of|about"},
});

// A line that begins so asks, with a question mark or without one. What follows such a beginning is no lead, so that
// only a name with its capital is looked for.
constexpr auto kOpens = std::to_array<std::string_view>({
    "who", "what", "where", "which", "whose", "why", "how", "whos", "whats", "wheres", "hows",
    "when did|was|were|is|does|will", "do you|they|we|i|people", "did|does|is|are|was|were|has", "have you|they|we",
    "can|could|will|would you|they|we|i", "any news|word|tales|rumours|idea|clue", "ever", "heard", "seen",
    "you know|heard|seen|met|ever", "know", "anyone|anybody|someone|somebody ever|know|knows|heard|seen",
    "got any|anything",
});

// What points back at a name just told of: "I found a note signed by one Fosco. Who is he?"
constexpr auto kPoints = std::to_array<std::string_view>(
    {"he", "her", "him", "it", "its", "she", "that", "them", "there", "they", "this"});

constexpr auto kCourtesy = std::to_array<std::string_view>(
    {"ah", "and", "but", "friend", "good", "greetings", "hello", "hey", "hi", "listen", "look", "now", "oh", "ok",
     "okay", "please", "say", "sir", "so", "then", "well", "yes"});

// What may stand within a name, and is none of its telling words.
constexpr auto kJoins = std::to_array<std::string_view>({"of", "the", "and", "de", "la", "von"});

// What ends a name: a word of the sentence that goes on after it.
constexpr auto kAfter = std::to_array<std::string_view>(
    {"a", "about", "after", "again", "all", "am", "an", "any", "are", "around", "as", "at", "back", "because", "been",
     "before", "but", "by", "can", "could", "did", "do", "does", "for", "from", "had", "has", "have", "he", "her",
     "here", "him", "his", "how", "i", "if", "in", "into", "is", "it", "its", "like", "me", "my", "near", "no", "not",
     "now", "on", "or", "our", "out", "please", "she", "so", "some", "still", "than", "that", "their", "them", "then",
     "there", "these", "they", "this", "those", "to", "today", "too", "up", "us", "was", "we", "were", "what", "when",
     "where", "which", "who", "whom", "whose", "why", "will", "with", "without", "would", "yet", "you", "your"});

// How an everyday word ends that no list of ours holds ("the easiest way", "the drawbridges", "somebody trustworthy").
constexpr auto kOrdinary = std::to_array<std::string_view>(
    {"able", "age", "al", "ance", "ant", "ed", "ence", "ent", "er", "ers", "est", "ful", "ible", "ic", "ies", "ing",
     "ings", "ish", "ism", "ist", "ive", "less", "man", "men", "ments", "ness", "ous", "ship", "sion", "some", "tion",
     "tions", "ture", "y"});

// Before a capital: somebody gives a name, and asks for none.
constexpr auto kGiven = std::to_array<std::string_view>({"am", "as", "im", "me", "myself"});

// Whose something is: the asker's own is no news to be asked for.
constexpr auto kOwn = std::to_array<std::string_view>({"my", "our", "mine"});

// What a place told by where it stands may be, and how the telling goes on.
constexpr auto kPlaces = std::to_array<std::string_view>(
    {"castle", "cathedral", "chapel", "church", "city", "fort", "fortress", "graveyard", "house", "hut", "inn", "manor",
     "mill", "mine", "monastery", "palace", "prison", "ruin", "ruins", "shack", "temple", "tomb", "tower", "town",
     "village", "windmill"});
constexpr auto kStands = std::to_array<std::string_view>(
    {"above", "across", "amid", "among", "at", "atop", "behind", "below", "beneath", "beside", "beyond", "by", "in",
     "near", "on", "over", "past", "under", "within"});
// Said of what both of them see; "there" but for "is there a ...".
constexpr auto kInSight = std::to_array<std::string_view>(
    {"distance", "here", "horizon", "that", "there", "these", "this", "those", "yonder"});
constexpr auto kIsThere = std::to_array<std::string_view>({"are", "is", "was", "were"});
// What was told to the one who speaks: "I hear there is a village in the snow" wants an answer as a question does
// (Lore's B250).
constexpr auto kHearsay = std::to_array<std::string_view>(
    {"hear", "heard", "rumour", "rumours", "said", "say", "says", "tale", "tales", "told"});
// What a place may be besides, before its own word: "the ruined city in the clouds" (B250).
constexpr auto kLooks = std::to_array<std::string_view>(
    {"abandoned", "ancient", "big", "black", "broken", "burning", "burnt", "dark", "drowned", "empty", "fallen",
     "floating", "forgotten", "golden", "great", "grey", "haunted", "hidden", "high", "huge", "large", "little",
     "lonely", "old", "red", "ruined", "small", "stone", "strange", "sunken", "tall", "white", "wooden"});
// Somebody or something that a talk points at, and no name by itself: with a word for how it looks, the two are none
// either, capitals or not ("the Old Man", "the Big Guy").
constexpr auto kPlain = std::to_array<std::string_view>(
    {"beast", "boss", "boy", "bridge", "door", "fellow", "folk", "gate", "girl", "guy", "hill", "horse", "king",
     "knight", "knights", "lady", "lake", "land", "light", "lord", "man", "men", "merchant", "monster", "monsters",
     "mountain", "one", "people", "place", "queen", "river", "road", "rock", "sea", "soldier", "soldiers", "statue",
     "thing", "things", "tree", "trees", "wall", "woman", "women", "woods"});
// What may stand before the word that a place stands by ("the village on the red mountain").
constexpr auto kSuch = std::to_array<std::string_view>(
    {"big", "black", "blue", "burning", "burnt", "cold", "dark", "dead", "deep", "east", "eastern", "far", "frozen",
     "golden", "great", "green", "grey", "high", "little", "long", "lost", "misty", "north", "northern", "old",
     "poison", "poisoned", "red", "rotten", "rotting", "small", "south", "southern", "steep", "sunken", "tall", "west",
     "western", "white", "wide"});

struct Token {
  std::string raw;   // as it was typed
  std::string word;  // as topic_words gives it; empty where that is none, or more than one
  bool capital = false;
};
struct Piece {
  std::vector<Token> tokens;
  bool asks = false;     // it ends with a question mark
  bool goes_on = false;  // it follows a comma
  bool tells = false;    // ... and tells of the name before it
  bool meant = false;    // a question after it points back, or it is a name by itself that a question follows
};

bool letter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || static_cast<unsigned char>(c) >= 0x80;
}

// The line's words, a capital marked, parted where a sentence or a part of one ends.
std::vector<Piece> pieces_of(std::string_view line) {
  std::string text(line);
  for (std::size_t at = text.find("\xE2\x80\x99"); at != std::string::npos; at = text.find("\xE2\x80\x99", at)) {
    text.replace(at, 3, "'");
  }
  std::vector<Piece> out(1);
  for (std::size_t i = 0; i < text.size();) {
    if (!letter(text[i])) {
      const bool within = text[i] == ' ' || text[i] == '-' || text[i] == '\'' || text[i] == '"';
      if (!within && !out.back().tokens.empty()) {
        out.back().asks = text[i] == '?';
        out.emplace_back();
        out.back().goes_on = text[i] == ',';
      }
      ++i;
      continue;
    }
    std::size_t end = i;
    while (end < text.size() &&
           (letter(text[end]) || (text[end] == '\'' && end + 1 < text.size() && letter(text[end + 1])))) {
      ++end;
    }
    Token t;
    t.raw = text.substr(i, end - i);
    if (Words words = topic_words(t.raw); words.size() == 1) t.word = std::move(words.front());
    t.capital = text[i] >= 'A' && text[i] <= 'Z';
    // "Where's Cindermoor?" topic_words takes the ending for an owner's and gives "where" alone.
    const bool is = t.raw.ends_with("'s") && (t.word == "what" || t.word == "where" || t.word == "who");
    if (t.word == "u") t.word = "you";
    out.back().tokens.push_back(std::move(t));
    if (is) out.back().tokens.push_back({"is", "is", false});
    i = end;
  }
  if (out.back().tokens.empty()) out.pop_back();
  return out;
}

// How many of a piece's words, from `at` on, the lead takes; 0 where it doesn't fit.
std::size_t taken(std::string_view lead, const std::vector<Token>& piece, std::size_t at) {
  const std::size_t from = at;
  const auto fits = [&](std::string_view part) {
    std::size_t k = at;
    while (!part.empty()) {
      const std::size_t cut = std::min(part.find('_'), part.size());
      if (k >= piece.size() || piece[k].word != part.substr(0, cut)) return std::size_t{0};
      ++k;
      part.remove_prefix(std::min(cut + 1, part.size()));
    }
    return k - at;
  };
  while (!lead.empty()) {
    const std::size_t end = std::min(lead.find(' '), lead.size());
    std::string_view one = lead.substr(0, end);
    std::size_t n = 0;
    while (!one.empty() && n == 0) {
      const std::size_t cut = std::min(one.find('|'), one.size());
      n = fits(one.substr(0, cut));
      one.remove_prefix(std::min(cut + 1, one.size()));
    }
    if (n == 0) return 0;
    at += n;
    lead.remove_prefix(std::min(end + 1, lead.size()));
  }
  return at - from;
}

struct Found {
  std::string name;
  Words fresh;  // its words that are new
};

class Finder {
 public:
  // `titles`: a name made of everyday words alone counts too, by its capitals ("the Glass Orchard").
  Finder(const WordsHeld& held, std::span<const std::string> leave, bool titles = false)
      : held_(held), leave_(leave), titles_(titles) {}

  // The place a question tells by where it stands, and its two telling words: what it is, and what it stands by.
  static std::optional<Found> place_in(std::string_view line) {
    const std::vector<Piece> pieces = pieces_of(line);
    for (auto p = pieces.rbegin(); p != pieces.rend(); ++p) {
      const std::vector<Token>& t = p->tokens;
      // "Who lives in the castle in the marsh, and is he kind?"
      bool asks = p->asks || lead_of(t).first > 0;
      for (auto next = p; !asks && next != pieces.rbegin() && (next - 1)->goes_on; --next) asks = (next - 1)->asks;
      const auto own = [](const Token& w) { return w.word == "my" || w.word == "our"; };
      if (std::any_of(t.begin(), t.end(), own)) continue;
      for (std::size_t k = 1; k + 3 < t.size() + 1; ++k) {
        if (!in(kPlaces, t[k].word) || !in(kStands, t[k + 1].word)) continue;
        const std::size_t from = k > 1 && in(kLooks, t[k - 1].word) ? k - 2 : k - 1;
        if (!article(t[from].word) || (!asks && !hearsay(t, from))) continue;
        std::size_t end = k + 2;
        if (end < t.size() && article(t[end].word)) ++end;
        if (end < t.size() && in(kSuch, t[end].word)) ++end;
        if (end >= t.size() || t[end].word.empty() || in(kAfter, t[end].word)) continue;
        ++end;
        // "the tower on the hill over there"
        for (std::size_t n = 0; n < t.size(); ++n) {
          if (in(kInSight, t[n].word) && !says_it_is(t, n)) return std::nullopt;
        }
        Found out;
        out.name = t[from].word;
        for (std::size_t n = from + 1; n < end; ++n) out.name += " " + t[n].raw;
        out.fresh = {t[k].word, t[end - 1].word};
        if (out.name.size() > kNameAskedMax) return std::nullopt;
        return out;
      }
    }
    return std::nullopt;
  }

  std::optional<Found> in_line(std::string_view line) const {
    std::vector<Piece> pieces = pieces_of(line);
    // All in capitals, a capital says nothing.
    if (std::none_of(line.begin(), line.end(), [](char c) { return c >= 'a' && c <= 'z'; })) {
      for (Piece& p : pieces) {
        for (Token& t : p.tokens) t.capital = false;
      }
    }
    // "Rykard, Lord of Blasphemy": what a name is followed by tells of the one it names, and is no second one.
    for (std::size_t k = 1; k < pieces.size(); ++k) {
      const std::vector<Token>& more = pieces[k].tokens;
      if (!pieces[k].goes_on || more.empty() || lead_of(more).first > 0) continue;
      if (!more.front().capital && more.front().word != "the") continue;
      const std::vector<Token>& one = pieces[k - 1].tokens;
      pieces[k].tells = pieces[k - 1].tells || (one.back().capital && held_.near_name(one.back().word));
    }
    // "The hermit spoke of Perpetua Glint. Who is she?", "Iskander Vell, hero or liar?"; but "Hobart, do you sell
    // arrows?" calls whoever is asked by a name.
    for (std::size_t k = 1; k < pieces.size(); ++k) {
      const std::vector<Token>& t = pieces[k].tokens;
      if (!pieces[k].asks && lead_of(t).first == 0 && !opens(t)) continue;
      const std::vector<Token>& one = pieces[k - 1].tokens;
      const bool points = std::any_of(t.begin(), t.end(), [](const Token& w) { return in(kPoints, w.word); });
      const bool you =
          std::any_of(t.begin(), t.end(), [](const Token& w) { return w.word == "you" || w.word == "your"; });
      const bool alone =
          std::all_of(one.begin(), one.end(), [](const Token& w) { return w.capital || in(kJoins, w.word); });
      pieces[k - 1].meant = points || (alone && !you);
    }
    for (auto p = pieces.rbegin(); p != pieces.rend(); ++p) {
      if (p->tells) continue;
      if (auto found = in_piece(*p)) return found;
    }
    return std::nullopt;
  }

 private:
  static bool article(const std::string& w) { return w == "the" || w == "a" || w == "an"; }

  // Whether "there" only says that a thing is ("is there a ...", "there's a ..."), or "that" comes before such a one
  // ("I heard that there is a ...").
  static bool says_it_is(const std::vector<Token>& t, std::size_t at) {
    const std::string next = at + 1 < t.size() ? t[at + 1].word : std::string();
    if (t[at].word == "that") return next == "there" && says_it_is(t, at + 1);
    return t[at].word == "there" && ((at > 0 && in(kIsThere, t[at - 1].word)) || in(kIsThere, next) || article(next));
  }

  // Whether the place at `at` is told of by hearsay: "I heard there was a town in the snow", "they say there's a castle
  // in the marsh", and not "I heard there was a fight in the town by the sea".
  static bool hearsay(const std::vector<Token>& t, std::size_t at) {
    std::size_t there = at;
    if (there > 1 && in(kIsThere, t[there - 1].word)) --there;
    if (there == 0 || t[there - 1].word != "there") return false;
    const auto end = t.begin() + static_cast<std::ptrdiff_t>(there);
    return std::any_of(t.begin(), end, [](const Token& w) { return in(kHearsay, w.word); });
  }

  bool left_out(const std::string& w) const { return std::find(leave_.begin(), leave_.end(), w) != leave_.end(); }

  // `w` alone: the content has no such word, nor a name that it may be meant for.
  bool is_new(const std::string& w) const {
    return w.size() >= 4 && !held_.holds(w) && !held_.near_name(w) && !left_out(w);
  }

  // What asks at a piece's beginning, and where the name would stand after it; {0, nullptr} where nothing does.
  static std::pair<std::size_t, const Lead*> lead_of(const std::vector<Token>& t) {
    std::size_t from = 0;
    while (from < t.size() && in(kCourtesy, t[from].word)) ++from;
    std::size_t most = 0;
    const Lead* by = nullptr;
    for (const Lead& l : kLeads) {
      if (const std::size_t n = taken(l.words, t, from); n > most) {
        most = n;
        by = &l;
      }
    }
    return {by != nullptr ? from + most : 0, by};
  }

  static bool opens(const std::vector<Token>& t) {
    std::size_t from = 0;
    while (from < t.size() && in(kCourtesy, t[from].word)) ++from;
    return std::any_of(kOpens.begin(), kOpens.end(), [&](std::string_view o) { return taken(o, t, from) > 0; });
  }

  // "Who is the Ashen Widow": everyday words, each with its capital, and nothing else in the line has one.
  bool title(const std::vector<Token>& t, std::size_t at, std::size_t end, const Words& words) const {
    if (!titles_ || end != t.size()) return false;
    for (std::size_t k = 1; k < at; ++k) {
      if (t[k].capital && t[k].word != "i") return false;
    }
    if (std::any_of(words.begin(), words.end(), [&](const std::string& w) { return left_out(w); })) return false;
    return !std::all_of(words.begin(), words.end(), [](const std::string& w) {
      return in(kPlain, w) || in(kPlaces, w) || in(kLooks, w) || in(kSuch, w);
    });
  }

  std::optional<Found> in_piece(const Piece& piece) const {
    const std::vector<Token>& t = piece.tokens;
    const auto [after, by] = lead_of(t);
    if (by != nullptr) {
      if (auto found = name_at(t, after, by)) return found;
    }
    // A capital within the question. In a line whose other words are mostly unknown it says nothing: it is in another
    // language.
    if (piece.meant) {
      std::size_t n = 0;
      while (n < t.size() && (t[n].capital || in(kJoins, t[n].word))) ++n;
      if (n == t.size()) return name_at(t, 0, nullptr);
    }
    if (!piece.asks && by == nullptr && !piece.meant && !opens(t)) return std::nullopt;
    const auto others = std::count_if(t.begin(), t.end(), [](const Token& w) { return !w.capital; });
    const auto held = std::count_if(t.begin(), t.end(), [&](const Token& w) {
      return !w.capital && (w.word.size() < 4 ? in(kAfter, w.word) || in(kJoins, w.word) : held_.holds(w.word));
    });
    if (others == 0 || held * 2 < others) return std::nullopt;
    for (std::size_t k = 1; k < t.size(); ++k) {
      if (!t[k].capital || t[k].word == "i" || in(kGiven, t[k - 1].word)) continue;
      if (piece.meant && !piece.asks && t[k - 1].word == "with") continue;  // "I travel with Osric. Can he rest here?"
      const bool the = t[k - 1].word == "the" && k >= 2;
      if (auto found = name_at(t, the ? k - 1 : k, nullptr)) return found;
      while (k + 1 < t.size() && t[k + 1].capital) ++k;  // the rest of a name that was none
    }
    return std::nullopt;
  }

  // The name that begins at `at`; `lead` where one of the leads brought it, or a capital did.
  std::optional<Found> name_at(const std::vector<Token>& t, std::size_t at, const Lead* lead) const {
    std::string article;
    if (at < t.size() && (t[at].word == "the" || t[at].word == "a" || t[at].word == "an")) article = t[at++].word;
    // "a woman called Aldith": the name alone.
    for (std::size_t k = at; k + 1 < t.size() && k < at + 4; ++k) {
      if (t[k].word == "called" || t[k].word == "named") {
        at = k + 1;
        article.clear();
        break;
      }
    }
    if (std::any_of(t.begin(), t.begin() + static_cast<std::ptrdiff_t>(std::min(at, t.size())),
                    [](const Token& w) { return in(kOwn, w.word); })) {
      return std::nullopt;
    }
    std::size_t end = at;
    bool capital = false;
    while (end < t.size() && !t[end].word.empty() && !in(kAfter, t[end].word)) capital |= t[end++].capital;
    if (capital) {  // what follows the last capital is the sentence's ("Captain Merrow alive")
      while (end > at && !t[end - 1].capital) --end;
    }
    while (end > at && in(kJoins, t[end - 1].word)) --end;
    const std::span<const Token> name(t.data() + at, end - at);
    Found out;
    Words words;
    bool all = true;  // each telling word has its capital
    for (const Token& w : name) {
      if (in(kJoins, w.word)) continue;
      all = all && w.capital;
      words.push_back(w.word);
    }
    if (words.empty() || words.size() > 4) return std::nullopt;
    const std::size_t telling = words.size();
    if (all && telling >= 2) {
      // "the Gallows Mill": by its capitals one name, so it is held against the names as a whole. A name in it that is
      // held ("Castle Stormvail", "Old Roderika") makes it one the speaker may well know.
      // Beside a word that is surely new ("Ulric Vane"), one that is two letters off a name is no slip of it.
      const bool sure = std::any_of(words.begin(), words.end(), [&](const std::string& w) { return is_new(w); });
      if (held_.near_whole(words) ||
          std::any_of(words.begin(), words.end(), [&](const std::string& w) { return held_.near_proper(w, sure); })) {
        return std::nullopt;
      }
      std::copy_if(words.begin(), words.end(), std::back_inserter(out.fresh),
                   [&](const std::string& w) { return w.size() >= 4 && !held_.holds(w) && !left_out(w); });
      if (out.fresh.empty() && title(t, at, end, words)) out.fresh = words;
    } else {
      std::copy_if(words.begin(), words.end(), std::back_inserter(out.fresh),
                   [&](const std::string& w) { return is_new(w); });
    }
    if (out.fresh.empty()) return std::nullopt;
    if (!capital) {
      if (lead == nullptr || !lead->lower || end != t.size()) return std::nullopt;
      if (!is_new(name.front().word) && (telling < 2 || !is_new(name.back().word))) return std::nullopt;
      // "the gallows mill", and not "the blacksmith" or "a rebirth".
      if (article == "a" || article == "an" || (!article.empty() && telling < 2)) return std::nullopt;
      // An everyday word that stands nowhere looks as new as a name, and so does one with a slip in it.
      const auto ordinary = [](const std::string& w) {
        return std::any_of(kOrdinary.begin(), kOrdinary.end(), [&w](std::string_view end) { return w.ends_with(end); });
      };
      if (std::all_of(out.fresh.begin(), out.fresh.end(), ordinary) ||
          std::any_of(out.fresh.begin(), out.fresh.end(), [&](const std::string& w) { return held_.near_word(w); })) {
        return std::nullopt;
      }
    }
    out.name = article;
    for (const Token& w : name) out.name += (out.name.empty() ? "" : " ") + w.raw;
    if (out.name.ends_with("'s")) out.name.resize(out.name.size() - 2);  // "Marrowdale's gate"
    if (out.name.size() > kNameAskedMax) return std::nullopt;
    return out;
  }

  const WordsHeld& held_;
  std::span<const std::string> leave_;
  bool titles_ = false;
};

constexpr std::size_t kLong = 7;  // letters

// Two letters off at the most, one where neither is longer than four.
bool slip_of(std::string_view typed, std::string_view name) {
  return letters_off(typed, name, std::max(name.size(), typed.size()) > 4 ? 2 : 1);
}

// The same for one word of a name of several, or for such a name written as one, where two letters are soon found.
bool slip_within(std::string_view typed, std::string_view name) {
  return letters_off(typed, name, std::min(name.size(), typed.size()) >= kLong ? 2 : 1);
}

bool has(const Words& words, const std::string& w) { return std::find(words.begin(), words.end(), w) != words.end(); }

// A word without a plural's ending, where enough of it is left; the word itself first.
std::array<std::string_view, 3> endings(std::string_view w) {
  std::array<std::string_view, 3> out = {w, w, w};
  if (w.size() > 3 && w.back() == 's') out[1] = w.substr(0, w.size() - 1);
  if (w.size() > 4 && w.ends_with("es")) out[2] = w.substr(0, w.size() - 2);
  return out;
}

void sort_once(Words& words) {
  std::sort(words.begin(), words.end());
  words.erase(std::unique(words.begin(), words.end()), words.end());
}

}  // namespace

void WordsHeld::add_text(std::string_view text) {
  bool begins = true;  // a sentence: its first word has a capital, name or not
  Words whole;         // the name of several words that is being read
  const auto close = [&] {
    if (whole.size() >= 2) wholes_.push_back(whole);
    whole.clear();
  };
  for (std::size_t i = 0; i < text.size();) {
    if (!letter(text[i])) {
      if (text[i] != ' ' && text[i] != '\'' && text[i] != '-') {
        begins = begins || text[i] != ',';
        close();
      }
      ++i;
      continue;
    }
    std::size_t end = i;
    while (end < text.size() &&
           (letter(text[end]) || (text[end] == '\'' && end + 1 < text.size() && letter(text[end + 1])))) {
      ++end;
    }
    const bool capital = text[i] >= 'A' && text[i] <= 'Z';
    for (std::string& w : topic_words(text.substr(i, end - i))) {
      std::string bare = plain_letters(w);
      const bool join = in(kJoins, w) || w == "a" || w == "an";
      if (capital && !join) whole.push_back(bare);
      if (!capital && !join) close();
      if (!capital) small_.push_back(bare);
      if (capital && !begins) names_.push_back(std::move(bare));
      words_.push_back(std::move(w));
    }
    begins = false;
    i = end;
  }
  close();
}

void WordsHeld::add_name(std::string_view name) {
  const bool capital = std::any_of(name.begin(), name.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
  Words whole;
  for (std::string& w : topic_words(name)) {
    std::string bare = plain_letters(w);
    if (!in(kJoins, w)) whole.push_back(bare);
    if (capital) names_.push_back(std::move(bare));
    words_.push_back(std::move(w));
  }
  if (whole.size() >= 2) wholes_.push_back(std::move(whole));
}

void WordsHeld::add_listed(std::string_view word) { listed_.push_back(plain_letters(word)); }

void WordsHeld::settle() {
  sort_once(words_);
  sort_once(names_);
  sort_once(small_);
  sort_once(listed_);
  std::erase_if(listed_, [&](const std::string& w) { return std::binary_search(small_.begin(), small_.end(), w); });
  std::set_difference(names_.begin(), names_.end(), small_.begin(), small_.end(), std::back_inserter(proper_));
  small_ = {};
  std::sort(wholes_.begin(), wholes_.end());
  wholes_.erase(std::unique(wholes_.begin(), wholes_.end()), wholes_.end());
  for (const Words& n : wholes_) {
    std::string& one = joined_.emplace_back();
    for (const std::string& w : n) one += w;
  }
  sort_once(joined_);
}

bool WordsHeld::holds(std::string_view word) const {
  const auto forms = endings(word);
  return std::any_of(forms.begin(), forms.end(),
                     [&](std::string_view f) { return std::binary_search(words_.begin(), words_.end(), f); });
}

bool WordsHeld::near_name(std::string_view word) const {
  const std::string typed = plain_letters(word);
  const auto off = [&typed](const std::string& n) { return n.size() >= 4 && slip_of(typed, n); };
  // A long word that the texts write small may be one too, for whoever types it ("demigod", "gargoyle").
  const auto as_one = [&typed](const std::string& n) { return n.size() >= kLong && slip_within(typed, n); };
  return std::any_of(names_.begin(), names_.end(), off) || std::any_of(joined_.begin(), joined_.end(), as_one) ||
         (typed.size() >= kLong && std::any_of(words_.begin(), words_.end(), [&](const std::string& w) {
            return w.size() >= kLong && off(w);
          }));
}

bool WordsHeld::listed(std::string_view word) const {
  return std::binary_search(listed_.begin(), listed_.end(), plain_letters(word));
}

bool WordsHeld::near_proper(std::string_view word, bool closely) const {
  const auto forms = endings(word);
  const bool known = holds(word);  // "castle" is no slip of anybody's name
  return std::any_of(forms.begin(), forms.end(), [&](std::string_view f) {
    const std::string typed = plain_letters(f);
    return std::any_of(proper_.begin(), proper_.end(), [&](const std::string& n) {
      return typed == n ||
             (!known && n.size() >= 4 && (closely ? letters_off(typed, n, 1) : slip_of(typed, n)));
    });
  });
}

bool WordsHeld::near_whole(std::span<const std::string> words) const {
  Words typed;
  std::string run;
  for (const std::string& w : words) {
    typed.push_back(plain_letters(endings(w)[1]));  // "Sites of Grace"
    run += plain_letters(w);
  }
  const auto is_run = [&run](const std::string& n) { return slip_of(run, n); };
  if (std::any_of(names_.begin(), names_.end(), is_run) ||
      std::any_of(joined_.begin(), joined_.end(), is_run)) {
    return true;
  }
  // Its words in another order ("Castle Stormveil"), or some of a longer name's.
  return std::any_of(wholes_.begin(), wholes_.end(), [&typed](const Words& n) {
    return std::all_of(typed.begin(), typed.end(), [&n](const std::string& w) {
      return std::any_of(n.begin(), n.end(), [&w](const std::string& m) {
        return w == m || endings(m)[1] == w || (m.size() >= 4 && slip_within(w, m));
      });
    });
  });
}

bool WordsHeld::near_word(std::string_view word) const {
  const std::string typed = plain_letters(word);
  return std::any_of(words_.begin(), words_.end(),
                     [&](const std::string& n) { return n.size() >= 5 && letters_off(typed, n, 1); });
}

std::optional<std::string> name_asked(std::string_view line, const WordsHeld& held, std::span<const std::string> leave,
                                      std::span<const SaidBefore> before) {
  const Finder finder(held, leave);
  auto found = finder.in_line(line);
  if (!found) return std::nullopt;
  // Told before, by whoever: somebody the speaker has heard of. A name that the Tarnished has only asked for is not,
  // nor is it by the answer that takes it up.
  Words asked, told;
  for (const SaidBefore& b : before) {
    if (b.tarnished) {
      if (const auto name = finder.in_line(b.text); name && !has(told, name->fresh.front())) {
        asked.insert(asked.end(), name->fresh.begin(), name->fresh.end());
      }
    }
    for (std::string& w : topic_words(b.text)) {
      if (!has(asked, w)) told.push_back(std::move(w));
    }
  }
  if (std::any_of(found->fresh.begin(), found->fresh.end(), [&](const std::string& w) { return has(told, w); })) {
    return std::nullopt;
  }
  return std::move(found->name);
}

std::optional<std::string> title_asked(std::string_view line, const WordsHeld& held, std::span<const std::string> leave,
                                       std::span<const SaidBefore> before) {
  const Finder finder(held, leave, true);
  auto found = finder.in_line(line);
  if (!found) return std::nullopt;
  // Told before, by whoever: the words of it in one line, for each of them by itself is an everyday one.
  for (const SaidBefore& b : before) {
    if (b.tarnished) {
      if (const auto asked = finder.in_line(b.text); asked && asked->fresh == found->fresh) break;
    }
    const Words words = topic_words(b.text);
    if (std::all_of(found->fresh.begin(), found->fresh.end(), [&](const std::string& w) { return has(words, w); })) {
      return std::nullopt;
    }
  }
  return std::move(found->name);
}

std::optional<std::string> place_asked(std::string_view line, std::span<const std::string> found,
                                       std::span<const std::string> own, std::span<const SaidBefore> before) {
  auto place = Finder::place_in(line);
  if (!place) return std::nullopt;
  const std::string& what = place->fresh.front();
  const std::string& by = place->fresh.back();
  // "castles" and "snows" too.
  const auto names = [](const Words& words, const std::string& w) {
    return std::any_of(words.begin(), words.end(), [&w](const std::string& m) {
      const auto forms = endings(m);
      return std::find(forms.begin(), forms.end(), w) != forms.end();
    });
  };
  for (const std::string& text : found) {
    if (const Words words = topic_words(text); names(words, what) || names(words, by)) return std::nullopt;
  }
  for (const std::string& text : own) {
    if (names(topic_words(text), what)) return std::nullopt;
  }
  // Told of before, by whoever. The answer that takes up a question tells nothing of it.
  for (const SaidBefore& b : before) {
    if (b.tarnished) {
      if (const auto asked = Finder::place_in(b.text); asked && asked->fresh == place->fresh) break;
    }
    if (const Words words = topic_words(b.text); names(words, what) && names(words, by)) return std::nullopt;
  }
  return std::move(place->name);
}

}  // namespace en::core
