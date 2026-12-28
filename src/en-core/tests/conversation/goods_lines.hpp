#pragma once
// Lines people type to a merchant or a teacher, and lines they type to anybody, written by hand before the rule was run on
// them (WHY§2127): what goods_asked() has to say of each. Left out, as no word tells them: whoever wants to sell, and
// those who ask to buy one thing back.

#include <array>
#include <string_view>

namespace en::core::goods_lines {

constexpr auto kGoods = std::to_array<std::string_view>({
    "what u selling", "what do u sell", "whatcha got", "what ya got", "whatcha selling", "what r u selling",
    "got anything good", "got anything good?", "anything good today", "anything good?", "got anything for me?",
    "have you got anything for me", "got anything new in?", "whats in your pack", "what's in the pack?",
    "what's in your bag?", "what do you have there?", "what have you got there", "let's see what you've got",
    "lets see what u got", "lemme see your stuff", "show me your stuff", "show me what u got", "show me the goods",
    "I'll take a look at your wares", "let me look at your goods", "I'd like to have a look", "can i have a look?",
    "can I take a look?", "mind if I look?", "mind if I browse?", "mind if i have a look at what you have",
    "I'm in the market for a new sword", "I could use some arrows", "I could do with a torch", "I'm out of arrows",
    "I'm running low on arrows", "I need smithing stones", "got any smithing stones?", "do you have a crafting kit?",
    "got a crafting kit?", "do you have anything to eat?", "I need something to heal my wounds",
    "got any healing items?", "do you have throwing knives?", "do you sell knives?", "do you have a telescope",
    "how much is the torch?", "how much for the torch", "how much is it", "how much are the arrows",
    "how many runes for the torch?", "how many runes for that?", "what does the torch cost?", "how much runes",
    "how much does it cost", "what's it worth", "i wanna buy something", "wanna trade", "wanna trade?",
    "i wanna trade", "gimme your wares", "lets do business", "let's do some business", "I have runes to spend",
    "I've got runes to spend", "got some runes to spend", "I have 500 runes, what can I get?",
    "what can i get for 500 runes?", "what can I get for my runes?", "take my runes",
    "I'd like to purchase something", "wares please", "your wares, please.", "open the shop", "shop", "trade", "buy",
    "buy stuff", "I want to buy stuff", "sell me something", "sell me a sword", "sell me your best sword",
    "what do you recommend?", "what would you recommend for a beginner?", "which of these should I buy?",
    "what should I buy first?", "what's your best item?", "what's the best thing you have?",
    "is there anything for sale here?", "are you open?", "are you a merchant?", "are you selling anything",
    "you got wares?", "you have wares?", "got wares?", "you sell stuff?", "u sell stuff?",
    "do you have something for me to buy", "can we trade", "sell me an ash of war"});

constexpr auto kLessons = std::to_array<std::string_view>({
    "Can you teach me sorcery?", "teach me sorcery", "teach me something", "teach me a spell",
    "i want to learn magic", "i want to learn sorcery", "I wish to become your pupil", "I want to be your student",
    "can I be your apprentice?", "make me your student", "take me as your pupil", "will you take me on as a pupil",
    "what spells do you know", "what sorceries can you teach", "what can you teach me?", "what do you teach",
    "can you train me?", "train me", "I'd like a lesson", "give me a lesson", "another lesson please", "next lesson",
    "any new spells?", "show me a new spell", "show me your spells", "do you have any prayers to teach",
    "teach me to pray", "I want to learn incantations", "teach me your skills", "learn ashes of war",
    "teach me ashes of war", "Teach me, master.", "master, teach me", "what else can you teach me",
    "I'm ready to learn", "I'm ready for my next lesson", "could you teach me how to cast?", "can i study with you?",
    "instruct me"});

constexpr auto kNeither = std::to_array<std::string_view>({
    "where do you get your stock?", "where did you find these goods?", "who buys your goods?",
    "how is trade these days?", "How's business?", "hows business", "is trade good?", "business good?",
    "is business good", "do you like selling things?", "have you always been a merchant?",
    "Do you trade with the soldiers?", "do you trade with other merchants", "do merchants trade with each other",
    "who taught you sorcery?", "who taught you to sew?", "did you learn sorcery at the academy?",
    "do you teach many pupils?", "do you miss the academy?", "what did you learn at the academy",
    "Who sells maps around here?", "is there a merchant near here?", "where can i buy arrows?",
    "where can I buy a map?", "where can I learn sorcery?", "where do I buy smithing stones",
    "who can teach me sorcery?", "is there someone who teaches incantations?",
    "I bought a torch from another merchant", "another merchant sold me this", "I already have a torch",
    "I have a sword already", "I lost my sword", "I broke my sword", "my sword is broken", "my shield is broken",
    "can you use a sword?", "do you know how to use a bow?", "do you want my sword?", "I like your bow", "nice bow",
    "nice sword", "is that your bow?", "where did you get that sword?", "who gave you that shield?",
    "I need a map of this place", "I need a key to get in", "I need the key to the academy", "do you have a key?",
    "do you have the key to the academy", "Have you seen a key?", "I'm looking for a key to the academy",
    "I'm looking for my sword", "i'm looking for the rold medallion", "do you have any family?",
    "do you have any kin left?", "do you have any friends?", "do you have some time?", "do you have some advice?",
    "do you have any idea where we are?", "what do you have against the soldiers?", "what have you got to lose?",
    "what have you got to say for yourself?", "what do you have to say?", "what do you offer the Erdtree?",
    "what do you want for it?", "what did it cost you?", "what did that cost you?", "how much did that cost?",
    "what's the price of power?", "what is the price of becoming Elden Lord?", "what's the cost of using the flame?",
    "how much time do we have?", "how much do you know?", "how much further is it?", "how much is a life worth?",
    "I need your help", "i need help with a boss", "I'd give anything to see it",
    "is anything here worth fighting for?", "You learn something new every day", "I learn something every day",
    "what can we learn from the past?", "what can I learn from this?", "what did you learn from her?",
    "teach them a lesson", "I'll teach you a lesson", "I'll teach him some manners", "that'll teach you",
    "time will teach me", "show me the way", "show me how to get there", "show me your face", "show me your hand",
    "show me the art of dying", "trade places with me", "I'd trade it all for a home",
    "would you trade this life for another?", "can I trust you?", "can I see your hands?",
    "can we see the castle from here?", "let me see your face", "I want to see your wares burn",
    "the shop in the village is empty", "the trade is dead here", "trade is dead", "your goods are rotten",
    "your wares are junk", "your wares are overpriced", "your prices are too high", "why are your prices so high?",
    "that's a fair price", "that's too expensive", "I can't afford that", "I'll steal your goods",
    "give me your goods or die", "give me everything you have", "hand over your goods", "what if I took your goods?",
    "I'm not buying it", "i dont buy that", "I don't buy your story", "do you buy that story?",
    "are you buying this?", "stock up before the fight", "should I stock up on arrows?",
    "do I need a shield for this fight?", "do you need a sword?", "do I need sorcery to beat her?",
    "sorcery is for cowards", "I use sorcery", "i like sorcery", "I'm a sorcerer", "magic is stupid",
    "is magic allowed here?", "is there magic in this place?", "do you know magic?", "do you know any sorcery?",
    "Can you use magic?", "what's your favourite spell?", "who was your teacher?", "your craft is impressive",
    "what is your craft?", "how long have you had this shop?", "is this your shop?", "how did you get your shop?",
    "who owns this shop?", "do you ever leave this shop?", "nice shop", "nice shop you have here",
    "I like your shop", "I'll come back for the shield", "I'm looking for my friend's bow", "I have a sword for you",
    "I'm carrying a key", "want to trade stories?", "the map is wrong", "is this map right?",
    "is your map any good?", "can you read this map?", "what does this key open?", "what is this key for?",
    "what's that potion?", "will you sell me out?", "you sold me out", "did you sell her the necklace?",
    "who did you sell it to?", "I'd like to buy you a drink", "I came here to trade blows",
    "I need to learn the truth", "I want to learn about the Erdtree", "I want to learn more about you",
    "i want to learn what happened here", "what can I learn here about the war", "can you teach me about the war?",
    "teach me about the Golden Order", "teach me about this land", "can you show me the arts of war"});

}  // namespace en::core::goods_lines
