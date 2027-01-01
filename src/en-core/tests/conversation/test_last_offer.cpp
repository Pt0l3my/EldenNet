// An offer of theirs that rests for one reply (last_offer.hpp; Lore's V116 to V119; O287): which replies offer or ask,
// which lines take that up, and when the two come together. Every line is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/last_offer.hpp"

using namespace en::core;

namespace {

Turn they(std::string s) { return {Turn::Who::Tarnished, std::move(s)}; }
Turn own(std::string s) { return {Turn::Who::Persona, std::move(s)}; }

// A ferryman robbed of his oar, a peddler, and a hermit who wants nothing of anybody.
Want ferryman() {
  return want_of(std::vector<std::string>{"Have his oar back from the millers", "Get on with his nets"},
                 "You sit by the landing, robbed of your oar.");
}
Want peddler() { return want_of(std::vector<std::string>{"Sell plain goods to those who come for them"}, ""); }
Want hermit() { return want_of(std::vector<std::string>{"Be left in quiet"}, "You keep to your cell."); }

}  // namespace

TEST_CASE("last offer: what somebody wants is told by its own words, never by the words any want has") {
  CHECK(ferryman().words == want_of(std::vector<std::string>{"Have oar, millers"}, "").words);
  CHECK(want_of(std::vector<std::string>{"Get on with his nets"}, "") == Want{});  // his own business
  CHECK_FALSE(ferryman().sells);
  CHECK(peddler().sells);
  CHECK(want_of({}, "You trade with this Tarnished by the landing.").sells);  // a stage's road tells it too
  CHECK(hermit() == Want{});
  CHECK(want_of({}, "") == Want{});
}

TEST_CASE("last offer: a reply that asks a deed, names the want or offers wares; and any other that does not") {
  for (const char* reply :
       {"Would you fetch my oar?", "If you'd only speak to them.", "If somebody would go to the mill for me.",
        "Bring it here before dark, and I'll row you over.", "I need a strong back.", "I'm looking for my brother.",
        "I've nobody to send.", "The millers have it yet.", "Shall I point you to the mill?",
        "If I had my own again, I'd sing too.", "It\xE2\x80\x99s only my oar I want."}) {
    CHECK_MESSAGE(offers_or_asks(reply, ferryman()), std::string(reply));
  }
  for (const char* reply : {"Arrows, knives, a shield.", "A torch would serve you better than a dream.",
                            "Cheap, too. Looking to buy?", "I've rope by the yard, if you've runes."}) {
    CHECK_MESSAGE(offers_or_asks(reply, peddler()), std::string(reply));
    CHECK_FALSE_MESSAGE(offers_or_asks(reply, hermit()), std::string(reply));  // who sells nothing
  }
  for (const char* reply :
       {"A hard winter, that was.", "I need not say.", "Would you believe it? Snow in the spring.", "Mind the step.",
        "I want nothing of it.", "Could you hear them too?", "So it goes.", ""}) {
    CHECK_FALSE_MESSAGE(offers_or_asks(reply, ferryman()), std::string(reply));
  }
}

TEST_CASE("last offer: a line that asks back, answers or names the matter takes it up; small talk leaves it lie") {
  for (const char* line :
       {"How far is it?", "Is it dangerous?", "What does he look like?", "Why?", "Yes.", "All right.", "I'll do it.",
        "No, I have no time for that.", "What do you need?", "What was it you wanted from me?", "Can I help you somehow?",
        "What should I do?", "How do I get there?", "Where is the mill, and your oar?", "What do you sell?",
        "Who took them?", "That sounds dangerous.", "What did you say?", "Say that again."}) {
    CHECK_MESSAGE(takes_it_up(line, ferryman()), std::string(line));
  }
  for (const char* line :
       {"I had a dream about a white bird.", "It's quiet today.", "Do you like music?", "I miss home.",
        "My feet are soaked through.", "I had a dog once. I miss him.", "That bird has been watching us.",
        "The fog never lifts here, does it?", "Nice fire you have there.", "Good day up there!", "Hello there.",
        "Doesn't it get cold up there at night?", "Is this seat taken?", "There's thunder in the hills.",
        "I can't remember my mother\xE2\x80\x99s face.", "Hello. Are you all right?"}) {
    CHECK_FALSE_MESSAGE(takes_it_up(line, ferryman()), std::string(line));
  }
}

TEST_CASE("last offer: it rests where the talk ends on an offer and no new line takes it up") {
  const std::vector<Turn> talk = {they("Good day."), own("And to you. They took my oar. Would you fetch it?")};
  const auto rests = [&](std::vector<std::string> lines) { return offer_left_lying(talk, lines, ferryman()); };
  CHECK(rests({"I had a dog once."}));
  CHECK_FALSE(rests({"How far is it?"}));
  CHECK_FALSE(rests({"How far is it?", "I had a dog once."}));  // every line since they last spoke
  CHECK_FALSE(rests({}));
  CHECK_FALSE(offer_left_lying({}, std::vector<std::string>{"I had a dog once."}, ferryman()));
  CHECK_FALSE(rests({"My day was good, and the oar is heavy."}));  // the reply's own word
  // One reply alone: once they have spoken of something else, nothing is left to rest.
  const std::vector<Turn> on = {talk[0], talk[1], they("I had a dog once."), own("A good companion, a dog.")};
  CHECK_FALSE(offer_left_lying(on, std::vector<std::string>{"He slept at my feet."}, ferryman()));
}
