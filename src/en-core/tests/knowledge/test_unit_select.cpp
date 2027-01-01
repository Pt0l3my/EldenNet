// Block 7's knowledge lines for a turn, block 3's later truths and a unit's text by id (knowledge.hpp knowledge_lines,
// self_lines, unit_text, topic_words, topic_in; MEM §5.4, §5.5; proposal 0006 §5), on the knowledge fixtures: the
// toll-warden's file and the invented library. The tables are worked by hand from the fixtures' topics and
// priorities: a term in the Tarnished's newest line counts 4, one in the two lines before it or in the NPC's last
// line 2, and a unit shown on the last turn 1 more (the design's 2, 1 and a half, doubled).
#include <doctest.h>

#include <string>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

const std::string kWarden = "knowledge/npcs/test_tollwarden.toml";
const std::string kPost = "post";
const std::string kBridge = "lore.things.test_bridge.toll_bridge";
const std::string kWatch = "lore.things.test_bridge.toll_bridge#watch";
const std::string kTrade = "lore.peoples.tollfolk.wardens#trade";
const std::string kStranger = "lore.figures.strangers.waiting_stranger";

struct Talk {
  Talk(std::vector<std::string> player_lines = {}, std::string npc = {}, std::vector<std::string> shown = {},
       std::vector<std::string> offers = {}, std::string cue = {}, std::size_t places = kTopicLinesMax)
      : player(std::move(player_lines)),
        npc_last(std::move(npc)),
        shown_last(std::move(shown)),
        offered(std::move(offers)),
        cued(std::move(cue)),
        slots(places) {}
  std::vector<std::string> player;
  std::string npc_last;
  std::vector<std::string> shown_last;
  std::vector<std::string> offered;
  std::string cued;
  std::size_t slots;
};

std::vector<KnowledgeLine> lines_at(const UnitsWorld& w, const std::string& npc, const std::string& state, const Talk& t) {
  const FlagState fs = units_state(w, state);
  TurnTalk talk;
  talk.player = t.player;
  talk.npc_last = t.npc_last;
  talk.shown_last = t.shown_last;
  talk.offered = t.offered;
  talk.cued = t.cued;
  talk.topic_slots = t.slots;
  return w.knowledge.knowledge_lines(units_subject(w, npc), fs, w.knowledge.derive(fs), talk);
}

// "id" for a line that is always shown, "id=score" for one the talk chose, "+id=score" for an offer.
std::string shape(const std::vector<KnowledgeLine>& lines) {
  std::string out;
  for (const KnowledgeLine& l : lines) {
    if (!out.empty()) out += " ";
    if (l.offer) out += "+";
    out += l.id;
    if (l.topic) out += "=" + std::to_string(l.score);
  }
  return out;
}

std::vector<std::string> words(std::string_view text) { return topic_words(text); }

}  // namespace

TEST_CASE("M2: topic_words folds a line to its words, a possessive's ending and an apostrophe aside") {
  CHECK(words("The warden's toll: two COINS, at four o'clock!") ==
        std::vector<std::string>{"the", "warden", "toll", "two", "coins", "at", "four", "oclock"});
  CHECK(words("Kalé’s road") == std::vector<std::string>{"kale", "road"});
  CHECK(words("  ...  ").empty());
}

TEST_CASE("M2: topic_in matches whole words and contiguous phrases, a plural's ending aside, and the aliases") {
  const std::vector<TopicAlias> aliases = {{{"fortress", "keep"}, "castle"}, {{"way north"}, "road"}};
  struct Row {
    const char* term;
    const char* line;
    bool plain;
    bool aliased;
  };
  const std::vector<Row> rows = {
      {"road", "Which road goes north?", true, true},
      {"road", "Are the roads watched?", true, true},        // a plural in the line
      {"roads", "Is this road safe?", true, true},           // a plural in the topic
      {"watch", "Who keeps the watches?", true, true},       // `es`
      {"road", "A broad street.", false, false},             // never part of a word
      // "giant" before a thing only describes it (Lore's B147).
      {"a giant", "What is a giant crab doing here?", false, false},
      {"that giant", "What are those giant ants?", false, false},
      {"giant", "Those giant crawling hands with rings on them?", false, false},
      {"the giant", "Who is the giant?", true, true},
      {"a giant", "Is that a giant with a hole in his belly?", true, true},
      {"the giant", "Who is the giant pulling the carriage?", true, true},
      {"the giant", "The giant blocks my way.", true, true},
      {"a giant", "A giant attacked me at the gate.", true, true},
      {"the giant", "Who put out the giant's fire?", true, true},
      {"giants", "What happened to the giants?", true, true},
      {"fire giant", "Where is the Fire Giant area?", true, true},
      {"elden ring", "Tell me of the Elden Ring.", true, true},
      {"elden ring", "Remember the ring I gave you?", false, false},  // a phrase needs all its words
      {"elden ring", "The ring, the elden one.", false, false},       // and in order, side by side
      {"castle", "What of the old fortress?", false, true},
      {"castle", "Who holds the keeps?", false, true},       // an alias' plural
      {"castles", "Who holds the keep?", false, true},       // the topic's plural, through its alias
      {"road", "Is there a way north?", false, true},        // an alias of two words
      {"road", "Is there a way to the north?", false, false},
      {"", "anything", false, false},
      // The price of setting plurals aside: `goods` reads in `good`. Topics are chosen to be specific.
      {"goods", "Good evening.", true, true},
  };
  for (const Row& r : rows) {
    CAPTURE(r.term);
    CAPTURE(r.line);
    const std::vector<std::string> w = words(r.line);
    CHECK(topic_in(r.term, w) == r.plain);
    CHECK(topic_in(r.term, w, aliases) == r.aliased);
  }
  // The aliases split once, as a loaded file holds them, answer exactly as the ones built by hand.
  std::vector<TopicAlias> split = aliases;
  for (TopicAlias& a : split) {
    a.topic_words = words(a.topic);
    for (const std::string& s : a.says) a.says_words.push_back(words(s));
  }
  for (const Row& r : rows) {
    CAPTURE(r.term);
    CAPTURE(r.line);
    const std::vector<std::string> w = words(r.line);
    CHECK(topic_in(r.term, w, split) == r.aliased);
    CHECK(topic_words_in(words(r.term), w, split) == r.aliased);
  }
}

const std::string kFord = "lore.things.test_bridge.gully_ford";

TEST_CASE("M2: the always lines stand whatever is said, and the talk chooses among the open topic units") {
  const UnitsWorld w = units_world();
  struct Row {
    std::string name;
    std::string state;
    Talk talk;
    std::string want;
  };
  const std::vector<Row> rows = {
      {"nothing said", "fresh", {}, kPost},
      {"no topic touched", "fresh", {{"A fine morning."}}, kPost},
      // `toll` is a topic of the bridge (its part inherits it) and of the wardens: three units at 4, all the
      // library's at the segment's priority, so by id.
      {"one term, three units", "fresh", {{"What is the toll?"}}, kPost + " " + kTrade + "=4 " + kBridge + "=4 " + kWatch + "=4"},
      {"two terms of one unit", "fresh", {{"Who is the stranger waiting on the road?"}}, kPost + " " + kStranger + "=12"},
      // Newest: `stranger` (4). Before it: `bridge` and `guard`: the watch 2 + 2, the bridge 2, and 2 more beside the
      // watch, a line of its own entry that scored 4 (proposal 0010: kPickRelated). At 4 the bridge segment's priority
      // (50) goes before the talk segment's (30). The wardens' trade, which the bridge's `see` names, comes with it.
      // Two words of an older line come to as much as one of the newest; what the newest names goes first (B208).
      {"older lines count half",
       "fresh",
       {{"What of the bridge guard?", "And that stranger?"}},
       kPost + " " + kStranger + "=4 " + kBridge + "=4 " + kWatch + "=4 " + kTrade + "=2"},
      // A line that points at nothing has turned to something else, and leaves them (B235).
      {"a line that turns away leaves the older ones",
       "fresh",
       {{"What of the bridge guard?", "And the stranger?"}},
       kPost + " " + kStranger + "=4"},
      {"only the two lines before the newest",
       "fresh",
       {{"What of the bridge?", "Fine weather.", "Truly.", "And the stranger?"}},
       kPost + " " + kStranger + "=4"},
      {"the NPC's last line counts as an older one",
       "fresh",
       {{"Go on."}, "A stranger waits there."},
       kPost + " " + kStranger + "=2"},
      {"a unit shown last turn leads its equals",
       "fresh",
       {{"What is the toll?"}, "", {kWatch}},
       kPost + " " + kWatch + "=5 " + kTrade + "=4 " + kBridge + "=4"},
      // Proposal 0010: being shown last turn orders the chosen and chooses nothing, so no line stays for that alone.
      {"shown last turn and untouched now: not chosen", "fresh", {{"A fine morning."}, "", {kStranger}}, kPost},
      // The bridge's two lines come beside the wardens' trade, whose `see` names the bridge.
      {"a plural and a possessive", "fresh", {{"The strangers' road, is it the warden's?"}},
       kPost + " " + kStranger + "=8 " + kTrade + "=4 " + kBridge + "=2 " + kWatch + "=2"},
      {"more places than the talk's three give no more room", "fresh", {{"What is the toll?"}, "", {}, {}, "", 9},
       kPost + " " + kTrade + "=4 " + kBridge + "=4 " + kWatch + "=4"},
      // After the castle's fall the warden's own view stands in the watch's place (O180), and its part is open.
      {"own text before the library's at an equal score",
       "after_godrick",
       {{"Who stands guard at the bridge?"}},
       "post post#slack watch_view=4 " + kBridge + "=4 " + kTrade + "=2 " + kFord + "=2"},
  };
  for (const Row& r : rows) {
    CAPTURE(r.name);
    CHECK(shape(lines_at(w, "test_tollwarden", r.state, r.talk)) == r.want);
  }

  // What a line carries: the unit's text, its certainty as the segment holds it, and the version given.
  const auto lines = lines_at(w, "test_tollwarden", "after_godrick", {{"Who stands guard at the bridge?"}});
  REQUIRE(lines.size() == 6);
  CHECK(lines[0].text == "The toll at the bridge is two coins for a traveller and four for a cart.");
  CHECK(lines[0].certainty == Certainty::Fact);
  CHECK(!lines[0].topic);
  CHECK(lines[2].text == "The castle's men will be back on the bridge before the season turns.");
  CHECK(lines[2].certainty == Certainty::Belief);
  CHECK(lines[2].topic);
  CHECK(!lines[2].offer);
  const auto fresh = lines_at(w, "test_tollwarden", "fresh", {{"Who keeps the watch?"}});
  REQUIRE(fresh.size() == 4);  // the watch, and beside it the bridge's base and the wardens' trade
  CHECK(fresh[1].id == kWatch);
  CHECK(fresh[1].version == 0);
  CHECK(fresh[1].text == "Men of the castle keep the watch on the bridge.");
}

TEST_CASE("M2: at most four always lines, by priority and then the file's order") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != kWarden) continue;
      const auto seg = [](const char* id, int priority) {
        return std::string("\n[[segment]]\nid = \"") + id + "\"\nwhen = [\"true\"]\nmode = \"always\"\ncertainty = \"fact\"\n" +
               "priority = " + std::to_string(priority) + "\ntext = \"An invented line of " + id + ".\"\n";
      };
      f.text += seg("a_low", 10) + seg("b_high", 90) + seg("c_mid", 80) + seg("d_mid", 80) + seg("e_top", 95);
    }
  });
  // post (80) stands before c_mid and d_mid (80) by the file's order; a_low and d_mid find no room.
  CHECK(shape(lines_at(w, "test_tollwarden", "fresh", {})) == "e_top b_high post c_mid");
  // The always lines are within the turn's ten, and leave the talk's lines their room.
  CHECK(shape(lines_at(w, "test_tollwarden", "fresh", {{"What is the toll?"}})) ==
        "e_top b_high post c_mid " + kTrade + "=4 " + kBridge + "=4 " + kWatch + "=4");
}

TEST_CASE("Proposal 0010: `knowledge.lines` holds the whole turn, the standing lines within it, the talk's narrowed first") {
  const UnitsWorld w = units_world();
  const FlagState fs = units_state(w, "fresh");
  const std::vector<std::string> said = {"What is the toll?"};
  TurnTalk talk;
  talk.player = said;
  const auto at = [&](std::size_t lines) {
    talk.lines = lines;
    return shape(w.knowledge.knowledge_lines(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk));
  };
  // The setting's floor is 4 (behaviour.hpp); the selection narrows to whatever it is given.
  CHECK(at(kKnowledgeLinesDefault) == kPost + " " + kTrade + "=4 " + kBridge + "=4 " + kWatch + "=4");
  CHECK(at(4) == kPost + " " + kTrade + "=4 " + kBridge + "=4 " + kWatch + "=4");
  CHECK(at(3) == kPost + " " + kTrade + "=4 " + kBridge + "=4");
  CHECK(at(1) == kPost);
  // The cue's own line takes one place of the turn (MEM §12.13): the caller gives one fewer of the talk's three.
  talk.topic_slots = kTopicLinesMax - 1;
  CHECK(at(4) == kPost + " " + kTrade + "=4 " + kBridge + "=4");
  CHECK(at(kKnowledgeLinesDefault) == kPost + " " + kTrade + "=4 " + kBridge + "=4 " + kWatch + "=4");
}

TEST_CASE("V119: the speaker's own last words find lines only where the newest line hangs on them") {
  const UnitsWorld w = units_world();
  const std::string reply = "Two coins is the toll, as it always was.";
  const auto at = [&](const std::string& line) { return shape(lines_at(w, "test_tollwarden", "fresh", {{line}, reply})); };
  const std::string found = at("How much is it?");
  CHECK(found.find(kTrade + "=2") != std::string::npos);
  // It points, asks for more, asks the speaker what they want, or says too little by itself.
  for (const char* line : {"And who pays that?", "Is there no way round?", "Tell me something more about yourself.", "Why?",
                           "What do you want from somebody like me?", "How can I help you today?", ""}) {
    CAPTURE(line);
    CHECK(at(line) == found);
  }
  // It speaks of something else, and would only bring back what the speaker spoke of.
  for (const char* line : {"I had a dream about my mother.", "Everything went wrong this morning.", "My feet are killing me.",
                           "I miss home.", "I've no one left to go home to."}) {
    CAPTURE(line);
    CHECK(at(line) == kPost);
  }
  // What the Tarnished said before counts as it did.
  CHECK(shape(lines_at(w, "test_tollwarden", "fresh", {{"What is the toll?", "My feet are killing me."}, "Two coins."})) ==
        found);
}

TEST_CASE("M2: a known piece of news block 5b has no room for is offered when the talk touches its topics") {
  const UnitsWorld w = units_world();
  const std::string star = "w:star_fallen";
  // The warden's own line for the star (its `news` segment), once the general has fallen.
  const Talk asked = {{"Did you see the star come down?"}, "", {}, {star}};
  const auto lines = lines_at(w, "test_tollwarden", "after_radahn", asked);
  CHECK(shape(lines) == "post post#slack +" + star + "=4");
  REQUIRE(lines.size() == 3);
  CHECK(lines[2].text == "A star came down beyond the hills, and no cart crossed the bridge that day.");
  CHECK(lines[2].version == -1);

  // Not offered: block 5b shows it; the cue's own line carries it; the talk does not touch it; it is not known yet.
  CHECK(shape(lines_at(w, "test_tollwarden", "after_radahn", {{"Did you see the star come down?"}})) == "post post#slack");
  Talk cued = asked;
  cued.cued = star;
  CHECK(shape(lines_at(w, "test_tollwarden", "after_radahn", cued)) == "post post#slack");
  CHECK(shape(lines_at(w, "test_tollwarden", "after_radahn", {{"A fine morning."}, "", {}, {star}})) == "post post#slack");
  CHECK(shape(lines_at(w, "test_tollwarden", "fresh", asked)) == "post");

  // An offer shares the turn's room with the units, its rank standing for a priority (MEM §5.4): the star's rank is
  // above the bridge segment's 50, so at an equal score it leads. (The ford comes beside the bridge.)
  const Talk both = {{"The star, the toll: which matters more?"}, "", {}, {star}, "", kTopicLinesMax};
  CHECK(shape(lines_at(w, "test_tollwarden", "after_radahn", both)) ==
        "post post#slack +" + star + "=4 " + kTrade + "=4 " + kBridge + "=4 " + kFord + "=2");

  CHECK(w.knowledge.topics_of(star).size() == 6);
  CHECK(w.knowledge.topics_of("w:no_such_stage").empty());
  CHECK(w.knowledge.topics_of("q:test_stake.castle_news").empty());
}

TEST_CASE("M2: the aliases file is read for matching, and refused in fixed words") {
  const UnitsWorld w = units_world();
  REQUIRE(!w.knowledge.aliases().empty());
  // `crossing` is no topic of the bridge; an alias makes `span` stand for `bridge`.
  CHECK(shape(lines_at(w, "test_tollwarden", "fresh", {{"Is the span sound?"}})) == kPost);
  const UnitsWorld aliased = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kAliasesPath) f.text += "\n[[alias]]\nsays = [\"span\", \"stone arch\"]\ntopic = \"bridge\"\n";
    }
  });
  CHECK(shape(lines_at(aliased, "test_tollwarden", "fresh", {{"Is the span sound?"}})) ==
        kPost + " " + kBridge + "=4 " + kWatch + "=4 " + kTrade + "=2");
  CHECK(shape(lines_at(aliased, "test_tollwarden", "fresh", {{"Who built the stone arches?"}})) ==
        kPost + " " + kBridge + "=4 " + kWatch + "=4 " + kTrade + "=2");
  // An alias and its topic in one line count once: one term.
  CHECK(shape(lines_at(aliased, "test_tollwarden", "fresh", {{"The span, the bridge: is it sound?"}})) ==
        kPost + " " + kBridge + "=4 " + kWatch + "=4 " + kTrade + "=2");

  const std::string path(kAliasesPath);
  const auto adding = [&](const std::string& more) {
    return units_errors([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == path) f.text += more;
      }
    });
  };
  CHECK(any_has(adding("\n[[alias]]\nsays = [\"...\"]\ntopic = \"bridge\"\n"), "each of says and the topic holds a word"));
  CHECK(any_has(adding("\n[[alias]]\nsays = [\"span\"]\ntopic = \"!\"\n"), "each of says and the topic holds a word"));
  CHECK(!adding("\n[[alias]]\nsays = [\"span\"]\n").empty());                       // no topic
  CHECK(!adding("\n[[alias]]\nsays = []\ntopic = \"bridge\"\n").empty());           // no word said
  CHECK(!adding("\n[[alias]]\nsays = [\"span\"]\ntopic = \"bridge\"\nnote = \"x\"\n").empty());  // an unknown key
  CHECK(adding("\n[[alias]]\nsays = [\"span\"]\ntopic = \"bridge\"\n").empty());
}

TEST_CASE("M2: the public lexicon is read from lexicon/public.toml") {
  const UnitsWorld w = units_world();
  const auto lexicon = w.knowledge.public_lexicon();
  CHECK(std::find(lexicon.begin(), lexicon.end(), "Tarnished") != lexicon.end());
  const auto refused = units_errors_with(std::string(kPublicLexiconPath), "format = 1", "format = 2");
  CHECK(!refused.empty());
}

TEST_CASE("M2: block 3's later truths are the open self units, in the file's order") {
  const UnitsWorld w = units_world();
  const auto self_at = [&](const std::string& state) {
    const FlagState fs = units_state(w, state);
    return w.knowledge.self_lines(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs));
  };
  CHECK(self_at("fresh") == std::vector<std::string>{"You have kept the toll at the bridge since before its gate was mended."});
  CHECK(self_at("after_godrick") ==
        std::vector<std::string>{"You have kept the toll at the bridge since before its gate was mended.",
                                 "With the castle masterless, you no longer know whom the toll is for."});
  // An NPC with no self segment has none.
  const FlagState fs = units_state(w, "after_godrick");
  CHECK(w.knowledge.self_lines(units_subject(w, "kale"), fs, w.knowledge.derive(fs)).empty());
}

TEST_CASE("M2: a unit's text by id, for the memory job's context line") {
  const UnitsWorld w = units_world();
  const Knowledge& k = w.knowledge;
  CHECK(k.unit_text("test_tollwarden", "post", -1) == "The toll at the bridge is two coins for a traveller and four for a cart.");
  CHECK(k.unit_text("test_tollwarden", "post#slack", -1) ==
        "Since word of a great fall came down the road, fewer carts pay the toll.");
  CHECK(k.unit_text("test_tollwarden", "watch_view", -1) ==
        "The castle's men will be back on the bridge before the season turns.");
  // The library's: an entry's own text, a part, and a part's version as it was shown.
  CHECK(k.unit_text("test_tollwarden", kBridge, -1) ==
        "A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.");
  CHECK(k.unit_text("test_tollwarden", kWatch, 0) == "Men of the castle keep the watch on the bridge.");
  CHECK(k.unit_text("test_tollwarden", kWatch, 1) != k.unit_text("test_tollwarden", kWatch, 0));
  CHECK(!k.unit_text("test_tollwarden", kWatch, 2).empty());
  // Nothing for what no file holds: a version past the last, a part or an id unknown, another NPC's segment.
  CHECK(k.unit_text("test_tollwarden", kWatch, 3).empty());
  CHECK(k.unit_text("test_tollwarden", kBridge + "#no_such_part", -1).empty());
  CHECK(k.unit_text("test_tollwarden", "lore.things.test_bridge.no_such_entry", -1).empty());
  CHECK(k.unit_text("test_tollwarden", "no_such_segment", -1).empty());
  CHECK(k.unit_text("kale", "post", -1).empty());
  CHECK(k.unit_text("no_such_npc", "post", -1).empty());
}
