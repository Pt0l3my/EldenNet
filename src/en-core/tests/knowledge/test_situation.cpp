// The turn's situation for the pick (situation.hpp; proposal 0010 §2.2, §2.3): what each persona perceived lately, and
// the place and the named ones near, in the game's own ids. The rig's two invented personas, an invented place row.
#include <doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "../conversation/rig.hpp"
#include "en/core/situation.hpp"

namespace en::core::test {
namespace {

augur::Event event(augur::EventKind kind, Mono at, std::vector<std::uint32_t> audience,
                   std::optional<augur::ActorRef> subject = std::nullopt, augur::Class cls = augur::Class::P,
                   std::optional<std::uint32_t> place = std::nullopt) {
  augur::Event e;
  e.kind = std::move(kind);
  e.event_class = cls;
  e.t_mono_ms = at;
  e.subject = subject;
  e.place.place_id = place;
  for (const std::uint32_t p : audience) e.audience.push_back(augur::AudienceEntry{augur::PersonaId{p}});
  return e;
}

augur::ActorRef persona(std::size_t index) {
  return augur::ActorRef{augur::ActorRef::Kind::Persona, {}, static_cast<std::uint32_t>(index), 0};
}

}  // namespace

TEST_CASE("RecentEvents: what a persona perceived of the world, newest first, within two minutes, at most four") {
  Rig rig;
  const Directory& cast = rig.cast();
  const std::size_t keeper = cast.find("lantern_keeper").value();
  const std::size_t wren = cast.find("wren").value();
  const auto k = static_cast<std::uint32_t>(keeper);
  RecentEvents recent;

  SUBCASE("a death the keeper saw, with the persona who fell and the place, as the store names them") {
    recent.note(event(augur::PersonaDied{augur::PersonaId{static_cast<std::uint32_t>(wren)}, true}, 1000, {k},
                      persona(wren), augur::Class::P, 4200),
                cast);
    const std::vector<SituationEvent> got = recent.of(keeper, 2000);
    REQUIRE(got.size() == 1);
    CHECK(got[0] == SituationEvent{"PersonaDied", "persona:wren", "", 4200, {}, ""});
    CHECK(recent.of(wren, 2000).empty());  // not in its audience
    recent.forget(wren);
    CHECK(recent.of(keeper, 2000).size() == 1);
    recent.forget(keeper);  // made to forget (MEM §9.5)
    CHECK(recent.of(keeper, 2000).empty());
  }

  SUBCASE("the Tarnished and a character with no profile") {
    augur::Event e = event(augur::PlaceEntered{77, std::nullopt}, 1000, {k}, augur::ActorRef::player());
    e.object = augur::ActorRef::mute(proto::ChrHandle{0x900});
    recent.note(e, cast);
    const std::vector<SituationEvent> got = recent.of(keeper, 1000);
    REQUIRE(got.size() == 1);
    CHECK(got[0].subject == "player");
    CHECK(got[0].object.empty());  // a mute character is left out
  }

  SUBCASE("a boss fight begun and ended: the bars' name ids, a bar with no name left out, and the outcome") {
    augur::BossFightStarted begun;
    REQUIRE(begun.bars.try_push_back(augur::BossRef{augur::ActorRef::player(), 904100}));
    REQUIRE(begun.bars.try_push_back(augur::BossRef{augur::ActorRef::player(), 0}));
    REQUIRE(begun.bars.try_push_back(augur::BossRef{augur::ActorRef::player(), 904101}));
    augur::BossFightEnded ended;
    ended.outcome = augur::BossOutcome::Victory;
    ended.bars = begun.bars;
    recent.note(event(begun, 1000, {k}), cast);
    recent.note(event(ended, 2000, {k}), cast);
    recent.note(event(augur::GraceLit{1, 2}, 2500, {k}), cast);
    const std::vector<SituationEvent> got = recent.of(keeper, 3000);
    REQUIRE(got.size() == 3);
    CHECK(got[2].kind == "BossFightStarted");
    CHECK(got[2].bosses == std::vector<std::int32_t>{904100, 904101});
    CHECK(got[2].outcome.empty());
    CHECK(got[1].kind == "BossFightEnded");
    CHECK(got[1].bosses == std::vector<std::int32_t>{904100, 904101});
    CHECK(got[1].outcome == "Victory");
    CHECK(got[0].bosses.empty());  // every other kind has none
    CHECK(got[0].outcome.empty());
  }

  SUBCASE("left out: a transient event, the talk, a stage, and an event no one perceived") {
    recent.note(event(augur::PlaceEntered{77, std::nullopt}, 1000, {k}, std::nullopt, augur::Class::T), cast);
    recent.note(event(augur::PlayerSaid{}, 1000, {k}), cast);
    const augur::StageChanged moved{augur::PersonaId{k}, static_cast<augur::StageId>(0), static_cast<augur::StageId>(1)};
    recent.note(event(moved, 1000, {k}), cast);
    recent.note(event(augur::PlaceEntered{78, std::nullopt}, 1000, {}), cast);
    CHECK(recent.size() == 0);
    CHECK(recent.of(keeper, 1000).empty());
  }

  SUBCASE("the window: two minutes before the turn, nothing after it") {
    recent.note(event(augur::GraceLit{1, 2}, 10000, {k}), cast);
    CHECK(recent.of(keeper, 10000 + kRecentWindowMs).size() == 1);
    CHECK(recent.of(keeper, 10000 + kRecentWindowMs + 1).empty());
    CHECK(recent.of(keeper, 9999).empty());
  }

  SUBCASE("the newest four, each once") {
    for (std::uint32_t i = 1; i <= 6; ++i) {
      recent.note(event(augur::PlaceEntered{i, std::nullopt}, 1000 * i, {k}, std::nullopt, augur::Class::P, i), cast);
    }
    recent.note(event(augur::PlaceEntered{6, std::nullopt}, 6500, {k}, std::nullopt, augur::Class::P, 6), cast);
    const std::vector<SituationEvent> got = recent.of(keeper, 7000);
    REQUIRE(got.size() == kRecentMax);
    CHECK(got[0].place == 6);
    CHECK(got[1].place == 5);
    CHECK(got[2].place == 4);
    CHECK(got[3].place == 3);
  }

  SUBCASE("a bounded ring, and nothing kept after a clear") {
    for (std::uint32_t i = 0; i < kRecentKept + 10; ++i) {
      recent.note(event(augur::GraceLit{i, i}, 1000, {k}), cast);
    }
    CHECK(recent.size() == kRecentKept);
    recent.clear();
    CHECK(recent.of(keeper, 1000).empty());
  }
}

TEST_CASE("situation_of: the place, the named ones near the Tarnished, and the speaker's recent events") {
  Rig rig;
  const Directory& cast = rig.cast();
  const std::size_t keeper = cast.find("lantern_keeper").value();
  proto::Place place;
  place.place_id = 6100;
  place.region = proto::RegionKey::from("limgrave").value();
  rig.snap.place = place;
  RecentEvents recent;
  recent.note(event(augur::GraceLit{1, 2}, 1000, {static_cast<std::uint32_t>(keeper)}), cast);

  SUBCASE("the speaker is never near itself; another persona within reach is") {
    rig.add(character(kWren, 4100, 10.0f));
    const TurnSituation s = situation_of(&rig.snap, cast, keeper, &recent, 2000);
    CHECK(s.place == 6100);
    CHECK(s.region == "limgrave");
    CHECK(s.nearby == std::vector<std::string>{"wren"});
    CHECK_FALSE(s.prompt);
    REQUIRE(s.recent.size() == 1);
    CHECK(s.recent[0].kind == "GraceLit");
  }

  SUBCASE("too far, or dead, or with no profile: not near") {
    rig.add(character(kWren, 4100, kNearM + 1.0f));
    rig.add(character(kWolf, 999999, 3.0f));
    CHECK(situation_of(&rig.snap, cast, keeper, &recent, 2000).nearby.empty());
    rig.remove(kWren);
    proto::Chr wren = character(kWren, 4100, 4.0f);
    wren.dead = true;
    rig.add(wren);
    CHECK(situation_of(&rig.snap, cast, keeper, &recent, 2000).nearby.empty());
  }

  SUBCASE("no snapshot: the recent events alone; no ring: none") {
    const TurnSituation s = situation_of(nullptr, cast, keeper, &recent, 2000);
    CHECK(s.place == 0);
    CHECK(s.region.empty());
    CHECK(s.nearby.empty());
    CHECK(s.recent.size() == 1);
    CHECK(situation_of(&rig.snap, cast, keeper, nullptr, 2000).recent.empty());
  }
}

}  // namespace en::core::test

TEST_CASE("stored_bars: a stored fight's bars, as the store path writes them") {
  CHECK(en::core::stored_bars(R"({"bars":[904100,0,904101],"outcome":"Victory"})") == std::vector<std::int32_t>{904100, 904101});
  CHECK(en::core::stored_bars(R"({"by_player":true})").empty());
  CHECK(en::core::stored_bars(R"({"bars":"904100"})").empty());
  CHECK(en::core::stored_bars(R"({"bars":[1.5,"x",-4,99999999999]})").empty());
  CHECK(en::core::stored_bars("not json").empty());
  CHECK(en::core::stored_bars("").empty());
}
