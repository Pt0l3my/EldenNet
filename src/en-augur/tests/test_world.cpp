// The world model (ARCH §8.7): the engagement machine's start conditions, raises, ends and fled; squads; the combat
// state; stance; trackers dropped after 2 s absent and the cap.
#include <doctest.h>

#include "helpers.hpp"

namespace en::augur {
namespace {

using test::chr;
using test::kPlayer;
using test::Rig;
using test::snap;

constexpr std::uint64_t kA = 0x200, kB = 0x201, kC = 0x202;

proto::WorldSnapshot at(Mono t, std::vector<proto::Chr> chars) {
  proto::WorldSnapshot s = snap(t);
  for (const auto& c : chars) (void)s.chars.try_push_back(c);
  return s;
}

TEST_CASE("each start condition, strongest first: Hit, LockClosing, Near, LockOnly") {
  SUBCASE("Hit, 0.9") {
    Rig r;
    r.step(at(0, {chr(kA, {15, 0, 0})}));
    proto::WorldSnapshot s = at(250, {chr(kA, {15, 0, 0}, 6, 900)});
    s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
    r.step(s);
    REQUIRE(r.of<Engaged>().size() == 1);
    CHECK(std::get<Engaged>(r.of<Engaged>()[0].kind).via == EngageVia::Hit);
    CHECK(r.of<Engaged>()[0].confidence == doctest::Approx(0.9f));
  }
  SUBCASE("LockOnly, 0.3, then Near raises it across 0.6: re-emitted") {
    Rig r;
    Mono t = 0;
    for (float x = 18; x >= 7; x -= 0.5f, t += 250) {
      proto::WorldSnapshot s = at(t, {chr(kA, {x, 0, 0})});
      if (t >= 250) s.player->locked_on = proto::ChrHandle{kA};
      r.step(s);
    }
    const auto e = r.of<Engaged>();
    REQUIRE(e.size() == 2);
    CHECK(std::get<Engaged>(e[0].kind).via == EngageVia::LockOnly);
    CHECK(e[0].confidence == doctest::Approx(0.3f));
    CHECK(e[0].interrupts == InterruptSet::None);  // below 0.6: no interrupt
    CHECK(std::get<Engaged>(e[1].kind).via == EngageVia::LockClosing);  // 3 m closer within 2 s, within 20 m
    CHECK(e[1].confidence == doctest::Approx(0.6f));
  }
  SUBCASE("a hostile within 8 m, 0.6; a non-hostile never") {
    Rig r;
    r.step(at(0, {chr(kA, {7, 0, 0}), chr(kB, {3, 0, 0}, 2)}));
    REQUIRE(r.of<Engaged>().size() == 1);
    CHECK(r.of<Engaged>()[0].subject->handle.raw == kA);
    CHECK(std::get<Engaged>(r.of<Engaged>()[0].kind).via == EngageVia::Near);
  }
}

TEST_CASE("whoever strikes the Tarnished is a foe from then on, whatever its team, but for a persona") {
  Rig r;
  const auto step = [&](Mono t, std::uint32_t hp, std::optional<std::uint64_t> by) {
    // Two of a team no list holds; the second strikes nobody.
    proto::WorldSnapshot s = at(t, {chr(kA, {5, 0, 0}, 35), chr(kB, {6, 0, 0}, 35)});
    s.player->hp.cur = hp;
    if (by) s.player->last_hit_by = proto::ChrHandle{*by};
    r.step(s);
    return r.augur.world().hostile(s.chars[0]);
  };
  SUBCASE("a stranger") {
    CHECK_FALSE(step(0, 1000, {}));
    CHECK_FALSE(step(250, 1000, kA));  // the last to strike them, from before: no blow now
    CHECK(r.of<Engaged>().empty());
    CHECK(step(500, 900, kA));
    REQUIRE(r.of<Engaged>().size() == 1);
    CHECK(r.of<Engaged>()[0].subject->handle.raw == kA);
    CHECK(std::get<Engaged>(r.of<Engaged>()[0].kind).via == EngageVia::Hit);
    CHECK(step(750, 900, kA));  // and still, between its blows
  }
  SUBCASE("a persona") {
    r.ctx.persona(kA, 0);
    CHECK_FALSE(step(0, 1000, {}));
    CHECK_FALSE(step(250, 900, kA));
    CHECK(r.of<Engaged>().empty());
  }
}

TEST_CASE("a foe whose team names no side for a moment stays in its fight; one that goes on so is let go") {
  Rig r;
  const auto side = [&](Mono from, Mono to, std::uint8_t team) {
    for (Mono t = from; t < to; t += 250) r.step(at(t, {chr(kA, {4, 0, 0}, team)}));
  };
  side(0, 1000, 6);
  REQUIRE(r.of<Engaged>().size() == 1);
  side(1000, 4500, 0);
  side(4500, 5000, 6);
  CHECK(r.of<Engaged>().size() == 1);  // one fight, not two
  CHECK(r.augur.world().find(proto::ChrHandle{kA})->eng.on);
  SUBCASE("ten seconds of it are the end") {
    side(5000, 14750, 0);
    CHECK(r.augur.world().hostile(chr(kA, {4, 0, 0}, 0)));
    side(14750, 15250, 0);
    CHECK_FALSE(r.augur.world().hostile(chr(kA, {4, 0, 0}, 0)));
    CHECK_FALSE(r.augur.world().find(proto::ChrHandle{kA})->eng.on);
  }
  SUBCASE("another side is one at once") {
    side(5000, 5250, 35);
    CHECK_FALSE(r.augur.world().hostile(chr(kA, {4, 0, 0}, 35)));
    CHECK_FALSE(r.augur.world().find(proto::ChrHandle{kA})->eng.on);
  }
  SUBCASE("one who was never a foe isn't made one") {
    r.step(at(5250, {chr(kB, {4, 0, 0}, 0)}));
    CHECK_FALSE(r.augur.world().hostile(chr(kB, {4, 0, 0}, 0)));
  }
}

TEST_CASE("ends: beyond 30 m (fled), after 12 s with no exchange and no lock-on (re-armed only once apart), on death") {
  SUBCASE("distance, fled") {
    Rig r;
    Mono t = 0;
    r.step(at(t, {chr(kA, {5, 0, 0})}));
    for (float x = 5; x <= 33; x += 4, t += 250) r.step(at(t, {chr(kA, {x, 0, 0})}));
    const auto d = r.of<Disengaged>();
    REQUIRE(d.size() == 1);
    CHECK(std::get<Disengaged>(d[0].kind).why == DisengageWhy::Distance);
    CHECK(std::get<Disengaged>(d[0].kind).fled);
    CHECK(*d[0].key == "eng:#200:player");
  }
  SUBCASE("timeout, then no Near again until it has been apart") {
    Rig r;
    Mono t = 0;
    for (; t <= 13000; t += 250) r.step(at(t, {chr(kA, {6, 0, 0})}));
    REQUIRE(r.of<Disengaged>().size() == 1);
    CHECK(std::get<Disengaged>(r.of<Disengaged>()[0].kind).why == DisengageWhy::Timeout);
    CHECK_FALSE(std::get<Disengaged>(r.of<Disengaged>()[0].kind).fled);
    for (; t <= 16000; t += 250) r.step(at(t, {chr(kA, {6, 0, 0})}));
    CHECK(r.of<Engaged>().size() == 1);
    r.step(at(t += 250, {chr(kA, {12, 0, 0})}));
    r.step(at(t += 250, {chr(kA, {6, 0, 0})}));
    CHECK(r.of<Engaged>().size() == 2);
  }
  SUBCASE("a build that can't say who struck: the foe's dropping health keeps the fight, and begins it again") {
    Rig r;
    std::uint32_t hp = 1000;
    const auto fight = [&](Mono t, bool blow, bool known) {
      if (blow) hp -= 10;
      proto::WorldSnapshot s = at(t, {chr(kA, {6, 0, 0}, 6, hp)});
      s.health.strikers_known = known;
      r.step(s);
    };
    Mono t = 0;
    for (; t <= 30000; t += 250) fight(t, t % 4000 == 0, false);
    CHECK(r.of<Disengaged>().empty());
    for (; t <= 45000; t += 250) fight(t, false, false);  // the blows end: 12 s, as ever
    REQUIRE(r.of<Disengaged>().size() == 1);
    CHECK(r.of<Engaged>().size() == 1);
    fight(t += 250, true, false);
    CHECK(r.of<Engaged>().size() == 2);  // struck again where it stands
    // Struck from afar while locked on to, as with a bow: the fight begins there.
    Rig far;
    for (Mono u = 0; u <= 500; u += 250) {
      proto::WorldSnapshot s = at(u, {chr(kA, {18, 0, 0}, 6, u == 500 ? 900 : 1000)});
      s.player->locked_on = proto::ChrHandle{kA};
      s.health.strikers_known = false;
      far.step(s);
    }
    const auto begun = far.of<Engaged>();
    REQUIRE(begun.size() == 2);  // the lock alone, 0.3, then the blow
    CHECK(std::get<Engaged>(begun[1].kind).via == EngageVia::Hit);
    CHECK(begun[1].confidence == doctest::Approx(0.6f));
    // A build that says who struck: a blow with no name on it is not the Tarnished's fight.
    Rig known;
    hp = 1000;
    for (Mono u = 0; u <= 13000; u += 250) {
      if (u % 4000 == 0) hp -= 10;
      known.step(at(u, {chr(kA, {6, 0, 0}, 6, hp)}));
    }
    CHECK(known.of<Disengaged>().size() == 1);
  }
  SUBCASE("death: no Disengaged") {
    Rig r;
    r.step(at(0, {chr(kA, {5, 0, 0})}));
    proto::Chr dead = chr(kA, {5, 0, 0}, 6, 0);
    dead.dead = true;
    r.step(at(250, {dead}));
    CHECK(r.of<Engaged>().size() == 1);
    CHECK(r.of<Disengaged>().empty());
    CHECK(r.augur.world().squads().empty());
  }
}

TEST_CASE("squads: the same side within 20 m of a member engaged within 10 s joins; another side starts its own") {
  Rig r;
  r.step(at(0, {chr(kA, {6, 0, 0}), chr(kB, {30, 0, 0}), chr(kC, {7, 2, 0}, 9)}));
  r.step(at(250, {chr(kA, {6, 0, 0}), chr(kB, {7, 1, 0}), chr(kC, {7, 2, 0}, 9)}));
  const auto e = r.of<Engaged>();
  REQUIRE(e.size() == 3);
  std::map<std::uint64_t, SquadId> squad;
  for (const Event& ev : e) squad[ev.subject->handle.raw] = std::get<Engaged>(ev.kind).squad;
  CHECK(squad[kA] == squad[kB]);
  CHECK(squad[kC] != squad[kA]);
  CHECK(r.augur.world().squads().size() == 2);
}

// v0.4 (NPC 9.3, ARCH 8.7): a card's side is its card, whatever its live team; a character that is no card keeps its
// team. So two cards on one team are two sides, one card over two teams one side, and AllyDied's witnesses follow.
TEST_CASE("squads and sides by card: the same card is one side, another card or a plain team another") {
  Rig r;
  const auto card = [&](std::uint64_t h, std::uint32_t index) {
    Subject s;
    s.kind = Subject::Kind::Card;
    s.card.index = index;
    r.ctx.classes[h] = s;
  };
  constexpr std::uint64_t kD = 0x240;
  card(kA, 3);
  card(kB, 3);
  card(kC, 4);
  r.step(at(0, {chr(kA, {6, 0, 0}), chr(kB, {7, 1, 0}, 9), chr(kC, {7, 2, 0}), chr(kD, {6, -2, 0})}));
  const auto e = r.of<Engaged>();
  REQUIRE(e.size() == 4);
  std::map<std::uint64_t, SquadId> squad;
  for (const Event& ev : e) squad[ev.subject->handle.raw] = std::get<Engaged>(ev.kind).squad;
  CHECK(squad[kA] == squad[kB]);  // one card over teams 6 and 9
  CHECK(squad[kC] != squad[kA]);  // another card on team 6
  CHECK(squad[kD] != squad[kA]);  // team 6 with no card
  CHECK(squad[kD] != squad[kC]);
  CHECK(r.augur.world().stance(ActorRef{ActorRef::Kind::Card, ChrHandle{kA}, 3, 0},
                               ActorRef{ActorRef::Kind::Card, ChrHandle{kB}, 3, 0}) == Stance::Ally);
  CHECK(r.augur.world().stance(ActorRef{ActorRef::Kind::Card, ChrHandle{kA}, 3, 0},
                               ActorRef{ActorRef::Kind::Card, ChrHandle{kC}, 4, 0}) == Stance::Bystander);
  proto::Chr dead = chr(kA, {6, 0, 0});
  dead.dead = true;
  dead.hp.cur = 0;
  r.step(at(250, {dead, chr(kB, {7, 1, 0}, 9), chr(kC, {7, 2, 0}), chr(kD, {6, -2, 0})}));
  const auto died = r.of<AllyDied>();
  REQUIRE(died.size() == 1);
  const auto& d = std::get<AllyDied>(died[0].kind);
  CHECK(d.side == SideId{SideId::Kind::Card, 3});
  REQUIRE(d.witnesses.size() == 1);
  CHECK(d.witnesses[0].raw == kB);
}

TEST_CASE("the combat state: damage, an engagement at 0.6, or a boss; 8 s after the last signal") {
  Rig r;
  r.step(at(0, {chr(kA, {50, 0, 0})}));
  CHECK_FALSE(r.augur.world().in_combat());
  proto::WorldSnapshot s = at(250, {chr(kA, {50, 0, 0})});
  s.player->hp.cur = 900;
  r.step(s);
  CHECK(r.augur.world().in_combat());
  Mono t = 250;
  for (; t <= 8250; t += 250) {
    s = at(t, {chr(kA, {50, 0, 0})});
    s.player->hp.cur = 900;
    r.step(s);
  }
  CHECK_FALSE(r.augur.world().in_combat());
  s.mono_ms = t;
  s.boss.active = true;
  r.step(s);
  CHECK(r.augur.world().in_combat());
}

TEST_CASE("stance towards a viewer, as v0.1 reads it") {
  Rig r;
  r.step(at(0, {chr(kA, {6, 0, 0}), chr(kB, {40, 0, 0}, 2), chr(kC, {42, 0, 0}, 2)}));
  const WorldModel& w = r.augur.world();
  CHECK(w.stance(ActorRef::player(), ActorRef::mute(proto::ChrHandle{kA})) == Stance::Enemy);
  CHECK(w.stance(ActorRef::mute(proto::ChrHandle{kA}), ActorRef::player()) == Stance::Enemy);
  CHECK(w.stance(ActorRef::player(), ActorRef::mute(proto::ChrHandle{kB})) == Stance::Bystander);
  CHECK(w.stance(ActorRef::mute(proto::ChrHandle{kB}), ActorRef::mute(proto::ChrHandle{kC})) == Stance::Ally);
  CHECK(w.stance(ActorRef::mute(proto::ChrHandle{kA}), ActorRef::mute(proto::ChrHandle{kB})) == Stance::Bystander);
  CHECK_FALSE(w.concealed_from(ActorRef::mute(proto::ChrHandle{kA})));  // never, until S7 and S8
}

TEST_CASE("trackers: dropped after 2 s absent, an engagement lost with them silently; at most 256") {
  Rig r;
  r.step(at(0, {chr(kA, {6, 0, 0})}));
  r.step(at(1000, {}));
  CHECK(r.augur.world().find(proto::ChrHandle{kA}) != nullptr);
  r.step(at(2000, {}));
  CHECK(r.augur.world().find(proto::ChrHandle{kA}) == nullptr);
  CHECK(r.of<Disengaged>().empty());
  Mono t = 3000;
  std::size_t most = 0;
  for (std::uint64_t base = 0; base < 32 * 12; base += 32, t += 200) {
    std::vector<proto::Chr> many;
    for (std::uint64_t i = 0; i < 32; ++i) many.push_back(chr(0x5000 + base + i, {60, 0, 0}, 2));
    r.step(at(t, many));
    most = std::max(most, r.augur.world().trackers().size());
    CHECK(r.augur.world().find(proto::ChrHandle{0x5000 + base}) != nullptr);  // the present ones are kept
  }
  CHECK(most == kMaxTrackers);
}

}  // namespace
}  // namespace en::augur
