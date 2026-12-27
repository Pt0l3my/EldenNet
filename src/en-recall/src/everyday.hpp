#pragma once
// What people say to anybody: prices, the way, the weather, how are you. A line that lies near these is about no memory,
// however near one happens to lie, so what it brings back must lie nearer than it does for other lines
// (Model::bound). In our own words, and none of them from tests/recall, which they are measured with. More kinds of
// small talk make it better; questions about the land made it worse (docs/quarry/log.md, y1.212).
#include <array>
#include <string_view>

namespace en::recall {

inline constexpr auto kEveryday = std::to_array<std::string_view>({
    "What do you sell?", "Show me your wares.", "How much does that cost?", "What is the price of this?",
    "That is too expensive.", "Can you give me a discount?", "I would like to buy some arrows.",
    "I'll take one of those.", "I don't need anything right now.", "I'm only looking around.",
    "Do you buy things as well?", "Do you have any food?", "Can you mend my sword?", "How long will it take?",
    "Can you teach me something?", "The weather is nice today.", "It is cold out here.", "Will it rain tonight?",
    "Hot day, isn't it?", "What time is it?", "When does the sun set?", "How is business?", "How are you today?",
    "Are you well?", "Are you busy?", "You look tired.", "What are you doing here?", "What is your name?",
    "Who are you?", "How old are you?", "Where are you from?", "Do you have a family?", "What do you like to eat?",
    "What is your favourite colour?", "Do you get lonely out here?", "Where am I?", "What is this place?",
    "Which way is the castle?", "How do I get to the next town?", "Is the road safe?",
    "Are there monsters near here?", "What is that tower over there?", "Who lives in that house?",
    "Who built this church?", "Who rules this land?", "Tell me about the war.", "Tell me about this land.",
    "Tell me a story.", "What do you know about dragons?", "What are the stars?",
    "Is there anything beyond the mountains?", "Have you heard any news?", "Any rumours lately?", "Hello there.",
    "Good evening to you.", "Thank you for your help.", "Goodbye, take care.", "See you later.", "All right, fine.",
    "Okay.", "Never mind.", "I see.", "That's funny.", "Wait a moment.", "Nice place you have here.",
    "That's a fine hat.", "Hello, how are you?", "Good to see you again.", "It's me again.", "What's up?",
    "I'm hungry.", "I'm tired.", "I'm lost.", "I'm in a hurry.", "That's interesting.", "I don't understand.",
    "What do you mean?", "Can you help me?", "I need your help.", "Let's go.", "Wait here.", "What should I do?",
    "What do you think?", "Do you like it here?", "Do you ever sleep?", "Can you sing?", "Tell me a joke.",
    "Do you have anything new?", "How many do you have left?", "Is it any good?", "What is it made of?",
    "Where did you get this?", "Can I sit here?", "I have no runes.", "Sorry about that.", "Excuse me.",
    "What is this for?", "Can you hold this for me?", "It smells good here.", "What are you cooking?",
    "What do you do all day?", "Is that your horse?", "Nice armour.", "What happened here?", "Is anybody there?",
    "Good luck.", "You look well.", "Have you eaten?", "It's getting dark.", "Is it always this quiet here?"});

}  // namespace en::recall
