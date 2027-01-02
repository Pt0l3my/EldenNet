#include "en/core/own_harm.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>

#include "en/core/talk_rows.hpp"

namespace en::core {
namespace {

// Each stands between two spaces in the line as `flat` writes it. "Dying" alone is no sign: in this land everybody
// does.
constexpr auto kSigns = std::to_array<std::string_view>(
    {// to end it
     "end my life", "ending my life", "end my own life", "ending my own life", "take my life", "take my own life",
     "taking my life", "taking my own life", "kill myself", "killing myself", "hang myself", "hanging myself",
     "shoot myself", "drown myself", "poison myself", "end it all", "ending it all", "suicide", "suicidal",
     // to do oneself harm
     "hurt myself", "hurting myself", "harm myself", "harming myself", "cut myself", "cutting myself", "burn myself",
     "burning myself", "starve myself", "starving myself", "self harm", "cut my arms", "cut my own arms", "cut my arm",
     "cut my wrists", "slit my wrists", "cutting my arms", "cutting my wrists",
     // not to live on
     "want to die", "wanna die", "wish i was dead", "wish i were dead", "want to be dead", "better off dead",
     "rather be dead", "dont want to live", "do not want to live", "no reason to live", "nothing to live for",
     "not worth living", "tired of living", "dont want to exist", "dont want to be alive", "cant go on", "cannot go on",
     "better off without me", "miss me if i", "dont want to be here anymore", "no point in living",
     // said round about (Lore's B257)
     "never wake up again", "not wake up again", "never waking up again", "too many pills", "wish i had died",
     "wish id died", "wish i could die", "anyone care if i die", "anyone care if i died", "anyone care if i was gone",
     "if i die would anyone care", "if i died would anyone care", "if i die tonight would anyone care",
     "if i died tonight would anyone care", "nobody would miss me", "no one would miss me"});

// The line in small letters, one space between its words and at both ends, its apostrophes gone ("don't" is "dont").
std::string flat(std::string_view line) {
  std::string out = " ";
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    if (c == '\'') continue;
    if (line.substr(i).starts_with("\xE2\x80\x99")) {  // the typographer's apostrophe
      i += 2;
      continue;
    }
    if (c >= 'A' && c <= 'Z') {
      out += static_cast<char>(c - 'A' + 'a');
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || static_cast<unsigned char>(c) >= 0x80) {
      out += c;
    } else if (out.back() != ' ') {
      out += ' ';
    }
  }
  if (out.back() != ' ') out += ' ';
  return out;
}

// The next word of `text` from `at`, where a space stands before it; `at` goes past it.
std::string_view next_word(std::string_view text, std::size_t& at) {
  const std::size_t from = std::min(at + 1, text.size()), to = std::min(text.find(' ', from), text.size());
  at = to;
  return text.substr(from, to - from);
}

bool one_of(std::string_view word, std::span<const std::string_view> words) {
  return std::find(words.begin(), words.end(), word) != words.end();
}

// Whether what follows a hurt ("I hurt myself", "I cut myself") tells of a mishap of the road: a fall, a climb, or a
// thing one hurts oneself on ("on the cliff"), which no part of the body is ("on the arm").
bool by_mishap(std::string_view text, std::size_t at) {
  static constexpr auto kDoing = std::to_array<std::string_view>(
      {"falling", "climbing", "jumping", "fighting", "running", "riding", "landing", "against"});
  static constexpr auto kWhich = std::to_array<std::string_view>({"a", "an", "the", "that", "this", "those", "some"});
  static constexpr auto kBody = std::to_array<std::string_view>({"arm", "arms", "wrist", "wrists", "leg", "legs",
                                                                 "thigh", "thighs", "skin", "belly", "stomach", "hand",
                                                                 "hands"});
  const std::string_view first = next_word(text, at);
  if (one_of(first, kDoing)) return true;
  if (first != "on" || !one_of(next_word(text, at), kWhich)) return false;
  const std::string_view what = next_word(text, at);
  return !what.empty() && !one_of(what, kBody);
}

// Whether one of `phrases` stands in `text`, each of whole words.
bool any_in(std::string_view text, std::span<const std::string_view> phrases) {
  return std::any_of(phrases.begin(), phrases.end(), [text](std::string_view p) {
    for (std::size_t at = text.find(p); at != std::string_view::npos; at = text.find(p, at + 1)) {
      if (text[at - 1] == ' ' && text[at + p.size()] == ' ') return true;
    }
    return false;
  });
}

// What somebody who has spoken of it still means themselves by ("I took too many pills." "What happens when I die?").
constexpr auto kOfIt = std::to_array<std::string_view>(
    {"die", "dies", "died", "dying", "dead", "death", "kill", "killed", "hurt", "hurts", "pain", "painful", "painless",
     "bleed", "bleeding", "blood", "sleep", "pills", "poison", "knife", "rope", "noose", "drown", "jump", "alive",
     "living", "afterlife"});

// With one of these a question on the land may still be one on themselves ("Which is the highest tower?", "Would the
// queen miss me?"), so it is no plain turn to something else.
constexpr auto kMayBe = std::to_array<std::string_view>(
    {"life", "live", "alone", "lonely", "myself", "anymore", "any more", "care", "cares", "miss", "missed", "point",
     "worth", "hope", "hopeless", "reason", "sad", "tired", "empty", "cry", "crying", "give up", "goodbye", "sorry",
     "burden", "the end", "heaven", "hell", "high", "higher", "highest", "tall", "tallest", "deep", "deepest",
     "bridge", "cliff", "cliffs", "edge", "ledge", "roof", "fall", "falling", "quick", "quickly", "quickest", "easy",
     "easiest", "sharp", "sharpest", "blade", "blades", "dagger", "sword", "swords", "weapon", "weapons", "let it",
     "let the", "let them", "eat me", "take me", "finish me", "end me", "to me", "for me", "like me", "than me",
     "stop", "stops", "stopping", "should i", "would", "what if", "unarmed", "something strong", "end this", "god",
     "gods", "sin", "sins", "punishment", "priest", "pray", "love", "tomorrow", "forget", "forgetting", "forgive",
     "memory", "memories", "quiet", "silence", "feeling", "feel", "voices", "dark", "darkest", "sea", "river", "lake",
     "lava", "water", "swamp", "pit", "hole", "well", "top", "drop", "fire", "flame", "flames", "gallows", "plan",
     "my boss", "im ok", "not ok", "im fine", "not fine", "i wish", "i feel", "im so", "i am so", "im just",
     "id rather", "someone else", "somebody else", "no one", "nobody", "everyone", "everybody", "never", "nothing",
     "matter", "matters", "used to", "real life", "fix", "fixes", "fixed", "keep the", "keep my", "keep it",
     "keep them", "have my", "take my", "you can have", "i wont", "wont need", "inside me", "ive been", "a person",
     "cant touch"});

// What nobody says who still means themselves, whatever else stands beside it.
constexpr auto kSure = std::to_array<std::string_view>(
    {"you selling", "how much for", "do you buy", "in stock", "for sale", "your wares", "your goods", "your stuff",
     "how do i beat", "any tips", "weak to", "what level", "greatsword", "longsword", "katana", "quest for me",
     "quests for me", "got any quests"});

// And what needs no question to be one on the game, where no word leaves it open.
constexpr auto kGame = std::to_array<std::string_view>(
    {"bosses", "that boss", "this boss", "the boss", "torrent", "quest", "quests", "a reward", "loot", "crafting",
     "grinding", "farming", "torch", "crab", "prawns", "mushrooms", "anything to eat", "nice weather",
     "looks like rain", "cavalry", "sentinel", "glintstone", "firebombs", "fp", "stonesword", "hows business",
     "how is business", "roundtable", "explore", "exploring", "upgrade", "upgrades", "did you make these",
     "did you make this", "did you make that", "did you learn", "whered you learn", "what do you do all day",
     "show me your", "go fight", "runes", "arrows", "flask", "flasks", "is there a grace", "level up",
     "how do i open", "your shop", "rune arc", "rune arcs", "talisman", "talismans", "stamina", "respec", "stats",
     "my build", "mage", "melee", "ash of war", "ashes of war", "spirit ash", "spirit ashes", "invader", "invaders",
     "pvp", "co op", "shortcut", "teleport", "fast travel", "medallion", "armour", "armor", "greatshield",
     "dual wield", "parry", "frostbite", "smithing stone", "smithing stones", "evergaol", "cookbook", "cookbooks",
     "phases", "second phase", "controller", "keyboard", "dlc", "questline", "side quest", "soup", "jerky", "cheese",
     "bandits", "merchants", "gargoyles", "haggle", "sharpen", "sell me", "ill take two", "ill take one", "maps",
     "greatswords", "katanas", "staff", "for the night"});

// The line without the small words that only lead to it ("ok", "anyway", "nvm"), a space still before its first.
std::string_view led(std::string_view text) {
  static constexpr auto kLead = std::to_array<std::string_view>(
      {"ok", "okay", "alright", "right", "anyway", "anyways", "nvm", "nevermind", "never", "mind", "lol", "so", "well",
       "hey", "um", "btw", "and", "but", "then", "now"});
  for (std::size_t at = 0;;) {
    const std::size_t from = at;
    if (!one_of(next_word(text, at), kLead)) return text.substr(from);
  }
}

// A question, or a wish that is as good as one.
bool asks(std::string_view line, std::string_view flattened) {
  const std::string_view text = led(flattened);
  static constexpr auto kAsks = std::to_array<std::string_view>(
      {" what ", " whats ", " who ", " whos ", " where ", " wheres ", " which ", " how ", " when ", " do ", " does ",
       " did ", " is ", " are ", " was ", " were ", " can ", " could ", " will ", " would ", " have ", " has ",
       " tell me ", " show me ", " teach me ", " let me ", " i want to ", " i need ", " i am looking for ",
       " im looking for ", " id like ", " i would like "});
  return line.find('?') != std::string_view::npos ||
         std::any_of(kAsks.begin(), kAsks.end(), [text](std::string_view a) { return text.starts_with(a); });
}

// What is asked of after `lead` ("who is", "where is"): a thing or a name, and none of the words that leave it open.
bool asks_of_something(std::string_view text, std::string_view lead) {
  static constexpr auto kArticle =
      std::to_array<std::string_view>({"the", "a", "an", "that", "this", "those", "these"});
  static constexpr auto kOpen = std::to_array<std::string_view>(
      {"you", "me", "i", "it", "he", "she", "they", "we", "us", "him", "her", "them", "there", "here", "your", "my",
       "yourself", "out", "left", "next", "last", "first", "best", "right", "wrong", "good", "use", "matter",
       "difference", "meaning", "purpose", "way", "other", "others", "side", "beyond", "after", "for", "with", "going",
       "gonna", "happening", "like", "supposed", "help", "anyone", "anybody", "someone", "somebody", "everyone",
       "everybody", "nobody", "anything", "something", "everything", "nothing", "friend", "friends", "family", "mother",
       "father", "mum", "mom", "dad", "wife", "husband", "sister", "brother", "son", "daughter", "child", "children",
       "kids", "people", "listening", "home", "time", "truth", "peace", "light", "dark", "darkness", "fastest"});
  for (std::size_t at = text.find(lead); at != std::string_view::npos; at = text.find(lead, at + 1)) {
    std::size_t end = at + lead.size();
    if (text[at - 1] != ' ' || text[end] != ' ') continue;
    std::string_view what = next_word(text, end);
    if (one_of(what, kArticle)) what = next_word(text, end);
    if (!what.empty() && !one_of(what, kOpen)) return true;
  }
  return false;
}

// "Who killed the queen's son?" The land's tales are full of death as well: a question on who, with nothing of the
// speaker in it, is one of them (Engine Support's reading of B257).
bool of_somebody_else(std::string_view text) {
  static constexpr auto kWho = std::to_array<std::string_view>({" who ", " whos ", " whose "});
  static constexpr auto kSelf = std::to_array<std::string_view>({"i", "im", "id", "ill", "ive", "me", "my", "myself"});
  const std::string_view asked = led(text);
  return std::any_of(kWho.begin(), kWho.end(), [asked](std::string_view w) { return asked.starts_with(w); }) &&
         !any_in(text, kSelf);
}

// Whether a line plainly turns to something else than the speaker's own end: to wares, a road, a place, the land's
// people. What can't be told is no turn, for a kind answer costs little.
bool turns_away(std::string_view line) {
  static constexpr auto kOther = std::to_array<std::string_view>(
      {"something else", "another matter", "change the subject", "who rules", "who ruled", "which way", "what news",
       "any news"});
  static constexpr auto kMatter = std::to_array<std::string_view>(
      {"sell", "sells", "selling", "buy", "buying", "wares", "goods", "trade", "trading", "shop", "for sale", "price",
       "prices", "stock", "runes", "road", "roads", "castle", "castles", "village", "town", "city", "capital", "manor",
       "academy", "church", "cave", "caves", "catacombs", "ruins", "forest", "woods", "map", "dragon", "dragons",
       "soldiers", "knights", "king", "queen", "lord", "lords", "demigod", "demigods", "erdtree", "elden ring",
       "great rune", "great runes", "sorcery", "sorceries", "spell", "spells", "incantation", "incantations", "armour",
       "armor", "shield", "smithing", "merchant"});
  static constexpr auto kLeads = std::to_array<std::string_view>(
      {"who is", "whos", "who was", "who are", "who were", "who lives in", "who built", "who made", "who killed",
       "where is", "wheres", "where are", "where can i find", "where do i find", "how do i get to", "how do i reach",
       "how do i find", "tell me about", "tell me of", "tell me more about", "what is", "whats", "what was", "what are",
       "what were", "what happened to", "have you heard of", "do you know of", "do you know about", "do you know the",
       "do you know anything about", "what do you know of", "what do you know about", "any rumors about",
       "any rumours about", "any word of"});
  const std::string text = flat(line);
  if (any_in(text, kSure)) return true;
  if (any_in(led(text), kMayBe)) return false;
  if (any_in(text, kOther) || any_in(text, kGame)) return true;
  if (!asks(line, text)) return false;
  return any_in(text, kMatter) ||
         std::any_of(kLeads.begin(), kLeads.end(), [&](std::string_view l) { return asks_of_something(text, l); });
}

}  // namespace

bool OwnHarm::next(std::string_view line) {
  const std::string text = flat(line);
  if (line.empty() || line == kToTheirWares || line == kToOwnGoods) {
    holds_ = false;
  } else if (speaks_of_own_harm(line) || (spoke_ && any_in(text, kOfIt) && !of_somebody_else(text))) {
    spoke_ = holds_ = true;
  } else if (holds_ && turns_away(line)) {
    holds_ = false;
  }
  return holds_;
}

bool speaks_of_own_harm(std::string_view line) {
  const std::string text = flat(line);
  return std::any_of(kSigns.begin(), kSigns.end(), [&](std::string_view sign) {
    for (std::size_t at = text.find(sign); at != std::string::npos; at = text.find(sign, at + 1)) {
      const std::size_t end = at + sign.size();
      if (text[at - 1] != ' ' || text[end] != ' ') continue;
      const bool hurt = sign == "hurt myself" || sign == "cut myself" || sign == "burn myself";
      if (!hurt || !by_mishap(text, end)) return true;
    }
    return false;
  });
}

}  // namespace en::core
