#include "en/core/goods_asked.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace en::core {

namespace {

using Words = std::vector<std::string_view>;

// A sign is looked for anywhere in a sentence of the line. Its places are parted by spaces: `|` parts what may stand in
// one, `_` joins words that go together, `<name>` is one of the lists below, `*` lets up to four words stand between,
// `^` is the sentence's beginning (its lead-ins taken off) and `$` its end.
constexpr auto kGoods = std::to_array<std::string_view>(
    {"goods", "wares", "ware", "merchandise", "stock", "stocks", "inventory", "selection", "shop", "store", "stall"});
// What people come to buy, by its kind: no name of the game's.
constexpr auto kThings = std::to_array<std::string_view>(
    {"arrow",   "arrows",  "bolt",     "bolts",     "ammo",       "ammunition", "potion",      "potions",     "torch",
     "torches", "lantern", "armour",   "armor",     "weapon",     "weapons",    "sword",       "swords",      "shield",
     "shields", "bow",     "bows",     "supplies",  "provisions", "gear",       "equipment",   "materials",   "bombs",
     "herbs",   "remedy",  "remedies", "cookbook",  "cookbooks",  "map",        "maps",        "key",         "keys",
     "spell",   "spells",  "sorcery",  "sorceries", "talisman",   "talismans",  "incantation", "incantations"});
constexpr auto kLessons = std::to_array<std::string_view>(
    {"sorcery", "sorceries", "incantation", "incantations", "spell", "spells", "magic", "prayer", "prayers", "skill",
     "skills", "art", "arts", "craft", "technique", "techniques", "miracle", "miracles"});

constexpr auto kLists = std::to_array<std::pair<std::string_view, std::span<const std::string_view>>>(
    {{"<goods>", kGoods}, {"<things>", kThings}, {"<lessons>", kLessons}});

// Taken off a sentence's front.
constexpr auto kLeadIns = std::to_array<std::string_view>(
    {"alright",  "also",  "and",  "but",    "friend", "hello", "hey",    "hi",    "listen",
     "merchant", "no",    "now",  "oh",     "ok",     "okay",  "please", "right", "sir",
     "so",       "sorry", "then", "trader", "well",   "yes",   "yeah",   "anyway"});

// With one of these before it, or in it, a sign is no wish for goods: the sentence refuses, or tells of what was.
constexpr auto kRefuses = std::to_array<std::string_view>(
    {"not",  "dont",   "never",  "nothing", "nobody", "wont", "cant", "cannot", "stop",  "without", "didnt",
     "isnt", "doesnt", "enough", "did",     "sold",   "used", "ever", "bought", "wasnt", "wouldnt", "shouldnt"});
// What is sold or traded only in a manner of speaking.
constexpr auto kSpeaking = std::to_array<std::string_view>(
    {"soul",  "souls",  "lies",   "lie",   "information", "secret",  "secrets",  "story",  "stories",
     "tale",  "tales",  "news",   "words", "blows",       "insults", "jokes",    "rumour", "rumours",
     "rumor", "rumors", "places", "life",  "lives",       "names",   "yourself", "out"});
// A question about the trade.
constexpr auto kAbout = std::to_array<std::string_view>(
    {"^ why|who|whom|whose|where|wheres|when|if|because|since|while|how_long|how_did|how_do|how_does|how_is|how_are|"
     "hows|how_many",
     "you|youd want|like|wish|care|need to buy|purchase", "buy|sell you", "buy|purchase * off_me|from_me",
     "you buy|purchase", "sell you|your"});

constexpr auto kAsksGoods = std::to_array<std::string_view>({
    // What have you got?
    "what|whats|anything|something|whatever|everything * you|your|youre|youve * sell|selling|sale|offer|offering|stock|"
    "trade|trading",
    "what|whats|which|anything|something|things|items * for_sale|on_offer|in_stock|to_sell",
    "what is|are your <goods>",
    "whats your <goods>",
    "what else do|have|can you|i have|got|sell|buy|offer",
    "what do you have|carry|keep $|for_me|for_us|today|in_stock|left",
    "what have you got $|for_me|for_us|today|left",
    "what you|youve got $|for_me|for_us|today",
    "what|anything|something * i|we can|could|may|might * buy|purchase",
    "what can|could|may|might i|we buy|purchase",
    // Let me see it.
    "show|open|display|lay_out|bring_out * <goods>",
    "show|let me|us * what|whatever|everything|anything * you|youve|youre * have|got|sell|selling|offer|offering|carry",
    "let me|us * see|view|check|inspect|browse|look|peek|peruse * <goods>",
    "can|could|may|might|shall i|we * see|view|check|inspect|browse|look|peek|peruse * <goods>",
    "want|like|love|care|need|wish|here|came|come|id|ill * see|view|check|inspect|browse|look|peek|peruse * <goods>",
    "^ see|browse|lets_see * <goods>",
    // I'll buy.
    "want|wish|like|love|need|came|come|here|looking|ready|hoping|care to buy|purchase|trade|shop|browse|barter|"
    "do_business|do_some_business",
    "can|could|may|might|shall i|we * buy|purchase|trade|shop|browse|barter|do_business|do_some_business",
    "let me|us buy|purchase|trade|browse|shop|barter|do_business|do_some_business",
    "lets trade|barter|shop|do_business|do_some_business|make_a_deal|make_a_trade",
    "im|i_am|were|we_are * buying|shopping|browsing",
    // Do you sell?
    "do|are|will|would|can|could|have you * sell|selling|for_sale|trade|trading|wares|goods|merchandise|in_stock",
    "^ you selling|sell|trading",
    "sell|trade me|us",
    // What does it cost?
    "how much for",
    "how much * cost|charge|price|want_for|asking|sell",
    "how much is|are your|this|that|these|those|it $",
    "what|whats * your price|prices",
    "what is|are|whats the price|prices",
    "what do|does|would|will * cost|charge",
    // Goods by their kind.
    "do|have you * any|some|a|an <things>",
    "got any|some|a|an <things>",
    "i|we|id * need|want|like|use|buy|after * <things>",
    "looking for * <things>",
    // A word is enough.
    "^ <goods>|trade|trading|buy|barter|browse|business $|please",
    "^ your|the <goods> $|please",
});

constexpr auto kAsksLessons = std::to_array<std::string_view>({
    "teach|train me|us $|<lessons>|something|anything|to|how|your|that|please|now",
    "teach|show me|us * a|an|some|any|your|the|new|more <lessons>",
    "you teach * any|anything|some|something|<lessons>",
    "what|anything|something * you * teach",
    "learn * <lessons>",
    "learn from you",
    "something|anything * learn",
    "learn something|anything",
    "what * i|we learn $|first|next|here|from",
    "can|could|will|would you * teach|train|instruct $|me_something|me_please",
    "what|which|any|some <lessons> * teach|learn|know",
    "^ <lessons> $|please",
});

std::vector<std::string> sentences(std::string_view line) {
  std::vector<std::string> out(1);
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80) {
      if (line.substr(i).starts_with("\xE2\x80\x99")) {  // a curly apostrophe
        i += 2;
      } else {
        out.back() += c;
      }
    } else if (c >= 'A' && c <= 'Z') {
      out.back() += static_cast<char>(c - 'A' + 'a');
    } else if (c == '.' || c == '!' || c == '?' || c == ';' || c == ':' || c == '\n') {
      out.emplace_back();
    } else if (c != '\'') {
      out.back() += ' ';
    }
  }
  return out;
}

Words split(std::string_view s, char by) {
  Words out;
  while (!s.empty()) {
    const std::size_t at = s.find(by);
    if (at != 0) out.push_back(s.substr(0, at));
    if (at == std::string_view::npos) break;
    s.remove_prefix(at + 1);
  }
  return out;
}

bool among(std::string_view word, std::span<const std::string_view> list) {
  return std::find(list.begin(), list.end(), word) != list.end();
}

// Where the sentence goes on once `choice` has stood at `at`; none if it doesn't stand there.
std::optional<std::size_t> past(std::string_view choice, std::span<const std::string_view> words, std::size_t at) {
  if (choice == "$") return at == words.size() ? std::optional(at) : std::nullopt;
  for (const auto& [name, list] : kLists) {
    if (choice == name) return at < words.size() && among(words[at], list) ? std::optional(at + 1) : std::nullopt;
  }
  for (const std::string_view w : split(choice, '_')) {
    if (at >= words.size() || words[at] != w) return std::nullopt;
    ++at;
  }
  return at;
}

// Where the sentence goes on once all of `places` have stood from `at` on.
std::optional<std::size_t> holds(std::span<const std::string_view> places, std::span<const std::string_view> words,
                                 std::size_t at) {
  constexpr std::size_t kBetween = 4;
  if (places.empty()) return at;
  if (places[0] == "*") {
    for (std::size_t skip = 0; skip <= kBetween && at + skip <= words.size(); ++skip) {
      if (const auto end = holds(places.subspan(1), words, at + skip)) return end;
    }
    return std::nullopt;
  }
  for (const std::string_view choice : split(places[0], '|')) {
    const auto next = past(choice, words, at);
    if (const auto end = next ? holds(places.subspan(1), words, *next) : std::nullopt) return end;
  }
  return std::nullopt;
}

std::optional<std::size_t> stands(std::string_view sign, std::span<const std::string_view> words) {
  const Words places = split(sign, ' ');
  if (places[0] == "^") return holds(std::span(places).subspan(1), words, 0);
  for (std::size_t at = 0; at < words.size(); ++at) {
    if (const auto end = holds(places, words, at)) return end;
  }
  return std::nullopt;
}

bool asks(std::span<const std::string_view> signs, std::span<const std::string_view> words) {
  return std::any_of(signs.begin(), signs.end(), [&](std::string_view sign) {
    const auto end = stands(sign, words);
    return end && std::none_of(words.begin(), words.begin() + static_cast<std::ptrdiff_t>(*end),
                               [](std::string_view w) { return among(w, kRefuses); });
  });
}

}  // namespace

GoodsAsked goods_asked(std::string_view line) {
  for (const std::string& sentence : sentences(line)) {
    Words words = split(sentence, ' ');
    // "Don't you sell arrows?", "Why not show me your goods?" are wishes all the same.
    if (words.size() > 1 && (words[0] == "dont" || words[0] == "cant" || words[0] == "wont") && words[1] == "you") {
      words[0] = "do";
    }
    while (!words.empty() && among(words[0], kLeadIns)) words.erase(words.begin());
    if (words.size() > 2 && words[0] == "why" && (words[1] == "not" || words[1] == "dont")) {
      words.erase(words.begin(), words.begin() + 2);
    }
    if (std::any_of(words.begin(), words.end(), [](std::string_view w) { return among(w, kSpeaking); })) continue;
    if (std::any_of(kAbout.begin(), kAbout.end(), [&](std::string_view s) { return stands(s, words).has_value(); })) {
      continue;
    }
    if (asks(kAsksLessons, words)) return GoodsAsked::Lessons;
    if (asks(kAsksGoods, words)) return GoodsAsked::Goods;
  }
  return GoodsAsked::None;
}

const TalkRow* goods_row(std::string_view line, std::span<const TalkRow> rows) {
  const auto opens = [](const TalkRow& r) { return r.leads == TalkRow::Leads::Shop; };
  if (std::none_of(rows.begin(), rows.end(), opens)) return nullptr;
  const auto chosen = std::find_if(rows.begin(), rows.end(), [&](const TalkRow& r) { return r.words == line; });
  if (chosen != rows.end()) return opens(*chosen) ? &*chosen : nullptr;
  const GoodsAsked asked = goods_asked(line);
  if (asked == GoodsAsked::None) return nullptr;
  const auto teaches = [](const TalkRow& r) {
    for (const std::string& s : sentences(r.words)) {
      for (const std::string_view w : split(s, ' ')) {
        if (w == "learn" || w == "teach" || among(w, kLessons)) return true;
      }
    }
    return false;
  };
  const auto find = [&](bool lessons) {
    return std::find_if(rows.begin(), rows.end(), [&](const TalkRow& r) { return opens(r) && teaches(r) == lessons; });
  };
  auto at = find(asked == GoodsAsked::Lessons);
  // Who only teaches shows that when asked for their wares; who only sells has no lesson to show.
  if (at == rows.end() && asked == GoodsAsked::Goods) at = find(true);
  return at == rows.end() ? nullptr : &*at;
}

}  // namespace en::core
