// The scenario DSL's core mode (scn.hpp, scn_core.hpp; NPC §9.6; v0.4 slice 2): its words and their refusals, the
// stand-in surface's frames, the line expectations against a run, the seed roots of line choice, and C7's check of a
// line. The scenarios themselves run as ctest entries (en_scn.*) and in the eval (en_eval.barks).
#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "as_table.hpp"
#include "en/core/checks.hpp"
#include "en/core/companions.hpp"
#include "en/core/content.hpp"
#include "en/core/core.hpp"
#include "en/gal/builds.hpp"
#include "en/gal/ids.hpp"
#include "en/gal/layout.hpp"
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

// as_table's list is what `lint --needs` says of the shipped table: a field confirmed since has to leave it, and be
// given to the scenarios again.
TEST_CASE("scn core mode: the fields `table shipped` leaves out are those the shipped table lacks") {
  const std::filesystem::path gal = std::filesystem::path(EN_TOOLS_SCENARIOS).parent_path().parent_path() / "gal";
  const auto read = [&](const std::string& name) {
    std::ifstream in(gal / name, std::ios::binary);
    std::stringstream all;
    all << in.rdbuf();
    return all.str();
  };
  const auto builds = gal::parse_builds(read("builds.toml"), "builds.toml");
  REQUIRE(builds);
  REQUIRE(!builds->entries.empty());
  const auto ids = gal::parse_ids(read("ids.toml"), "ids.toml");
  REQUIRE(ids);
  gal::LayoutNeeds needs;
  needs.task = false;
  needs.ids = &*ids;
  std::set<std::string> lacks;
  for (const gal::BuildEntry& e : builds->entries) {
    for (const gal::GroupNeeds& g : gal::group_needs(e, read(e.layout), needs, gal::LayoutMode::Dev, e.layout)) {
      lacks.insert(g.without.begin(), g.without.end());
    }
  }
  const std::set<std::string> left_out(kNotGiven.begin(), kNotGiven.end());
  CHECK(lacks.size() == kNotGiven.size());
  for (const std::string& f : lacks) CHECK_MESSAGE(left_out.count(f) == 1, f);
  for (const std::string& f : left_out) CHECK_MESSAGE(lacks.count(f) == 1, f);
}

// A build without a checks record has every check unknown: the named characters would never speak unasked there, and
// only the log's `content_load … checks=0` would say why.
TEST_CASE("the shipped content holds a checks record for every build the shipped table supports") {
  const std::filesystem::path gal = std::filesystem::path(EN_TOOLS_SCENARIOS).parent_path().parent_path() / "gal";
  std::ifstream in(gal / "builds.toml", std::ios::binary);
  std::stringstream all;
  all << in.rdbuf();
  const auto builds = gal::parse_builds(all.str(), "builds.toml");
  REQUIRE(builds);
  const std::vector<core::ContentFile> files = core::builtin_content();
  const auto checks = core::Checks::parse(files);
  REQUIRE(checks);
  std::size_t supported = 0;
  for (const gal::BuildEntry& e : builds->entries) {
    if (e.status != gal::BuildStatus::Supported) continue;
    ++supported;
    CHECK_MESSAGE(checks->record(e.key).build == e.key, e.key);
  }
  CHECK(supported > 0);
}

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
  CHECK(bad("route r\nmode core\ntable mine\n", "table takes shipped"));
  CHECK(bad("route r\ntable shipped\n", "without `mode core`"));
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
  core::BarkNote answer = idle;  // a call-out's answer waits for no sleep signal (O44), and comes in no boss fight
  answer.trigger = std::string(core::kAddressed);
  CHECK(c8_problems(*sc, answer, s).empty());
  CHECK(one(boss, answer, "a call-out in a boss fight"));
}

TEST_CASE("scn core mode: speaking up's words: play_time, flags on, the stand-in model, and has=") {
  const auto bad = [](const std::string& text, const std::string& words) {
    const auto r = parse_scn(text);
    if (r) return false;
    const bool ok = r.error().problem.find(words) != std::string::npos;
    if (!ok) MESSAGE(r.error().problem);
    return ok;
  };
  auto sc = parse_scn("route r\nmode core\nplay_time 2000\nflags on\nmodel echo\nat 9000 model silence\n"
                      "expect line trigger=autonomy has=I_think_on count 1\n");
  REQUIRE(sc);
  CHECK(sc->play_time == 2000);
  CHECK(sc->flags);
  CHECK(sc->model == "echo");
  REQUIRE(sc->actions.size() == 1);
  CHECK(sc->actions[0].verb == "model");
  CHECK(sc->actions[0].args == std::vector<std::string>{"silence"});
  REQUIRE(sc->expects.size() == 1);
  CHECK(sc->expects[0].fields.back() == std::pair<std::string, std::string>{"has", "I_think_on"});
  auto plain = parse_scn("route r\nmode core\n");
  REQUIRE(plain);
  CHECK(plain->play_time == 600000);
  CHECK_FALSE(plain->flags);
  CHECK(plain->model.empty());
  CHECK(bad("route r\nmode core\nflags maybe\n", "flags takes on"));
  CHECK(bad("route r\nmode core\nmodel loud\n", "model takes"));
  CHECK(bad("route r\nmode core\nat 0 model loud\n", "model takes"));
  CHECK(bad("route r\nmode core\nplay_time soon\n", "play_time takes"));
  CHECK(bad("route r\nflags on\n", "without `mode core`"));
  CHECK(bad("route r\nmodel echo\n", "without `mode core`"));
  CHECK(bad("route r\nat 0 model echo\n", "without `mode core`"));
  auto calls = parse_scn("route r\nmode core\nat 6000 call Who holds this gate?\n");
  REQUIRE(calls);
  REQUIRE(calls->actions.size() == 1);
  CHECK(calls->actions[0].verb == "call");
  CHECK(calls->actions[0].args == std::vector<std::string>{"Who", "holds", "this", "gate?"});
  CHECK(bad("route r\nmode core\nat 0 call\n", "call takes the words"));
  CHECK(bad("route r\nat 0 call Hail\n", "without `mode core`"));
}

TEST_CASE("the stand-in model's echo tells a greeting, a beckon and an autonomy subject apart") {
  const auto ask = [](const std::string& motive) {
    proto::ChatRequest c;
    c.messages = {proto::Message::system("An invented frame."),
                  proto::Message::user("Your turn, unasked:\n" + motive + "\nSay one line.")};
    return echo_line(c);
  };
  CHECK(ask("The Tarnished has just come near.") == "Well met.");
  CHECK(ask("The Tarnished is near, and there is a matter you would speak of with them: the oil.") ==
        "A matter for you: the oil.");
  CHECK(ask("A moment passes, and your thoughts may turn to the road.") == "I think on the road.");
  CHECK(ask("A moment passes.") == "The road is quiet.");
  CHECK(ask("The Tarnished calls out to the speaker: \"Who holds this gate tonight?\"") == "You call, who holds this gate.");
  CHECK(ask("The Tarnished calls out to the speaker: \"Hail!\"") == "You call, hail.");
}

TEST_CASE("C8's own-line rows: before S3, from no profile, in a boss fight, and addressed beyond range.talk_m") {
  auto with = parse_scn("route r\nmode core\ncheck s3.observer\n");
  auto without = parse_scn("route r\nmode core\n");
  REQUIRE(with);
  REQUIRE(without);
  core::BarkNote n;
  n.id = core::kOwnViewIds + 1;
  n.trigger = "greet_player";
  n.speaker = proto::ChrHandle{0x500};
  n.kind_key = "persona:lantern_keeper";
  n.cls = core::LineClass::Autonomous;
  proto::WorldSnapshot s;
  s.player = proto::Player{};
  proto::Chr c;
  c.handle = n.speaker;
  c.pos = {0, 0, 6};
  (void)s.chars.try_push_back(c);
  const auto has = [](const std::vector<std::string>& p, std::string_view words) {
    return std::any_of(p.begin(), p.end(), [&](const std::string& x) { return x.find(words) != std::string::npos; });
  };
  CHECK(c8_problems(*with, n, s).empty());
  CHECK(has(c8_problems(*without, n, s), "before S3's observer"));
  core::BarkNote card = n;
  card.kind_key = "card:godrick_soldier";
  CHECK(has(c8_problems(*with, card, s), "no profile"));
  core::BarkNote character = n;  // one with a character profile speaks for itself, as a persona does (NPC §4.5)
  character.kind_key = "character:test_glassblower";
  CHECK(c8_problems(*with, character, s).empty());
  proto::WorldSnapshot boss = s;
  boss.boss.active = true;
  CHECK(has(c8_problems(*with, n, boss), "an own line in a boss fight"));
  proto::WorldSnapshot far = s;
  far.chars[0].pos = {0, 0, 10};
  CHECK(has(c8_problems(*with, n, far), "beyond range.talk_m"));
  core::BarkNote musing = n;
  musing.trigger = "autonomy";
  CHECK(c8_problems(*with, musing, far).empty());  // autonomy is no line to the Tarnished
  core::BarkNote bark = n;
  bark.id = 7;  // a bark of the persona's seeds: not an own line
  CHECK(c8_problems(*without, bark, s).empty());
  core::BarkNote gone = n;
  gone.speaker = proto::ChrHandle{0x501};
  CHECK(has(c8_problems(*with, gone, s), "a speaker that is gone"));
  gone.speaker = core::companion_handle(0);  // one who travels along with no body stands in no list (O242)
  CHECK(c8_problems(*with, gone, s).empty());
}
