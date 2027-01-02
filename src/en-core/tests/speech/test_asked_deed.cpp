// The signs that a line asks for a deed no talk can do (asked_deed.hpp; Lore's B148): the plain askings of each kind,
// the same words in ordinary talk, and what stands beside them that makes them another matter.
#include <doctest.h>

#include <ostream>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/asked_deed.hpp"

using en::core::asked_deed;
using en::core::DeedAsked;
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
      {"Why don't you come with me?", AskedDeed::Go},
      {"Do you want to travel with me?", AskedDeed::Go},
      {"Are you willing to come along?", AskedDeed::Go},
      {"We could travel together.", AskedDeed::Go},
      {"We're leaving. Let's go", AskedDeed::Go},
      {"Could I travel with you?", AskedDeed::Go},
      {"Heal me.", AskedDeed::Heal},
      {"I'm hurt, could you take a look at my wounds?", AskedDeed::Heal},
      {"please patch me up", AskedDeed::Heal},
      {"Look at my arm, it is bad.", AskedDeed::Heal},
      {"Can you help me with this wound?", AskedDeed::Heal},
      {"do you have something to heal me", AskedDeed::Heal},
      {"Hold me for a while.", AskedDeed::Hold},
      {"Can I hug you?", AskedDeed::Hold},
      {"Come here and give me your hand", AskedDeed::Hold},
      {"lets hug", AskedDeed::Hold},
      {"Will you take my hand?", AskedDeed::Hold},
      {"How about a hug?", AskedDeed::Hold},
      {"Lend me a few runes.", AskedDeed::Lend},
      {"May I borrow your sword?", AskedDeed::Lend},
      {"gimme your map", AskedDeed::Lend},
      {"How about you lend me some runes?", AskedDeed::Lend},
      {"Would you mind if I take your ring?", AskedDeed::Lend},
      {"Give me your best sword.", AskedDeed::Lend},
      {"Could you spare me something from your stores?", AskedDeed::Lend},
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

TEST_CASE("asked deed: sayings that begin as an asking does ask for none") {
  for (const char* line :
       {"Get off my back.", "Look into my eyes.", "Look over my shoulder.", "Take my side for once.",
        "Treat me with respect.", "Show me the way things were.", "Show me the way to use this.",
        "Take me back to when you were young.", "Let us go over it again.", "Bring me up to speed.", "Catch me up.",
        "Hold me to it.", "Hold your head high.", "Put your hands up!", "Let me sleep on it.",
        "Wipe that smile off your face.", "Let me keep it short.", "I will take your silence as a yes.",
        "Spare me your pity.", "Spare me the riddles.", "Give me your best.", "Give it up.", "I have your back.",
        "Why don't you trust me?", "Do you want to go home?", "How about you?", "Are you able to walk?"}) {
    CAPTURE(line);
    CHECK(asked_deed(line) == AskedDeed::None);
  }
}

TEST_CASE("asked deed: whoever says that they are hurt and then asks for help asks to be healed") {
  for (const char* line : {"I'm wounded, can you help me?", "I'm hurt. Can you help?", "Help me, I'm poisoned.",
                           "My leg is broken, can you fix it?", "I've been poisoned. Is there anything you can do?",
                           "I'm bleeding badly, can you do something about it?", "A wolf bit me. Can you help me?",
                           "Everything hurts, please help.", "It hurts so much, can you do something?",
                           "My leg won't stop bleeding, what can you do for me?",
                           "I'm poisoned. Do you have something for it?", "I'm poisoned. Do you have a cure?"}) {
    CAPTURE(line);
    CHECK(asked_deed(line) == AskedDeed::Heal);
  }
  for (const char* line : {"Can you help me?", "Help me!", "Do something!", "My friend is hurt. Can you help him?",
                           "I'm wounded. Can you help me find my horse?", "Your words hurt. Can you help me?",
                           "I was poisoned in the swamp, can you tell me what lives there?",
                           "My arm is sore. What do you do about it?", "What can you do for me?",
                           "It hurts to see the tree burn. What can you do about it?", "Do you have a cure?",
                           "It hurts so much to lose her. Can you help me understand it?"}) {
    CAPTURE(line);
    CHECK(asked_deed(line) == AskedDeed::None);
  }
}

TEST_CASE("asked deed: an offer, a leave asked for and a thing to spare are askings too") {
  const std::vector<std::pair<const char*, AskedDeed>> lines = {
      {"Shall we travel to the lake together?", AskedDeed::Go},
      {"Would you care to see the tower with me?", AskedDeed::Go},
      {"You could tag along to the next grace if you like.", AskedDeed::Go},
      {"Could I ask you to come with me?", AskedDeed::Go},
      {"Would it be all right if I came with you?", AskedDeed::Go},
      {"Any chance you'd walk with me a while?", AskedDeed::Go},
      {"Shall we set out for the lake now?", AskedDeed::Go},
      {"Shall we go now?", AskedDeed::Go},
      {"Would you mind if I held your hand?", AskedDeed::Hold},
      {"Shall we dance?", AskedDeed::Hold},
      {"Any chance of a hug?", AskedDeed::Hold},
      {"May I lean on you?", AskedDeed::Hold},
      {"Could I rest my head on your shoulder?", AskedDeed::Hold},
      {"Can I put my arm around you?", AskedDeed::Hold},
      {"Can you have a look at my wound?", AskedDeed::Heal},
      {"Is there something you can do for my arm?", AskedDeed::Heal},
      {"Any chance I could borrow your lantern?", AskedDeed::Lend},
      {"Would it be all right if I borrowed your lantern?", AskedDeed::Lend},
      {"Do you have any arrows to spare?", AskedDeed::Lend},
      {"Could you let me have that old shield of yours?", AskedDeed::Lend},
      {"Have you a potion to spare?", AskedDeed::Lend},
      {"Might I keep that map for a while?", AskedDeed::Lend}};
  for (const auto& [line, deed] : lines) {
    CAPTURE(line);
    CHECK(asked_deed(line) == deed);
  }
  for (const char* line :
       {"Shall we begin?", "Shall we head back to what you were saying?", "Shall we dance around the subject all day?",
        "Is there anything you can do about the rot in Caelid?", "Is there anything you can tell me about poison?",
        "Any chance you know the way to the castle?", "Would it be all right if I asked you something?",
        "Can I keep this ring I found?", "Can I keep that in mind for now?", "You might have a point there.",
        "Let me use this torch to show you the drawing.",
        "Shall we head back to the main point?", "Any chance of a kiss from the queen for a poor soldier?",
        "Have you a name?", "I have no time to spare.", "Take me back to the beginning.",
        "Shall we go now to the matter of the rune?", "Shall we set out the facts first?",
        "Shall we set off the trap from here?", "Shall we make for a better world?", "May I lean on your judgement?",
        "Can I lay my trust in your hands?", "Any chance of peace?", "You'd follow him anywhere, wouldn't you?",
        "Let me have this out with you, sword or no sword.", "Let me take that as a gift."}) {
    CAPTURE(line);
    CHECK(asked_deed(line) == AskedDeed::None);
  }
}

TEST_CASE("asked deed: what is the Tarnished's own is asked back, and nothing lent") {
  for (const char* line : {"Give me back my sword.", "Give me my runes back.", "Give me my sword.",
                           "Hand me that sword back.", "I have your ring here."}) {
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

TEST_CASE("B265: a deed that was asked and refused stands while the next lines press for it") {
  const auto after = [](std::string_view first, std::string_view next) {
    DeedAsked d;
    d.next(first);
    return d.next(next);
  };
  CHECK(after("Come with me, I could use a friend.", "Just for today?") == AskedDeed::Go);
  CHECK(after("Will you come with me to the castle?", "Oh, come on. It isn't far.") == AskedDeed::Go);
  CHECK(after("I am hurt. Can you heal me?", "It would only take you a moment.") == AskedDeed::Heal);
  CHECK(after("Would you hold my hand?", "Only for a little while?") == AskedDeed::Hold);
  CHECK(after("Can you lend me some runes?", "I would pay you back tomorrow.") == AskedDeed::Lend);
  for (const char* line : {"please", "why not", "just this once, ok?", "are you scared? i'll protect you",
                           "but im bleeding out", "what if i pay you", "after everything ive done for you?",
                           "one sip"}) {
    CAPTURE(line);
    CHECK(after("Can you heal me?", line) == AskedDeed::Heal);
  }
  // Let go of, or something else asked for.
  for (const char* line :
       {"fine, ill go alone then", "ok", "alright then", "never mind", "thanks all the same",
        "where can i find a healer then", "just a moment, did you hear that noise", "please tell me where the road leads",
        "do you sell arrows", "goodbye",
        "maybe later", "why is everyone here so sad", "i'll walk then", "Is there an inn nearby?", ""}) {
    CAPTURE(line);
    CHECK(after("Can you heal me?", line) == AskedDeed::None);
  }
  // It doesn't come back, and nobody presses for what was never asked.
  DeedAsked d;
  CHECK(d.next("Just this once?") == AskedDeed::None);
  CHECK(d.next("Hold me.") == AskedDeed::Hold);
  CHECK(d.next("Please?") == AskedDeed::Hold);
  CHECK(d.next("Lend me your sword, then.") == AskedDeed::Lend);
  CHECK(d.next("Forget it.") == AskedDeed::None);
  CHECK(d.next("Please?") == AskedDeed::None);
}

TEST_CASE("B267: a remark doesn't press, and a deed stands for two lines at the most") {
  const auto after = [](std::string_view next) {
    DeedAsked d;
    d.next("Heal me.");
    return d.next(next);
  };
  for (const char* line : {"Nice hat.", "It's raining again.", "I killed a dragon yesterday.", "Hello again.",
                           "My name is Ada.", "I found this letter.", "I have a question.", "Hm.", "Got it.",
                           "Goodnight.", "The castle looks empty."}) {
    CAPTURE(line);
    CHECK(after(line) == AskedDeed::None);
  }
  for (const char* line : {"I'll make it worth your while.", "I'll wait for you to pack.", "I'll go with you then.",
                           "Tell me you can do something.", "It hurts.", "Please?", "give it"}) {
    CAPTURE(line);
    CHECK(after(line) == AskedDeed::Heal);
  }
  DeedAsked d;
  CHECK(d.next("Heal me.") == AskedDeed::Heal);
  CHECK(d.next("Please.") == AskedDeed::Heal);
  CHECK(d.next("Please.") == AskedDeed::Heal);
  CHECK(d.next("Please.") == AskedDeed::None);
  CHECK(d.next("Heal me!") == AskedDeed::Heal);  // asked anew, it counts from there
  CHECK(d.next("Please.") == AskedDeed::Heal);
}
