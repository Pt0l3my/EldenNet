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
      {warden, "news = \"w:castle_risen\"\n", "segment[8].news: names no world stage"},
      {warden, "news = \"q:nobody\"\ncertainty = \"rumour\"\n", "segment[8].news: names no track"},
      {warden, "news = \"q:test_tollwarden\"\ncertainty = \"rumour\"\n", "segment[8].news: never the NPC's own track (W8)"},
      {stake, "news = \"q:test_stake\"\ncertainty = \"rumour\"\n", "segment[6].news: never the NPC's own track (W8)"},
      {warden, "news = \"q:manor\"\nfrom = \"feasting\"\ncertainty = \"rumour\"\n", "segment[8].from: names no step of its track"},
      {warden, "news = \"w:capital_ashen\"\nspoiler = 2\n", "segment[8].spoiler: at least its item's"},
      {warden, "news = \"w:star_fallen\"\nspoiler = 1\n", "segment[8].news: another news segment of this file names the same item"},
      // The fixture persona's file holds its own stake in the castle's fall: a second segment is the same item twice.
      {stake, "news = \"w:castle_fallen\"\nby = \"own\"\nspoiler = 1\n",
       "segment[6].news: another news segment of this file names the same item"},
  };
  for (const Row& r : rows) {
    CAPTURE(r.segment);
    const auto errors = adding(r.path, r.segment);
    CHECK_MESSAGE(any_has(errors, r.words), joined(errors));
  }
  // A track of the world files, and a step of it, are fine.
  CHECK(adding(warden, "news = \"q:manor\"\nfrom = \"vigil\"\ncertainty = \"rumour\"\nspoiler = 2\n").empty());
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

TEST_CASE("NPC §3.1: a stage at \"here\" stands where the Tarnished is, or at the persona's home while that is unknown") {
  // The fixture persona, at home in the lake country, waits at "here" now (K194): met wherever the Tarnished is.
  const UnitsWorld w = units_world_with(
      [](std::vector<ContentFile>& files) { replace_in(files, "personas/test_stake.toml", "at = \"limgrave\"", "at = \"here\""); });
  const std::size_t stake = units_subject(w, "test_stake");
  const auto at = [&](const std::string& state, std::optional<std::string> region) {
    FlagState fs = units_state(w, state);
    fs.region = std::move(region);
    return fs;
  };
  const auto path_of = [&](const FlagState& fs, const std::string& item) -> std::optional<Path> {
    for (const KnownLine& l : w.knowledge.known_lines(stake, fs, w.knowledge.derive(fs))) {
      if (l.known.item == item) return l.known.path;
    }
    return std::nullopt;
  };
  // A regional stage is heard near where the Tarnished stands, and only as word of the road elsewhere; while the
  // region is unknown the stage stands at home, which is not the red general's country.
  CHECK(path_of(at("after_radahn", "caelid"), "w:general_fallen") == Path::Near);
  CHECK(path_of(at("after_radahn", "limgrave"), "w:general_fallen") == Path::Word);
  CHECK(path_of(at("after_radahn", std::nullopt), "w:general_fallen") == Path::Word);
  // The sky: none over the Hold, so the star's fall is word of the road there; the home's sky while unknown.
  CHECK(path_of(at("after_radahn", "roundtable"), "w:star_fallen") == Path::Word);
  CHECK(path_of(at("after_radahn", "limgrave"), "w:star_fallen") == Path::Sky);
  CHECK(path_of(at("after_radahn", std::nullopt), "w:star_fallen") == Path::Sky);

  // Local talk (MEM §12.13), for an eager persona met within the hour, its own castle news already seen: the first new
  // item heard near is here where the Tarnished stands, else at home; the home stands for here while unknown.
  const auto cue_at = [&](const FlagState& fs) {
    NewsRecord r;
    r.temperament = "eager";
    r.pt_now = 10 * 3600000;
    r.seen_pt = r.pt_now - 3600000;
    r.seen = {Seen{"w:castle_fallen", Certainty::Fact}};
    return w.knowledge.cue(stake, fs, w.knowledge.derive(fs), r);
  };
  CHECK(cue_at(at("after_radahn", "caelid")) == Cue{"w:general_fallen", CueWhy::LocalHere});
  CHECK_FALSE(cue_at(at("after_radahn", "limgrave")).has_value());
  CHECK(cue_at(at("two_runes", "caelid")) == Cue{"w:queen_fallen", CueWhy::LocalHome});
  CHECK(cue_at(at("two_runes", std::nullopt)) == Cue{"w:queen_fallen", CueWhy::LocalHere});

  // One with no home: while the Tarnished's region is unknown, "here" stands at the last region an earlier stage gives.
  const UnitsWorld homeless = units_world_with([](std::vector<ContentFile>& files) {
    replace_in(files, "personas/test_stake.toml", "home = [\"liurnia\"]", "home = []");
    replace_in(files, "personas/test_stake.toml", "id = \"castle_news\"\nwhen = \"world('castle_fallen')\"\n",
               "id = \"castle_news\"\nwhen = \"world('castle_fallen')\"\nat = \"here\"\n");
  });
  const std::size_t roamer = units_subject(homeless, "test_stake");
  const auto roaming = [&](std::optional<std::string> region, const std::string& item) -> std::optional<Path> {
    FlagState fs = units_state(homeless, "after_radahn");
    fs.region = std::move(region);
    for (const KnownLine& l : homeless.knowledge.known_lines(roamer, fs, homeless.knowledge.derive(fs))) {
      if (l.known.item == item) return l.known.path;
    }
    return std::nullopt;
  };
  CHECK(roaming(std::nullopt, "w:star_fallen") == Path::Sky);  // the grassland's sky, from the waiting stage
  CHECK(roaming("roundtable", "w:star_fallen") == Path::Word);
  CHECK(roaming("caelid", "w:general_fallen") == Path::Near);

  // The build takes "here" as a value of its own, and still refuses a region that does not exist.
  CHECK(units_errors_with("personas/test_stake.toml", "at = \"limgrave\"", "at = \"here\"").empty());
  CHECK(any_has(units_errors_with("personas/test_stake.toml", "at = \"limgrave\"", "at = \"the_moon\""), "names no region"));
}
