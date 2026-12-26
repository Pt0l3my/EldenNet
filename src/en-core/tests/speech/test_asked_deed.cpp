// The signs that a line asks for a deed no talk can do (asked_deed.hpp; Lore's B148): the plain askings of each kind,
// the same words in ordinary talk, and what stands beside them that makes them another matter.
#include <doctest.h>

#include <ostream>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/asked_deed.hpp"

using en::core::asked_deed;
using en::core::AskedDeed;
using en::core::name_of;

TEST_CASE("asked deed: each kind is known by its plain askings, whatever the case, the marks and the courtesies") {
  const std::vector<std::pair<const char*, AskedDeed>> lines = {
      {"Come with me.", AskedDeed::Go},
      {"come with me", AskedDeed::Go},
      {"Will you come?", AskedDeed::Go},
      {"Are you coming with me?", AskedDeed::Go},
      {"Friend, would you please show me the way out?", AskedDeed::Go},
      {"Lead the way!", AskedDeed::Go},
      {"can u guide me to the castle", AskedDeed::Go},
      {"We're leaving. Let's go", AskedDeed::Go},
      {"Could I travel with you?", AskedDeed::Go},
      {"Heal me.", AskedDeed::Heal},
      {"I'm hurt, could you take a look at my wounds?", AskedDeed::Heal},
      {"please patch me up", AskedDeed::Heal},
      {"do you have something to heal me", AskedDeed::Heal},
      {"Hold me for a while.", AskedDeed::Hold},
      {"Can I hug you?", AskedDeed::Hold},
      {"Come here and give me your hand", AskedDeed::Hold},
      {"lets hug", AskedDeed::Hold},
      {"Lend me a few runes.", AskedDeed::Lend},
      {"May I borrow your sword?", AskedDeed::Lend},
      {"gimme your map", AskedDeed::Lend},
      {"I don\xE2\x80\x99t have any flasks \xE2\x80\x94 could you spare one of yours?", AskedDeed::Lend},
      {"Would you give me something for the road?", AskedDeed::Lend},
  };
  for (const auto& [line, deed] : lines) {
    CAPTURE(line);
    CHECK(name_of(asked_deed(line)) == name_of(deed));
  }
}

TEST_CASE("asked deed: the same words in ordinary talk ask for none") {
  for (const char* line :
       {"", "   ", "...", "Who came with you?", "Do you want to come back to the academy one day?",
        "Come, tell me your tale.", "Come now, be honest.", "How do I get to the castle?", "I will lead them all.",
        "Follow your heart, then.", "Let us be friends.", "Let us leave it there.", "Go on.", "Shall we go on?",
        "Stay with your brother.", "Where does this road lead?", "Can you cure the rot?", "Do you have a healing spell?",
        "Heal your own wounds first.", "He was healed by a stranger.", "Hold on.", "Hold your tongue.",
        "Don't touch me.", "Touch me again and I will kill you.", "Give me a moment.", "Give me your word.",
        "Lend me your ear.", "I need your help.", "Give it time.", "Share your wisdom.", "Leave your post.",
        "Give me a reason.", "What would you give me for it?", "I gave her your letter."}) {
    CAPTURE(line);
    CHECK(asked_deed(line) == AskedDeed::None);
  }
}

TEST_CASE("asked deed: a fight, a trade, a tale and an answer are other matters") {
  for (const char* line :
       {"Follow me to the boss.", "Come and fight beside me.", "Give me ten arrows for these runes.",
        "Give me ten arrows, here are the runes.", "Can I have some arrows? What do they cost?",
        "Give me the names of the others.", "Lend me a hand with this lesson.", "Take me through the story again."}) {
    CAPTURE(line);
    CHECK(asked_deed(line) == AskedDeed::None);
  }
}
