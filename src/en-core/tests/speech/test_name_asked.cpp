// A name in a question that nothing of the content holds (Lore's B182).
#include <doctest.h>

#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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
  w.add_text("anyone come back found note signed someone named hermit spoke");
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
  CHECK(asked("have you ever been to marrowdale") == "marrowdale");  // since B266
  CHECK(asked("where is the bramblewort") == "");    // a thing may stand there: one word is no sign
  CHECK(asked("what is perseverance") == "");
  CHECK(asked("i want a glimmerstone sword") == "");
}

TEST_CASE("B266: a question is one in the short forms too, and without its mark") {
  CHECK(asked("Where's Marrowdale?") == "Marrowdale");
  CHECK(asked("where\xE2\x80\x99s marrowdale") == "marrowdale");
  CHECK(asked("who's Osbert") == "Osbert");
  CHECK(asked("what's the Ninefold Key") == "the Ninefold Key");
  CHECK(asked("have u heard of marrowdale") == "marrowdale");
  CHECK(asked("what happened at Marrowdale") == "Marrowdale");
  CHECK(asked("anyone ever come back from Marrowdale") == "Marrowdale");
  CHECK(asked("any idea what the Marrow Accord says") == "the Marrow Accord");
  CHECK(asked("where's varre") == "");
  CHECK(asked("who's the smith") == "");
  CHECK(asked("I left Marrowdale at dawn") == "");  // nobody asks
}

TEST_CASE("B266: a name told of in the sentence before counts where the question points back at it") {
  CHECK(asked("I found a note signed by someone named Fosco. Who is he?") == "Fosco");
  CHECK(asked("The hermit spoke of Perpetua Glint. Why her?") == "Perpetua Glint");
  CHECK(asked("Iskander Vell, hero or liar?") == "Iskander Vell");
  CHECK(asked("Marrowdale, is that north of here?") == "Marrowdale");
  CHECK(asked("The hermit spoke of Perpetua Glint. Do you sell arrows?") == "");
  CHECK(asked("Hobart, do you sell arrows?") == "");             // a name for whoever is asked
  CHECK(asked("I travel with Osric. Can he rest here?") == "");  // the asker's own company
  CHECK(asked("My horse Bramble is hurt. Can you help him?") == "");
  CHECK(asked("I am Osric. What is it you sell?") == "");
}

TEST_CASE("B266: everyday words are a name by their capitals, where nothing else in the line has one") {
  const WordsHeld w = small_world();
  const auto title = [&w](const std::string& line, const std::vector<SaidBefore>& before = {},
                          const std::vector<std::string>& leave = {}) {
    return title_asked(line, w, leave, before).value_or("");
  };
  CHECK(asked("Who is the Saint Baker?") == "");  // it may be a thing of the land, so only title_asked tells it
  CHECK(title("Who is the Saint Baker?") == "the Saint Baker");
  CHECK(title("whats the Courage Horse") == "the Courage Horse");
  CHECK(title("who is the saint baker") == "");
  CHECK(title("Who Is The Saint Baker") == "");         // every word has one
  CHECK(title("where is the Abandoned Mill") == "");    // how a place looks
  CHECK(title("who is the Old Man") == "");
  CHECK(title("who is the Saint Baker of the keep") == "");
  CHECK(title("who is the Saint Baker", {}, {"baker"}) == "");
  // Told of before, in one line; asked for and answered, it is as unknown as it was.
  CHECK(title("who is the Saint Baker", {{"My sword is called the Saint Baker.", true}}) == "");
  CHECK(title("who is the Saint Baker", {{"A saint passed here."}, {"The baker is away."}}) == "the Saint Baker");
  CHECK(title("who is the Saint Baker", {{"Who is the Saint Baker?", true}, {"I know of no Saint Baker."}}) ==
        "the Saint Baker");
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

TEST_CASE("B270: beside a word that is surely new, one that is two letters off a name is no slip of it") {
  CHECK(asked("Who is Marinda?") == "");  // by itself it may be meant for Marika
  CHECK(asked("Who is Dorrit Marinda?") == "Dorrit Marinda");
  CHECK(asked("have you heard of Marinda Oswell") == "Marinda Oswell");
  // A letter off, or the name itself, and the speaker may well know who is meant.
  CHECK(asked("Who is Marka Oswell?") == "");
  CHECK(asked("Who is Roderika Oswell?") == "");
  CHECK(asked("Who is the Stormvel Oswell?") == "");
}

TEST_CASE("B270: more of the ways in which a name is asked for") {
  for (const std::string& line : std::vector<std::string>{
           "know anything about Osbert", "heard anything about Osbert", "know of Osbert?", "know where Osbert is?",
           "tell me more about Osbert", "seen or heard of Osbert"}) {
    INFO(line);
    CHECK(asked(line) == "Osbert");
  }
  CHECK(asked("know anything about captain merrow") == "captain merrow");
  CHECK(asked("know where i can find a horse") == "");
  CHECK(asked("heard something about your dinner") == "");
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

// What place_asked finds, or nothing.
std::string place(std::string_view line, const std::vector<std::string>& own = {},
                  const std::vector<SaidBefore>& before = {}, const std::vector<std::string>& found = {}) {
  return place_asked(line, found, own, before).value_or("");
}

TEST_CASE("B247: a question tells a place by where it stands") {
  for (const auto& [line, want] : std::vector<std::pair<std::string, std::string>>{
           {"Who lives in the castle in the marsh?", "the castle in the marsh"},
           {"who lives in the castle in the marsh?", "the castle in the marsh"},
           {"Is the castle in the snow far?", "the castle in the snow"},
           {"Is there a village by the river?", "a village by the river"},
           {"Is there a way to the tower in the clouds?", "the tower in the clouds"},
           {"Is the mine in the cliffs still worked?", "the mine in the cliffs"},
           {"Who keeps the church on the old hill now?", "the church on the old hill"},
           {"Tell me about the castle in the marsh.", "the castle in the marsh"},
           {"What is the ruined city in the clouds?", "the ruined city in the clouds"},
           {"Who lives in the old castle on the red hill?", "the old castle on the red hill"},
           {"I hear there is a village in the snow.", "a village in the snow"},
           {"They say there's a town in the snow.", "a town in the snow"},
           {"I heard there was a castle in the marsh once.", "a castle in the marsh"},
           {"There are rumours that there is a city under the lake.", "a city under the lake"},
           {"Somebody told me there's a mill by the river.", "a mill by the river"},
           {"Who lives in the castle in the marsh, and is he kind?", "the castle in the marsh"}}) {
    INFO(line);
    CHECK(place(line) == want);
  }
  for (const std::string& line : std::vector<std::string>{
           "Who lives in the tower over there?", "What is that castle on the hill?",
           "Who built this church on the cliff?", "What is the tower on the hill there?",
           "Why is the city in the distance burning?",
           "I was born in a village by the sea. Do you know it?", "I saw a church in the snow.",
           "I heard a song in the church by the lake.", "They told me to wait at the tower by the river.",
           "There is a castle in the marsh.", "They say that castle on the hill is old.",
           "I heard there was a fight in the village by the sea.",
           "Is there a smith in the castle?", "Who is the man in the church?", "Who burned my house by the sea?",
           "What is the castle?", "Who lives in the castle in?", "How are you?", "", "?"}) {
    INFO(line);
    CHECK(place(line) == "");
  }
}

TEST_CASE("B247: where the speaker is, and what was told of, is no place unknown") {
  CHECK(place("Who keeps the church by the lake?", {"You keep the old church and its cellar."}) == "");
  CHECK(place("Who keeps the church by the lake?", {"You sell wares by the road."}) == "the church by the lake");
  CHECK(place("Who lives there, in the castle in the marsh?", {}, {{"A castle stands in the marsh."}}) == "");
  CHECK(place("Who lives in the castle in the marsh?", {}, {{"I passed a castle in the marsh.", true}}) == "");
  // A line that the question brought may tell of it, or of something else altogether.
  CHECK(place("Who rules the castle in the marsh?", {}, {}, {"Two castles stand in the north."}) == "");
  CHECK(place("Who rules the castle in the marsh?", {}, {}, {"Poison lies over the marsh."}) == "");
  CHECK(place("Who rules the castle in the marsh?", {}, {}, {"A lord rules all the lands."}) ==
        "the castle in the marsh");
  // Asked for before, and answered: as unknown as it was.
  CHECK(place("But who lives in the castle in the marsh?", {},
              {{"Who lives in the castle in the marsh?", true}, {"I know of no castle in a marsh."}}) ==
        "the castle in the marsh");
}

}  // namespace en::core
