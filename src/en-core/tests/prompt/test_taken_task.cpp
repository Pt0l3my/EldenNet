// A line of the game's own talk in the person's own words (taken_task.hpp; O267; proposal 0018 §4): what the task
// holds, and what the shipped block says in each case. Every line here is invented.
#include <doctest.h>

#include <string>

#include "en/core/content.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/dialogue_prompt.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/taken_task.hpp"

using namespace en::core;

namespace {

const Passage kBridge{{{1, "The bridge at Harrow Ford is down."}, {2, "If you mean to cross, go by day."}}};

bool has(const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("the task keeps the end of what was said before, from a sentence on, and has room for the passage") {
  const TakenTask t = taken_task(kBridge, false, "Good day.", "Which way?", 20);
  CHECK(t.words == "The bridge at Harrow Ford is down. If you mean to cross, go by day.");
  CHECK(t.after == "Good day.");
  CHECK(t.answered == "Which way?");
  CHECK(t.most == words_for(kBridge, 20));
  std::string said;
  for (int i = 0; i < 12; ++i) said += "I kept the ferry here for nine winters. ";
  said += "Then the flood came.";
  const std::string after = taken_task(kBridge, false, said, "", 20).after;
  CHECK(after.size() <= kTakenAfterBytes);
  CHECK(after.rfind("I kept the ferry", 0) == 0);
  CHECK(after.substr(after.size() - 20) == "Then the flood came.");
  // One sentence without an end: its last words, never a part of one.
  const std::string dots(400, 'a');
  CHECK(taken_task(kBridge, false, dots, "", 20).after.empty());
  CHECK(taken_task(kBridge, false, dots + " and so on we went", "", 20).after == "and so on we went");
}

TEST_CASE("the shipped block: the passage in quotes, and what stood before it, each case in its own words") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  const DialoguePrompt& prompt = *speech->prompt;
  REQUIRE(prompt.has_taken());
  const Persona& p = pack->personas.front();
  const nlohmann::json record = p.resolved(0, false);
  const auto user = [&](const TakenTask& t) {
    DialogueContext c;
    c.persona = p.id;
    c.record = &record;
    c.name = p.display_name_fallback;
    c.taken = &t;
    const std::string mine = "Is this the way?";
    c.recap = std::span(&mine, 1);
    const auto r = prompt.report(c);
    if (!r) FAIL(r.error().detail);
    CHECK(r->blocks[static_cast<std::size_t>(Block::Recap)].tokens == 0);
    CHECK_FALSE(r->blocks[static_cast<std::size_t>(Block::Task)].over_cap);
    return r->prompt.messages.back().joined();
  };
  const std::string first = user(taken_task(kBridge, false, "", "", 30));
  CHECK(has(first, "Now you say this to the Tarnished"));
  CHECK(has(first, "The bridge at Harrow Ford is down. If you mean to cross, go by day."));
  CHECK(has(first, "so it answers nothing."));
  CHECK_FALSE(has(first, "Recall"));
  CHECK_FALSE(has(first, "Is this the way?"));
  CHECK_FALSE(has(first, "You have just said"));
  CHECK_FALSE(has(first, "You have told them so before"));
  const std::string on = user(taken_task(kBridge, true, "The road is a poor one.", "", 30));
  CHECK(has(on, "You have just said to the Tarnished: \"The road is a poor one.\""));
  CHECK(has(on, "Go straight on from what you said."));
  CHECK(has(on, "You have told them so before"));
  const std::string chosen = user(taken_task(kBridge, false, "Ask, then.", "Which way?", 30));
  CHECK(has(chosen, "They have just answered: \"Which way?\""));
  CHECK_FALSE(has(chosen, "so it answers nothing."));
  CHECK_FALSE(has(chosen, "Go straight on"));
  // The largest there can be: a line of 800 bytes, and all that may stand before it.
  Passage largest{{{1, std::string()}}};
  while (largest.lines[0].text.size() < kPassageFirstBytes - 8) largest.lines[0].text += "lantern ";
  std::string said;
  while (said.size() < 600) said += "The road is a poor one, and long. ";
  (void)user(taken_task(largest, true, said, "I will take the lantern down to the ford and look for him there.", 60));
}
