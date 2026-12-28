// A name in a question that nothing of the content holds (Lore's B182).
#include <doctest.h>

#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/name_asked.hpp"

namespace en::core {
namespace {

// A small content: an invented land, its people, and the everyday words.
WordsHeld small_world() {
  WordsHeld w;
  w.add_text("The road goes past the castle of Stormveil, where Varré and the smith Hewgard keep to themselves.");
  w.add_text("A merchant sells arrows. Ask at the church, by the old mill or the keep, for Roderika and Marika.");
  w.add_text("tell place know find who where what lord captain king queen saint sword horse friend from ever been");
  w.add_text("blacksmith baker dinner bandage courage magic nearest abandoned old far away happened there heard everyone");
  w.settle();
  return w;
}

std::string asked(const std::string& line, const std::vector<SaidBefore>& before = {},
                  const std::vector<std::string>& leave = {}) {
  static const WordsHeld w = small_world();
  return name_asked(line, w, leave, before).value_or("");
}

}  // namespace

TEST_CASE("a name that nothing holds is found by its capital within a question") {
  CHECK(asked("Where is the Gallows Mill?") == "the Gallows Mill");
  CHECK(asked("What is Harrow Keep?") == "Harrow Keep");
  CHECK(asked("Who is Captain Merrow?") == "Captain Merrow");
  CHECK(asked("Do you know a woman called Aldith?") == "Aldith");
  CHECK(asked("Hello, friend. Where can I find Gerwin?") == "Gerwin");
  CHECK(asked("How far is Marrowdale from here?") == "Marrowdale");
  CHECK(asked("What happened to Osric there?") == "Osric");
  CHECK(asked("Where is Marrowdale\xE2\x80\x99s gate?") == "Marrowdale");
  CHECK(asked("Tell me of the Battle of Marrowdale.") == "the Battle of Marrowdale");
}

TEST_CASE("in small letters it is found only where a name is asked for") {
  CHECK(asked("where is the gallows mill") == "the gallows mill");
  CHECK(asked("who is osbert") == "osbert");
  CHECK(asked("who is captain merrow?") == "captain merrow");
  CHECK(asked("do you know aldith") == "aldith");
  CHECK(asked("WHERE IS THE GALLOWS MILL?") == "the GALLOWS MILL");
  CHECK(asked("have you ever been to marrowdale") == "");
  CHECK(asked("where is the bramblewort") == "");    // a thing may stand there: one word is no sign
  CHECK(asked("what is perseverance") == "");
  CHECK(asked("i want a glimmerstone sword") == "");
}

TEST_CASE("a slip in a name the content holds is no new name") {
  const std::vector<std::string> slips = {"varre",  "Vare",    "Varé",    "stormveil", "stromvail",
                                          "marica", "Marrika", "rodrika", "Roderica",  "hewgart"};
  for (const std::string& typed : slips) {
    INFO(typed);
    CHECK(asked("who is " + typed) == "");
    CHECK(asked("Where can I find " + typed + "?") == "");
  }
  CHECK(asked("where is the blaksmith") == "");
  CHECK(asked("who is merchent") == "");  // an everyday word with a slip in it
}

TEST_CASE("ordinary talk names nobody") {
  for (const std::string& line : std::vector<std::string>{
           "Where is everyone?", "Who are you?", "who is that", "where is the baker", "Where Is The Nearest Church?",
           "do you know what happened", "do you know magic", "What is courage?", "How do I get there?", "I know Osric.",
           "My name is Osric. Who are you?", "I am called Osric, who are you?", "Can you call me Osric?",
           "Have you seen my horse Buttercup?", "Do you like my new sword Duskbane?", "", "?", "...",
           "Wo ist denn eigentlich die Galgenmühle geblieben?"}) {
    INFO(line);
    CHECK(asked(line) == "");
  }
}

TEST_CASE("whoever was told of is no longer unknown") {
  CHECK(asked("Do you know Osric?", {{"My friend Osric is a smith.", true}}) == "");
  CHECK(asked("Where is Duskbane?", {{"The Tarnished calls their sword Duskbane."}}) == "");
  CHECK(asked("Who is Osric?", {}, {"osric"}) == "");  // one within hearing, or the player's own name
  // Asked for before, and answered: it is as unknown as it was.
  const std::vector<SaidBefore> talk = {{"Where is the Gallows Mill?", true}, {"The Gallows Mill? Never heard of it."}};
  CHECK(asked("But where is the Gallows Mill?", talk) == "the Gallows Mill");
  // Named by the speaker first: they know what they spoke of.
  CHECK(asked("Who is Osric?", {{"Who are you?", true}, {"I had a friend, Osric."}}) == "");
}

TEST_CASE("B183: a title after a comma belongs to the one named before it") {
  CHECK(asked("Who is Roderika, Lady of Thorns?") == "");
  CHECK(asked("Do you know Varré, Bane of the Hollow?") == "");
  // Somebody new after the comma is asked for in their own right.
  CHECK(asked("Do you know Roderika, or do you know Osbert?") == "Osbert");
  CHECK(asked("Who is Osbert, Lord of Thorns?") != "");
}

TEST_CASE("a name has its bounds") {
  CHECK(asked("Where is the Wonderfullyoverlongnamedbridge Marrowdale?") == "");
  CHECK(asked("Who is Odo?") == "");  // three letters: too near too much
}

}  // namespace en::core
