// The scenario DSL's core mode (scn.hpp, scn_core.hpp; NPC §9.6; v0.4 slice 2): its words and their refusals, the
// stand-in surface's frames, the line expectations against a run and the seed roots of line choice. The scenarios
// themselves run as ctest entries (en_scn.*).
#include <doctest.h>

#include <filesystem>
#include <set>
#include <string>

#include "scn.hpp"
#include "scn_core.hpp"

using namespace en;
using namespace en::tools;

namespace {

const std::filesystem::path kFolder = std::filesystem::path(EN_TOOLS_SCENARIOS) / "barks";

// A soldier the Tarnished strikes after the gate's 5 s hold.
std::string one_fight(const std::string& extra = "") {
  return "route one-fight\nmode core\nseeds 2\nend 12000\ncard godrick_soldier verified\n"
         "card godrick_soldier scripted=none\n" +
         extra +
         "at 0 spawn player hp=1000/1000 pos=0,0,0\nat 0 place 61001\n"
         "at 0 spawn s1 card=godrick_soldier team=6 pos=0,0,12 hp=500/500\nat 6000 hit player -> s1 dmg=10\n";
}

}  // namespace

TEST_CASE("scn core mode: its words, and each refusal") {
  const auto bad = [](const std::string& text, const std::string& words) {
    const auto r = parse_scn(text);
    if (r) return false;
    const bool ok = r.error().problem.find(words) != std::string::npos;
    if (!ok) MESSAGE(r.error().problem);
    return ok;
  };
  auto sc = parse_scn(one_fight("check s3.observer\noff idle\nseeds 3\n") +
                      "at 6000 stall 1000\nexpect line trigger=engaged count 1..2\nexpect lines gap 2500 except "
                      "player_fell class=combat\nexpect dropped why=late count 0\nexpect no line within 0..5000\n"
                      "expect line of Engaged within 1000\n");
  REQUIRE(sc);
  CHECK(sc->core);
  CHECK(sc->seeds == 3);
  CHECK(sc->verified_cards == std::vector<std::string>{"godrick_soldier"});
  CHECK(sc->scripted_none == std::vector<std::string>{"godrick_soldier"});
  CHECK(sc->checks == std::vector<std::string>{"s3.observer"});
  CHECK(sc->off == std::vector<std::string>{"idle"});
  REQUIRE(sc->expects.size() == 5);
  CHECK(sc->expects[0].what == Expect::What::Line);
  CHECK(sc->expects[0].counted == std::pair<std::size_t, std::size_t>{1, 2});
  CHECK(sc->expects[1].rule == "gap");
  CHECK(sc->expects[1].except == "player_fell");
  CHECK(sc->expects[1].fields.size() == 1);
  CHECK(sc->expects[3].what == Expect::What::NoLine);
  CHECK(sc->expects[4].of_kind == "Engaged");
  CHECK(bad("route r\ncard godrick_soldier verified\n", "without `mode core`"));
  CHECK(bad("route r\nexpect line count 1\n", "without `mode core`"));
  CHECK(bad("route r\nat 0 spawn a card=godrick_soldier pos=0,0,1\n", "without `mode core`"));
  CHECK(bad("route r\nmode core\ncard godrick_soldier shouts\n", "card takes"));
  CHECK(bad("route r\nmode core\nseeds 40\n", "seeds is 1 to 16"));
  CHECK(bad("route r\nmode core\ncontent /etc\n", "content takes one folder"));
  CHECK(bad("route r\nmode core\nexpect lines loud 3\n", "expect lines takes"));
  CHECK(bad("route r\nmode core\nexpect dropped why=late\n", "expect dropped takes a count"));
  CHECK(bad("route r\nmode core\nexpect line colour=red\n", "a line's field is"));
  CHECK(bad("route r\nmode core\nexpect line of Frobbed within 9\n", "of takes <Kind> within <ms>"));
  // A check no scenario may set, a card that does not exist: refused when the run starts.
  auto odd = parse_scn(one_fight("check s1.invader\n"));
  REQUIRE(odd);
  CHECK_FALSE(run_core_mode(*odd, kFolder, 0));
  auto ghost = parse_scn("route r\nmode core\ncard ghost_soldier verified\n");
  REQUIRE(ghost);
  CHECK_FALSE(run_core_mode(*ghost, kFolder, 0));
}

TEST_CASE("scn core mode: a fight's line drawn on the next frame, and checked; a stall drops it late") {
  auto sc = parse_scn(one_fight() + "expect line trigger=engaged count 1\nexpect lines expiry\nexpect lines p95 250\n");
  REQUIRE(sc);
  const auto run = run_core_mode(*sc, kFolder, 0);
  REQUIRE(run);
  REQUIRE(run->shown.size() == 1);
  CHECK(run->shown[0].speaker == "s1");
  CHECK(run->shown[0].note.at == 6250);  // admitted at 6000, drawn on the next frame
  CHECK(check_lines(*sc, *run).empty());
  auto late = parse_scn(one_fight() + "at 6000 stall 3000\nexpect lines expiry\n");
  REQUIRE(late);
  const auto dropped = run_core_mode(*late, kFolder, 0);
  REQUIRE(dropped);
  CHECK(dropped->shown.empty());
  const auto failures = check_lines(*late, *dropped);
  REQUIRE(failures.size() == 1);
  CHECK(failures[0].find("dropped late") != std::string::npos);
  // Turned off, the reaction says nothing.
  auto off = parse_scn(one_fight("off engaged\n") + "expect no line\n");
  REQUIRE(off);
  const auto quiet = run_core_mode(*off, kFolder, 0);
  REQUIRE(quiet);
  CHECK(check_lines(*off, *quiet).empty());
}

TEST_CASE("scn core mode: the seed roots choose different lines; the same root the same ones") {
  auto sc = parse_scn(one_fight());
  REQUIRE(sc);
  std::set<std::string> texts;
  for (std::uint64_t seed = 0; seed < 8; ++seed) {
    const auto run = run_core_mode(*sc, kFolder, seed);
    REQUIRE(run);
    REQUIRE(run->shown.size() == 1);
    texts.insert(run->shown[0].note.text);
    const auto again = run_core_mode(*sc, kFolder, seed);
    REQUIRE(again);
    CHECK(again->shown[0].note.text == run->shown[0].note.text);
  }
  CHECK(texts.size() >= 2);
}
