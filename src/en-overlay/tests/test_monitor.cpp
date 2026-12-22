// Tools › Event monitor's two tables (monitor.hpp; PAGES §4.6.8, SP5, SP7): each result in words, and what no row
// tells. All people and words are invented.
#include <doctest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "en/overlay/monitor.hpp"
#include "memory_fixture.hpp"

using namespace en::overlay;
using nlohmann::json;
using Fate = en::proto::LineFate;
using Actor = en::proto::SeenActor;

namespace {

const MemoryFacts& world() { return *test::memory_fixture("world"); }

}  // namespace

TEST_CASE("event monitor: the decisions in words, newest first") {
  const json rows = MemoryPages::body(kDecisionsTopic, &world())["rows"];
  REQUIRE(rows.size() == 6);
  CHECK(rows[0] == json{{"id", "0"}, {"when", play_clock(726000)}, {"who", "Oswin the Lamplighter"},
                        {"moment", "Greeting you"}, {"result", "Waiting"}, {"why", ""}, {"source", ""}});
  CHECK(rows[1]["who"] == "Marsh guard");
  CHECK(rows[1]["result"] == "Played");
  CHECK(rows[1]["source"] == "Prepared");
  CHECK(rows[2]["who"] == "Someone");  // the ferry warden, not met: a stranger's reaction
  CHECK(rows[2]["result"] == "Held back");
  CHECK(rows[2]["why"] == "Too soon after the last line (4 s left)");  // 3.2 s, rounded up
  CHECK(rows[3]["moment"] == "A thought aloud");
  CHECK(rows[3]["why"] == "Said too lately (4 min left), 3 times");
  CHECK(rows[4]["result"] == "Not shown");
  CHECK(rows[4]["why"] == "A fight was on");
  CHECK(rows[5]["moment"] == "Something to tell you");
  CHECK(rows[5]["source"] == "Written");
}

TEST_CASE("event monitor: nothing tells of a person not met, nor that somebody has business waiting") {
  MemoryFacts f = world();
  const auto rows_of = [&](Fate x) {
    x.journey = f.current;
    f.fates = {std::move(x)};
    return decisions_body(&f)["rows"];
  };
  const Actor warden{Actor::Kind::Persona, "ferry_warden", ""}, keeper{Actor::Kind::Persona, "lantern_keeper", ""};
  const Actor stranger{Actor::Kind::Other, "", ""};
  Fate x;
  x.trigger = "greet_player";
  x.own = true;
  for (const auto r : {Fate::Result::Waiting, Fate::Result::Played, Fate::Result::Dropped, Fate::Result::Refused}) {
    x.result = r;
    x.who = warden;
    CHECK(rows_of(x).empty());  // an own line, which only a person with a profile has
    x.who = keeper;
    CHECK(rows_of(x).size() == 1);
  }
  // A reaction of a person not met reads exactly as a stranger's.
  Fate a;
  a.trigger = "struck_hard";
  a.result = Fate::Result::Refused;
  a.why = "pace:window";
  Fate b = a;
  a.who = warden;
  b.who = stranger;
  CHECK(rows_of(a) == rows_of(b));
  // Business waiting is not told; once told aloud, it is.
  x.trigger = "stage_talk";
  x.who = keeper;
  for (const auto r : {Fate::Result::Waiting, Fate::Result::Dropped, Fate::Result::Refused}) {
    x.result = r;
    CHECK(rows_of(x).empty());
  }
  x.result = Fate::Result::Played;
  CHECK(rows_of(x).size() == 1);
  // That a person with a profile is near reads as the rule for the game's own lines does.
  CHECK(reason_words("gate:persona_near", 0) == reason_words("gate:scripted_near", 0));
  // Another journey's, and nothing loaded.
  x.journey = 1;
  f.fates = {x};
  CHECK(decisions_body(&f)["rows"].empty());
  CHECK(decisions_body(nullptr)["rows"].empty());
  CHECK(events_body(nullptr)["rows"].empty());
}

TEST_CASE("event monitor: every reason a rule can give has words, and none is an id") {
  for (const char* why :
       {"gate:hud", "gate:banner", "gate:conversation", "gate:allowed", "gate:boss", "gate:sleep", "gate:native_talk",
        "gate:before_s3", "gate:persona_near", "gate:scripted_near", "gate:scripted", "gate:not_in_fight",
        "gate:idle_range", "gate:concealed", "gate:confidence", "gate:stage", "gate:hostile", "gate:fight",
        "pace:cooldown", "pace:asked", "pace:gap", "pace:group_gap", "pace:window", "late", "another", "offscreen",
        "epoch", "interrupted", "gone", "silence", "failed", "expired", "ring", "motive", "conversation",
        "native_talk", "gap"}) {
    const std::string w = reason_words(why, 0);
    CHECK_MESSAGE(!w.empty(), why);
    CHECK_MESSAGE(w.find_first_of(":_") == std::string::npos, why);
  }
  CHECK(reason_words("", 5000).empty());
  CHECK(reason_words("pace:gap", 119'000) == "Too soon after the last line (119 s left)");
  CHECK(reason_words("pace:gap", 121'000) == "Too soon after the last line (3 min left)");
}

TEST_CASE("event monitor: the events, both kinds in one list, as Home words them") {
  const json rows = MemoryPages::body(kEventsTopic, &world())["rows"];
  REQUIRE(rows.size() == 4);  // the ferry warden's first sight is left out
  CHECK(rows[0]["what"] == "Struck you");
  CHECK(rows[1]["who"] == "Someone");
  CHECK(rows[2]["what"] == "Spoke with you");
  CHECK(rows[3]["what"] == "Died");
  // The three sorts of History › Events, for the filter.
  CHECK(rows[0]["sort"] == "Fights and deaths");
  CHECK(rows[2]["sort"] == "People");
  CHECK(rows[3]["sort"] == "Fights and deaths");
  CHECK(rows.dump().find("arden") == std::string::npos);
}
