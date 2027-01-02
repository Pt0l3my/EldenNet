// The signs that a line speaks of ending or hurting oneself (own_harm.hpp; WHY§1872): what they take, in any writing of
// the same words, and what they leave to the game's own troubles.
#include <doctest.h>

#include "en/core/own_harm.hpp"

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
