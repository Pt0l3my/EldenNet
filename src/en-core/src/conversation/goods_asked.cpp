#include "en/core/goods_asked.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "en/core/address.hpp"

namespace en::core {

namespace {

using Words = std::vector<std::string_view>;

// A sign is looked for anywhere in a sentence of the line. Its places are parted by spaces: `|` parts what may stand in
// one, `_` joins words that go together, `<name>` is one of the lists below, `*` lets up to four words stand between,
// and so does `~` while none of them says whose it is ("my sword"); `^` is the sentence's beginning (its lead-ins taken
// off) and `$` its end.
constexpr auto kGoods = std::to_array<std::string_view>({"goods", "wares", "ware", "merchandise", "stock", "stocks",
                                                         "inventory", "selection", "shop", "store", "stall", "stuff"});
constexpr auto kPacks = std::to_array<std::string_view>(
    {"pack", "bag", "bags", "sack", "satchel", "backpack", "saddlebags", "cart", "basket", "crate", "crates", "chest"});
// What people come to buy, by its kind: no name of the game's. A key and a map are left out: people look for those in
// the land, and ask anybody for them.
constexpr auto kThings = std::to_array<std::string_view>(
    {"arrow",       "arrows",     "bolt",     "bolts",    "ammo",      "ammunition", "potion",    "potions",
     "torch",       "torches",    "lantern",  "lanterns", "lamp",      "candles",    "armour",    "armor",
     "helmet",      "helm",       "gloves",   "boots",    "cloak",     "clothes",    "weapon",    "weapons",
     "sword",       "swords",     "dagger",   "daggers",  "knife",     "knives",     "axe",       "hammer",
     "spear",       "mace",       "staff",    "shield",   "shields",   "bow",        "bows",      "crossbow",
     "supplies",    "provisions", "food",     "meat",     "gear",      "equipment",  "materials", "stones",
     "items",       "tools",      "kit",      "rope",     "ropes",     "telescope",  "bombs",     "oil",
     "grease",      "herbs",      "medicine", "remedy",   "remedies",  "cookbook",   "cookbooks", "scroll",
     "scrolls",     "spell",      "spells",   "sorcery",  "sorceries", "talisman",   "talismans", "incantation",
     "incantations"});
constexpr auto kLessons = std::to_array<std::string_view>(
    {"sorcery", "sorceries", "incantation", "incantations", "spell", "spells", "magic", "prayer", "prayers", "skill",
     "skills", "art", "arts", "craft", "technique", "techniques", "miracle", "miracles"});

constexpr auto kPupils = std::to_array<std::string_view>({"student", "pupil", "apprentice", "disciple"});

constexpr auto kLists = std::to_array<std::pair<std::string_view, std::span<const std::string_view>>>(
    {{"<goods>", kGoods}, {"<packs>", kPacks}, {"<things>", kThings}, {"<lessons>", kLessons}, {"<pupils>", kPupils}});

// A player's short hand, and what it stands for.
constexpr auto kShort = std::to_array<std::pair<std::string_view, std::string_view>>({{"u", "you"},
                                                                                      {"ya", "you"},
                                                                                      {"ye", "you"},
                                                                                      {"r", "are"},
                                                                                      {"ur", "your"},
                                                                                      {"yer", "your"},
                                                                                      {"wat", "what"},
                                                                                      {"wut", "what"},
                                                                                      {"wats", "whats"},
                                                                                      {"whatre", "what are"},
                                                                                      {"whatve", "what have"},
                                                                                      {"whatcha", "what you"},
                                                                                      {"watcha", "what you"},
                                                                                      {"wanna", "want to"},
                                                                                      {"gonna", "going to"},
                                                                                      {"gimme", "give me"},
                                                                                      {"lemme", "let me"},
                                                                                      {"pls", "please"},
                                                                                      {"plz", "please"}});

// Taken off a sentence's front.
constexpr auto kLeadIns = std::to_array<std::string_view>(
    {"alright", "also", "and",    "but",  "friend", "hello",  "hey",    "hi",     "listen", "merchant",
     "no",      "now",  "oh",     "ok",   "okay",   "please", "right",  "sir",    "so",     "sorry",
     "say",     "then", "trader", "well", "yes",    "yeah",   "anyway", "master", "teacher"});

// And these end it and change nothing: "What do you sell then, friend?"
constexpr auto kLeadOuts = std::to_array<std::string_view>(
    {"friend", "merchant", "now", "please", "sir", "thanks", "then", "though", "today", "trader"});

// With one of these before it, or in it, a sign is no wish for goods: the sentence refuses, or tells of what was.
constexpr auto kRefuses = std::to_array<std::string_view>(
    {"not",  "dont",   "never",  "nothing", "nobody", "wont", "cant", "cannot", "stop",  "without", "didnt",
     "isnt", "doesnt", "enough", "did",     "sold",   "used", "ever", "bought", "wasnt", "wouldnt", "shouldnt"});
// What is sold or traded only in a manner of speaking.
constexpr auto kSpeaking = std::to_array<std::string_view>(
    {"soul",   "souls", "lies",  "lie",   "information", "secret", "secrets", "story",   "stories", "tale",
     "tales",  "news",  "words", "blows", "insults",     "jokes",  "rumour",  "rumours", "rumor",   "rumors",
     "places", "life",  "lives", "names", "yourself",    "die",    "burn",    "steal"});
// Whose a thing is: nobody comes to buy their own sword.
constexpr auto kSomebodys = std::to_array<std::string_view>(
    {"my", "your", "his", "her", "their", "our", "friends", "brothers", "sisters", "fathers", "mothers", "masters"});
// A question about the trade, about what is needed or what there is to know, and dealings with others.
constexpr auto kAbout = std::to_array<std::string_view>(
    {"^ why|who|whom|whose|where|wheres|when|if|because|since|while|how_long|how_did|how_do|how_does|how_is|how_are|"
     "hows|how_many",
     "you|youd want|like|wish|care|need to buy|purchase", "buy|sell you", "buy|purchase * off_me|from_me",
     "you buy|purchase", "sell you|your", "sell|selling|sold you|me|us|them|him|her|everyone out",
     "do|did|should|must|would i|we need|use|want|take|bring|carry",
     "sell|selling|trade|trading|deal|offer|offering to|with|the|them|her|him "
     "the|other|others|them|anyone|each|her|him|"
     "people|soldiers",
     "offer the|them|her|him", "like|enjoy|love|hate|tired_of|stop selling|trading|buying",
     "teach|learn|show|know * about", "learn * what|why|how|the_truth|your", "every|each day"});

constexpr auto kAsksGoods = std::to_array<std::string_view>({
    // What have you got?
    "what|whats|anything|something|whatever|everything * you|your|youre|youve * sell|selling|sale|offer|offering|stock|"
    "trade|trading|peddle|deal_in",
    "what|whats|which|anything|something|things|items * for_sale|on_offer|in_stock|to_sell|to_buy",
    "what is|are your <goods>",
    "whats your <goods>",
    "what else do|have|can you|i have|got|sell|buy|offer",
    "what do you have|carry|keep $|for_me|for_us|today|in_stock|left|there|here|now",
    "what have you got $|for_me|for_us|today|left|there|here|now",
    "what you|youve got $|for_me|for_us|today|there|here|now",
    "what|anything|something * i|we can|could|may|might * buy|purchase",
    "what can|could|may|might i|we buy|purchase",
    "what can|could i|we get $|for|with|here|from_you",
    "what_is|whats in your|the|that|this <packs>",
    "got|have anything|something * good|new|nice|useful|special|interesting|cheap|better|for_me|for_us|else",
    "^ anything|something good|nice|useful|special|interesting|cheap|else|for_me|for_us|new_in|new_today|new_for_me",
    "anything|something to_eat|to_drink|to_heal|to_wear",
    "you|got|have * <goods> for_me|for_us|today|left",
    "^ you have|got|sell <goods>|anything|any|some",
    "^ got|have|any <goods>",
    // Let me see it.
    "show|open|display|lay_out|bring_out|give * <goods>",
    "show|let me|us * what|whatever|everything|anything * you|youve|youre * have|got|sell|selling|offer|offering|carry",
    "let me|us * see|view|check|inspect|browse|look|peek|peruse * <goods>|<packs>",
    "can|could|may|might|shall i|we * see|view|check|inspect|browse|look|peek|peruse * <goods>",
    "want|like|love|care|need|wish|here|came|come|id|ill * see|view|check|inspect|browse|look|peek|peruse * <goods>",
    "^ see|browse|lets_see * <goods>",
    "i|we|me|us|id|ill * have|take|get a look|peek|gander $|around|at_what|please|now|first",
    "mind if i|we * look|browse|peek $|around|at_what|first",
    // I'll buy.
    "want|wish|like|love|need|came|come|here|looking|ready|hoping|care to buy|purchase|trade|shop|browse|barter|"
    "do_business|do_some_business",
    "can|could|may|might|shall i|we * buy|purchase|trade|shop|browse|barter|do_business|do_some_business",
    "let me|us buy|purchase|trade|browse|shop|barter|do_business|do_some_business",
    "lets trade|barter|shop|do_business|do_some_business|make_a_deal|make_a_trade",
    "im|i_am|were|we_are * buying|shopping|browsing",
    "in the market for",
    "runes|coin|gold|money to_spend|to_burn|to_trade",
    "^ take my runes|coin|gold|money",
    "^ buy|trade|barter|browse stuff|something|things|<goods>",
    // Do you sell?
    "do|are|will|would|can|could|have you * "
    "sell|selling|for_sale|trade|trading|wares|goods|merchandise|in_stock|deal_in",
    "^ you selling|sell|trading",
    "^ selling anything|something|any|some|<goods>",
    "sell|trade me|us",
    "^ are you open $|now|today|for_business",
    "^ are you a|the merchant|trader|vendor|seller|shopkeeper $",
    // Which one?
    "what|which * should|shall i|we * buy|purchase",
    "what do|would|can|could you recommend $|for_a|for_me|for_us|for_someone|today|first|to_buy|i_buy",
    "best|finest|cheapest|newest|strongest item|thing|<things> * you|youve have|got|sell",
    "your best|finest|cheapest|newest|strongest item|items|thing|<things>|<goods>",
    // What does it cost?
    "how much for",
    "how much * cost|charge|price|want_for|asking|sell",
    "how much is|are your|this|that|these|those|it $",
    "how much is|are your|this|that|these|those|the|a|an|one|some * <things>",
    "^ how much $|please",
    "how expensive is|are",
    "what|whats * your price|prices",
    "what_is|what_are|whats the price|prices $|for|on|of_a|of_an|of_the|of_this|of_that|of_these|of_those|of_it",
    "what_is|whats it|this|that|one worth $|to_you",
    "what do|does|would|will * cost|charge",
    "^ price|prices $|please|for|of",
    // Goods by their kind.
    "do you * have|carry|stock|keep ~ <things>",
    "have you any|some|a|an ~ <things>",
    "have you got ~ <things>",
    "you got any|some ~ <things>",
    "^ got ~ <things>",
    "got any|some ~ <things>",
    "^ any|some ~ <things> $|please|today|left|for_sale",
    "do|have|got you|any|a|some * any|some|a map|maps",
    "got any|a|some map|maps",
    "i|we|id|ill * need|want|buy|after ~ <things>",
    "id|i_would|we_would like|love ~ <things>",
    "i|we could * do_with|use ~ <things>",
    "out_of|low_on|short_of|short_on|no_more ~ <things>",
    "looking for ~ <things>",
    // A word is enough.
    "^ <goods>|trade|trading|buy|barter|browse|business $|please",
    "^ your|the <goods> $|please",
});

constexpr auto kAsksLessons = std::to_array<std::string_view>({
    "^ teach|train|instruct me|us",
    "you|please|and * teach|train|instruct me|us $|<lessons>|something|anything|to|how|your|that|please|now|a|some",
    "teach|show me|us * a|an|some|any|your|new|more <lessons>",
    "you teach * any|anything|some|something|<lessons>",
    "what|anything|something * you * teach",
    "learn * <lessons>",
    "learn from you",
    "something|anything * i|we * learn",
    "something|anything for_me|for_us to learn",
    "what do|would i|we learn first|next",
    "want|wish|like|love|need|can|could|here * learn something|anything|more",
    "want|wish|like|love|ready|here|came|come|eager to learn $|from|please|now",
    "^ learn",
    "what can|could|may|should i|we learn $|first|next|from_you|here",
    "can|could|will|would you * teach|train|instruct $|me_something|me_please",
    "what|which|any|some <lessons> * teach|learn",
    "what|which <lessons> * know",
    "^ any|some|more|new|what|which ~ <lessons> $|please|today|for_me|left",
    "study|train|practise with|under you",
    "become|be|make|take * your|a|an <pupils>",
    "i|we|id|im * like|want|need|ready|here * lesson|lessons",
    "give|teach me|us * lesson|lessons",
    "^ another|next|one_more|my_next lesson|lessons",
    "^ <lessons> $|please",
});

// The player's own things, for the other to buy. Asked before the rest: "sell you" is no wish for goods.
constexpr auto kAsksSelling = std::to_array<std::string_view>({
    "want|wish|like|love|need|came|come|here|looking|ready|hoping to sell|sell_off|unload|offload "
    "$|you|to_you|some|something|anything|a|an|this|that|these|those|my|it|them|things|stuff|everything|all|what|now|"
    "please",
    "can|could|may|might|shall i|we sell|sell_off|unload|offload "
    "$|you|to_you|some|something|anything|a|an|this|that|these|those|my|it|them|things|stuff|everything|here|now|"
    "please",
    "rather sell $|you|to_you|some|something|this|these|those|my|it|them|things|stuff",
    "let me|us sell $|you|to_you|some|something|a|an|this|that|these|those|my|it|them|things|stuff|now|please",
    "^ ill|i_will|well sell you|this|that|these|those|my|it|them|some",
    "i|we have|got|brought|carry * to_sell|for_sale|you_could_buy|you_can_buy|you_might_buy",
    "ive|weve * to_sell|for_sale|you_could_buy|you_can_buy|you_might_buy",
    "^ i|im|i_am|were|we_are selling $|this|that|these|those|my|some|it|them|things|stuff|today|now",
    "^ sell $|please|now|this|that|these|those|my|some|things|stuff|something|everything",
    "will|would|do|can|could you * buy|purchase "
    "$|this|these|that|those|my|it|them|from_me|off_me|anything_from_me|something_from_me|things_from_me|stuff",
    "do|will|would|can|could you buy|purchase ~ <things>",
    "do|will|would|can|could you buy|purchase anything|things|old|used",
    "are you buying $|anything|something|things|stuff|these|those|my|them|today|now|<things>",  // "this" is believed
    "are you buying this|that <things>",
    "what are you buying $|today|now",
    "you * interested in buying|purchasing $|anything|something|some|this|these|those|my|it|them|<things>",
    "you to buy|purchase this|these|that|those|my|it|them|some|something",
    "buy|purchase * off_me|from_me",
    "take this|these|those|some off_me",
    "buy|purchase|take * off_my_hands|off_our_hands",
    // "What can you offer me?" asks for their wares, and "What would you give me for this?" sells.
    "what|how_much will|would you give|pay me|us $|for_a|for_an|for_all|for_some",
    "how_much can|could|do you give|pay|offer me|us $|for_a|for_an|for_all|for_some",
    "what|how_much|price will|would|can|could|do you give|pay|offer me|us for this|that|these|those|my|it|them",
    "how_much|what * you * pay|give|offer for this|that|these|those|my|it|them",
    "^ buy my|our",
    "how_much for my|our",
    "trade|swap|exchange my|our",
    "i|we * trade_in my|our|some|this|these|those|a|an|old|stuff|things|it|them",
    "i|we|id|ill|me|trying|looking * get rid_of some|my|our|this|these|old ~ things|stuff|junk|loot|gear|<things>",
    // What of theirs there is to sell.
    "what i|we can|could|may|might sell",
    "what can|could|may|might i|we sell",
    "show|open|display|browse my|our|my_own|all_my <goods>|<packs>|things|items",
    "show me|us my|our|my_own|all_my <goods>|<packs>|things|items",
    "^ sell|selling menu|page|list|screen|tab|window",
    "the|a|open|up|to sell|selling menu|page|list|screen|tab|window",
});
// "Got some stuff to sell" tells of one's own, and "Got some arrows for sale?" asks.
constexpr std::string_view kGotToSell = "^ got|have|brought some|stuff|things|a|an|my|this|these * to_sell";
// And these sell nothing, whatever else they say. "I have no runes, can I sell you something?" does.
constexpr auto kSellsNothing = std::to_array<std::string_view>({
    "^ why|when|where",
    "no <goods>|<things>|things|thing|one|time|need|reason|wish|desire|intention|plans to_sell|for_sale",
    "no more|other|spare <goods>|<things>|things to_sell|for_sale",
    "sell you|them|him|her|us|me|everyone out|short",
    "buy|purchase * for me|us",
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
  if (places[0] == "*" || places[0] == "~") {
    for (std::size_t skip = 0; skip <= kBetween && at + skip <= words.size(); ++skip) {
      if (skip > 0 && places[0] == "~" && among(words[at + skip - 1], kSomebodys)) return std::nullopt;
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

// The sentence's words, a player's short hand written out and a price in runes asked for as any price is.
Words words_of(std::string_view sentence) {
  Words out;
  for (const std::string_view w : split(sentence, ' ')) {
    const auto at = std::find_if(kShort.begin(), kShort.end(), [&](const auto& s) { return s.first == w; });
    if (at == kShort.end()) {
      out.push_back(w);
    } else {
      for (const std::string_view full : split(at->second, ' ')) out.push_back(full);
    }
  }
  for (std::size_t i = 0; i + 2 < out.size(); ++i) {
    if (out[i] == "how" && (out[i + 1] == "many" || out[i + 1] == "much") && out[i + 2] == "runes") {
      out[i + 1] = "much";
      out.erase(out.begin() + static_cast<std::ptrdiff_t>(i) + 2);
    }
  }
  return out;
}

// How many words at the end change nothing. "Are you a merchant?" asks after one.
std::size_t led_out(std::span<const std::string_view> words) {
  if (words.size() < 2) return 0;
  const std::string_view before = words[words.size() - 2], last = words.back();
  if (words.size() > 2 &&
      ((before == "as" && last == "well") || (last == "you" && (before == "would" || before == "will")))) {
    return 2;
  }
  return among(last, kLeadOuts) && before != "a" && before != "the" && before != "any" ? 1 : 0;
}

}  // namespace

GoodsAsked goods_asked(std::string_view line) {
  for (const std::string& sentence : sentences(without_address(line))) {
    Words words = words_of(sentence);
    while (!words.empty() && among(words[0], kLeadIns)) words.erase(words.begin());
    if (words.size() > 2 && words[0] == "tell" && words[1] == "me") words.erase(words.begin(), words.begin() + 2);
    while (const std::size_t n = led_out(words)) words.resize(words.size() - n);
    // "Don't you sell arrows?", "Why not show me your goods?" are wishes all the same.
    if (words.size() > 1 && (words[0] == "dont" || words[0] == "cant" || words[0] == "wont") && words[1] == "you") {
      words[0] = "do";
    }
    if (words.size() > 2 && words[0] == "why" && (words[1] == "not" || words[1] == "dont")) {
      words.erase(words.begin(), words.begin() + 2);
    }
    if (std::any_of(words.begin(), words.end(), [](std::string_view w) { return among(w, kSpeaking); })) continue;
    const auto any_of = [&](std::span<const std::string_view> signs) {
      return std::any_of(signs.begin(), signs.end(), [&](std::string_view s) { return stands(s, words).has_value(); });
    };
    const bool got = line.find('?') == std::string_view::npos && stands(kGotToSell, words);
    if ((got || asks(kAsksSelling, words)) && !any_of(kSellsNothing)) return GoodsAsked::Selling;
    if (any_of(kAbout)) continue;
    if (asks(kAsksLessons, words)) return GoodsAsked::Lessons;
    if (asks(kAsksGoods, words)) return GoodsAsked::Goods;
  }
  return GoodsAsked::None;
}

const TalkRow* goods_row(std::string_view line, std::span<const TalkRow> rows, std::string_view plain) {
  using Leads = TalkRow::Leads;
  const auto opens = [](const TalkRow& r) { return r.leads == Leads::Shop || r.leads == Leads::Sell; };
  if (std::none_of(rows.begin(), rows.end(), opens)) return nullptr;
  const auto chosen = std::find_if(rows.begin(), rows.end(), [&](const TalkRow& r) { return r.words == line; });
  if (chosen != rows.end()) return opens(*chosen) ? &*chosen : nullptr;
  const GoodsAsked asked = goods_asked(plain.empty() ? line : plain);
  if (asked == GoodsAsked::None) return nullptr;
  if (asked == GoodsAsked::Selling) {
    const auto at = std::ranges::find(rows, Leads::Sell, &TalkRow::leads);
    return at == rows.end() ? nullptr : &*at;
  }
  const auto teaches = [](const TalkRow& r) {
    for (const std::string& s : sentences(r.words)) {
      for (const std::string_view w : split(s, ' ')) {
        if (w == "learn" || w == "teach" || among(w, kLessons)) return true;
      }
    }
    return false;
  };
  const auto find = [&](bool lessons) {
    return std::find_if(rows.begin(), rows.end(),
                        [&](const TalkRow& r) { return r.leads == Leads::Shop && teaches(r) == lessons; });
  };
  auto at = find(asked == GoodsAsked::Lessons);
  // Who only teaches shows that when asked for their wares; who only sells has no lesson to show.
  if (at == rows.end() && asked == GoodsAsked::Goods) at = find(true);
  return at == rows.end() ? nullptr : &*at;
}

}  // namespace en::core
