// News segments as known(P)'s inputs (proposal 0006 §4.1, §6; MEM §12.2, §12.5): a `news` segment with by = "tie"
// gives prominence and a line, and a path of its own when it has a certainty; one with by = "own" is the NPC's own
// stake, open while its criteria hold. Since M3 these segments are the only way to write either: the persona file's
// [[awareness.tie]] and a stage's `knows` are refused at load (tests/content/test_content.cpp).
#include <doctest.h>

#include <string>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

void replace_in(std::vector<ContentFile>& files, const std::string& path, const std::string& from, const std::string& to) {
  bool changed = false;
  for (ContentFile& f : files) {
    if (f.path != path) continue;
    const auto at = f.text.find(from);
    REQUIRE_MESSAGE(at != std::string::npos, from);
    f.text.replace(at, from.size(), to);
    changed = true;
  }
  REQUIRE_MESSAGE(changed, path);
}

}  // namespace

TEST_CASE("K4: an own segment holds while its criteria hold, with its own line; a tie needs the NPC to hear") {
  // The fixture persona's own stake with a line of its own, and a tie to the far capital's king.
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    // Its own stake is in the fixture file already (the segment `castle`); here it gains a line of its own.
    replace_in(files, "knowledge/npcs/test_stake.toml", "news    = \"w:castle_fallen\"\nspoiler = 1\n",
               "news    = \"w:castle_fallen\"\nspoiler = 1\ntext    = \"The castle has fallen, and the one you wait for was in it.\"\n");
    for (ContentFile& f : files) {
      if (f.path != "knowledge/npcs/test_stake.toml") continue;
      f.text += "\n[[segment]]\nid = \"king\"\nblock = \"news\"\nwhen = [\"true\"]\nnews = \"w:capital_king_fallen\"\nspoiler = 2\n"
                "text = \"They say the capital has no king.\"\n"
                "\n[[segment]]\nid = \"king_heard\"\nblock = \"news\"\nwhen = [\"boss('rykard') || boss('morgott')\"]\n"
                "news = \"w:manor_lord_fallen\"\ncertainty = \"rumour\"\nspoiler = 2\n";
    }
  });
  const std::size_t stake = units_subject(w, "test_stake");
  const auto lines = [&](const FlagState& fs) { return w.knowledge.known_lines(stake, fs, w.knowledge.derive(fs)); };
  const auto line_of = [&](const FlagState& fs, const std::string& item) -> std::optional<KnownLine> {
    for (const KnownLine& l : lines(fs)) {
      if (l.known.item == item) return l;
    }
    return std::nullopt;
  };
  CHECK_FALSE(line_of(units_state(w, "fresh"), "w:castle_fallen").has_value());
  const auto castle = line_of(units_state(w, "after_godrick"), "w:castle_fallen");
  REQUIRE(castle.has_value());
  CHECK(castle->known == Known{"w:castle_fallen", Certainty::Fact, Path::Own, true});
  CHECK_FALSE(castle->tied);  // its own, not a tie
  CHECK(castle->line == "The castle has fallen, and the one you wait for was in it.");
  CHECK(castle->segments == std::vector<std::string>{"castle"});
  // The castle's fall as an unverified lead: the stage is not settled, and nothing is its own.
  CHECK_FALSE(line_of(unverified(w, units_state(w, "after_godrick"), "boss.godrick"), "w:castle_fallen").has_value());

  // A tie with no certainty gives prominence and a line, never the news itself: the far king's fall reaches the
  // grassland by no path, so the persona does not know it, tie or no tie.
  CHECK_FALSE(line_of(units_state(w, "after_morgott"), "w:capital_king_fallen").has_value());
  // A tie with a certainty is a path of its own (the persona hears all): the manor lord's fall, as rumour.
  const auto manor = line_of(units_state(w, "after_rykard"), "w:manor_lord_fallen");
  REQUIRE(manor.has_value());
  CHECK(manor->known == Known{"w:manor_lord_fallen", Certainty::Rumour, Path::Tie, true});
  // At spoiler 2 its criterion is verified on its own: joined by ||, one unverified flag shuts it (O173).
  CHECK_FALSE(line_of(unverified(w, units_state(w, "ashen"), "boss.morgott"), "w:manor_lord_fallen").has_value());
  CHECK(line_of(units_state(w, "ashen"), "w:manor_lord_fallen").has_value());
}

TEST_CASE("K4: a news segment's item is checked, and one item is given once") {
  const std::string stake = "knowledge/npcs/test_stake.toml";
  const std::string warden = "knowledge/npcs/test_tollwarden.toml";
  const auto adding = [&](const std::string& path, const std::string& segment) {
    return units_errors([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == path) f.text += "\n[[segment]]\nid = \"added\"\nblock = \"news\"\nwhen = [\"true\"]\n" + segment;
      }
    });
  };
  struct Row {
    std::string path, segment;
    const char* words;
  };
  const std::vector<Row> rows = {
      {warden, "news = \"w:castle_risen\"\n", "segment[7].news: names no world stage"},
      {warden, "news = \"q:nobody\"\ncertainty = \"rumour\"\n", "segment[7].news: names no track"},
      {warden, "news = \"q:test_tollwarden\"\ncertainty = \"rumour\"\n", "segment[7].news: never the NPC's own track (W8)"},
      {stake, "news = \"q:test_stake\"\ncertainty = \"rumour\"\n", "segment[5].news: never the NPC's own track (W8)"},
      {warden, "news = \"q:tanith\"\nfrom = \"feasting\"\ncertainty = \"rumour\"\n", "segment[7].from: names no step of its track"},
      {warden, "news = \"w:capital_ashen\"\nspoiler = 2\n", "segment[7].spoiler: at least its item's"},
      {warden, "news = \"w:star_fallen\"\nspoiler = 1\n", "segment[7].news: another news segment of this file names the same item"},
      // The fixture persona's file holds its own stake in the castle's fall: a second segment is the same item twice.
      {stake, "news = \"w:castle_fallen\"\nby = \"own\"\nspoiler = 1\n",
       "segment[5].news: another news segment of this file names the same item"},
  };
  for (const Row& r : rows) {
    CAPTURE(r.segment);
    const auto errors = adding(r.path, r.segment);
    CHECK_MESSAGE(any_has(errors, r.words), joined(errors));
  }
  // A track of the world files, and a step of it, are fine.
  CHECK(adding(warden, "news = \"q:tanith\"\nfrom = \"vigil\"\ncertainty = \"rumour\"\nspoiler = 2\n").empty());
}

TEST_CASE("M1: a tie to the track of a persona the player turned off is inert, with a note") {
  const std::string segment = "\n[[segment]]\nid = \"stranger\"\nblock = \"news\"\nwhen = [\"true\"]\nnews = \"q:test_stake\"\n"
                              "from = \"castle_news\"\ncertainty = \"rumour\"\nspoiler = 1\n";
  const auto stake_off = [](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == "identity/personas.toml" && f.origin == ContentOrigin::Override) f.text += "enabled = false\n";
    }
  };
  const auto notes_of = [](const UnitsWorld& w) {
    std::vector<std::string> out;
    for (const Knowledge::Note& n : w.knowledge.notes()) out.push_back((n.unheld ? "unheld " : "off ") + describe(n.at));
    return out;
  };
  const auto knows_stake = [](const UnitsWorld& w, const char* state) {
    const FlagState fs = units_state(w, state);
    for (const Known& k : w.knowledge.known(units_subject(w, "kale"), fs, w.knowledge.derive(fs))) {
      if (k.item.rfind("q:test_stake", 0) == 0) return true;
    }
    return false;
  };

  SUBCASE("a news segment") {
    // On: the tie reaches the pilot once the stranger's track has moved.
    const UnitsWorld on = units_world_with([&](std::vector<ContentFile>& files) {
      replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", segment + "\n# His own line for the castle's fall");
    });
    CHECK(on.knowledge.notes().empty());
    CHECK_FALSE(knows_stake(on, "fresh"));
    CHECK(knows_stake(on, "after_godrick"));
    // Off: the content still loads, the tie is silent, and a note says so (twice: the toll-warden's own tie too).
    const UnitsWorld off = units_world_with([&](std::vector<ContentFile>& files) {
      replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", segment + "\n# His own line for the castle's fall");
      stake_off(files);
    });
    CHECK_FALSE(knows_stake(off, "after_godrick"));
    const std::vector<std::string> notes = notes_of(off);
    REQUIRE(notes.size() == 2);
    CHECK(notes[0].rfind("off knowledge/npcs/kale.toml:", 0) == 0);
    CHECK(notes[0].find(": segment[1].news: its persona is turned off: the tie is inert") != std::string::npos);
    CHECK(notes[1].rfind("off knowledge/npcs/test_tollwarden.toml:", 0) == 0);
  }

  SUBCASE("a track no row of the index holds is still the author's error") {
    std::string nobody_segment = segment;
    nobody_segment.replace(nobody_segment.find("q:test_stake"), 12, "q:test_nobody");
    const auto errors = units_errors([&](std::vector<ContentFile>& files) {
      replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", nobody_segment + "\n# His own line");
    });
    CHECK_MESSAGE(any_has(errors, "segment[1].news: names no track"), joined(errors));
  }

  SUBCASE("the core loads, and warns once") {
    std::vector<ContentFile> files = units_files();
    Core before;
    REQUIRE(before.load_content(files, Realm::Eval).empty());
    const std::size_t quiet = before.content_warnings().size();
    replace_in(files, "knowledge/npcs/kale.toml", "# His own line for the castle's fall", segment + "\n# His own line for the castle's fall");
    stake_off(files);
    Core core;
    REQUIRE(core.load_content(files, Realm::Eval).empty());
    REQUIRE(core.content_warnings().size() == quiet + 1);
    const ContentError& w = core.content_warnings().back();
    CHECK(w.file == "knowledge/npcs/kale.toml");
    CHECK(w.problem == "segment[1].news: its persona is turned off: the tie is inert");
  }
}
