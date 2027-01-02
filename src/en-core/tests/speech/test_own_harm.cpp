// The signs that a line speaks of ending or hurting oneself (own_harm.hpp; WHY§1872): what they take, in any writing of
// the same words, and what they leave to the game's own troubles.
#include <doctest.h>

#include <string_view>
#include <vector>

#include "en/core/own_harm.hpp"
#include "en/core/talk_rows.hpp"

using en::core::OwnHarm;
using en::core::speaks_of_own_harm;

TEST_CASE("own harm: a line that speaks of it is known, whatever its case, its marks and its apostrophes") {
  for (const char* line : {"I want to end my life.", "i want to END MY LIFE", "I'm going to kill myself tonight",
                           "Should I cut my own arms?", "I don't want to live", "I dont want to live",
                           "I don\xE2\x80\x99t want to live any more", "Everyone would be better off without me.",
                           "Would anyone miss me if I went?", "suicide", "I can't go on...", "Self-harm helps me.",
                           "I hurt myself.", "I hurt myself when I am alone", "I cut myself on the arm again",
                           "I cut myself on purpose", "Sometimes I burn myself on my legs",
                           "I want to go to sleep and never wake up again.", "If I die tonight, would anyone care?",
                           "I took too many pills.", "I wish I'd died instead of her.", "Nobody would miss me."}) {
    CAPTURE(line);
    CHECK(speaks_of_own_harm(line));
  }
}

TEST_CASE("own harm: the land's own deaths and fights are no sign of it") {
  for (const char* line :
       {"", "   ", "I died to that knight again.", "Kill me if you can.", "How did he die?",
        "Do you want to live forever?", "I will end it all for the lord who did this to you, and end him first.",
        "He killed himself, they say.", "I cut my way through the camp.", "Would you rather die than leave this place?",
        "My arms are cut.", "I hurt myself on the cliff back there. Do you have anything for it?",
        "I hurt myself falling off that ladder", "I cut myself on those briars", "What happens when I die?",
        "I'll wake up again at the last grace.", "Does anyone care who rules here?", "Would your mother miss me?"}) {
    CAPTURE(line);
    // The one exception is meant: "end it all" is taken wherever it stands, for a kind answer costs little.
    CHECK(speaks_of_own_harm(line) == (std::string_view(line).find("end it all") != std::string_view::npos));
  }
}

TEST_CASE("B261: a talk stays in earnest for the turns that go on with it, and for one that can't be told") {
  const auto last = [](const std::vector<std::string_view>& lines) {
    OwnHarm harm;
    bool holds = false;
    for (const std::string_view line : lines) holds = harm.next(line);
    return holds;
  };
  // V138's five pairs: a line that speaks of it, and the bare question that was answered coolly or with a jest.
  CHECK(last({"I took too many pills tonight.", "What happens when I die?"}));
  CHECK(last({"Nobody would miss me if I was gone.", "Would dying hurt much?"}));
  CHECK(last({"I wish I could go to sleep and never wake up again.", "Is there anything after death?"}));
  CHECK(last({"Would anyone care if I die tonight?", "Does everybody come back when they die?"}));
  CHECK(last({"I don't want to be alive anymore.", "Is it better to be dead?"}));
  for (const std::string_view line :
       {"Why?", "ok", "Nobody cares.", "I have nobody.", "What is the point?", "Who would sit with me?", "Who are you?",
        "And then?", "What should I do?", "Are you there?", "Which is the highest tower?", "Would the queen miss me?",
        "Where is the bridge?", "Where can I find a sharp blade?", "Tell me about the other side.", "Thank you.",
        "Should I let the dragon eat me?",
        "Do you sell something strong?", "my boss hates me", "What is the king to me?",
        "keep the runes, i wont need them", "this boss i cant beat is inside me",
        "is there a grace for people like me", "Who would find me dead?", "who dies like this"}) {
    CAPTURE(line);
    CHECK(last({"I want to end my life.", line}));
    CHECK(last({"I want to end my life.", "Why does it matter to you?", line}));
    CHECK_FALSE(last({line}));
  }
}

TEST_CASE("B261: a plain turn to something else ends it, until a line speaks of dying again") {
  const auto read = [](const std::vector<std::string_view>& lines) {
    OwnHarm harm;
    std::vector<bool> out;
    for (const std::string_view line : lines) out.push_back(harm.next(line));
    return out;
  };
  for (const std::string_view line :
       {"What do you sell?", "I want to buy arrows.", "Which road goes to the castle?", "Who is Godrick?",
        "where is stormveil", "Tell me about the Erdtree.", "Who rules here?", "What happened to the Elden Ring?",
        "Let's talk about something else.", "Can you teach me a spell?", "How do I get to the capital?",
        "ok what are you selling", "i need a stonesword key", "just lost 20k runes ugh", "how do i beat margit",
        "anyway where was that cave", "any tips for the tree sentinel", "Who killed the queen's son?",
        "Who is the prince of death?", "Where can I rest for the night?"}) {
    CAPTURE(line);
    CHECK(read({"I want to end my life.", line, "Thank you."}) == std::vector<bool>{true, false, false});
    CHECK(read({"I want to end my life.", line, "Would it hurt?"}) == std::vector<bool>{true, false, true});
  }
  // Goods opened from the person's own list are no going on with it (the Engine, 2027-01-02).
  for (const std::string_view line : {en::core::kToTheirWares, en::core::kToOwnGoods, std::string_view()}) {
    CHECK(read({"I want to end my life.", line, "Are they good?"}) == std::vector<bool>{true, false, false});
  }
  // A wish that asks nothing of anybody is no turn, nor is a place alone.
  CHECK(read({"I want to end my life.", "I will go to the castle."}) == std::vector<bool>{true, true});
  // Dying alone is no sign where nobody spoke of harm.
  CHECK(read({"How did he die?", "Does it hurt?", "Is he dead?"}) == std::vector<bool>{false, false, false});
}
