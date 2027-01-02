// What was said before in a talk (said_again.hpp; the owner, 2026-12-28; WHY§2120): the same line put again, a sentence
// that says again what was said, and what the core's own speech makes of both. Every line is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/said_again.hpp"
#include "../snapshots.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

Turn they(std::string s) { return {Turn::Who::Tarnished, std::move(s)}; }
Turn own(std::string s) { return {Turn::Who::Persona, std::move(s)}; }

}  // namespace

TEST_CASE("said again: the same line whatever its marks and small words, never one word, nor one that only points") {
  CHECK(same_line("who wove this rug of yours?", "Who wove this rug of yours"));
  CHECK(same_line("who wove your rug?", "Tell me, who wove your rug?"));
  CHECK(same_line("Who wove your rug?!", "and who wove your rug then?"));
  CHECK(same_line("who are you?", "Who are you?"));
  CHECK(same_line("my mare is gone", "My mare is gone."));
  CHECK_FALSE(same_line("who wove your rug?", "who wove my rug?"));  // of another's
  CHECK_FALSE(same_line("who wove your rug?", "who wove your sail?"));
  CHECK_FALSE(same_line("what is your name?", "what is my name?"));
  CHECK_FALSE(same_line("I trust you now", "I do not trust you now"));
  CHECK_FALSE(same_line("yes", "yes"));  // to two questions
  CHECK_FALSE(same_line("and why?", "why?"));
  CHECK_FALSE(same_line("what is that?", "what is that?"));  // of two things
  CHECK_FALSE(same_line("who was he?", "who was he?"));
  CHECK(same_line("what is that lamp worth?", "what is that lamp worth?"));
  CHECK_FALSE(same_line("", ""));
}

// Lore's e707: read against the questions people do put twice.
TEST_CASE("said again: who asks for more asks for the next thing, and what hangs on the last line is about another") {
  CHECK_FALSE(same_line("Tell me about the ford.", "Tell me more about the ford."));
  CHECK_FALSE(same_line("What can you tell me of the ford?", "What more can you tell me of the ford?"));
  for (const char* line : {"What else do you know?", "Is there anything else to say?", "Tell me more about the ford.",
                           "Do you know another way over?", "What do you mean?", "What do you mean by that?",
                           "How do you know?", "How do you know that?", "Are you sure about that?", "I don't understand.",
                           "What do you think of it?", "Why do you say so?", "What happened then?"}) {
    CHECK_FALSE_MESSAGE(same_line(line, line), std::string(line));
  }
  for (const char* line : {"What do you mean by a black tide?", "How do you know my name?", "Are you sure of the ford?",
                           "What do you think of the abbot?", "Who made the lamp?", "What was my trade?"}) {
    CHECK_MESSAGE(same_line(line, line), std::string(line));
  }
}

TEST_CASE("said again: a line counts as answered once for each time the persona spoke after it") {
  const std::vector<Turn> talk = {they("Good day."), own("And to you."), they("Who wove your rug?"), own("My aunt."),
                                  they("Is the ford open?"), own("Not since the rain."), they("who wove your rug?"),
                                  own("My aunt, long ago.")};
  CHECK(answered_before("Who wove your rug?", {}) == 0);
  CHECK(answered_before("Who wove your rug?", talk) == 2);
  CHECK(answered_before("Is the ford open", talk) == 1);
  CHECK(answered_before("Is the bridge open", talk) == 0);
  // What is only said to them makes no other question of it, in the newest line or in the one before.
  for (const char* line : {"Friend, who wove your rug?", "Who wove your rug, my lord?", "Thank you. Who wove your rug?",
                           "Wren, who wove your rug?", "wren who wove your rug"}) {
    CHECK_MESSAGE(answered_before(line, talk, "Wren") == 2, std::string(line));
  }
  CHECK(answered_before("Wren, who wove your rug?", talk) == 0);  // somebody who isn't spoken to
  CHECK(same_line("Is the ford open, old friend?", "Well met. Is the ford open?"));
  CHECK_FALSE(same_line("Is the ford open, my lord?", "Is my lord at the ford?"));
  // Put twice before one answer: answered once. Not answered at all: no answer to go by.
  const std::vector<Turn> run = {they("Who wove your rug?"), they("Who wove your rug?"), own("My aunt.")};
  CHECK(answered_before("Who wove your rug?", run) == 1);
  const std::vector<Turn> open = {they("Who wove your rug?")};
  CHECK(answered_before("Who wove your rug?", open) == 0);
}

TEST_CASE("said again: a sentence is the same by its words on end, whatever stands around them") {
  const std::vector<Turn> talk = {
      they("Who wove your rug?"),
      own("My aunt, most likely. Only her knots hold like that, though the damp's been hard on it. I've a needle if "
          "you've the coin to mend yours.")};
  const auto again = [&](std::string_view s) { return says_again(s, {}, talk); };
  CHECK(again("My aunt, most likely."));
  CHECK(again("Only her knots hold like that, though the damp's been hard on it."));
  CHECK(again("Aye, only her knots hold like that, though the damp\xE2\x80\x99s been hard on it!"));
  CHECK(again("I've a needle if you've the coin to mend yours."));
  CHECK_FALSE(again("My aunt, as I said."));
  CHECK_FALSE(again("Her knots, I told you: nobody else ties them so."));
  CHECK_FALSE(again("Do you want that needle or not?"));
  CHECK_FALSE(again("My aunt."));  // too short to be anybody's
  CHECK_FALSE(says_again("Who wove your rug?", {}, talk));  // the Tarnished's words, not their own
  CHECK(says_again("My aunt, most likely.", talk, {}));
  CHECK_FALSE(says_again("", {}, talk));
}

TEST_CASE("said again: a short sentence may be somebody's refrain, a long one is none") {
  CHECK(a_refrain("Mind the dark between lamps."));
  CHECK(a_refrain("So it was, and so it shall be."));  // eight
  CHECK_FALSE(a_refrain("Only her knots hold like that, though the damp's been hard on it."));
}

TEST_CASE("said again: who asks to hear it once more may hear it as it was") {
  for (const char* line : {"What did you say?", "Say that again.", "Could you repeat that?", "Pardon?", "What?",
                           "I didn't hear you.", "Sorry?", "Once more, please", "Remind me: who wove your rug?"}) {
    CHECK_MESSAGE(wants_it_again(line), std::string(line));
  }
  for (const char* line : {"Who wove your rug?", "What do you sell?", "You say that every day.", "Say nothing of it.",
                           "I am sorry for your loss.", ""}) {
    CHECK_FALSE_MESSAGE(wants_it_again(line), std::string(line));
  }
}
