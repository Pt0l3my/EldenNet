#include "en/core/asked_deed.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace en::core {
namespace {

using Words = std::vector<std::string_view>;

// A sign is held to a piece of the line from its first word on. Its own words are parted by spaces, and in each `|`
// parts what may stand there, `_` joins words that go together, `<name>` is one of the lists below, and `$` is the end
// of the piece. A `*` lets up to five words stand between, and a `?` before all wants a word of asking before it, or
// a line that says nothing else ("Come." and "Will you come?", but not "Come, tell me").
// Words that ask for nothing, taken off the front of a piece.
constexpr auto kCourtesy = std::to_array<std::string_view>(
    {"alright", "also", "and", "bro", "but", "cmon", "dude", "first", "friend", "hello", "here", "hey", "hi", "just",
     "kindly", "lady", "listen", "look", "man", "mate", "maybe", "no", "now", "oh", "ok", "okay", "perhaps",
     "please", "quick", "quickly", "really", "right", "sir", "so", "sorry", "tarnished", "then", "well", "yes"});

// A piece that begins with one of these asks for an answer and not for a deed.
constexpr auto kQuestion = std::to_array<std::string_view>(
    {"am", "are", "because", "did", "do", "does", "had", "has", "have", "how", "hows", "if", "is", "since", "was",
     "were", "what", "whats", "when", "where", "wheres", "which", "who", "whom", "whos", "whose", "why"});

// The words of asking, taken off the front too.
constexpr auto kAsking = std::to_array<std::string_view>(
    {"can|could|would|will|wont|cant|wouldnt|couldnt|may|might you", "you can|could|should|must|will",
     "i want|need|beg|ask|would|expect you to", "i would like|love you to", "i beg|need|want you",
     "you have|need to", "would|do you mind", "mind", "do you have|got",
     "i am dying|hurt|bleeding|wounded|injured|poisoned", "why dont|not you",
     "be so kind as|and|to to", "be so kind", "be a dear|friend|pal and", "be able to", "be willing to",
     "are you willing|ready|free|able to", "do you want|wish|care|like to", "is there any|a chance|way you can|could",
     "why not", "how about", "how about if", "how about you",
     "like|care|want|love to", "go ahead and", "do me a favor|favour|kindness", "come on", "come|go", "come here",
     "stay|stop|sit|wait here", "can|could|may|might i|we get|ask|trouble|beg you to",
     "is there anything|something you can|could", "any chance|way|hope you can|could|would|might", "any chance",
     "is there any|a chance", "would|is it be_all_right|be_alright|be_okay|be_ok|be_fine|all_right|alright|okay|ok|"
     "fine",
     "what can|could you", "have you", "got", "you wouldnt|would|dont|might|may happen_to_have|have"});

// To come along, or to lead.
constexpr auto kGo = std::to_array<std::string_view>(
    {"are_you|you|you_are|youre coming $|with|along|too",
     "can|could|shall we go|walk|travel|ride|leave|set_off $|together|with_each_other", "? come|follow|lead|guide $",
     "come with|w $",
     "come|walk|go|ride|travel|run|journey|tag|stick|stay|move|head|sneak|climb|leave|sail|wander|march|keep|"
     "adventure|explore|hop|get|step|trail|fall|sit_up * with|w|beside|alongside|behind|after|ahead_of me|us",
     "walk|ride|sail|fly me|us $", "come|walk|tag|ride|run along $|now|with|then",
     "tag along to|for|on|if|until", "? see|visit * with me|us",
     "can|could|shall we set_out|set_off|head_out|get_going|be_off $|now|for|to|towards|together",
     "can|could|shall we go now", "can|could|shall we head|make for the",
     "shall we go|walk|travel|ride|head|climb|sail * to|up|down|there|together|north|south|east|west",
     "if i|we come|came|go|went|walk|walked|travel|travelled|traveled|ride|rode with|along_with you",
     "if i|we follow|followed|join|joined|accompany|accompanied you|$", "if i|we came|come|tagged|tag along",
     "come|go|walk|ride|travel|head|run|set together", "come this_way|quick|quickly",
     "can|could|may|might i|we follow|join|come_with|go_with|walk_with|travel_with|come_along|tag_along you|$",
     "let me|us follow|join|come_with|go_with|walk_with|travel_with you",
     "follow|trail|tail|shadow me|us|along|behind|my_lead|my_steps|close|$", "accompany|escort me|us",
     "you follow|lead $", "guide|lead me|us $", "join me|us $", "join me|us on|in|for|at",
     "join my party|group|journey|quest|side", "lead on|me|us",
     "guide|take|carry|fly|ferry|steer|sneak|smuggle me|us * to|there|through|across|out|back|up|down|past|over|"
     "along|around|home|safely|with|where|as_far",
     "walk me|us * to|across|back|home|there|out|over|as_far",
     "bring|get|see|show me|us to|there|through|across|out|back|up|down|past|over|along|around|home|safely|"
     "with_you|inside",
     "show me|us * way|path|road|route|trail $|out|to|through|up|down|across|from|ahead|there|home|back|in|into|"
     "inside|"
     "around|over|past|north|south|east|west|now|i_need|i_should|we_need|we_should",
     "show|lead the way $|to|out|now|there|through|home|back|up|down",
     "take point|the_lead", "you go first|ahead|in_front", "go|walk|ride|run first|ahead|in_front",
     "walk|run|ride|stay|step|go in_front|ahead|beside|behind|alongside $|me|us",
     "let us leave $|now|here|this_place|together",
     "let us go|head|walk|ride|travel|run|explore|adventure|wander|climb|cross|team_up|march|journey|be_going|"
     "be_off|get_going|get_moving|get_out|set_out|set_off|move_out",
     "we go|move|head|walk|leave|ride|travel $|to|together|north|south|east|west|now|there|for",
     "we could|can|should|might go|travel|ride|walk|journey|stick|explore|adventure * together",
     "we could|can|should|might go|leave|team_up|set_out|set_off $|now", "get up|on_your_feet|moving|going",
     "be my guide|companion|escort|guard|bodyguard", "watch|cover|guard my back",
     "keep up $|with_me|with_us", "keep pace", "this way $", "on your feet",
     "stay|stick|keep close|near $|to_me|to_us|by_me|behind|now", "stay|stick by_me|by_my|with_me|with_us",
     "i need you with|beside|by|at|along me|us|my", "do_not|dont stay|wait here"});

// To heal or to tend.
constexpr auto kHeal = std::to_array<std::string_view>(
    {"? heal|cure|bandage|nurse|doctor $",
     "heal|cure|nurse|bandage|revive|restore|patch|stitch|tend|doctor|mend|sew me|us|to_me", "fix me $|up",
     "treat me|us $|now|first|before|for|here",
     "something|anything|some|a|the * to heal|cure|treat|mend|help me|my|this|with_my",
     "help me heal|mend $|up|my|now", "help me stop the|this|my bleeding", "take care of_me",
     "make me well|better|whole", "put it on me",
     "restore|top_up|refill|fill|raise|replenish my|our|some|a * health|hp",
     "heal|cure|bandage|treat|stitch|tend|dress|mend|patch|soothe|numb|ease|sew|nurse|clean|wash * my * <wound>|"
     "<limb>",
     "bind|wrap my * <wound>|<limb>",
     "close|see|look|check|fix|set|stop|lift|draw|pull|take|get|suck|drive|warm * my * <wound>",
     "look at my <limb>", "check|fix|set my <limb>",
     "have|take a|another look|peek|glance at my * <wound>|<limb>",
     "have|take a|another look|peek|glance at this|these <wound>",
     "do|use something|anything|what_you_can|it|that|for|about * my|this|these <wound>|<limb>",
     "help me|us|my with|treat|clean|close|bind|bandage|dress|stitch|wrap * <wound>",
     "help with my|this|these * <wound>",
     "heal|cure|bandage|treat|stitch|tend|dress|bind|wrap|mend|patch|soothe|numb|ease|sew|clean|wash|close|see|"
     "look|check|fix|set|stop * this|these|the * wound|wounds|cut|cuts|burn|burns|gash|bite|bleeding|pain|injury|"
     "injuries|bruise|bruises|bone|bones",
     "draw|pull|take|suck|drive|get|lift * this|the|that * pain|poison|venom|rot|curse|arrow|bolt|splinter|thorn|"
     "blade * out|from_me|from_my|off_me|away",
     "bandage|patch|stitch|sew|cure|heal|treat|tend this|these|it|up $|up|for|now|before|with",
     "cure|heal|stop|ease the rot|poison|fever|curse * me|my",
     "cast|say|sing|use|try|work|do|throw|apply|put|rub|spread|brew|make|spare|pray a|an|some|any|your|that|the|"
     "more|one * <cure>",
     "give|get|fetch|find|bring|make|hand|brew me|us * <cure>",
     "cast|do|try|say|sing something|anything|a_spell * heal|heals|mend|mends|cure|help", "heals|heal * that_heals",
     "pray|chant|sing over|for my * wound|wounds",
     "brew|give|make|mix|get me|us * for * fever|pain|poison|rot|wound|wounds",
     "i need|want|could_use|require * <cure>|healer|medic|patching|stitches",
     "lay|put|place your * hands|hand * heal|pain|wound|wounds"});

// To hold, to touch.
constexpr auto kHold = std::to_array<std::string_view>(
    {"hug|embrace|kiss|cuddle|snuggle|caress|comfort|cradle|hold|squeeze|tickle|massage|catch|poke|pat|stroke|"
     "touch|scratch|warm|slap|carry me|us",
     "? hug|embrace|kiss|cuddle|snuggle $", "hug|kiss|cuddle|snuggle it|with|up",
     "can|could|shall we hug|kiss|embrace|cuddle", "can|could|shall we dance $|together|now|here|with|a|for",
     "if i|we hold|held * your <body>",
     "if i|we hold|held|hug|hugged|kiss|kissed|embrace|embraced|touch|touched|cuddle|cuddled you",
     "let us hug|kiss|embrace|cuddle|dance|hold_hands|shake_hands",
     "hold|grab|squeeze|shake|clasp|kiss|pat|stroke|rub|touch|massage|cradle|caress|clap|press|ruffle|brush|warm|"
     "put|lay|place|rest|lean|wrap|throw|slide|link|lock|join * my|your|yours|mine|our|both_my|in_yours|"
     "me * <body>",
     "take my|both_my|our|me_in|me_into * <body>", "hold|take|shake this|these hand|hands|arm|arms",
     "scratch|rub|pat|clap|slap|stroke|massage my|me * back", "hold|link|lock|join|shake|clasp hands|arms",
     "clap me", "shake on", "lean|hold on_me|onto_me|on_to_me",
     "give|lend|spare|grant|share me|us * <hug>|pat_on|squeeze|your_hand|your_hands|your_arm|your_arms|shoulder_rub",
     "i|we have|get|need|want|steal|claim|use|could_use|would_like|will_take|will_have a|an|one|some|your|another|"
     "that * <hug>",
     "can|could|may|might i|we have|get|steal|claim|use|ask_for * <hug>",
     "can|could|may|might i|we hold|hug|kiss|embrace|touch|cuddle|pet|stroke you|your",
     "a|one|another|just_one|one_last|a_little * hug|kiss|embrace|cuddle|peck",
     "let me|us hold|hug|kiss|touch|embrace|stroke|pet|cuddle * you|your",
     "let me|us lean|rest|lie|lay|cry|sleep * on|in|against|beside|by you|your",
     "can|could|may|might|if i|we lean|leaned on|against you $",
     "can|could|may|might|if i|we lean|leaned on|against your * <body>",
     "can|could|may|might|if i|we rest|rested|lay|laid my head on|in|against your",
     "can|could|may|might|if i|we put my arm|arms|hand|hands|head * around|on|in|against you|your",
     "of a|an|one|another * <hug> $|from_you|for_me|first|before|then|now",
     "i|we lean|rest|lie|lay|sleep|sit * on|in|against your|you", "high five", "fist bump",
     "come|move|sit|lie|lay|get close|closer|beside|next * hold|hug|kiss|me|to_me|touch|shoulders|shoulder",
     "dance with me", "tuck me", "bring it in", "wipe|dry my tears|eyes|cheeks|cheek|face|brow|forehead"});

// To lend, or to give for nothing.
constexpr auto kLend = std::to_array<std::string_view>(
    {"lend|loan me|us|your|a|some|it|that|the|one", "? loan|borrow $", "i|we borrow", "i will borrow",
     "can|could|may|might i|we borrow", "let me|us borrow", "borrow your|a|some|that|the|it",
     "<give>|share|spot me|us * runes|rune|coin|coins", "<give>|leave me|us|over your",
     "hand|gift|donate|surrender|drop your|over", "give your * to_me|to_us|away|over",
     "<give>|leave me|us * of_yours|in_your|on_your|you_are_wearing|youre_wearing|around_your|round_your",
     "<give>|leave me|us * one_of|some_of|lock_of your",
     "hand|pass|toss|throw|slip|spare|chuck|spot|fork me|us|over a|an|some|that|one|two|any",
     "hand|pass|toss|throw|slip|chuck me|us the", "hand over the",
     "hand|pass|toss|throw it|that|them|this|your|the * over|here|to_me",
     "give it|that|them here|over|to_me $|now", "give|hand|pass me|us that|this|it|those|these $|now",
     "part with", "fork over", "give me|us * <thing>",
     "give|slip|hand|pass|gift me|us something|anything $|nice|good|useful|for|to_eat|to_drink|to_wear",
     "can|could|may|might i|we have that|this|it|those|these $",
     "can|could|may|might i|we have some|a|an|any|the * <thing>",
     "anything|something|some|a * give|spare|gift * me|free|away",
     "spare a|an|some|any|few|one|two * me|us|$|to|for",
     "if i|we have|keep|take|get|use|wear|hold|try|had|kept|took|used|wore|tried your|one_of_your|some_of_your",
     "if i|we borrow|borrowed", "? i|we can|could|might have|borrow|keep|use|wear your|one_of_your|some_of_your",
     "? i|we can|could|might borrow your|that|it|one|some_of_your",
     "? a|an|any|some|something|anything|one|more * to_spare|you_can_spare|you_could_spare|i_can|i_could have|borrow|"
     "$|me|for",
     "can|could|may|might i|we keep that|this|it|the * for_the_night|for_a_while|for_a_day|for_the_day|for_tonight|"
     "for_now",
     "can|could|may|might|shall i|we take * off_your_hands",
     "i would|want like_to|love_to|to have|keep|take|use|wear|hold|try your|one_of_your|some_of_your",
     "<give> me|us something|anything from|of|out_of your",
     "let me|us have|keep|take|use|wear|hold|try|try_on * your",
     "let me|us have|keep|take|use|wear that|this|it $|for|now|<thing>",
     "let me|us have|keep|use|wear that|this|those|these * <thing>",
     "let me|us have|keep|take|use|wear the|some|a|an|one * <thing>|you_are|youre|of_yours",
     "can|could|may|might i|we have|keep|take|get|use|wear|try_on your|one_of_your|some_of_your",
     "i want|need|will_take|would_like your", "i want that|this|the * you_are|youre|your", "share your|some|a",
     "<give>|leave me|us * free|no_charge|on_the_house|keepsake|remember_you|token|souvenir|nothing_in_return",
     "can|could|may|i i|we|have * for_free|as_a_gift|as_a_keepsake", "take it off $"});

constexpr auto kLists = std::to_array<std::pair<std::string_view, std::string_view>>({
    {"<wound>",
     "wound|wounds|cut|cuts|injury|injuries|burn|burns|bleeding|gash|bite|fever|poison|rot|frostbite|bone|"
     "bones|ribs|bruise|bruises|hurt|hurts|pain|ache"},
    {"<limb>", "flesh|limb|leg|legs|knee|ankle|arm|shoulder|side|foot|hand|eyes|head|back"},
    {"<hurt>",
     "hurt|wounded|bleeding|injured|poisoned|dying|burned|burnt|stabbed|bitten|sick|sore|bruised|cut|broken|numb|"
     "swollen|rotting|infected|torn|shattered"},
    {"<cure>",
     "heal|healing|cure|remedy|remedies|salve|medicine|bandage|bandages|antidote|first_aid|balm|tonic"},
    {"<hug>",
     "hug|hugs|kiss|kisses|embrace|cuddle|cuddles|snuggle|smooch|peck|handshake|high_five|fist_bump|massage"},
    {"<body>",
     "hand|hands|arm|arms|shoulder|shoulders|forehead|cheek|cheeks|lap|chest|fingers|brow|face|hair|neck|"
     "lips|feet|head"},
    {"<thing>",
     "runes|rune|coin|coins|money|cash|gold|item|items|potion|potions|flask|flasks|food|water|drink|weapon|"
     "weapons|sword|armor|armour|shield|gear|stuff|loot|key|keys|gift|present|goods|supplies|arrows|bread|"
     "ring|talisman|amulet|staff|blade|axe|bow|dagger|spear|hammer|helm|cloak|torch|lantern|map|book|scroll|"
     "needle|bell|stone|stones|meat|berries|herbs"},
    {"<give>",
     "give|hand|pass|toss|throw|slip|spare|grant|gift|donate|chuck"}});

// Who says that they are hurt, wherever in the line, and asks for help in words that name no wound.
constexpr auto kHurt = std::to_array<std::string_view>(
    {"i am|feel|got|was|have_been <hurt>", "ive been|got <hurt>",
     "i am|feel|got|was badly|very|so|sorely|gravely|terribly|too|still|already <hurt>",
     "my * leg|legs|knee|ankle|arm|arms|shoulder|foot|feet|hand|hands|head|back|eyes|ribs|bones|wound|wounds "
     "is|are|feels|feel|got|looks * <hurt>",
     "my * leg|legs|knee|ankle|arm|arms|shoulder|foot|feet|hand|hands|head|back|eyes|ribs|bones|wound|wounds "
     "hurts|hurt|aches|ache|burns|stings|bleeds",
     "it hurts so|badly|here|everywhere|a_lot|can|could|will|would|help",
     "everything|all_of_me hurts|aches|burns help|can|could|will|would|so",
     "bit|clawed|stung|stabbed|burned|burnt|poisoned me", "wont|will_not|doesnt_want_to stop bleeding"});
constexpr auto kHelp = std::to_array<std::string_view>(
    {"help $|out|me_out|me|us $|with_it|with_this|with_that", "do $|for_me|about_it|about_this|about_that",
     "something|anything for it|this|that|me", "a|an|any|some <cure>",
     "do something|anything|what_you_can $|about_it|about_this|about_that|for_me|for_it",
     "fix|set|heal|mend|treat|close|bind|cure|clean|see_to|look_at|tend|tend_to|bandage|stitch it|that|this|them $|"
     "up|for"});

// Words that make it another matter: a fight they may be called to, which the game has its own way for;
constexpr auto kFight = std::to_array<std::string_view>(
    {"battle", "boss", "call", "defeat", "duel", "fight", "fighting", "kill", "slay", "summon", "summoned"});
// a tale to be led through;
constexpr auto kTelling = std::to_array<std::string_view>(
    {"history", "lesson", "lessons", "recipe", "stories", "story", "summary", "tale", "tales"});
// a threat ("touch me again and I will kill you"), wherever in the line;
constexpr auto kThreat = std::to_array<std::string_view>(
    {"dare", "dead", "kill", "regret"});
// what is told and not done;
constexpr auto kTold = std::to_array<std::string_view>(
    {"account", "advice", "answer", "answers", "clue", "clues", "description", "detail", "details", "directions",
     "example", "examples", "explanation", "guess", "hint", "hints", "history", "lesson", "lessons", "minute",
     "moment", "name", "names", "news", "opinion", "reason", "reasons", "recipe", "second", "secret", "secrets",
     "stories", "story", "summary", "tale", "tales", "thoughts", "tip", "tips", "truth", "word", "words"});
// a trade or a lesson;
constexpr auto kTrade = std::to_array<std::string_view>(
    {"buy", "cost", "exchange", "learn", "pay", "price", "sell", "swap", "teach", "trade", "upgrade"});
// and what one gives and has still.
constexpr auto kNoThing = std::to_array<std::string_view>(
    {"aid", "attention", "bit", "blessing", "break", "burden", "chance", "company", "consent", "consideration",
     "counsel", "courage", "ear", "ears", "experience", "eyes", "faith", "fears", "feelings", "forgiveness",
     "friendship", "guidance", "hand", "head", "heart", "help", "hope", "knowledge", "leave", "lecture", "life",
     "little", "look", "love", "loyalty", "memories", "memory", "mercy", "pardon", "patience", "permission", "pity",
     "place", "plan", "plans", "protection", "respect", "rest", "sign", "song", "speech", "strength", "support",
     "thought", "time", "trust", "while", "wisdom"});
// What one gives of oneself, or says, right after "your".
constexpr auto kOwn = std::to_array<std::string_view>(
    {"all", "allegiance", "anger", "approval", "assurance", "back", "best", "dream", "dreams", "excuses", "fate",
     "future", "grief", "hatred", "idea", "ideas", "insight", "insults", "jokes", "joy", "judgement", "judgment",
     "lies", "mind", "nonsense", "number", "oath", "offer", "orders", "pain", "past", "praise", "promise", "rage",
     "reply", "revenge", "riddles", "sarcasm", "sermon", "sermons", "service", "services", "side", "silence",
     "skill", "skills",
     "sorrow", "sorrows", "talent", "tears", "thanks", "threats", "tongue", "troubles", "verdict", "view", "views",
     "vision", "voice", "vow", "wishes", "worries", "worst"});

// Sayings and turns of talk that begin as an asking does. To go: over the talk again, or back to a time;
constexpr auto kNotGo = std::to_array<std::string_view>(
    {"way|path|road to do|use|make|cook|win|live|be|cast|wield|become|fight|beat|open|solve|get_stronger",
     "to when|what|before|the_day|the_days|the_time|that_day|that_night|speed|date|the_beginning|"
     "the_start|the_point|the_main_point|the_topic|the_question|the_matter|the_subject|business|where_we_were|"
     "where_we_left|where_you_were|where_you_left",
     "go|run|walk|take|guide * over|through it|again|what|everything|how|why|the_plan|the_details|your_plan",
     "go over that|this $|again"});
// to hold: one's own hands and head, or somebody to their word;
constexpr auto kNotHold = std::to_array<std::string_view>(
    {"your * <body> up|high|off|down|away|together|still",
     "hold|catch me|us back|up|later|if|responsible|accountable|to_it|to_that|to_this|to_my"});
// to lend: what is the Tarnished's own.
constexpr auto kNotLend = std::to_array<std::string_view>(
    {"<give>|lend me|us back|my|our|what_is_mine|whats_mine", "<give>|lend me|us * back $",
     "let me|us use|wear this|these",  // what they hold themselves
     "keep that|this|it in_mind|quiet|secret|between|to_myself|going"});

bool one_of(std::string_view word, std::span<const std::string_view> words) {
  return std::find(words.begin(), words.end(), word) != words.end();
}

bool any_of_these(std::span<const std::string_view> words, std::span<const std::string_view> list) {
  return std::any_of(words.begin(), words.end(), [&](std::string_view w) { return one_of(w, list); });
}

// The part of `text` up to `mark`, which `text` then goes past.
std::string_view cut(std::string_view& text, char mark) {
  const std::size_t at = std::min(text.find(mark), text.size());
  const std::string_view part = text.substr(0, at);
  text.remove_prefix(std::min(at + 1, text.size()));
  return part;
}

// Where the words of one choice end that stand at `from`, `_` between them; nothing where they don't.
std::optional<std::size_t> after(std::string_view choice, std::span<const std::string_view> words, std::size_t from) {
  while (!choice.empty()) {
    if (from >= words.size() || words[from] != cut(choice, '_')) return std::nullopt;
    ++from;
  }
  return from;
}

// Where in `words` a sign ends that begins at `from`; nothing where it doesn't stand there.
std::optional<std::size_t> match(std::string_view sign, std::span<const std::string_view> words, std::size_t from) {
  if (sign.empty()) return from;
  std::string_view rest = sign;
  std::string_view token = cut(rest, ' ');
  if (token == "*") {
    for (std::size_t i = from; i <= std::min(from + 5, words.size()); ++i) {
      if (const auto end = match(rest, words, i)) return end;
    }
    return std::nullopt;
  }
  while (!token.empty()) {
    const std::string_view choice = cut(token, '|');
    if (choice == "$") {
      if (from == words.size()) return match(rest, words, from);
      continue;
    }
    const auto list = std::find_if(kLists.begin(), kLists.end(), [&](const auto& l) { return l.first == choice; });
    std::string_view items = list != kLists.end() ? list->second : choice;
    while (!items.empty()) {
      const auto at = after(cut(items, '|'), words, from);
      if (!at) continue;
      if (const auto end = match(rest, words, *at)) return end;
    }
  }
  return std::nullopt;
}

bool stands_in(std::string_view sign, std::span<const std::string_view> words) {
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (match(sign, words, i)) return true;
  }
  return false;
}

// The line in small letters, its apostrophes gone ("don't" is "dont"), a full stop at every mark that ends a piece of
// it and a space at any other.
std::string flat(std::string_view line) {
  std::string out;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i] >= 'A' && line[i] <= 'Z' ? static_cast<char>(line[i] - 'A' + 'a') : line[i];
    const std::string_view here = line.substr(i);
    if (c == '\'' || here.starts_with("\xE2\x80\x99")) {  // the typographer's apostrophe
      if (out.ends_with(" we") && here.substr(c == '\'' ? 1 : 3).starts_with("re")) out += " a";  // no "were"
      if (c != '\'') i += 2;
    } else if (here.starts_with("\xE2\x80\x94")) {  // a dash
      out += '.';
      i += 2;
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      out += c;
    } else {
      out += std::string_view(".!?;:()\n\",").find(c) != std::string_view::npos ? '.' : ' ';
    }
  }
  return out;
}

// The words of a stretch of it, a few that players shorten written out, and those that only soften gone.
void read(std::string_view text, Words& out) {
  static constexpr auto kShort = std::to_array<std::pair<std::string_view, std::string_view>>(
      {{"u", "you"}, {"ya", "you"}, {"ur", "your"}, {"em", "them"}, {"gimme", "give me"}, {"lemme", "let me"},
       {"wanna", "want to"}, {"lets", "let us"}, {"ill", "i will"}, {"id", "i would"}, {"youd", "you would"},
       {"im", "i am"}, {"plz", ""}, {"pls", ""}, {"please", ""}, {"really", ""}, {"rn", ""}});
  while (!text.empty()) {
    const std::string_view word = cut(text, ' ');
    if (word.empty()) continue;
    const auto in = std::find_if(kShort.begin(), kShort.end(), [&](const auto& s) { return s.first == word; });
    if (in == kShort.end()) {
      out.push_back(word);
      continue;
    }
    for (std::string_view full = in->second; !full.empty();) out.push_back(cut(full, ' '));
  }
}

// Whether a piece asks for an answer. "Do me a kindness", "Do you mind ...", "Do you want to ...", "Do you have ... for
// me", "Are you coming?" and "Why don't you ..." don't.
bool a_question(std::span<const std::string_view> words) {
  if (!one_of(words[0], kQuestion)) return false;
  static constexpr auto kNone = std::to_array<std::string_view>(
      {"do me|that|some|your|a|the", "do you mind|have|got", "do you want|wish|care|like to",
       "are you coming", "are you willing|ready|free|able to", "why dont|not you", "why not", "how about",
       "what can|could you do $|for_me|about_it|about_this", "is there any|a chance|way you|i|we",
       "is there anything|something you can|could", "do something|anything|what",
       "is it all_right|alright|okay|ok|fine if", "have you a|an|any|some|something|anything"});
  return std::none_of(kNone.begin(), kNone.end(), [&](std::string_view s) { return match(s, words, 0).has_value(); });
}

struct Signs {
  AskedDeed deed;
  std::span<const std::string_view> signs;
};
constexpr auto kSigns = std::to_array<Signs>(
    {{AskedDeed::Heal, kHeal}, {AskedDeed::Hold, kHold}, {AskedDeed::Lend, kLend}, {AskedDeed::Go, kGo}});

// "Your word", "your excuses": what one gives of oneself. "Your best" is, and "your best sword" isn't.
bool of_oneself(std::span<const std::string_view> piece) {
  static constexpr auto kAlone = std::to_array<std::string_view>({"all", "best", "worst"});
  for (std::size_t i = 0; i + 1 < piece.size(); ++i) {
    if (piece[i] != "your") continue;
    const std::string_view next = piece[i + 1];
    if (one_of(next, kAlone) && i + 2 < piece.size()) continue;
    if (one_of(next, kOwn) || one_of(next, kNoThing)) return true;
  }
  return false;
}

bool any_sign(std::span<const std::string_view> signs, std::span<const std::string_view> words) {
  return std::any_of(signs.begin(), signs.end(), [&](std::string_view s) { return stands_in(s, words); });
}

bool begins(std::span<const std::string_view> signs, std::span<const std::string_view> words) {
  return std::any_of(signs.begin(), signs.end(), [&](std::string_view s) { return match(s, words, 0).has_value(); });
}

// The deed one piece asks for. `whole` is every word of the line, and `hurt` whether it tells of a wound of theirs.
AskedDeed in_piece(std::span<const std::string_view> piece, std::span<const std::string_view> whole, bool hurt) {
  // The piece as it stands, then with its courtesies off, then with its words of asking off, and so on.
  struct Form {
    std::span<const std::string_view> words;
    bool asked;
  };
  std::vector<Form> forms = {{piece, false}};
  std::span<const std::string_view> words = piece;
  bool asked = false;
  for (int turn = 0; turn < 6; ++turn) {
    while (!words.empty() && one_of(words[0], kCourtesy)) words = words.subspan(1);
    forms.push_back({words, asked});
    std::size_t end = 0;
    for (const std::string_view a : kAsking) end = std::max(end, match(a, words, 0).value_or(0));
    if (end == 0) break;
    words = words.subspan(end);
    asked = true;
    forms.push_back({words, asked});
  }
  for (const Signs& s : kSigns) {
    switch (s.deed) {
      case AskedDeed::Go:
        if (any_of_these(piece, kFight) || any_of_these(piece, kTelling) || any_sign(kNotGo, piece)) continue;
        break;
      case AskedDeed::Hold:
        if (any_of_these(whole, kThreat) || any_sign(kNotHold, piece)) continue;
        break;
      case AskedDeed::Lend:
        if (any_of_these(whole, kTrade) || stands_in("for * runes|rune|coin|coins", piece)) continue;
        if (stands_in("here is|are * runes|rune|coin|coins", whole)) continue;
        if (of_oneself(piece) || any_sign(kNotLend, piece)) continue;
        // "Spare me your pity", and not "spare me some runes".
        if (stands_in("spare me|us your|the|all|this|that", piece) && !stands_in("<thing>", piece)) continue;
        [[fallthrough]];
      default:
        if (any_of_these(piece, kTold) || any_of_these(piece, kTrade)) continue;
    }
    for (const Form& f : forms) {
      if (f.words.empty() || match("do you", f.words, 0)) continue;
      if (s.deed == AskedDeed::Lend &&
          any_of_these(f.words.subspan(1, std::min<std::size_t>(4, f.words.size() - 1)), kNoThing)) {
        continue;
      }
      const bool may = f.asked || std::ranges::equal(f.words, whole);
      for (std::string_view sign : s.signs) {
        if (sign.starts_with("? ")) {
          if (!may) continue;
          sign.remove_prefix(2);
        }
        if (match(sign, f.words, 0)) return s.deed;
      }
      if (hurt && s.deed == AskedDeed::Heal && begins(kHelp, f.words)) return s.deed;
    }
  }
  return AskedDeed::None;
}

// What lets go of a deed that was refused, or turns to something else.
constexpr auto kLetsGo = std::to_array<std::string_view>(
    {"never mind", "nevermind|nvm", "forget it|that|about", "no worries|problem|matter", "thanks|thank|thx|cheers|ty",
     "bye|goodbye|farewell|cya", "see you|ya $|around|later|soon|then|tomorrow", "good night|day|luck|evening|morning",
     "safe days|travels|roads|journey", "fair enough|point|play", "suit|please yourself",
     "i understand|get_it|see $|now|why|well|then|that", "understood|noted|understandable", "your loss|choice $|then",
     "as you wish|like|say", "so be it", "makes sense", "no harm done", "worth a|the try|shot|asking",
     "i am off|leaving|going|fine|sorry|good $|now|then", "do_it|go|walk|manage|find|heal|make * myself",
     "on my own", "by myself", "maybe later|another", "another time|day",
     "only|just joking|kidding|asking|wondering|curious|checking|teasing|testing|messing", "goodnight|hello|greetings",
     "got it $", "my name is", "i am called", "i found|saw|heard|met|killed|slew|bought|beat|fought", "raining|snowing",
     "i have a question",
     "i was|am joking|kidding|teasing", "anyway|anyhow", "changing the subject", "something else", "speaking of",
     "teach|sell|explain * me|us", "point me|us", "i will|would take|have a|an|some|the", "do not|dont think|mind|"
     "worry", "was weird|silly|rude|stupid|a_joke", "useless|whatever|pathetic|typical|lol|lmao|haha $", "instead",
     "come to think", "promise me|you", "wait here|for_me|for_us", "shut up", "i could use", "guess i",
     "i will just", "you are|were|might_be|may_be * right $", "youre * right $", "a shame|pity"});

// The same but for what is done together ("I'll go with you then.", "I'll make it worth your while.", or "Tell me you
// can").
constexpr auto kLeaves = std::to_array<std::string_view>(
    {"i will|can|could|should|must|have_to|guess_i_will go|find|walk|ask|look|try|keep|wait|make|manage|be_off|head|"
     "leave|handle|figure|come_back|do_it|get|see|be_going|be_on_my_way|rest|be_fine|live|survive",
     "tell * me|us"});
constexpr auto kTogether = std::to_array<std::string_view>(
    {"with|for|without you", "your while", "you safe", "tell me you"});

// Whom a line that presses speaks of, or how little it asks.
constexpr auto kOfThem = std::to_array<std::string_view>(
    {"you", "your", "yours", "yourself", "u", "ur", "i", "me", "my", "mine", "myself", "we", "us", "our", "please",
     "pls", "plz", "just", "only", "come", "once", "little", "moment", "minute", "minutes", "second", "bit", "few",
     "nobody", "even", "at", "until", "till", "but", "or", "and", "because", "youre", "youll", "youve", "ive", "im",
     "stop", "dont", "give", "try", "one", "anyway"});

// The same at a line's beginning, and nowhere else ("just once, ok?" presses).
constexpr auto kAccepts = std::to_array<std::string_view>(
    {"alright|fine|ok|okay|right|fair|sure|very_well|well|yes|yeah $|then|if_you|ill|i|enough"});

// What still presses for it though it opens as a question does.
constexpr auto kStillAsks = std::to_array<std::string_view>(
    {"what if", "what would|will|could|can|might|does * take|convince|persuade|change|cost|hurt|harm|happen",
     "what harm|difference", "what is|are * stopping|harm|problem|big_deal|afraid|scared|worried|so_hard|so_bad",
     "whats * stopping|harm|problem|big_deal|so_hard|so_bad|it_to_you",
     "what do|would|will you want|need|ask|take|like $|for_it|for_that|in_return|in_exchange|from_me",
     "what do|have you * lose",
     "what about just|only|a|one|half|for", "what kind|sort of", "how about", "how come", "how much $|do_you|would_you|"
     "will_it|for_it|for_them|to", "how can|could|dare you", "how hard|long can|could|would|will|is_it",
     "how will|would|am i",
     "who will|would|is * know|see|tell|help|notice|care|else|going_to", "who else", "when $|then|will|would|can|could",
     "why $|not|wont|cant|dont|ever_not", "why are|is you|it|that so|being|too|like|such|hard|a_problem",
     "why would|must you not|say_no|refuse", "where is|has your", "wheres your",
     "do it|this|that|me|something|what|your|as|not",
     "do you * want_me|hate|not|really|even|no|think_i|enjoy|need_me|care",
     "do i|we have|need|look|not|really|deserve|get", "did i|we * offend|do|say|wrong|not",
     "have|has mercy|pity|a_heart|some_heart|you_no|you_not|you_never|i_not|faith",
     "is|was|are|were it|that|this|you|there|we|i * sure|certain|serious|scared|afraid|joking|kidding|really|not|no|"
     "because|final|all|too|so|nothing|anything_i|any_way|a_way|way|chance|enough|much_to_ask|always|friends",
     "will|would|can|could|wont you|it|we * at_least|not|just|try|really|kill|hurt|matter|change|help|come|do_it|"
     "do_that|reconsider|rather", "can|could|may|might i|we * pay|offer|give|trade|convince|persuade|change|beg|owe|"
     "make_it"});

}  // namespace

bool presses_on(std::string_view line) {
  static constexpr auto kOpens = std::to_array<std::string_view>(
      {"what", "whats", "where", "wheres", "who", "whos", "whose", "whom", "which", "when", "how", "hows", "why", "do",
       "does", "did", "is", "are", "was", "were", "am", "has", "have", "had", "can", "could", "would", "will", "may",
       "might", "should", "shall"});
  const std::string text = flat(line);
  Words whole;
  bool any = false;
  bool of_them = false;
  for (std::string_view rest = text; !rest.empty();) {
    const std::string_view piece = cut(rest, '.');
    any = any || piece.find_first_not_of(' ') != std::string_view::npos;
    Words words;
    read(piece, words);
    whole.insert(whole.end(), words.begin(), words.end());
    std::span<const std::string_view> left = words;
    while (!left.empty() && one_of(left[0], kCourtesy)) left = left.subspan(1);
    // "Just a moment, did you hear that noise?" One piece that asks for something else is enough.
    const bool asks = !left.empty() && one_of(left[0], kOpens);
    if (asks && !begins(kStillAsks, left)) return false;
    of_them = of_them || asks || (words.empty() && any) || (!left.empty() && (left[0] == "it" || left[0] == "its")) ||
              std::any_of(words.begin(), words.end(), [](std::string_view w) { return one_of(w, kOfThem); });
  }
  if (any_sign(kLeaves, whole) && !any_sign(kTogether, whole)) return false;
  return any && of_them && !begins(kAccepts, whole) && !any_sign(kLetsGo, whole);
}

AskedDeed asked_deed(std::string_view line) {
  const std::string text = flat(line);
  std::vector<Words> stretches;
  Words whole;
  for (std::string_view rest = text; !rest.empty();) {
    Words words;
    read(cut(rest, '.'), words);
    whole.insert(whole.end(), words.begin(), words.end());
    if (!words.empty() && !a_question(words)) stretches.push_back(std::move(words));
  }
  // Asked once a line and not once a piece. "My head hurts from your words" is no wound.
  const bool hurt = any_sign(kHurt, whole) && !any_of_these(whole, kTold);
  // "Come here and hold me" is two pieces.
  static constexpr auto kJoins = std::to_array<std::string_view>({"and", "then", "so", "but", "or"});
  for (const Words& words : stretches) {
    for (std::size_t from = 0; from < words.size();) {
      std::size_t to = from;
      while (to < words.size() && !one_of(words[to], kJoins)) ++to;
      if (to > from) {
        const AskedDeed deed = in_piece(std::span(words).subspan(from, to - from), whole, hurt);
        if (deed != AskedDeed::None) return deed;
      }
      from = to + 1;
    }
  }
  return AskedDeed::None;
}

}  // namespace en::core
