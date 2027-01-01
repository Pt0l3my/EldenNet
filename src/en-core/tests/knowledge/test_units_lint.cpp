// The knowledge files' lints and the unlock golden (proposal 0006 §9.3, §9.4; units_lint.hpp): the fixtures lint with no
// error and no warning, each lint is tripped by one change to them, and the golden the tool wrote is the one the engine
// gives. Invented data throughout.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "en/core/speech_content.hpp"  // kLightPath
#include "en/core/units_lint.hpp"
#include "units_rig.hpp"

using namespace en::core;
using namespace en::core::test;

namespace {

// The fixture states in the order the tool reads them: by file name.
constexpr std::array<const char*, 14> kByName = {"after_godrick", "after_mohg", "after_morgott", "after_radahn",
                                                 "after_rykard", "ashen", "capital_reached", "erdtree_burned",
                                                 "festival", "fresh", "lake_no_rune", "late_on",
                                                 "midway", "two_runes"};

const std::string kBridge = "knowledge/lore/things/test_bridge.toml";
const std::string kAge = "knowledge/lore/history/test_age.toml";
const std::string kWarden = "knowledge/npcs/test_tollwarden.toml";

std::vector<LintState> lint_states(const UnitsWorld& w) {
  std::vector<LintState> out;
  for (const char* name : kByName) out.push_back(LintState{name, units_state(w, name)});
  return out;
}

struct Change {
  std::string path, from, to;
};

// The NPCs a change is for: the fixtures' own, and the one whose file it changes. The others are what the lint of the
// unchanged files reads (lint_unchanged() below).
std::vector<std::string> npcs_of(const std::vector<Change>& changes) {
  std::vector<std::string> out = {"test_stake", "test_tollwarden"};
  for (const Change& c : changes) {
    for (const std::string_view folder : {"knowledge/npcs/", "personas/", "characters/"}) {
      if (c.path.rfind(folder, 0) != 0 || c.path.size() < folder.size() + 5) continue;
      out.push_back(c.path.substr(folder.size(), c.path.size() - folder.size() - 5));  // less ".toml"
    }
  }
  return out;
}

// What the lints say of the fixtures once each change has replaced its first `from` by `to`: of every NPC's file with
// no change, else of the library and of the NPCs the changes are for (npcs_of).
std::vector<std::string> lint_with(const std::vector<Change>& changes, UnitLintOptions options = {}) {
  if (!changes.empty()) options.npcs = npcs_of(changes);
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (const Change& c : changes) {
      bool changed = false;
      for (ContentFile& f : files) {
        if (f.path != c.path) continue;
        const auto at = f.text.find(c.from);
        if (at == std::string::npos) continue;  // a path given twice (shipped, then laid over): the one that holds it
        f.text.replace(at, c.from.size(), c.to);
        changed = true;
      }
      REQUIRE_MESSAGE(changed, (c.path + ": " + c.from));
    }
  });
  const std::vector<LintState> states = lint_states(w);
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_units(w.knowledge, states, options)) out.push_back(describe(f));
  return out;
}

// The same with no change, read once: every NPC's file, which takes seconds in a debug build.
const std::vector<std::string>& lint_unchanged() {
  static const std::vector<std::string> found = lint_with({});
  return found;
}

// One finding holds every one of the words.
bool finds(const std::vector<std::string>& findings, std::initializer_list<std::string_view> words) {
  return std::any_of(findings.begin(), findings.end(), [&](const std::string& f) {
    return std::all_of(words.begin(), words.end(), [&](std::string_view w) { return f.find(w) != std::string::npos; });
  });
}

std::string repeated(std::string_view word, std::size_t n) {
  std::string out;
  for (std::size_t i = 0; i < n; ++i) out += (i == 0 ? "" : " ") + std::string(word);
  return out;
}

}  // namespace

TEST_CASE("KN: the fixtures lint with no error, and no warning but of what nobody is given; no file: reported") {
  const std::vector<std::string>& found = lint_unchanged();
  for (const std::string& f : found) {
    // Every region has its gate since Lore's e76 (O207); what nobody is given (KN18) has a case of its own, and so have
    // the looks that meet a search word of the fixtures' (KN20).
    CHECK_MESSAGE((f.rfind("KN9 report ", 0) == 0 || f.rfind("KN18 warn ", 0) == 0 || f.rfind("KN20 warn ", 0) == 0), f);
  }
  CHECK_FALSE(finds(found, {"lantern_keeper"}));  // his file ships since M2
  CHECK_FALSE(finds(found, {"kale"}));  // the pilot's file ships, and lints clean
  CHECK_FALSE(finds(found, {"test_stake"}));
  CHECK_FALSE(finds(found, {"test_tollwarden"}));
}

TEST_CASE("KN: a finding reads rule, level, file, line and key in fixed words, and never a value of the file") {
  const std::vector<std::string> found = lint_with({{kAge, "spoiler = 2", "spoiler = 1"}});
  REQUIRE(finds(found, {"KN5 error knowledge/lore/history/test_age.toml:"}));
  for (const std::string& f : found) {
    CHECK_MESSAGE(f.find("Smoke") == std::string::npos, f);
    CHECK_MESSAGE(f.find("erdtree_burned'") == std::string::npos, f);
  }
}

TEST_CASE("KN1: a stand-in for a unit its file does not link is a warning") {
  const std::vector<std::string> found =
      lint_with({{kWarden, "over      = [\"lore.things.test_bridge.toll_bridge#watch\"]", "over      = [\"lore.peoples.tollfolk.wardens#oath\"]"}});
  CHECK_MESSAGE(finds(found, {"KN1 warn", "segment[2].over: stands in for a unit this file does not link"}), joined(found));
}

TEST_CASE("KN1: an `about` that names no one the content holds is a warning, and excludes no one") {
  const std::vector<std::string> found = lint_with({{"knowledge/lore/figures/strangers.toml", "about   = \"test_stake\"",
                                                     "about   = \"test_nobody\""}});
  CHECK_MESSAGE(finds(found, {"KN1 warn knowledge/lore/figures/strangers.toml", "entry[0].about: names no persona or character"}),
                joined(found));
}

TEST_CASE("KN1: a tie to a persona the player turned off is reported, and is no error") {
  const std::vector<std::string> found =
      lint_with({{"identity/personas.toml", "file = \"personas/test_stake.toml\"\n", "file = \"personas/test_stake.toml\"\nenabled = false\n"}});
  CHECK_MESSAGE(finds(found, {"KN1 report knowledge/npcs/test_tollwarden.toml", "segment[6].news: its persona is turned off: the tie is inert"}),
                joined(found));
  for (const std::string& f : found) {
    CHECK_MESSAGE(f.find(" error ") == std::string::npos, f);
  }
}

TEST_CASE("KN3: a part or a version whose own criterion holds where its parent is closed is a warning") {
  SUBCASE("a part") {
    const std::vector<std::string> found =
        lint_with({{kWarden, "id        = \"post\"\nwhen      = [\"true\"]", "id        = \"post\"\nwhen      = [\"knows('queen_fallen')\"]"}});
    CHECK_MESSAGE(finds(found, {"KN3 warn", "segment[0].part[0].when: holds at after_godrick, where its parent is closed"}), joined(found));
  }
  SUBCASE("a version") {
    const std::vector<std::string> found = lint_with(
        {{kBridge, "id      = \"lore.things.test_bridge.toll_bridge\"\nwhen    = [\"true\"]",
          "id      = \"lore.things.test_bridge.toll_bridge\"\nwhen    = [\"world('queen_fallen')\"]"}});
    CHECK_MESSAGE(finds(found, {"KN3 warn", "entry[0].part[0].version[1].when: holds at after_godrick, where its part is closed"}),
                  joined(found));
    // A version of `true` narrows nothing, and is no finding.
    CHECK_FALSE(finds(found, {"KN3", "version[0].when"}));
  }
}

TEST_CASE("KN4: gaps, dead versions and a slip in the versions' order are warnings") {
  SUBCASE("a gap, unless the part says it is meant") {
    const std::vector<std::string> found = lint_with({{kBridge, "  silent  = true\n", ""}});
    CHECK_MESSAGE(finds(found, {"KN4 warn", "entry[0].part[1]: is open at fresh and no version holds (a gap"}), joined(found));
  }
  SUBCASE("a version that holds at no fixture state") {
    const std::vector<std::string> found =
        lint_with({{kBridge, "[\"world('capital_ashen')\"]", "[\"world('capital_ashen') && journey >= 2\"]"}});
    CHECK_MESSAGE(finds(found, {"KN4 warn", "entry[0].part[0].version[2]: holds at no fixture state"}), joined(found));
  }
  SUBCASE("a later winner of a lower spoiler") {
    const std::vector<std::string> found =
        lint_with({{kBridge, "text = \"Men of the castle", "spoiler = 2\n    text = \"Men of the castle"}});
    CHECK_MESSAGE(finds(found, {"KN4 warn", "entry[0].part[0].version[1]: wins at after_godrick over an earlier version of a higher"}),
                  joined(found));
  }
  SUBCASE("a gap that shows only with a world stage the versions name turned off") {
    const std::vector<std::string> found = lint_with(
        {{kBridge, "[[entry]]\nid      = \"lore.things.test_bridge.gully_ford\"",
          "  [[entry.part]]\n  id      = \"gate\"\n  when    = [\"boss('godrick')\"]\n  spoiler = 1\n"
          "    [[entry.part.version]]\n    when = [\"world('castle_fallen')\"]\n"
          "    text = \"The bridge's gate stands open, and no one asks why.\"\n\n"
          "[[entry]]\nid      = \"lore.things.test_bridge.gully_ford\""}});
    CHECK_MESSAGE(finds(found, {"KN4 warn", "entry[0].part[2]: is open at after_godrick with castle_fallen off and no version holds"}),
                  joined(found));
    CHECK_FALSE(finds(found, {"entry[0].part[2]: is open at after_godrick and no version holds"}));
  }
}

TEST_CASE("KN5: a level's spoiler is at least what its criteria read, and a spoiler unit's chain holds a criterion") {
  SUBCASE("its own criteria") {
    const std::vector<std::string> found = lint_with({{kAge, "spoiler = 2", "spoiler = 1"}});
    CHECK_MESSAGE(finds(found, {"KN5 error", "entry[0].spoiler: lower than the flags and world stages its criteria read"}), joined(found));
  }
  SUBCASE("a segment of its own text open at every state") {
    const std::vector<std::string> found = lint_with({{kWarden, "when      = [\"knows('castle_fallen')\"]\ncertainty = \"belief\"",
                                                       "when      = [\"true\"]\ncertainty = \"belief\""}});
    CHECK_MESSAGE(finds(found, {"KN5 error", "segment[2]", "a unit of spoiler 1 or more is open at every state"}), joined(found));
  }
  SUBCASE("a linked unit: the library's criteria and the segment's together") {
    const std::vector<std::string> found =
        lint_with({{kBridge, "when    = [\"world('castle_fallen')\", \"runes >= 2\"]", "when    = [\"true\"]"}});
    CHECK_MESSAGE(finds(found, {"KN5 error knowledge/npcs/test_tollwarden.toml", "segment[3].link: a unit of spoiler 1 or more"}),
                  joined(found));
    CHECK_MESSAGE(finds(found, {"KN5 error knowledge/npcs/test_stake.toml", "segment[1].link: a unit of spoiler 1 or more"}), joined(found));
  }
  SUBCASE("the library's region() opens ground of spoiler 1 at most (O198)") {
    const std::string drift = "knowledge/lore/places/snowfield.toml";
    const std::vector<std::string> found = lint_with({{drift, "spoiler = 1", "spoiler = 2"}});
    CHECK_MESSAGE(finds(found, {"KN5 error", drift, "entry[0].when[1]: region() opens library ground of spoiler 1 at most (O198)"}),
                  joined(found));
    CHECK_FALSE(finds(lint_unchanged(), {"(O198)"}));
  }
}

TEST_CASE("KN6: at a release, a route at spoiler 2 or more on a flag with no id is reported inert (O209)") {
  UnitLintOptions release;
  release.release = true;
  const std::vector<std::string> found = lint_with({}, release);
  // The fixtures' flags are test aliases (`ci:` evidence), read in the eval's realm alone: both routes inert in game.
  const auto inert = [](const std::vector<std::string>& f, const char* at) {
    return finds(f, {"KN6 report knowledge/lore/history/test_age.toml", at, "inert in game"});
  };
  CHECK_MESSAGE(inert(found, "entry[0].when[0]: "), joined(found));
  CHECK(inert(found, "entry[0].when[1]: "));
  // O209: a lead with an id from research is read in game, verified or not, so its route is no longer inert.
  const std::string test_alias = "id = 990009\nkind = \"outcome\"\nng = \"unknown\"\nverified = true\nevidence = [\"ci:pilot\"]";
  const std::string lead = "id = 990009\nkind = \"outcome\"\nng = \"unknown\"\nverified = false\nevidence = []";
  const std::vector<std::string> read = lint_with({{"flags/catalog.toml", test_alias, lead}}, release);
  CHECK_FALSE(inert(read, "entry[0].when[0]: "));
  CHECK(inert(read, "entry[0].when[1]: "));
  // A lead with no id yet is never read: inert.
  const std::string no_id = "id = 0\nkind = \"outcome\"\nng = \"unknown\"\nverified = false\nevidence = []";
  CHECK(inert(lint_with({{"flags/catalog.toml", test_alias, no_id}}, release), "entry[0].when[0]: "));
  for (const std::string& f : found) {
    // KN10: only a shipped entry or file may still wait for the owner's review; a fixture's review is "fixture".
    const bool waits = f.rfind("KN10 error ", 0) == 0 && f.find("test_") == std::string::npos &&
                       f.find("tollfolk") == std::string::npos && f.find("strangers") == std::string::npos;
    const bool counted = f.rfind("KN9 report ", 0) == 0 || f.rfind("KN18 warn ", 0) == 0 ||
                         f.rfind("KN20 warn ", 0) == 0;  // each has a case of its own
    CHECK_MESSAGE((f.rfind("KN6 report ", 0) == 0 || counted || waits), f);
  }
  CHECK_FALSE(finds(lint_unchanged(), {"KN6"}));
  CHECK_FALSE(finds(lint_unchanged(), {"KN10"}));
}

TEST_CASE("KN16: what asks \"not yet\" of a step with no number can never open in the game, and is a warning") {
  // Two steps of the test's own: one with a number and one with none, which a later one may prove.
  const std::string first = "[[flag]]\nalias = \"";
  const auto step = [](const std::string& alias, int id, const std::string& more = "") {
    return "[[flag]]\nalias = \"" + alias + "\"\nid = " + std::to_string(id) +
           "\nkind = \"state\"\nng = \"unknown\"\nsrc = [\"invented\"]\nverified = false\nspoiler = 0\nevidence = []\n" + more + "\n";
  };
  const std::string steps = step("weir.read", 990123) + step("weir.unread", 0) + step("weir.late", 990124) +
                            step("weir.proved", 0, "proved_by = [\"weir.late\"]\n") + first;
  const auto with = [&](const std::string& when) {
    return lint_with({{"flags/catalog.toml", first, steps},
                      {kWarden, "id        = \"post\"\nwhen      = [\"true\"]", "id        = \"post\"\nwhen      = [" + when + "]"}});
  };
  const auto warns = [&](const std::string& when) {
    return finds(with(when), {"KN16 warn " + kWarden, "segment[0].when: never opens in the game", "weir.unread"});
  };
  CHECK(warns("\"!passed('weir.unread')\""));
  CHECK(warns("\"!flag('weir.unread')\""));
  CHECK(warns("\"passed('weir.read') && !passed('weir.unread')\""));
  CHECK(warns("\"!(passed('weir.read') || passed('weir.unread'))\""));
  // A step that can be read may well not have come, and one criterion that can hold is enough.
  CHECK_FALSE(warns("\"!passed('weir.read')\""));
  CHECK_FALSE(warns("\"!passed('weir.read') || !passed('weir.unread')\""));
  CHECK_FALSE(warns("\"!passed('weir.unread')\", \"passed('weir.read')\""));
  // One that waits for its own step waits for its number (KN6), and is no finding here.
  CHECK_FALSE(warns("\"passed('weir.unread')\""));
  CHECK_FALSE(warns("\"passed('weir.unread') && !passed('weir.proved')\""));
  // At spoiler 2 every step of a criterion must be read (MEM 7.4), so there an `||` opens nothing by itself, whether it
  // asks "not yet" or not.
  const auto deep = [&](const std::string& when) {
    return finds(lint_with({{"flags/catalog.toml", first, steps},
                            {kWarden, "when      = [\"knows('castle_fallen')\"]\ncertainty = \"belief\"\nspoiler   = 1",
                             "when      = [" + when + "]\ncertainty = \"belief\"\nspoiler   = 2"}}),
                 {"KN16 warn " + kWarden, "segment[2].when: never opens in the game", "weir.unread"});
  };
  CHECK(deep("\"!passed('weir.read') || !passed('weir.unread')\""));
  CHECK(deep("\"passed('weir.read') || passed('weir.unread')\""));
  CHECK_FALSE(deep("\"!passed('weir.read')\", \"!passed('weir.unread')\""));
  CHECK_FALSE(deep("\"passed('weir.read') || passed('weir.proved')\""));  // it may be proved
  // A step that a later one proves can be true, and never "not yet".
  CHECK_FALSE(finds(with("\"passed('weir.proved')\""), {"KN16"}));
  CHECK(finds(with("\"!passed('weir.proved')\""), {"KN16 warn", "weir.proved"}));
  // A character's stage can wait for good in the same way.
  const auto stage = [&](const std::string& when) {
    return finds(lint_with({{"flags/catalog.toml", first, steps}, {"personas/test_stake.toml", "when = \"world('castle_fallen')\"", "when = \"" + when + "\""}}),
                 {"KN16 warn personas/test_stake.toml", "stages[1].when: never holds in the game", "weir.unread"});
  };
  CHECK(stage("world('castle_fallen') && !flag('weir.unread')"));
  CHECK_FALSE(stage("world('castle_fallen') && !flag('weir.read')"));
  // A deep line of a stage asks that the stage's own steps are read too (Lore's 7): the stage opens by the other side
  // of its `||`, and the line on it does not.
  const auto on_stage = [&](const std::string& when, int spoiler) {
    return finds(lint_with({{"flags/catalog.toml", first, steps},
                            {"personas/test_stake.toml", "when = \"world('castle_fallen')\"", "when = \"" + when + "\""},
                            {"knowledge/npcs/test_stake.toml", "when    = [\"since('castle_news')\"]\n  spoiler = 1",
                             "when    = [\"since('castle_news')\"]\n  spoiler = " + std::to_string(spoiler)}}),
                 {"KN16 warn knowledge/npcs/test_stake.toml", "segment[0].part[0].when: never opens in the game: at spoiler 2", "weir.unread"});
  };
  CHECK(on_stage("world('castle_fallen') || passed('weir.unread')", 2));
  CHECK_FALSE(on_stage("world('castle_fallen') || passed('weir.unread')", 1));
  CHECK_FALSE(on_stage("world('castle_fallen') || passed('weir.proved')", 2));
  // One that waits for its own step is no finding, and nor is a line on it (Melina's story from the bargain on).
  CHECK_FALSE(on_stage("passed('weir.unread')", 2));
  // A level is read at the deepest spoiler below it: this one opens for itself, and not for the part that stands in it.
  const auto part = [&](int spoiler) {
    return finds(lint_with({{"flags/catalog.toml", first, steps},
                            {kWarden, "id        = \"post\"\nwhen      = [\"true\"]",
                             "id        = \"post\"\nwhen      = [\"passed('weir.read') || passed('weir.unread')\"]"},
                            {kWarden, "id      = \"slack\"\n  when    = [\"knows('castle_fallen')\", \"knows('queen_fallen')\"]\n  spoiler = 1",
                             "id      = \"slack\"\n  when    = [\"knows('castle_fallen')\", \"knows('queen_fallen')\"]\n  spoiler = " +
                                 std::to_string(spoiler)}}),
                 {"KN16 warn " + kWarden, "segment[0].part[0]", "never opens in the game: at spoiler 2", "weir.unread"});
  };
  CHECK(part(2));
  CHECK_FALSE(part(1));
}

// Gates for the places the KN12 cases name (O207): the plateau's and the mountaintops' on an event, the burnt land's
// open from the start; the lake country's is left unset. They stand in place of the shipped gates (shipped_gates()).
const std::string kTestGates = "\n\n[[gate]]\nregion = \"altus\"\nwhen   = \"boss('godrick')\"\n"
                               "\n[[gate]]\nregion = \"caelid\"\nopen   = true\n"
                               "\n[[gate]]\nregion = \"mountaintops\"\nwhen   = \"boss('morgott')\"\n";

TEST_CASE("KN12: a unit of spoiler 2 or 3 asks its floor and its place reached or its event seen (O207)") {
  const std::string when = "when    = [\"flag('story.erdtree_burned')\", \"boss('morgott')\"]";
  const auto age = [&](const std::string& to, const std::string& spoiler = "spoiler = 2") {
    return lint_with({{kAge, when, to}, {kAge, "spoiler = 2", spoiler}, {std::string(kFloorsFile), shipped_gates(), kTestGates}});
  };
  const std::string_view at = "KN12 error knowledge/lore/history/test_age.toml";
  CHECK_FALSE(finds(lint_unchanged(), {at}));  // its event seen opens it alone at level 2
  // A step of a character's own story has happened as well, so it opens a line alone (O235); while it has not, no.
  CHECK_FALSE(finds(age("when = [\"passed('tanith.devouring')\"]"), {at}));
  CHECK(finds(age("when = [\"!flag('tanith.devouring')\"]"), {at, "its chain lacks runes >= 2"}));
  CHECK(finds(age("when = [\"runes >= 2\"]"), {at, "its chain lacks a place reached or an event seen"}));
  CHECK(finds(age("when = [\"reached('altus')\"]"), {at, "its chain lacks runes >= 2"}));
  CHECK_FALSE(finds(age("when = [\"runes >= 2 && reached('altus')\"]"), {at}));
  CHECK_FALSE(finds(age("when = [\"runes >= 3 && (reached('altus') || reached('caelid'))\"]"), {at}));
  CHECK(finds(age("when = [\"runes >= 2 && !reached('altus')\"]"), {at, "lacks a place reached"}));
  CHECK(finds(age("when = [\"runes >= 2 && reached('altus')\", \"runes >= 1 && reached('altus')\"]"),
              {at, "lacks runes >= 2"}));  // each criterion of a level opens it alone
  // Level 3: the capital's king fallen and the place reached, or the event seen; through a world stage's own when too.
  CHECK(finds(age("when = [\"runes >= 2 && reached('mountaintops')\"]", "spoiler = 3"),
              {at, "spoiler 3", "lacks flag('boss.morgott')"}));
  CHECK_FALSE(finds(age("when = [\"world('capital_king_fallen') && reached('mountaintops')\"]", "spoiler = 3"), {at}));
  CHECK_FALSE(finds(age("when = [\"flag('story.erdtree_burned')\"]", "spoiler = 3"), {at}));
  // A region with no gate set yet is reported, not refused, while the gates are researched (region(), standing there
  // now, asks no gate and is no place reached).
  CHECK(finds(age("when = [\"runes >= 2 && reached('liurnia')\"]"),
              {"KN12 report knowledge/lore/history/test_age.toml",
               "when[0]: reached('liurnia') waits for its gate in knowledge/floors.toml (O207)"}));
  CHECK_FALSE(finds(lint_with({{kAge, when, "when = [\"runes >= 2 && reached('liurnia')\"]"}}), {at, "its chain lacks"}));
}

TEST_CASE("KN12: knowledge/floors.toml names a level once, and only aliases of the catalogue") {
  const std::string floors = std::string(kFloorsFile);
  auto errors = units_errors_with(floors, "[\"boss.morgott\"]", "[\"boss.no_one\"]");
  REQUIRE(errors.size() == 1);
  CHECK(errors[0].find("floor[1].flags: names no alias of the catalogue") != std::string::npos);
  errors = units_errors_with(floors, "= 3", "= 2");
  REQUIRE(errors.size() == 1);
  CHECK(errors[0].find("floor[1].spoiler: is named twice") != std::string::npos);
  // A gate (O207): a region of regions.toml once, a when or open = true, and its when of a world stage's kind (W1).
  const auto gate = [&](const std::string& rows) { return units_errors_with(floors, shipped_gates(), "\n\n" + rows); };
  CHECK(gate("[[gate]]\nregion = \"altus\"\nwhen = \"boss('godrick')\"\n").empty());
  CHECK(gate("[[gate]]\nregion = \"caelid\"\nopen = true\n").empty());
  CHECK(any_has(gate("[[gate]]\nregion = \"nowhere\"\nopen = true\n"), "gate[0].region: names no region of regions.toml"));
  CHECK(any_has(gate("[[gate]]\nregion = \"caelid\"\nopen = true\n\n[[gate]]\nregion = \"caelid\"\nopen = true\n"),
                "gate[1].region: is named twice"));
  CHECK(any_has(gate("[[gate]]\nregion = \"caelid\"\n"), "gate[0]: gives a when or open = true, one of the two"));
  CHECK(any_has(gate("[[gate]]\nregion = \"caelid\"\nopen = true\nwhen = \"boss('godrick')\"\n"),
                "gate[0]: gives a when or open = true, one of the two"));
  CHECK(any_has(gate("[[gate]]\nregion = \"altus\"\nwhen = \"region('altus')\"\n"),
                "a gate's when uses outcome flags, runes and world() only (W1)"));
  CHECK(gate("[[gate]]\nregion = \"altus\"\nwhen = \"runes >= 2 && world('capital_king_fallen')\"\n").empty());
}

TEST_CASE("KN10: a release refuses a profile and a card whose review is still to come (S14.4.a)") {
  const auto file = [](std::string path, std::string text, ContentOrigin origin = ContentOrigin::Shipped) {
    return ContentFile{std::move(path), std::move(text), origin};
  };
  const std::vector<ContentFile> files = {
      file("personas/wren.toml", "id = \"wren\"\nreview = \"P1-a-sheet\"\n"),
      file("personas/late.toml", "id = \"late\"\nreview = \"pending\"\n"),
      file("characters/blank.toml", "id = \"blank\"\nreview = \"\"\n"),
      file("personas/test.toml", "id = \"test\"\n"),  // the load refuses it unless it is a test's
      file("archetypes/bare.toml", "id = \"bare\"\n"),
      file("archetypes/read.toml", "id = \"read\"\nreview = \"reviewed\"\n"),
      file("archetypes/unread.toml", "id = \"unread\"\nreview = \"pending\"\n"),
      file("archetypes/sheet.toml", "id = \"sheet\"\nreview = \"P1-a-sheet\"\n"),  // a card has two states alone
      file("archetypes/mine.toml", "review = \"pending\"\n", ContentOrigin::Override),
      file("personas/broken.toml", "review = \n"),  // its own error at the load
      file("identity/personas.toml", "review = \"pending\"\n"),
  };
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_reviews(files)) out.push_back(describe(f));
  CHECK(out == std::vector<std::string>{
                   "KN10 error personas/late.toml:2: review: is still to come (PL12)",
                   "KN10 error characters/blank.toml:2: review: is still to come (PL12)",
                   "KN10 error archetypes/bare.toml:0: review: is still to come (PL12; O166)",
                   "KN10 error archetypes/unread.toml:2: review: is still to come (PL12; O166)",
                   "KN10 error archetypes/sheet.toml:2: review: is still to come (PL12; O166)",
               });
}

TEST_CASE("KN17: what a text calls the one it is about stands in that text") {
  const char* path = "knowledge/lore/figures/strangers.toml";
  const auto called = [&](const std::string& name) {
    return lint_with({{path, "about   = \"test_stake\"", "about   = \"test_stake\"\ncalled  = \"" + name + "\""}});
  };
  // Read before the check: a message that itself holds a check waits for ever on doctest's lock once that one fails.
  const std::vector<std::string> wrong = called("Wren");
  CHECK_MESSAGE(finds(wrong, {"KN17 error knowledge/lore/figures/strangers.toml", "entry[0]: holds no \"Wren\""}), joined(wrong));
  CHECK_FALSE(finds(called("A stranger"), {"KN17"}));
}

TEST_CASE("KN17: a name that a text leaves out is a search word of its line, and stands in no text of it") {
  const char* path = "knowledge/lore/figures/strangers.toml";
  const auto named = [&](const std::string& name) {
    return lint_with({{path, "about   = \"test_stake\"", "about   = \"test_stake\"\nnamed   = \"" + name + "\""}});
  };
  const std::vector<std::string> unsaid = named("Wren");
  CHECK_MESSAGE(finds(unsaid, {"KN17 error", path, "entry[0].named: \"Wren\" is none of its topics"}), joined(unsaid));
  const std::vector<std::string> given = named("stranger");
  CHECK_MESSAGE(finds(given, {"KN17 error", path, "holds \"stranger\", so it is `called` that"}), joined(given));
  CHECK_FALSE(finds(named("Waiting"), {"KN17", path}));
}

TEST_CASE("KN20: a look is neither a name nor what another entry is found by") {
  const char* path = "knowledge/lore/figures/strangers.toml";
  const auto looks = [&](const std::string& words) {
    return lint_with({{path, "about   = \"test_stake\"", "about   = \"test_stake\"\nlooks   = [" + words + "]"}});
  };
  CHECK_FALSE(finds(looks("\"wimpled\", \"gnomon\""), {"KN20", path}));
  // Of the shipped looks none is a name, and none meets a search word but the invented library's.
  for (const std::string& f : lint_unchanged()) {
    if (f.rfind("KN20 ", 0) != 0) continue;
    CHECK_MESSAGE((f.rfind("KN20 warn ", 0) == 0 && (f.find(".test_") != std::string::npos || f.find(".strangers.") != std::string::npos)), f);
  }
  const std::vector<std::string> name = looks("\"wimpled\", \"sorcerers\"");
  CHECK_MESSAGE(finds(name, {"KN20 error knowledge/lore/figures/strangers.toml", "looks[1]: is one of the names of aliases.toml"}),
                joined(name));
  // What another entry is found by, a plural's ending aside; a word of its own entry's is no fault.
  CHECK_FALSE(finds(looks("\"wimpled\", \"strangers\""), {"KN20", path}));
  const std::vector<std::string> other = looks("\"wimpled\", \"eagles\"");
  CHECK_MESSAGE(finds(other, {"KN20 warn knowledge/lore/figures/strangers.toml", "looks[1]: is a search word of lore.beasts.birds.birds"}), joined(other));
}

TEST_CASE("KN17: whoever a profile calls by a name is a character of the indexes") {
  const auto file = [](const char* path, const char* text) { return ContentFile{path, text, ContentOrigin::Shipped}; };
  const std::vector<ContentFile> files{
      file("identity/personas.toml",
           "schema = 1\n"
           "[[persona]]\nid = \"one\"\nfile = \"personas/one.toml\"\nenabled = true\n"
           "[[persona]]\nid = \"off\"\nfile = \"personas/off.toml\"\nenabled = false\n"),
      file("identity/characters.toml",
           "schema = 1\n[[character]]\nid = \"two\"\nfile = \"characters/two.toml\"\nbindings = []\n"),
      file("personas/one.toml",
           "id = \"one\"\ncalls = [\n  { who = \"two\", name = \"Two\" },\n  { who = \"off\", name = \"Off\" },\n"
           "  { who = \"gone\", name = \"Gone\" },\n]\n"),
      file("characters/two.toml", "id = \"two\"\n"),
      ContentFile{"personas/own.toml", "calls = [{ who = \"gone\", name = \"Gone\" }]\n", ContentOrigin::Override},
  };
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_calls(files)) out.push_back(describe(f));
  CHECK(out == std::vector<std::string>{
                   "KN17 error personas/one.toml:5: calls[2].who: names no character of the indexes"});
}

TEST_CASE("PL10: a release names the profiles and the great foes that nothing in the game reaches") {
  const auto file = [](const char* path, const char* text) { return ContentFile{path, text, ContentOrigin::Shipped}; };
  const std::vector<ContentFile> files{
      file("identity/personas.toml",
           "schema = 1\n"
           "[[persona]]\nid = \"sure\"\nfile = \"personas/sure.toml\"\nenabled = true\n"
           "npc_params = [{ param = 11, form = \"default\", verified = true }]\n"
           "[[persona]]\nid = \"lead\"\nfile = \"personas/lead.toml\"\nenabled = true\n"
           "npc_params = [{ param = 12, form = \"default\", verified = false }]\n"
           "[[persona]]\nid = \"lamp\"\nfile = \"personas/lamp.toml\"\nenabled = true\ntest_only = true\n"),
      file("identity/characters.toml",
           "schema = 1\n"
           "[[character]]\nid = \"barred\"\nfile = \"characters/barred.toml\"\n"
           "bindings = [{ bar = 900000001, verified = true }]\n"
           "[[character]]\nid = \"nobody\"\nfile = \"characters/nobody.toml\"\nbindings = []\n"),
  };
  KnowledgeFiles k;
  k.bars = {{900000001, "reed"}};
  k.foes.resize(3);
  k.foes[0].key = "by_boss", k.foes[0].boss = "reed";
  k.foes[1].key = "by_bar", k.foes[1].bars = {900000002};
  k.foes[2].key = "unknown", k.foes[2].boss = "other";
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_reach(files, k)) out.push_back(describe(f));
  CHECK(out == std::vector<std::string>{
                   "PL10 report identity:0: 2 of 4 profiles have no verified row, placement or bar: lead, nobody",
                   "PL10 report knowledge/foes.toml:0: 1 of 3 great foes have no verified bar: unknown",
               });
  k.foes.pop_back();
  CHECK(lint_reach({}, k).empty());
}

TEST_CASE("KN19: what a character is within fits its block at every stage, its later truths with it") {
  UnitsWorld w = units_world();
  const std::vector<LintState> states = lint_states(w);
  CHECK(lint_self_block(w.pack.personas, w.knowledge, states).empty());
  // The block holds 350 tokens, some 1,100 characters. One line of the persona's own that fills most of it still
  // passes, and one more sentence is an error at the stage where it is longest.
  Persona& p = w.pack.personas.front();
  p.record["private"] = {{"personality", std::string(700, 'a')}};
  CHECK(lint_self_block(w.pack.personas, w.knowledge, states).empty());
  p.record["private"]["claims"] = std::string(500, 'b');
  const std::vector<UnitFinding> out = lint_self_block(w.pack.personas, w.knowledge, states);
  REQUIRE(out.size() == 1);
  CHECK(out[0].rule == "KN19");
  CHECK(out[0].level == LintLevel::Error);
  CHECK(out[0].file == p.file);
  CHECK(out[0].words.find("block 3 holds 350") != std::string::npos);
}

TEST_CASE("KN10: a release refuses a review that is still to come, in the library and in an NPC's file") {
  UnitLintOptions release;
  release.release = true;
  const auto lint = [&](const char* path, const char* from, const char* to) {
    return lint_with({{path, from, to}}, release);
  };
  CHECK(finds(lint("knowledge/lore/things/test_bridge.toml", "drafted = \"hand\"\nreview  = \"fixture\"\ntext    = \"A stone",
                   "drafted = \"hand\"\nreview  = \"pending\"\ntext    = \"A stone"),
              {"KN10 error knowledge/lore/things/test_bridge.toml", "entry[0].review: is still to come (PL12)"}));
  CHECK(finds(lint("knowledge/npcs/test_stake.toml", "review  = \"fixture\"", "review  = \"pending\""),
              {"KN10 error knowledge/npcs/test_stake.toml:0: review: is still to come (PL12)"}));
}

TEST_CASE("KN11: one word under two alias tables is an error for two topics, and a warning for one") {
  const std::string path(kAliasesPath);
  const auto lint = [&](const std::string& tables) { return lint_with({{path, "[[alias]]", tables + "[[alias]]"}}); };
  // Compared as the matcher compares it: `spans` is `span`. Two topics: the word would find both.
  const auto two = lint("[[alias]]\nsays = [\"span\"]\ntopic = \"bridge\"\n[[alias]]\nsays = [\"old ford\", \"spans\"]\n"
                        "topic = \"ford\"\n");
  CHECK_MESSAGE(finds(two, {"KN11 error knowledge/aliases.toml:", "alias[1].says[1]: stands for another topic in alias[0]"}),
                joined(two));
  CHECK_FALSE(finds(two, {"KN11 warn"}));
  // One topic, written `bridge` and `bridges`: only said twice.
  const auto one = lint("[[alias]]\nsays = [\"span\"]\ntopic = \"bridge\"\n[[alias]]\nsays = [\"spans\"]\n"
                        "topic = \"bridges\"\n");
  CHECK_MESSAGE(finds(one, {"KN11 warn knowledge/aliases.toml:", "alias[1].says[0]: is said already for this topic, in alias[0]"}),
                joined(one));
  CHECK_FALSE(finds(one, {"KN11 error"}));
  // Twice in one table.
  const auto twice = lint("[[alias]]\nsays = [\"span\", \"stone arch\", \"spans\"]\ntopic = \"bridge\"\n");
  CHECK_MESSAGE(finds(twice, {"KN11 warn", "alias[0].says[2]: is said already for this topic, in alias[0]"}), joined(twice));
  // A finding holds no word of the file, and tables that share no word are left alone.
  CHECK_FALSE(finds(two, {"KN11", "span"}));
  const auto apart = lint("[[alias]]\nsays = [\"span\"]\ntopic = \"bridge\"\n[[alias]]\nsays = [\"old ford\"]\ntopic = \"ford\"\n");
  CHECK_FALSE(finds(apart, {"KN11"}));
}

TEST_CASE("KN7: at most four always units open at a state, and the open self units within 80 words") {
  SUBCASE("always") {
    const std::vector<std::string> found =
        lint_with({{kWarden, "id        = \"bridge\"\nwhen      = [\"true\"]", "id        = \"bridge\"\nmode      = \"always\"\nwhen      = [\"true\"]"}});
    CHECK_MESSAGE(finds(found, {"KN7 error knowledge/npcs/test_tollwarden.toml:0: more than 4 always units are open at "}), joined(found));
    CHECK_FALSE(finds(found, {"more than 4 always units are open at fresh"}));
  }
  SUBCASE("self") {
    const std::vector<std::string> found = lint_with(
        {{kWarden, "You have kept the toll at the bridge since before its gate was mended.", "You keep " + repeated("the toll", 30) + "."},
         {kWarden, "With the castle masterless, you no longer know whom the toll is for.", "You doubt " + repeated("the toll", 12) + "."}});
    CHECK_MESSAGE(finds(found, {"KN7 error", "the open self units pass 80 words at after_godrick"}), joined(found));
    CHECK_FALSE(finds(found, {"the open self units pass 80 words at fresh"}));
  }
  SUBCASE("words are counted by spaces, as block 3's cut counts them in play (WHY§1243)") {
    // 62 and 18 words by spaces: 80, the cap; the speech lint's count, which splits at a hyphen, would make it 110.
    const auto lint_at = [](std::size_t doubts) {
      return lint_with({{kWarden, "You have kept the toll at the bridge since before its gate was mended.",
                         "You keep " + repeated("the toll-gate", 30) + "."},
                        {kWarden, "With the castle masterless, you no longer know whom the toll is for.",
                         "You doubt " + repeated("the toll", doubts) + "."}});
    };
    const std::vector<std::string> at_cap = lint_at(8);
    CHECK_FALSE_MESSAGE(finds(at_cap, {"the open self units pass 80 words"}), joined(at_cap));
    const std::vector<std::string> past = lint_at(9);  // 82
    CHECK_MESSAGE(finds(past, {"KN7 error", "the open self units pass 80 words at after_godrick"}), joined(past));
  }
  // By stage (WHY§1242): two stages of the CI persona on flags no fixture state sets, as a stage on a step of no id.
  const std::string stake = "personas/test_stake.toml";
  const std::string stake_file = "knowledge/npcs/test_stake.toml";
  const std::string castle = "id = \"castle_news\"\nwhen = \"world('castle_fallen')\"\n";
  const std::string more = "\n[[stages]]\nid = \"oath\"\nwhen = \"flag('melina.accord')\"\n"
                           "road = \"You have sworn an oath by the castle road.\"\n\n[[stages]]\nid = \"sworn\"\n"
                           "when = \"flag('melina.hold_shown')\"\nroad = \"You keep the oath by the castle road.\"\n";
  const std::string fear = "text    = \"You fear the one you wait for died when the castle fell, and you have said so to no one.\"\n";
  // The two stages, and the segments given after `fear`.
  const auto staged = [&](const std::string& segments) {
    return lint_with({{stake, castle, castle + more}, {stake_file, fear, fear + segments}});
  };
  const auto segment = [](std::string_view id, std::string_view when, const std::string& text) {
    return "\n[[segment]]\nid    = \"" + std::string(id) + "\"\nblock = \"self\"\nwhen  = [\"" + std::string(when) + "\"]\ntext  = \"" + text +
           "\"\n";
  };
  SUBCASE("by stage: a stage no fixture state reaches is walked") {
    const std::vector<std::string> found =
        staged(segment("vow", "during('oath')", "You keep " + repeated("the oath", 20) + ".") +
               segment("doubt", "during('oath')", "You doubt " + repeated("the oath", 20) + "."));
    CHECK_MESSAGE(finds(found, {"KN7 error", "the open self units pass 80 words at stage oath (from "}), joined(found));
    CHECK_FALSE(finds(found, {"KN7 error knowledge/npcs/test_stake.toml:0: the open self units pass 80 words at after"}));
    CHECK_FALSE(finds(found, {"at stage sworn"}));
  }
  SUBCASE("by stage: a flag of a stage that may be passed by is tried both ways (Lore's e155)") {
    // At `sworn`, holding the oath's flag closes `unsworn`; one who came to `sworn` past the oath has both lines.
    const std::vector<std::string> found =
        staged(segment("kept", "since('sworn')", "You keep " + repeated("the oath", 22) + ".") +
               segment("unsworn", "since('oath') && !flag('melina.accord')", "You doubt " + repeated("the oath", 19) + "."));
    CHECK_MESSAGE(finds(found, {"KN7 error", "the open self units pass 80 words at stage sworn (from "}), joined(found));
    CHECK_FALSE(finds(found, {"at stage oath"}));
  }
}

TEST_CASE("KN8: W6 and W7 on every text; the library and known texts impersonal; no banned word") {
  const std::string ford = "where the gully's bank fell in";
  SUBCASE("a library text's `inside` speaks to the one inside, and is linted as a text is (proposal 0009)") {
    const std::string base = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
    const std::vector<std::string> told = lint_with({{kBridge, base, base + "inside  = \"You keep its gate, and the toll is yours.\"\n"}});
    CHECK_FALSE_MESSAGE(finds(told, {"KN8"}), joined(told));
    const std::vector<std::string> flat = lint_with({{kBridge, base, base + "inside  = \"The keeper holds its gate.\"\n"}});
    CHECK_MESSAGE(finds(flat, {"KN8 error", "entry[0].inside: speaks to the one inside, in the second person"}), joined(flat));
    const std::vector<std::string> named = lint_with({{kBridge, base, base + "inside  = \"You keep the Harrow gate.\"\n"}});
    CHECK_MESSAGE(finds(named, {"KN8 error", "entry[0].inside: a capitalised word is in neither its lexicon nor the public one"}),
                  joined(named));
  }
  SUBCASE("a capitalised word needs its lexicon, or the public one") {
    const std::vector<std::string> found = lint_with({{kBridge, ford, "where the Harrow bank fell in"}});
    CHECK_MESSAGE(finds(found, {"KN8 error", "entry[1].text: a capitalised word is in neither its lexicon nor the public one"}),
                  joined(found));
    const std::vector<std::string> own = lint_with(
        {{kBridge, ford, "where the Harrow bank fell in"}, {kBridge, "see     = [", "lexicon = [\"Harrow\"]\nsee     = ["}});
    CHECK_FALSE_MESSAGE(finds(own, {"KN8"}), joined(own));
    UnitLintOptions with_public;
    with_public.public_lexicon = {"Harrow"};
    const std::vector<std::string> pub = lint_with({{kBridge, ford, "where Harrow's bank fell in"}}, with_public);
    CHECK_FALSE_MESSAGE(finds(pub, {"KN8"}), joined(pub));
  }
  SUBCASE("a persona's name is known, word by word, from the pack's persona files (O196)") {
    // The CI persona test_stake's display_name_fallback is "Waiting Stranger"; neither word is in any lexicon.
    const std::vector<std::string> named = lint_with({{kBridge, ford, "where the Waiting Stranger's bank fell in"}});
    CHECK_FALSE_MESSAGE(finds(named, {"KN8"}), joined(named));
    // An unknown capitalised word beside a name is refused as before, and so is a name no persona of the pack has.
    const std::vector<std::string> beside =
        lint_with({{kBridge, ford, "where the Waiting Stranger's Harrow bank fell in"}});
    CHECK_MESSAGE(finds(beside, {"KN8 error", "entry[1].text: a capitalised word is in neither"}), joined(beside));
    const std::vector<std::string> stranger = lint_with({{kBridge, ford, "where Wenna's bank fell in"}});
    CHECK_MESSAGE(finds(stranger, {"KN8 error", "entry[1].text: a capitalised word is in neither"}), joined(stranger));
    // A title is no name: KN8 is not told of it.
    const std::vector<std::string> titled =
        lint_with({{"personas/test_stake.toml", "display_name_fallback = \"Waiting Stranger\"",
                    "display_name_fallback = \"Waiting Stranger\"\ntitle = \"the Patient Guest\""},
                   {kBridge, ford, "where the Patient bank fell in"}});
    CHECK_MESSAGE(finds(titled, {"KN8 error", "entry[1].text: a capitalised word is in neither"}), joined(titled));
  }
  SUBCASE("a library text's tales, each as impersonal as the text (O246)") {
    const std::string text = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
    const auto found = lint_with({{kBridge, text, text + "tales   = [\"Some say giants built it.\", \"Some say you built it.\"]\n"}});
    CHECK_MESSAGE(finds(found, {"KN8 error knowledge/lore/things/test_bridge.toml", "entry[0].tales[1]: is impersonal"}), joined(found));
    CHECK_MESSAGE(!finds(found, {"entry[0].tales[0]"}), joined(found));
  }
  SUBCASE("a library text's other wordings, each as impersonal as the text (B123)") {
    const std::string text = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
    const auto found = lint_with({{kBridge, text, text + "said    = [\"Giants built the bridge.\", \"You pay to cross it.\"]\n"}});
    CHECK_MESSAGE(finds(found, {"KN8 error knowledge/lore/things/test_bridge.toml", "entry[0].said[1]: is impersonal"}), joined(found));
    CHECK_MESSAGE(!finds(found, {"entry[0].said[0]"}), joined(found));
  }
  SUBCASE("the library speaks to no one") {
    const std::vector<std::string> found = lint_with({{kBridge, "a toll is asked at its gate", "a toll is asked of you at its gate"}});
    CHECK_MESSAGE(finds(found, {"KN8 error knowledge/lore/things/test_bridge.toml", "entry[0].text: is impersonal"}), joined(found));
  }
  SUBCASE("nor does a known segment, though a self segment does") {
    const std::vector<std::string> found = lint_with({{kWarden, "two coins for a traveller", "two coins from you"}});
    CHECK_MESSAGE(finds(found, {"KN8 error", "segment[0].text: is impersonal"}), joined(found));
    CHECK_FALSE(finds(found, {"segment[4]"}));
  }
  SUBCASE("a segment given when its speaker is asked of themselves speaks to them, and must (B106)") {
    const std::string mode = "mode      = \"always\"";
    const std::vector<std::string> flat = lint_with({{kWarden, mode, "mode      = \"asked\""}});
    CHECK_MESSAGE(finds(flat, {"KN8 error", "segment[0].text: is about its speaker, in the second person"}), joined(flat));
    const std::vector<std::string> own =
        lint_with({{kWarden, mode, "mode      = \"asked\""}, {kWarden, "two coins for a traveller", "two coins to you from a traveller"}});
    CHECK_FALSE_MESSAGE(finds(own, {"segment[0].text"}), joined(own));  // its part is flat still
  }
  SUBCASE("the lines on how the two first met and on a gift speak to their speaker, though found by topic (V45, B217)") {
    const std::string id = "id        = \"post\"";
    for (const char* own : {"met_first", "gave"}) {
      const std::vector<std::string> flat = lint_with({{kWarden, id, "id        = \"" + std::string(own) + "\""}});
      CHECK_MESSAGE(finds(flat, {"KN8 error", "segment[0].text: is about its speaker, in the second person"}), joined(flat));
    }
  }
  SUBCASE("a news line: no witness verb, no doer, no number") {
    const std::string star = "A star came down beyond the hills, and no cart crossed the bridge that day.";
    const std::vector<std::string> saw = lint_with({{kWarden, star, "The carters saw a star come down beyond the hills."}});
    CHECK_MESSAGE(finds(saw, {"KN8 error", "segment[5].text: a news line holds no witness verb"}), joined(saw));
    const std::vector<std::string> doer = lint_with({{kWarden, star, "A star came down beyond the hills, by your hand."}});
    CHECK_MESSAGE(finds(doer, {"KN8 error", "segment[5].text: a news line names no doer"}), joined(doer));
    const std::vector<std::string> number = lint_with({{kWarden, star, "A star came down, and 3 carts turned back."}});
    CHECK_MESSAGE(finds(number, {"KN8 error", "segment[5].text: a news line holds no number"}), joined(number));
  }
  SUBCASE("no text says a later event has not happened") {
    const std::vector<std::string> found =
        lint_with({{kBridge, "Men of the castle keep the watch on the bridge.", "The castle still stands, and its men keep the watch."}});
    CHECK_MESSAGE(finds(found, {"KN8 error", "entry[0].part[0].version[0].text: says a later event has not happened"}), joined(found));
  }
  SUBCASE("no text says quest") {
    const std::vector<std::string> found = lint_with({{kWarden, "fewer carts pay the toll", "fewer carts on a quest pay the toll"}});
    CHECK_MESSAGE(finds(found, {"KN8 error", "segment[0].part[0].text: holds a banned word"}), joined(found));
  }
}

TEST_CASE("KN18: a library text that no character is given at any state is reported, by its part or its version") {
  const std::vector<std::string>& found = lint_unchanged();
  // A part no file links, an entry of its own that none links, and a version that wins at no state anybody is asked at.
  CHECK(finds(found, {"KN18 warn", "tollfolk.toml", "entry[0].part[1]: "}));
  CHECK(finds(found, {"KN18 warn", "snowfield.toml", "entry[0]: "}));
  CHECK(finds(found, {"KN18 warn", "test_bridge.toml", "entry[0].part[0].version[2]: "}));
  // What the tollwarden or the stake is told of is no finding: the bridge, and the watch on it as it first was.
  CHECK_FALSE(finds(found, {"KN18", "test_bridge.toml", "entry[0]: "}));
  CHECK_FALSE(finds(found, {"KN18", "test_bridge.toml", "entry[0].part[0].version[0]: "}));
  // With one character's file read, nobody can say what the others are given: the rule is left out.
  CHECK_FALSE(finds(lint_with({{kAge, "spoiler = 2", "spoiler = 1"}}), {"KN18"}));
}

TEST_CASE("KN9: the census's ids no entry holds are counted, never listed") {
  UnitLintOptions census;
  census.census = {900001, 900002, 900003};
  census.npcs = {"test_stake"};  // the census is the library's
  const std::vector<std::string> found = lint_with({}, census);
  CHECK_MESSAGE(finds(found, {"KN9 report knowledge/lore/:0: 2 census ids have no entry"}), joined(found));
  CHECK_FALSE(finds(found, {"900002"}));
}

TEST_CASE("M1: the shipped content lints clean, and its unlock golden is the committed one") {
  const std::vector<ContentFile> builtin = builtin_content();
  auto pack = load_content(builtin);
  REQUIRE(pack.has_value());
  auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  std::vector<LintState> states;
  for (const char* name : kByName) {
    auto fs = k->fixture(test_file(std::string("tests/fixtures/flagstates/") + name + ".toml"));
    REQUIRE_MESSAGE(fs.has_value(), name);
    states.push_back(LintState{name, std::move(*fs)});
  }
  // Lines that wait for a step's number and are known to (KN16), by their file; another file's is a finding to mend.
  const std::vector<std::string> waiting = {"knowledge/npcs/tanith.toml"};
  for (const UnitFinding& f : lint_units(*k, states)) {
    if (f.rule == "KN16" && std::find(waiting.begin(), waiting.end(), f.file) != waiting.end()) continue;
    CHECK_MESSAGE(f.level == LintLevel::Report, describe(f));  // KN9: the profiles still without a file
  }
  // KN22: no key of the light check stands in a line that its character may tell from the start, but for those that
  // light_open.toml lets stand there. A finding: the thing is common knowledge now, so the key goes or is written anew.
  const auto keys_file = std::find_if(builtin.begin(), builtin.end(),
                                      [](const ContentFile& f) { return f.path == kLightPath; });
  REQUIRE(keys_file != builtin.end());
  const auto light = parse_light(keys_file->text);
  REQUIRE(light.has_value());
  const auto open = parse_light_open(test_file("tests/knowledge/light_open.toml"));
  REQUIRE(open.has_value());
  const auto fresh = std::find_if(states.begin(), states.end(), [](const LintState& s) { return s.name == "fresh"; });
  REQUIRE(fresh != states.end());
  for (const UnitFinding& f : lint_light_keys(*light, pack->personas, *k, *fresh, *open)) {
    CHECK_MESSAGE(false, describe(f));
  }
  // Invented keys for the pilot: a word of his profile, a phrase of a line of his, a stem, one that is nowhere, and one
  // key of three forms, two of which stand in one line of his, and the first in none.
  const auto key = [](std::string_view plain) { return light_key(plain).value().fingerprint; };
  LightKeys invented;
  std::vector<std::string> shot = {key("arrows"), key("bolts")};
  std::string nowhere;
  for (const char* const word : {"quivers", "fletchings", "bowstrings", "slings", "javelins", "catapults", "arbalests",
                                 "harpoons", "slingstones", "blowpipes"}) {
    if (nowhere.empty() || key(word) < key(nowhere)) nowhere = word;
  }
  shot.push_back(key(nowhere));
  std::sort(shot.begin(), shot.end());
  REQUIRE(shot.front() == key(nowhere));
  invented.words = {key("customer"), key("washed out"), key("glimmerstone")};
  invented.words.insert(invented.words.end(), shot.begin(), shot.end());
  invented.stems = {key("telescop*")};
  invented.groups = {shot};
  std::sort(invented.words.begin(), invented.words.end());
  LightList list;
  list.set("kale", invented);
  const auto told = [&](std::vector<LightOpen> known) {
    std::vector<std::string> out;
    for (const UnitFinding& f : lint_light_keys(list, pack->personas, *k, *fresh, known)) out.push_back(describe(f));
    return out;
  };
  const auto id = [&](std::string_view plain) { return key(plain).substr(0, kLightShortId); };
  const std::vector<std::string> all = told({});
  CHECK(all.size() == 4);
  CHECK(finds(all, {"KN22 warn lexicon/lightcheck.toml", "kale: ", id("customer") + " stands in their own profile"}));
  CHECK(finds(all, {"kale: ", id("washed out") + " stands in trade, which they may tell from the start"}));
  CHECK(finds(all, {"kale: ", id("telescop*") + " stands in "}));
  CHECK(finds(all, {"kale: ", id(nowhere) + " stands in "}));  // by its first form, though another is what stands there
  CHECK_FALSE(finds(all, {id("glimmerstone")}));
  CHECK_FALSE(finds(all, {"telescop"}));  // never the word
  // What is let stand is no finding, and letting stand what stands nowhere is one.
  // A key of several forms is let stand by any form's id.
  const std::vector<std::string> left = told(
      {{"kale", id("customer")}, {"kale", id("glimmerstone")}, {"kale", id("telescop*")}, {"kale", id("arrows")}});
  CHECK(left.size() == 2);
  CHECK(finds(left, {id("washed out")}));
  CHECK(finds(left, {"kale: the key " + id("glimmerstone") + " is allowed in an open line, and stands in none"}));
  CHECK_FALSE(parse_light_open("kale = \"14ddb1\"").has_value());
  CHECK_FALSE(parse_light_open("kale = [\"lantern\"]").has_value());
  // One golden file per character, listed by an index in order by id, so that no one file grows with the roster.
  CHECK(unlock_index(*k, "unlock") == test_file("tests/knowledge/golden/unlock.txt"));
  std::string golden = unlock_golden(*k, states, std::vector<std::string>{"no_such_npc"});  // the header alone
  const std::size_t header = golden.size();
  const std::vector<std::string> covered = unlock_npcs(*k);
  CHECK(std::is_sorted(covered.begin(), covered.end()));
  for (const std::string& npc : covered) {
    const std::string one = unlock_golden(*k, states, std::vector<std::string>{npc});
    CHECK_MESSAGE(one == test_file("tests/knowledge/golden/unlock/" + npc + ".txt"), npc);
    golden += one.substr(header);
  }
  CHECK(golden == unlock_golden(*k, states));  // the files together are the one golden, section for section
  // The pilot's two lines open where the news has reached him, and nowhere else: at `fresh` he has only what block 7
  // always gives him.
  // `fresh` is the state that the listing writes out in full; the others stand against it.
  const auto section = [&](const std::string& head) {
    const auto from = golden.find("== " + head + "\n");
    REQUIRE_MESSAGE(from != std::string::npos, head);
    const auto to = golden.find("\n== ", from + 1);
    return golden.substr(from, to == std::string::npos ? std::string::npos : to - from);
  };
  CHECK(golden.find("== kale @ fresh\nknown always fact s0 text trade\n") != std::string::npos);
  CHECK(section("kale @ fresh").find("news ") == std::string::npos);
  CHECK(section("kale @ after_godrick").find("= as @ fresh\n") != std::string::npos);
  CHECK(section("kale @ after_godrick").find("\n+ news - rumour s1 text castle\n") != std::string::npos);
  CHECK(section("kale @ after_godrick").find("text star\n") == std::string::npos);
  CHECK(section("kale @ after_radahn").find("\n+ news - fact s1 text star\n") != std::string::npos);
}

TEST_CASE("The unlock golden: the committed file is what the engine gives, and a changed criterion shows as a diff") {
  const UnitsWorld w = units_world();
  const std::vector<LintState> states = lint_states(w);
  const std::vector<std::string> only = {"test_stake", "test_tollwarden"};
  const std::string golden = unlock_golden(w.knowledge, states, only);
  CHECK(golden == test_file("tests/fixtures/knowledge/golden/unlock.txt"));
  // No line passes 120 columns, and no criterion, source or note is in it.
  std::size_t start = 0;
  while (start < golden.size()) {
    const std::size_t end = std::min(golden.find('\n', start), golden.size());
    CHECK(end - start <= 120);
    start = end + 1;
  }
  CHECK(golden.find("world(") == std::string::npos);
  CHECK(golden.find("lore-note") == std::string::npos);

  // The ford now opens on the castle's fall alone: the toll-warden loses nothing, and the golden is the same; opened on
  // the queen's fall instead, the states between differ.
  const UnitsWorld later = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != kBridge) continue;
      const std::string from = "when    = [\"world('castle_fallen')\", \"runes >= 2\"]";
      const auto at = f.text.find(from);
      REQUIRE(at != std::string::npos);
      f.text.replace(at, from.size(), "when    = [\"world('queen_fallen')\"]");
    }
  });
  const std::string changed = unlock_golden(later.knowledge, lint_states(later), only);
  CHECK(changed != golden);
  CHECK(changed.find("== test_tollwarden @ ashen") != std::string::npos);
}

namespace {
// knowledge/foes.toml (O216; S14.3.f) as a test writes it: a reviewed head and the rows given, the shipped rows gone.
std::vector<std::string> foes_errors(const std::string& rows) {
  return units_errors([&](std::vector<ContentFile>& files) {
    bool set = false;
    for (ContentFile& f : files) {
      if (f.path != kFoesFile) continue;
      f.text = "schema  = 1\ndrafted = \"hand\"\nreview  = \"fixture\"\n" + rows;
      set = true;
    }
    REQUIRE(set);
  });
}

std::string foe_row(const std::string& key, const std::string& more) {
  return "\n[[foe]]\nkey    = \"" + key + "\"\nground = [\"story\"]\n" + more;
}

const std::string kTitled = "title  = \"The test lord\"\nfaced  = \"A lord of the test stood in the way.\"\n";

// What the lints say of the fixtures with knowledge/foes.toml as a test writes it: `head`, then the rows given.
std::vector<std::string> lint_foes(const std::string& head, const std::string& rows, const UnitLintOptions& options = {}) {
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path == kFoesFile) f.text = head + rows;
    }
  });
  const std::vector<LintState> states = lint_states(w);
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_units(w.knowledge, states, options)) out.push_back(describe(f));
  return out;
}

const std::string kReviewed = "schema  = 1\ndrafted = \"hand\"\nreview  = \"fixture\"\n";
}  // namespace

TEST_CASE("O216: knowledge/foes.toml, its keys, its lines or a persona's stage, and its bars told apart by region") {
  CHECK(foes_errors(foe_row("test_lord", "bars = [904100]\n" + kTitled)).empty());
  CHECK(foes_errors(foe_row("test_lord", "boss = \"godrick\"\n" + kTitled + "felled = \"It fell.\"\n")).empty());
  CHECK(any_has(foes_errors(foe_row("Test Lord", kTitled)), "foe[0].key: is one word of a to z, 0 to 9 and _"));
  CHECK(any_has(foes_errors(foe_row("test_lord", kTitled) + foe_row("test_lord", kTitled)), "foe[1].key: is named twice"));
  CHECK(any_has(foes_errors("\n[[foe]]\nkey = \"test_lord\"\nground = [\"glory\"]\n" + kTitled), "foe[0].ground"));
  // A persona's foe takes its title and faced line from the stage it names; any other gives both.
  CHECK(foes_errors(foe_row("test_lord", "persona = \"gideon_ofnir\"\nstage = \"bars_the_way\"\n")).empty());
  CHECK(any_has(foes_errors(foe_row("test_lord", "persona = \"gideon_ofnir\"\n")), "foe[0]: gives a persona and its stage, or neither"));
  CHECK(any_has(foes_errors(foe_row("test_lord", "persona = \"gideon_ofnir\"\nstage = \"bars_the_way\"\n" + kTitled)),
                "foe[0]: a persona's foe takes its title and faced line from its stage, so gives neither"));
  CHECK(any_has(foes_errors(foe_row("test_lord", "title = \"The test lord\"\n")),
                "foe[0]: gives a title and a faced line, or a persona and its stage"));
  CHECK(any_has(foes_errors(foe_row("test_lord", "persona = \"gideon_ofnir\"\nstage = \"no_such\"\n")),
                "foe[0].stage: names no stage of gideon_ofnir"));
  CHECK(any_has(foes_errors(foe_row("test_lord", "persona = \"test_stake\"\nstage = \"waiting\"\n")),
                "foe[0].stage: has no Journey title and line to stand as faced"));
  CHECK(foes_errors(foe_row("test_lord", "persona = \"no_one\"\nstage = \"waiting\"\n")).empty());  // a note, unheld
  // Its boss, of the catalogue and once; its region, of regions.toml.
  CHECK(any_has(foes_errors(foe_row("test_lord", "boss = \"no_one\"\n" + kTitled)), "foe[0].boss: names no boss alias of the catalogue"));
  CHECK(any_has(foes_errors(foe_row("a", "boss = \"godrick\"\n" + kTitled) + foe_row("b", "boss = \"godrick\"\n" + kTitled)),
                "foe[1].boss: is foe[0]'s already"));
  CHECK(any_has(foes_errors(foe_row("test_lord", "region = \"nowhere\"\n" + kTitled)), "foe[0].region: names no region of regions.toml"));
  // Its bars: each once; one shared with another entry only where each names a different region.
  CHECK(any_has(foes_errors(foe_row("test_lord", "bars = [5, 5]\n" + kTitled)), "foe[0].bars[1]: is named twice"));
  const auto twins = [&](const std::string& a, const std::string& b) {
    return foes_errors(foe_row("east", "bars = [5, 6]\n" + a + kTitled) + foe_row("west", "bars = [7, 5]\n" + b + kTitled));
  };
  CHECK(twins("region = \"limgrave\"\n", "region = \"liurnia\"\n").empty());
  const std::string shared = "foe[1].region: shares a bar's id with foe[0], so each names a different region";
  CHECK(any_has(twins("", ""), shared));
  CHECK(any_has(twins("region = \"limgrave\"\n", ""), shared));
  CHECK(any_has(twins("region = \"limgrave\"\n", "region = \"limgrave\"\n"), shared));
}

TEST_CASE("O216: a great foe's title and lines are worded for the player, and a release waits for the file's review") {
  const auto lint = [&](const std::string& title, const std::string& more = "") {
    return lint_foes(kReviewed, foe_row("test_lord", "title = \"" + title + "\"\nfaced = \"A lord of the test stood in the way.\"\n" + more));
  };
  const auto clean = [](const std::vector<std::string>& found) { return !finds(found, {"knowledge/foes.toml"}); };
  CHECK(clean(lint("The test lord")));
  CHECK(finds(lint("The Zorbat on the bridge"),
              {"KN8 error knowledge/foes.toml:", "foe[0].title: a capitalised word is in neither its lexicon nor the public one (W6)"}));
  CHECK(clean(lint("The Zorbat on the bridge", "lexicon = [\"Zorbat\"]\n")));
  CHECK(finds(lint("One who barred your way"), {"KN8 error knowledge/foes.toml:", "foe[0].title: is impersonal, with no second person"}));
  CHECK(finds(lint("The test lord", "felled = \"Your blade felled it.\"\n"), {"foe[0].felled: is impersonal, with no second person"}));
  // A felled line is a record of its moment: what was not yet so then stays true of then.
  CHECK(clean(lint("The test lord", "felled = \"It fell, beaten but not yet dead.\"\n")));
  UnitLintOptions release;
  release.release = true;
  CHECK(clean(lint_foes(kReviewed, foe_row("test_lord", kTitled), release)));
  CHECK(finds(lint_foes("schema  = 1\ndrafted = \"assisted\"\nreview  = \"pending\"\n", foe_row("test_lord", kTitled), release),
              {"KN10 error knowledge/foes.toml:0: review: is still to come (PL12)"}));
}

TEST_CASE("KN13: the news of a great foe who has a profile says whom it is of") {
  const std::string path(kWorldStagesPath);
  const auto without = [&](const char* about) { return lint_with({{path, about, ""}}); };
  CHECK_FALSE(finds(lint_unchanged(), {"KN13"}));  // the shipped stages say so
  const auto castle = without("about   = \"godrick\"\n");
  CHECK_MESSAGE(finds(castle, {"KN13 warn world/stages.toml:", "world_stage[0].about: missing", "\"godrick\""}), joined(castle));
  // The foe's key names a form of them; the profile is the one whose id begins it.
  const auto blood = without("about   = \"mohg\"\n");
  CHECK_MESSAGE(finds(blood, {"KN13 warn world/stages.toml:", "\"mohg\""}), joined(blood));
  // One the content has no profile for: the news is kept from no one, and the lint says so.
  const auto nobody = lint_with({{path, "about   = \"godrick\"", "about   = \"nobody_here\""}});
  CHECK_MESSAGE(finds(nobody, {"KN1 warn world/stages.toml:", "world_stage[0].about: names no persona or character of the content"}),
                joined(nobody));
}
