// The scenario DSL's core mode (scn.hpp, scn_core.hpp; NPC §9.6; v0.4 slice 2): its words and their refusals, the
// stand-in surface's frames, the line expectations against a run, the seed roots of line choice, and C7's check of a
// line. The scenarios themselves run as ctest entries (en_scn.*) and in the eval (en_eval.barks).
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
  CHECK(run->c7.empty());
  CHECK(run->c8.empty());
  CHECK(run->seeds_checked == 243);  // every seed of the six cards and the fallback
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

TEST_CASE("C7: a line of ours is at most 120 bytes and untouched by the sanitizer") {
  CHECK(c7_problems("Steel out, it's coming for us.").empty());
  CHECK(c7_problems("Wait\xE2\x80\xA6 there.").empty());  // "…" is the sanitizer's own "..."
  CHECK(!c7_problems("Hold the *line*.").empty());
  CHECK(!c7_problems("<think>no</think> Fine.").empty());
  CHECK(!c7_problems("Fine.\nACT: wave").empty());
  CHECK(!c7_problems(std::string(121, 'a') + ".").empty());
  CHECK(!c7_problems("").empty());
}

TEST_CASE("C8: a line shown against the scenario's own snapshot: each way to break silence is named") {
  auto sc = parse_scn(one_fight("off low_hp\n"));
  REQUIRE(sc);
  core::BarkNote n;
  n.trigger = "engaged";
  n.speaker = proto::ChrHandle{0x1000};
  n.kind_key = "card:godrick_soldier";
  n.cls = core::LineClass::Combat;
  proto::WorldSnapshot s;
  proto::Chr c;
  c.handle = n.speaker;
  (void)s.chars.try_push_back(c);
  CHECK(c8_problems(*sc, n, s).empty());
  const auto one = [&](const proto::WorldSnapshot& w, const core::BarkNote& x, std::string_view words) {
    const auto p = c8_problems(*sc, x, w);
    return p.size() == 1 && p[0].find(words) != std::string::npos;
  };
  proto::WorldSnapshot dead = s;
  dead.chars[0].dead = true;
  CHECK(one(dead, n, "a dead speaker"));
  proto::WorldSnapshot asleep = s;
  asleep.chars[0].asleep = true;
  CHECK(one(asleep, n, "an asleep speaker"));
  CHECK(one(proto::WorldSnapshot{}, n, "gone"));
  proto::WorldSnapshot banner = s;
  banner.ui.banner = 3;
  CHECK(one(banner, n, "over a banner"));
  core::BarkNote gloat = n;
  gloat.trigger = "player_fell";
  CHECK(c8_problems(*sc, gloat, banner).empty());  // the gloat, before the death banner
  banner.ui.banner = 5;
  CHECK(one(banner, gloat, "over a banner"));
  proto::WorldSnapshot talk = s;
  talk.ui.talk_cam = true;
  CHECK(one(talk, n, "native talk"));
  core::BarkNote off = n;
  off.trigger = "low_hp";
  CHECK(one(s, off, "turned off"));
  core::BarkNote mute = n;
  mute.kind_key = "creature:troll";
  CHECK(one(s, mute, "no voice"));
  proto::WorldSnapshot boss = s;
  boss.boss.active = true;
  CHECK(c8_problems(*sc, n, boss).empty());  // the card is recorded scripted = "none"
  core::BarkNote stranger = n;
  stranger.kind_key = "card:nameless_soldier";
  CHECK(one(boss, stranger, "boss fight"));
  core::BarkNote idle = n;
  idle.trigger = "idle";
  idle.cls = core::LineClass::Ambient;
  CHECK(one(s, idle, "before S8"));
}
