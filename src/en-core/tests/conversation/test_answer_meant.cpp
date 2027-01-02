// Which answer of the game's a line gives (answer_meant.hpp): by rule, and the call for what no rule tells.
#include "en/core/answer_meant.hpp"

#include <doctest.h>

#include <string>
#include <vector>

namespace {

using en::core::answer_call;
using en::core::answer_meant;
using en::core::answer_of;

using Texts = std::vector<std::string>;

const Texts kPlain = {"Yes", "No"};
const Texts kTurned = {"No, not I", "I will carry it"};
const Texts kDeed = {"Give the lamp away", "Do not give the lamp away"};
const Texts kList = {"See the lamps", "Ask after the ford", "Mend a lamp", "Leave"};

// The place of the answer from 1; 0: no rule tells.
std::size_t meant(std::string_view line, const Texts& answers, std::string_view asks = "Will you do it?") {
  const auto at = answer_meant(line, answers, "Lantern-Keeper", asks);
  return at ? *at + 1 : 0;
}

}  // namespace

TEST_CASE("the answer meant: a plain yes or no, however it is put") {
  for (const char* yes : {"yes", "Yes.", "Yes, please.", "aye", "Aye, my lady", "Of course!", "yes of course", "I do",
                          "I will.", "Yes, I will", "Very well then", "sure", "Yes, Lantern-Keeper", "yes yes",
                          "I suppose so, yes", "All right.", "Yes \xE2\x80\x94 gladly", "it\xE2\x80\x99s a deal"}) {
    CAPTURE(std::string(yes));
    CHECK(meant(yes, kPlain) == 1);
    CHECK(meant(yes, kTurned) == 2);  // the one that refuses stands first here
    CHECK(meant(yes, kDeed) == 1);
  }
  for (const char* no : {"no", "No.", "No, thank you.", "never", "I won't", "I won\xE2\x80\x99t.",
                         "No, I do not", "I would rather not", "Of course not!", "nay", "No, never, Lantern-Keeper"}) {
    CAPTURE(std::string(no));
    CHECK(meant(no, kPlain) == 2);
    CHECK(meant(no, kTurned) == 1);
    CHECK(meant(no, kDeed) == 2);
  }
}

TEST_CASE("the answer meant: what says more than yes or no is no rule's to tell") {
  for (const char* line : {"Yes, but who are you?", "No, of course I will.", "Who are you?", "Yes, if you tell me why.",
                           "I do not know.", "Let me think.", "I would, were it mine.", "Tell me of the ford first.",
                           "What happens if I say yes?", "", "...", "thank you", "Lantern-Keeper", "maybe",
                           "I am not sure", "Not without a lamp", "Not today, friend.", "not yet", "Not now."}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, kPlain) == 0);
    CHECK(meant(line, kDeed) == 0);
  }
  CHECK(meant("Not yet.", {"Yes", "Not yet"}) == 2);  // put off, by an answer's own words
  // Where neither refuses, or both do, a yes says nothing.
  CHECK(meant("yes", {"The ford", "The mill"}) == 0);
  CHECK(meant("no", {"No, not I", "Never"}) == 0);
  CHECK(meant("yes", kList) == 0);
}

TEST_CASE("the answer meant: its number") {
  for (const char* two : {"2", "2.", "two", "number two", "option 2", "the second", "The second one, please.",
                          "I'll take the second one"}) {
    CAPTURE(std::string(two));
    CHECK(meant(two, kList) == 2);
  }
  CHECK(meant("the last one", kList) == 4);
  CHECK(meant("the former", kPlain) == 1);
  CHECK(meant("the latter", kPlain) == 2);
  CHECK(meant("the latter", kList) == 0);
  CHECK(meant("5", kList) == 0);
  CHECK(meant("0", kList) == 0);
  CHECK(meant("I'll take one", kList) == 0);  // of what?
  CHECK(meant("one of each", kList) == 0);
}

TEST_CASE("the answer meant: an answer's own words") {
  CHECK(meant("See the lamps", kList) == 1);  // as a click says them
  CHECK(meant("see the lamps!", kList) == 1);
  CHECK(meant("I would like to see the lamps", kList) == 1);
  CHECK(meant("Leave.", kList) == 4);
  CHECK(meant("Time to leave", kList) == 4);
  for (const char* line : {"I don't want to see the lamps", "Can I see the lamps?", "Why would I mend a lamp",
                           "See the lamps and mend a lamp", "Before I leave tell me who lit this one",
                           "I came all this way over the hills to see the lamps", "lamps"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, kList) == 0);
  }
  CHECK(meant("the ford", {"The ford", "The ford"}) == 0);  // two that can't be told apart
}

TEST_CASE("the answer meant: a question of the Tarnished's own chooses nothing") {
  for (const char* line : {"Yes?", "No?", "Sure?", "The second one?", "2?", "Give the lamp away?"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, kPlain) == 0);
    CHECK(meant(line, kDeed) == 0);
  }
  CHECK(meant("Who lit it?", {"Who lit it?", "Leave"}) == 1);  // the answer asks itself
}

TEST_CASE("the answer meant: an answer's words with any other beside them are no rule's to tell") {
  for (const char* line : {"I would sooner die than give the lamp away", "Only a fool would give the lamp away",
                           "Nobody would give the lamp away", "Should I give the lamp away", "Did she give the lamp away",
                           "You give the lamp away", "I might give the lamp away later", "I could give the lamp away"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, kDeed) == 0);
  }
  for (const char* line : {"I leave that to you", "Leave my horse out of this", "I must leave the lamp here"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, kList) == 0);
  }
  const Texts bargain = {"Accept", "Turn away"};
  for (const char* line : {"I accept nothing from you", "Accept my thanks", "Did they accept"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, bargain) == 0);
  }
  for (const char* line : {"I accept", "I will accept, then", "Very well, I accept, Lantern-Keeper"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, bargain) == 1);
  }
  for (const char* line : {"Let me see the lamps, please", "I want to see the lamps first", "Yes, I'd like to see the lamps"}) {
    CAPTURE(std::string(line));
    CHECK(meant(line, kList) == 1);
  }
}

TEST_CASE("the answer meant: a count is no place where the answers count themselves") {
  const Texts lamps = {"Three lamps", "Five lamps", "Ten lamps"};
  CHECK(meant("three", lamps) == 0);
  CHECK(meant("3", lamps) == 0);
  CHECK(meant("the third", lamps) == 3);
  CHECK(meant("number three", lamps) == 3);
  CHECK(meant("three lamps", lamps) == 1);
}

TEST_CASE("the answer meant: a yes to a question with a not in it is no rule's to tell") {
  const Texts tells = {"I will tell her", "I will not tell her"};
  CHECK(meant("yes", tells, "Will you tell her?") == 1);
  for (const char* asks : {"You will not tell her?", "You won't tell her, will you?", "You won\xE2\x80\x99t tell her?"}) {
    CAPTURE(std::string(asks));
    CHECK(meant("yes", tells, asks) == 0);
    CHECK(meant("no", tells, asks) == 0);
    CHECK(meant("I will not tell her", tells, asks) == 2);
  }
}

TEST_CASE("the answer meant: the call has each answer under its number, and none of them as its rule") {
  const std::vector<en::core::ContentFile> none;
  const auto call = answer_call("Will you carry it?", kDeed, "It would be an honour.", none);
  CHECK(call.task == "game_answer");
  REQUIRE(call.options.size() == 3);
  CHECK(call.options[0].key == "1");
  CHECK(call.options[0].text == kDeed[0]);
  CHECK(call.options[1].key == "2");
  CHECK(call.options[2].key == "none");
  CHECK(call.rule == "none");
  CHECK(call.messages.empty());  // no file: the client's own layout
  REQUIRE(call.state.size() == 2);
  CHECK(call.state[0].text == "Will you carry it?");
  CHECK(answer_call("", kList, "Lamps, then.", none).state.size() == 1);

  CHECK(answer_of("1", 2) == std::size_t{0});
  CHECK(answer_of("2", 2) == std::size_t{1});
  CHECK_FALSE(answer_of("3", 2).has_value());
  CHECK_FALSE(answer_of("0", 2).has_value());
  CHECK_FALSE(answer_of("none", 2).has_value());
  CHECK_FALSE(answer_of("", 2).has_value());
}

TEST_CASE("the answer meant: the asker's name may be typed without its accent") {
  const char* kale = "Kal\xC3\xA9";
  const Texts shop = {"Buy", "Sell", "Leave"};
  for (const char* line : {"yes kale", "Yes, Kal\xC3\xA9", "kale, yes"}) {
    CHECK_MESSAGE(answer_meant(line, kPlain, kale, "Will you do it?") == std::size_t{0}, std::string(line));
  }
  CHECK(en::core::words_meant("kale i want to sell", shop, kale) == std::size_t{1});
  CHECK(en::core::words_meant("sell, kale", shop, kale) == std::size_t{1});
  CHECK_FALSE(en::core::words_meant("sell boc", shop, kale).has_value());
}
