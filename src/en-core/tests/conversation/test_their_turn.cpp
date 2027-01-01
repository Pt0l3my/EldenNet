// Whose turn a reply is (their_turn.hpp; the owner, 2026-12-28; O287): what offers or asks something of the Tarnished,
// which lines ask for that, and the sentence in the prompt. Every line is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/their_turn.hpp"

using namespace en::core;

namespace {

using Seeks = std::vector<std::string>;
const Seeks kNone;
const Seeks kSpoon = {"Have her silver spoon back from the thief on the hill", "Hear how the harvest went"};

}  // namespace

TEST_CASE("their turn: goods offered, help asked for and a way shown are taken, by their words") {
  for (const char* line :
       {"I've arrows and a shield, should you need them.", "Looking to buy?", "One for you?", "See anything you fancy?",
        "Arrows, knives, a shield.", "Would you fetch it for me?", "Will you do it?", "Bring me the lamp.",
        "So bring it back to me.", "If you could carry a letter.", "If only somebody went up there.",
        "I\xE2\x80\x99" "d be so grateful.", "Have a look.", "Better buy a torch before dark.", "Shall I show you the way?",
        "So what'll it be?", "I've knives for sale.", "Take a few, they're cheap.", "I'll gladly mend it.",
        "The blade will break, should it need the work.", "If there's no need of my craft, we can talk of rain.",
        "You'll need a rope first, for that climb."}) {
    CHECK_MESSAGE(offers_or_asks(line, kNone), std::string(line));
  }
}

TEST_CASE("their turn: a greeting, a tale or a question out of interest offers nothing") {
  for (const char* line :
       {"Good day, friend. The fire's free to sit by.", "I'm waiting, that's all.", "What brings you here?",
        "Did you sleep at all?", "You can see me? I meant no harm by it.", "He sold the shield long ago.",
        "I find it cold here at night.", "Would you believe it?", "If you like.", "It took me a year to come this far.",
        "The knife was my father's.", "I'd gladly sleep a week.", "They need no help from anyone.",
        "You'll see it from the hill.", "", "...", "?!"}) {
    CHECK_FALSE_MESSAGE(offers_or_asks(line, kNone), std::string(line));
  }
}

TEST_CASE("their turn: what the persona would have of them is named by the thing itself") {
  CHECK(offers_or_asks("It was a silver thing, that spoon.", kSpoon));
  CHECK(offers_or_asks("Spoons like mine are rare.", kSpoon));
  CHECK_FALSE(offers_or_asks("There's a thief on the hill.", kSpoon));       // not where it is, or with whom
  CHECK_FALSE(offers_or_asks("The harvest went badly, they say.", kSpoon));  // wants to hear, not to have
  CHECK_FALSE(offers_or_asks("It was a silver thing, that spoon.", kNone));
  CHECK(offers_or_asks("A spare wheel would do.", Seeks{"Be given a spare wheel, should one turn up"}));
  CHECK_FALSE(offers_or_asks("Well now.", Seeks{"", "Have", "Have this stranger go"}));
}

TEST_CASE("their turn: a line of their own after an offer, and not one that asks for it") {
  const std::string offer = "I've arrows and a shield, should you need them.";
  for (const char* line : {"I had a dream about a white bird.", "Did it rain here last night?", "Good evening.",
                           "My brother used to sing.", "I should be going."}) {
    CHECK_MESSAGE(their_turn(line, offer, kNone), std::string(line));
  }
  for (const char* line : {"How much would that cost me?", "What do you sell?", "Show me your wares.", "What have you got?",
                           "What sort of arrows?", "Can I help you?", "What do you want of me?", "What would I get for it?",
                           "Is there anything I can do for you?", "Let me buy one."}) {
    CHECK_FALSE_MESSAGE(their_turn(line, offer, kNone), std::string(line));
  }
  CHECK_FALSE(their_turn("I had a dream.", "Good day to you.", kNone));
  CHECK(their_turn("I had a dream.", "My spoon is up there yet.", kSpoon));
  CHECK_FALSE(their_turn("Tell me of the spoon.", "My spoon is up there yet.", kSpoon));
}
