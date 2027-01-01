// The task of one who waits for the Tarnished's answer (question_task.hpp; O286): what the task holds, and what the
// shipped block says in each case. Every line here is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/dialogue_prompt.hpp"
#include "en/core/question_task.hpp"
#include "en/core/speech_content.hpp"

using namespace en::core;

namespace {

const std::vector<std::string> kTwo = {"Carry the lamp", "Leave it where it stands"};
const std::vector<std::string> kList = {"See the \"old\" lamps", "Ask after the ford", "Leave"};

bool has(const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("the waiting task: the end of a long question, and words for a choice whoever puts it") {
  const QuestionTask t = question_task(false, "Will you carry the lamp?", kTwo, "", {}, 12);
  CHECK(t.asks == "Will you carry the lamp?");
  CHECK(t.answers == kTwo);
  CHECK(t.most == kQuestionWordsLeast);
  CHECK(question_task(false, "", kTwo, "", {}, 60).most == kQuestionWordsMost);
  std::string long_one;
  while (long_one.size() < 900) long_one += "The lamp has burned here for nine winters. ";
  long_one += "Will you carry it?";
  const std::string asks = question_task(false, long_one, kTwo, "", {}, 30).asks;
  CHECK(asks.size() <= kQuestionBytes);
  CHECK(asks.rfind("The lamp has", 0) == 0);
  CHECK(asks.substr(asks.size() - 18) == "Will you carry it?");
}

TEST_CASE("the waiting task: the shipped block, a question, a list, and what was said that chooses nothing") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  const DialoguePrompt& prompt = *speech->prompt;
  REQUIRE(prompt.has_question());
  const Persona& p = pack->personas.front();
  const nlohmann::json record = p.resolved(0, false);
  const auto user = [&](const QuestionTask& t) {
    DialogueContext c;
    c.persona = p.id;
    c.record = &record;
    c.name = p.display_name_fallback;
    c.question = &t;
    const std::string mine = "Is this the way?";
    c.recap = std::span(&mine, 1);
    const auto r = prompt.report(c);
    if (!r) FAIL(r.error().detail);
    CHECK(r->blocks[static_cast<std::size_t>(Block::Recap)].tokens == 0);
    CHECK_FALSE(r->blocks[static_cast<std::size_t>(Block::Task)].over_cap);
    return r->prompt.messages.back().joined();
  };
  const std::string asked = user(question_task(false, "Will you carry the lamp?", kTwo, "", {}, 30));
  CHECK(has(asked, "You have put this to the Tarnished: \"Will you carry the lamp?\""));
  CHECK(has(asked, "They can answer: \"Carry the lamp\", \"Leave it where it stands\"."));
  CHECK(has(asked, "They have not answered yet"));
  CHECK(has(asked, "the choice is theirs to make"));
  CHECK(has(asked, "in at most 30 words."));
  CHECK_FALSE(has(asked, "They have just said"));
  CHECK_FALSE(has(asked, "Recall"));
  CHECK_FALSE(has(asked, "Is this the way?"));
  CHECK(has(user(question_task(false, "", kTwo, "", {}, 30)), "You have put a question to the Tarnished.\n"));

  // The answers aren't known: nothing is named that nobody could read.
  const std::string bare = user(question_task(false, "", {}, "", {}, 30));
  CHECK(has(bare, "You have put a question to the Tarnished.\nThey have not answered yet"));
  CHECK(has(bare, "that the word is theirs now"));
  CHECK_FALSE(has(bare, "They can answer"));
  CHECK(has(user(question_task(true, "", {}, "", {}, 30)), "The Tarnished has turned to you.\nThey have not"));

  const std::string list = user(question_task(true, "", kList, "", {}, 30));
  CHECK(has(list, "can have one of these of you: \"See the 'old' lamps\", \"Ask after the ford\", \"Leave\"."));
  CHECK(has(list, "Ask them which it shall be"));
  CHECK_FALSE(has(list, "You have put"));

  const std::string said = user(question_task(false, "Will you carry the lamp?", kTwo, "How heavy is it?", {}, 30));
  CHECK(has(said, "They have just said: \"How heavy is it?\" That chooses none of these."));
  CHECK(has(said, "Then put the choice to them again"));
  CHECK_FALSE(has(said, "They have not answered yet"));

  // The largest there can be: a long question and eleven long answers.
  const std::vector<std::string> many(
      11, "The lamp that stands by the ford at the foot of the old mill road, with its keeper");
  (void)user(question_task(false, std::string(kQuestionBytes, 'a'), many, std::string(500, 'b'), {}, 60));
}
