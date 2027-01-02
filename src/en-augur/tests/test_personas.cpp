// v0.3's persona rules and frozen audiences (MEM §1.1 to §1.3; ARCH §8.6, §8.8): who perceived each event, and how,
// on invented characters around the Tarnished at the origin. Personas are the tests' own ids; every number is ours.
#include <doctest.h>

#include <algorithm>
#include <string>

#include "en/augur/audience.hpp"
#include "helpers.hpp"

using namespace en::augur;
using namespace en::augur::test;
namespace proto = en::proto;

namespace {

constexpr std::uint64_t kKale = 0x200;     // persona 0
constexpr std::uint64_t kKeeper = 0x201;   // persona 1
constexpr std::uint64_t kFar = 0x202;      // persona 2
constexpr std::uint64_t kSoldier = 0x300;  // a generic
constexpr std::uint64_t kAlder = 0x210;    // persona 5, an invented name
constexpr std::uint64_t kWren = 0x211;     // persona 6, an invented name

// PersonaAway's rule, as the stanza the shipped persona.toml is to take (DESIGN §6.5): the world's away_due rising.
constexpr const char* kAwayRule = R"(
[[rule]]
id = "persona_away"
emits = "PersonaAway"
subjects = { kinds = ["world"] }
signal = "away_due"
detect = { kind = "count_increment" }
class = "P"
confidence = 1.0
audience = { radius = "none" }
priority = 40
)";

std::vector<std::pair<std::uint32_t, How>> audience_of(const Event& e) {
  std::vector<std::pair<std::uint32_t, How>> v;
  for (const AudienceEntry& a : e.audience) v.emplace_back(a.persona.index, a.how);
  return v;
}

proto::WorldSnapshot with(Mono t, std::vector<proto::Chr> chars) {
  proto::WorldSnapshot s = snap(t);
  for (const proto::Chr& c : chars) (void)s.chars.try_push_back(c);
  return s;
}

}  // namespace

TEST_CASE("personas: seen within 10 m for 2 s, once, by the persona only, and again only after 30 m") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1);
  Mono t = 0;
  for (; t <= 4000; t += 250) rig.step(with(t, {chr(kKale, {8, 0, 0}, 1), chr(kKeeper, {4, 0, 0}, 1)}));
  auto seen = rig.of<PersonaSeen>();
  REQUIRE(seen.size() == 2);
  for (const Event& e : seen) {
    CHECK(e.event_class == Class::P);
    const auto who = std::get<PersonaSeen>(e.kind).persona.index;
    CHECK(audience_of(e) == std::vector<std::pair<std::uint32_t, How>>{{who, How::Direct}});
  }
  // Away to 20 m and back: no re-arm (30 m); then away to 35 m and back: seen again.
  for (; t <= 8000; t += 250) rig.step(with(t, {chr(kKale, {20, 0, 0}, 1)}));
  for (; t <= 12000; t += 250) rig.step(with(t, {chr(kKale, {5, 0, 0}, 1)}));
  CHECK(rig.of<PersonaSeen>().size() == 2);
  for (; t <= 16000; t += 250) rig.step(with(t, {chr(kKale, {35, 0, 0}, 1)}));
  for (; t <= 20000; t += 250) rig.step(with(t, {chr(kKale, {5, 0, 0}, 1)}));
  CHECK(rig.of<PersonaSeen>().size() == 3);
}

TEST_CASE("personas: approached within 6 m for 1 s, a T event with no audience") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  for (Mono t = 0; t <= 3000; t += 250) rig.step(with(t, {chr(kKale, {5, 0, 0}, 1)}));
  const auto near = rig.of<PersonaApproached>();
  REQUIRE(near.size() == 1);
  CHECK(near[0].event_class == Class::T);
  CHECK(near[0].audience.empty());
}

TEST_CASE("personas: CameNear within range.talk_m for 1 s, re-armed beyond talk_m + 4 m, at the player's setting") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  Mono t = 0;
  rig.augur.set_tuning(Tuning{8.0f, 120});
  // At 8 m: 9 m is beyond it, nothing; 7 m for 1 s: one CameNear{Kalé, Tarnished}, a T event with no audience.
  for (; t <= 2000; t += 250) rig.step(with(t, {chr(kKale, {9, 0, 0}, 1)}));
  CHECK(rig.of<CameNear>().empty());
  for (; t <= 2750; t += 250) rig.step(with(t, {chr(kKale, {7, 0, 0}, 1)}));
  CHECK(rig.of<CameNear>().empty());  // 750 ms inside
  for (; t <= 4000; t += 250) rig.step(with(t, {chr(kKale, {7, 0, 0}, 1)}));
  auto near = rig.of<CameNear>();
  REQUIRE(near.size() == 1);
  CHECK(near[0].event_class == Class::T);
  CHECK(near[0].audience.empty());
  CHECK(std::get<CameNear>(near[0].kind).subject.kind == ActorRef::Kind::Persona);
  CHECK(std::get<CameNear>(near[0].kind).other == ActorRef::player());
  // Out to 11 m (within 8 + 4) and back: no re-arm; out to 13 m and back: CameNear again.
  for (; t <= 6000; t += 250) rig.step(with(t, {chr(kKale, {11, 0, 0}, 1)}));
  for (; t <= 8000; t += 250) rig.step(with(t, {chr(kKale, {5, 0, 0}, 1)}));
  CHECK(rig.of<CameNear>().size() == 1);
  for (; t <= 10000; t += 250) rig.step(with(t, {chr(kKale, {13, 0, 0}, 1)}));
  for (; t <= 12000; t += 250) rig.step(with(t, {chr(kKale, {5, 0, 0}, 1)}));
  CHECK(rig.of<CameNear>().size() == 2);
  // The player's range.talk_m at 12 m: 11 m is within it, 15 m within its re-arm, 17 m beyond.
  rig.augur.set_tuning(Tuning{12.0f, 120});
  for (; t <= 14000; t += 250) rig.step(with(t, {chr(kKale, {17, 0, 0}, 1)}));
  for (; t <= 16000; t += 250) rig.step(with(t, {chr(kKale, {11, 0, 0}, 1)}));
  CHECK(rig.of<CameNear>().size() == 3);
  // Generics never: CameNear between two NPCs is the scheduler's own (en-core's pair_near.hpp, greet_npc).
  Rig g;
  for (Mono u = 0; u <= 3000; u += 250) g.step(with(u, {chr(kSoldier, {3, 0, 0}, 1)}));
  CHECK(g.of<CameNear>().empty());
}

TEST_CASE("personas: AutonomyTick once per autonomy.period_s, in the persona's phase second, within talk_m only") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1);
  rig.augur.set_tuning(Tuning{8.0f, 30});
  // Kalé at 5 m, the Keeper at 12 m (beyond talk_m), a generic at 4 m: 95 s of play, sampled every 250 ms.
  for (Mono t = 0; t <= 95000; t += 250) {
    rig.step(with(t, {chr(kKale, {5, 0, 0}, 1), chr(kKeeper, {12, 0, 0}, 1), chr(kSoldier, {4, 0, 0}, 1)}));
  }
  const auto ticks = rig.of<AutonomyTick>();
  REQUIRE(ticks.size() >= 3);
  REQUIRE(ticks.size() <= 4);
  for (const Event& e : ticks) {
    CHECK(e.event_class == Class::T);
    CHECK(e.audience.empty());
    const ActorRef who = std::get<AutonomyTick>(e.kind).subject;
    CHECK(who.kind == ActorRef::Kind::Persona);
    CHECK(who.handle.raw == kKale);
    CHECK((e.t_mono_ms / 1000 + autonomy_phase(ChrHandle{kKale}, 30)) % 30 == 0);
  }
  // A card's character within hear_m, out of a fight (its own live line; en-core's live_lines.hpp): every period too, and
  // never beyond it.
  Rig camp;
  Subject card;
  card.kind = Subject::Kind::Card;
  card.card.index = 2;
  camp.ctx.classes[kSoldier] = card;
  camp.ctx.classes[kFar] = card;
  camp.augur.set_tuning(Tuning{8.0f, 30, 20.0f});
  for (Mono t = 0; t <= 95000; t += 250) camp.step(with(t, {chr(kSoldier, {18, 0, 0}, 1), chr(kFar, {21, 0, 0}, 1)}));
  const auto thoughts = camp.of<AutonomyTick>();
  REQUIRE(thoughts.size() >= 3);
  REQUIRE(thoughts.size() <= 4);
  for (const Event& e : thoughts) {
    CHECK(std::get<AutonomyTick>(e.kind).subject.kind == ActorRef::Kind::Card);
    CHECK(std::get<AutonomyTick>(e.kind).subject.handle.raw == kSoldier);
  }
  // Phase-staggered: two handles rarely share a phase, and the phase is the handle's alone.
  CHECK(autonomy_phase(ChrHandle{kKale}, 120) == autonomy_phase(ChrHandle{kKale}, 120));
  CHECK(autonomy_phase(ChrHandle{kKale}, 120) < 120);
}

TEST_CASE("personas: an attack is direct for the victim, witnessed within 20 m, unseen beyond") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1);
  rig.ctx.persona(kFar, 2);
  auto kale = chr(kKale, {3, 0, 0}, 1);
  const auto keeper = chr(kKeeper, {3, 12, 0}, 1);   // 12 m from Kalé
  const auto far = chr(kFar, {3, 25, 0}, 1);         // 25 m from Kalé
  Mono t = 0;
  for (; t <= 1000; t += 250) rig.step(with(t, {kale, keeper, far}));
  kale.hp = {800, 1000};
  kale.last_hit_by = ChrHandle{test::kPlayer};
  rig.step(with(t, {kale, keeper, far}));
  const auto hits = rig.of<PersonaAttacked>();
  REQUIRE(hits.size() == 1);
  CHECK(hits[0].event_class == Class::P);
  CHECK(hits[0].confidence == doctest::Approx(0.95));
  CHECK(audience_of(hits[0]) ==
        std::vector<std::pair<std::uint32_t, How>>{{0, How::Direct}, {1, How::Witnessed}});
}

TEST_CASE("personas: a death is witnessed within 30 m, the dead persona never perceives, and the Tarnished's hand") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1);
  auto kale = chr(kKale, {3, 0, 0}, 1);
  const auto keeper = chr(kKeeper, {3, 25, 0}, 1);
  Mono t = 0;
  for (; t <= 1000; t += 250) rig.step(with(t, {kale, keeper}));
  kale.dead = true;
  kale.hp = {0, 1000};
  kale.last_hit_by = ChrHandle{test::kPlayer};
  rig.step(with(t, {kale, keeper}));
  const auto died = rig.of<PersonaDied>();
  REQUIRE(died.size() == 1);
  CHECK(std::get<PersonaDied>(died[0].kind).by_player);
  CHECK(audience_of(died[0]) == std::vector<std::pair<std::uint32_t, How>>{{1, How::Witnessed}});
}

TEST_CASE("personas: whose hand a death was at is the death's own mark, not the last blow's") {
  // Of a persona (PersonaDied) and of a soldier a persona saw fall (KilledNear): struck last by `hit`, felled by `by`.
  const auto by_player = [](std::uint32_t hit, std::uint32_t by) {
    Rig rig;
    rig.ctx.persona(kKale, 0);
    rig.ctx.persona(kKeeper, 1);
    auto kale = chr(kKale, {3, 0, 0}, 1);
    auto soldier = chr(kSoldier, {4, 0, 0}, 6);
    const auto keeper = chr(kKeeper, {3, 5, 0}, 1);
    Mono t = 0;
    for (; t <= 1000; t += 250) rig.step(with(t, {kale, soldier, keeper}));
    for (proto::Chr* c : {&kale, &soldier}) {
      c->dead = true;
      c->hp = {0, 1000};
      c->last_hit_by = ChrHandle{hit};
      c->felled_by = ChrHandle{by};
    }
    rig.step(with(t, {kale, soldier, keeper}));
    const auto died = rig.of<PersonaDied>();
    REQUIRE(died.size() == 1);
    CHECK(rig.of<KilledNear>().size() == (std::get<PersonaDied>(died[0].kind).by_player ? 1 : 0));
    return std::get<PersonaDied>(died[0].kind).by_player;
  };
  CHECK(by_player(kKeeper, test::kPlayer));
  CHECK_FALSE(by_player(test::kPlayer, kKeeper));
}

TEST_CASE("personas: a phantom of one called to a fight falls: no death of theirs, and no place they were last seen") {
  const auto run = [](std::uint8_t kind, bool called = false) {
    Rig rig;
    rig.ctx.persona(kKale, 0);
    rig.ctx.persona(kKeeper, 1);
    auto kale = chr(kKale, {3, 0, 0}, 1);
    kale.kind = kind;
    kale.called = called;
    const auto keeper = chr(kKeeper, {3, 5, 0}, 1);
    Mono t = 0;
    for (; t <= 4000; t += 250) rig.step(with(t, {kale, keeper}));
    kale.dead = true;
    kale.hp = {0, 1000};
    rig.step(with(t, {kale, keeper}));
    std::size_t placed = 0;
    for (const Event& e : rig.of<PersonaSeen>()) placed += e.spot && std::get<PersonaSeen>(e.kind).persona == PersonaId{0};
    return std::pair{rig.of<PersonaDied>().size(), placed};
  };
  CHECK(run(0) == std::pair<std::size_t, std::size_t>{1, 1});
  CHECK(run(proto::kChrTypeWhiteSummonNpc) == std::pair<std::size_t, std::size_t>{0, 0});
  CHECK(run(5) == std::pair<std::size_t, std::size_t>{1, 1});
  CHECK(run(5, true) == std::pair<std::size_t, std::size_t>{0, 0});  // by the reader's word, whatever the type
}

TEST_CASE("personas: one called to a fight fights the bar's holder, on the Tarnished's side") {
  constexpr std::uint64_t kLord = 0x400, kSoldierBy = 0x500;
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.classes[kKale].called = true;
  rig.ctx.persona(kKeeper, 1);
  rig.ctx.classes[kKeeper].called = true;
  auto kale = chr(kKale, {3, 0, 0}, 2);
  auto keeper = chr(kKeeper, {3, 5, 0}, 2);
  auto lord = chr(kLord, {15, 0, 0}, 6);
  const auto soldier = chr(kSoldierBy, {3, 9, 0}, 6);  // a foe with no bar, 9 m from the Tarnished and 9 from Kale
  Mono t = 0;
  const auto run = [&](Mono until, bool bar) {
    for (; t <= until; t += 250) {
      auto s = with(t, {kale, keeper, lord, soldier});
      s.boss.active = bar;
      if (bar) (void)s.boss.bars.try_push_back(proto::BossBar{ChrHandle{kLord}, 7777});
      rig.step(s);
    }
  };
  const auto theirs = [&](std::uint64_t who) {
    std::vector<Event> out;
    for (const Event& e : rig.of<Engaged>()) {
      if (std::get<Engaged>(e.kind).subject.handle.raw == who) out.push_back(e);
    }
    return out;
  };
  const WorldModel& w = rig.augur.world();
  // No bar: nobody has called for a fight with anyone, whoever stands near.
  kale.pos = {12, 0, 0};
  run(2000, false);
  CHECK(theirs(kKale).empty());
  // A bar, 12 m off: not yet. Within 8 m: it fights the one who holds the bar.
  kale.pos = {3, 0, 0};
  run(4000, true);
  CHECK(theirs(kKale).empty());
  kale.pos = {8, 0, 0};
  run(6000, true);
  auto on = theirs(kKale);
  REQUIRE(on.size() == 1);
  const Engaged first = std::get<Engaged>(on[0].kind);
  CHECK(first.opponent.handle.raw == kLord);
  CHECK(first.via == EngageVia::Near);
  CHECK(on[0].confidence == doctest::Approx(0.6f));
  CHECK(*on[0].key == "eng:persona:0:#400");
  REQUIRE(on[0].object);
  CHECK(on[0].object->handle.raw == kLord);
  // Allies of the Tarnished and of each other, foes of who fights them.
  const ActorRef k = first.subject, l = first.opponent, 
                 kp = ActorRef::of(rig.ctx.classes[kKeeper], ChrHandle{kKeeper});
  CHECK(w.stance(ActorRef::player(), k) == Stance::Ally);
  CHECK(w.stance(k, ActorRef::player()) == Stance::Ally);
  CHECK(w.stance(k, kp) == Stance::Ally);
  CHECK(w.stance(k, l) == Stance::Enemy);
  CHECK(w.stance(l, k) == Stance::Enemy);
  CHECK(w.stance(kp, ActorRef::mute(ChrHandle{kSoldierBy})) == Stance::Enemy);
  CHECK(WorldModel::side_of(*w.find(ChrHandle{kKale})).kind == SideId::Kind::Tarnished);
  // The other one, 12 m from the foe, is in it from the first blow taken; one squad, the Tarnished's side.
  CHECK(theirs(kKeeper).empty());
  keeper.hp = {900, 1000};
  keeper.last_hit_by = ChrHandle{kLord};
  run(7000, true);
  on = theirs(kKeeper);
  REQUIRE(on.size() == 1);
  CHECK(std::get<Engaged>(on[0].kind).via == EngageVia::Hit);
  CHECK(std::get<Engaged>(on[0].kind).squad == first.squad);
  // It lasts while the bar does, with no blow for longer than any other fight would, and ends silently with its foe.
  run(30000, true);
  CHECK(WorldModel::combatant(*w.find(ChrHandle{kKale})));
  CHECK(theirs(kKale).size() == 1);
  lord.dead = true;
  lord.hp = {0, 1000};
  run(31000, true);
  CHECK_FALSE(WorldModel::combatant(*w.find(ChrHandle{kKale})));
  for (const Event& e : rig.of<Disengaged>()) CHECK(std::get<Disengaged>(e.kind).subject.handle.raw == kSoldierBy);
}

TEST_CASE("personas: the Tarnished's own blow puts nobody called in a fight, and one who falls leaves a witness") {
  constexpr std::uint64_t kLord = 0x400;
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.classes[kKale].called = true;
  rig.ctx.persona(kKeeper, 1);
  rig.ctx.classes[kKeeper].called = true;
  auto kale = chr(kKale, {3, 0, 0}, 2);
  const auto keeper = chr(kKeeper, {3, 5, 0}, 2);
  const auto lord = chr(kLord, {15, 0, 0}, 6);
  Mono t = 0;
  const auto run = [&](Mono until) {
    for (; t <= until; t += 250) {
      auto s = with(t, {kale, keeper, lord});
      s.boss.active = true;
      (void)s.boss.bars.try_push_back(proto::BossBar{ChrHandle{kLord}, 7777});
      rig.step(s);
    }
  };
  run(1000);
  kale.hp = {900, 1000};
  kale.last_hit_by = ChrHandle{test::kPlayer};
  run(2000);
  CHECK(rig.of<Engaged>().empty());
  kale.dead = true;
  kale.hp = {0, 1000};
  kale.last_hit_by = ChrHandle{kLord};
  run(3000);
  const auto fell = rig.of<AllyDied>();
  REQUIRE(fell.size() == 1);
  const auto& d = std::get<AllyDied>(fell[0].kind);
  CHECK(d.side.kind == SideId::Kind::Tarnished);
  REQUIRE(d.witnesses.size() == 1);
  CHECK(d.witnesses[0].raw == kKeeper);
}

TEST_CASE("personas: one that may not perceive (asleep, muted) is in no audience") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1, false);
  auto kale = chr(kKale, {3, 0, 0}, 1);
  const auto keeper = chr(kKeeper, {3, 5, 0}, 1);
  Mono t = 0;
  for (; t <= 1000; t += 250) rig.step(with(t, {kale, keeper}));
  kale.hp = {700, 1000};
  kale.last_hit_by = ChrHandle{test::kPlayer};
  rig.step(with(t, {kale, keeper}));
  const auto hits = rig.of<PersonaAttacked>();
  REQUIRE(hits.size() == 1);
  CHECK(audience_of(hits[0]) == std::vector<std::pair<std::uint32_t, How>>{{0, How::Direct}});
}

TEST_CASE("personas: a kill near personas is a K event for its witnesses; none when no persona saw it") {
  Rig rig;
  rig.ctx.persona(kKeeper, 1);
  auto soldier = chr(kSoldier, {6, 0, 0}, 6);
  const auto keeper = chr(kKeeper, {6, 10, 0}, 1);
  Mono t = 0;
  for (; t <= 1000; t += 250) rig.step(with(t, {soldier, keeper}));
  soldier.dead = true;
  soldier.hp = {0, 1000};
  soldier.last_hit_by = ChrHandle{test::kPlayer};
  rig.step(with(t, {soldier, keeper}));
  const auto kills = rig.of<KilledNear>();
  REQUIRE(kills.size() == 1);
  CHECK(kills[0].event_class == Class::K);
  CHECK(std::get<KilledNear>(kills[0].kind).witnesses == std::vector<PersonaId>{PersonaId{1}});
  CHECK(audience_of(kills[0]) == std::vector<std::pair<std::uint32_t, How>>{{1, How::Witnessed}});

  Rig alone;
  auto other = chr(kSoldier, {6, 0, 0}, 6);
  for (t = 0; t <= 1000; t += 250) alone.step(with(t, {other}));
  other.dead = true;
  other.last_hit_by = ChrHandle{test::kPlayer};
  alone.step(with(t, {other}));
  CHECK(alone.of<KilledNear>().empty());
}

TEST_CASE("personas: the Tarnished's `seen` takes a persona's radius and area, with no row of its own") {
  const proto::BlockId open = proto::BlockId::of(60, 1, 2, 0);
  // A death at `at` in `block`, the Tarnished at the origin in `mine`: whether the stored event reads as seen.
  const auto death_seen = [](std::array<float, 3> at, proto::BlockId block, proto::BlockId mine, bool by_player) {
    Rig rig;
    rig.ctx.persona(kAlder, 5);
    rig.ctx.persona(kWren, 6);
    auto alder = chr(kAlder, at, 1);
    alder.block = block;
    auto wren = chr(kWren, {at[0] + 2, at[1], at[2]}, 1);  // beside the body: always a witness
    wren.block = block;
    const auto at_t = [&](Mono t) {
      proto::WorldSnapshot s = with(t, {alder, wren});
      s.player->block = mine;
      return s;
    };
    Mono t = 0;
    for (; t <= 1000; t += 250) rig.step(at_t(t));
    alder.dead = true;
    alder.hp = {0, 1000};
    if (by_player) alder.last_hit_by = ChrHandle{test::kPlayer};
    rig.step(at_t(t));
    const auto died = rig.of<PersonaDied>();
    REQUIRE(died.size() == 1);
    CHECK(audience_of(died[0]) == std::vector<std::pair<std::uint32_t, How>>{{6, How::Witnessed}});
    return died[0].seen;
  };
  CHECK(death_seen({20, 0, 0}, open, open, false));        // within the death radius (30 m), the same area
  CHECK_FALSE(death_seen({40, 0, 0}, open, open, false));  // beyond it: "Alive when last met" stays
  CHECK(death_seen({20, 0, 0}, proto::BlockId::of(60, 3, 4, 0), open, false));  // the open world: the area byte
  const proto::BlockId hall = proto::BlockId::of(30, 0, 0, 0);
  CHECK(death_seen({20, 0, 0}, hall, hall, false));
  CHECK_FALSE(death_seen({20, 0, 0}, hall, proto::BlockId::of(30, 1, 0, 0), false));  // indoors: the same block only
  CHECK(death_seen({40, 0, 0}, open, open, true));  // the Tarnished's own hand: a party to it, as the victim is
}

TEST_CASE("personas: PersonaAway once per last-seen point, after 1 s near it without them, never while perceived") {
  const auto rules = rules_of(kAwayRule);
  REQUIRE(rules != nullptr);
  Rig rig(rules);
  rig.ctx.persona(kAlder, 5);
  const proto::BlockId open = proto::BlockId::of(60, 1, 2, 0);
  rig.ctx.away = {AwayPoint{PersonaId{5}, Spot{{4, 0, 0}, open}}};
  Mono t = 0;
  // Perceived where they were last seen: nothing, however long.
  for (; t <= 3000; t += 250) rig.step(with(t, {chr(kAlder, {4, 0, 0}, 1)}));
  CHECK(rig.of<PersonaAway>().empty());
  // Gone: 750 ms is not enough; at 1 s, one event naming them, with no audience, at confidence 1.0.
  const Mono gone = t;
  for (; t < gone + 1000; t += 250) rig.step(with(t, {}));
  CHECK(rig.of<PersonaAway>().empty());
  for (; t <= gone + 4000; t += 250) rig.step(with(t, {}));
  auto away = rig.of<PersonaAway>();
  REQUIRE(away.size() == 1);
  CHECK(std::get<PersonaAway>(away[0].kind).persona == PersonaId{5});
  REQUIRE(away[0].subject.has_value());
  CHECK(away[0].subject->kind == ActorRef::Kind::Persona);
  CHECK(away[0].subject->id == 5);
  CHECK(away[0].audience.empty());  // the one it names is not there to perceive it
  CHECK_FALSE(away[0].seen);
  CHECK(away[0].confidence == doctest::Approx(1.0));
  // Once per point: lingering, leaving and coming back give no second one.
  for (; t <= gone + 8000; t += 250) {
    proto::WorldSnapshot s = with(t, {});
    if (t > gone + 6000) s.player->pos = {50, 0, 0};
    rig.step(s);
  }
  for (; t <= gone + 11000; t += 250) rig.step(with(t, {}));
  CHECK(rig.of<PersonaAway>().size() == 1);
  // A new last-seen point (a meeting since): it may fire again there.
  rig.ctx.away = {AwayPoint{PersonaId{5}, Spot{{6, 0, 0}, open}}};
  for (; t <= gone + 14000; t += 250) rig.step(with(t, {}));
  CHECK(rig.of<PersonaAway>().size() == 2);
}

TEST_CASE("personas: PersonaAway needs the Tarnished near the point, whatever range.talk_m says, in its block") {
  const auto rules = rules_of(kAwayRule);
  REQUIRE(rules != nullptr);
  const proto::BlockId open = proto::BlockId::of(60, 1, 2, 0);
  const auto fires = [&](Spot at, float talk_m) {
    Rig rig(rules);
    rig.ctx.persona(kAlder, 5);
    rig.augur.set_tuning(Tuning{talk_m, 120});
    rig.ctx.away = {AwayPoint{PersonaId{5}, at}};
    for (Mono t = 0; t <= 3000; t += 250) rig.step(with(t, {}));
    return rig.of<PersonaAway>().size();
  };
  CHECK(fires(Spot{{7, 0, 0}, open}, Tuning{}.talk_m) == 1);
  CHECK(fires(Spot{{9, 0, 0}, open}, Tuning{}.talk_m) == 0);  // from there nobody can tell who is missing
  CHECK(fires(Spot{{7, 0, 0}, open}, 6.0f) == 0);             // the player's own setting, where that is less
  CHECK(fires(Spot{{2, 0, 0}, proto::BlockId::of(60, 1, 3, 0)}, 8.0f) == 0);  // another block: positions differ there
  // No point given (no memory, or nobody met): never.
  Rig none(rules);
  for (Mono t = 0; t <= 3000; t += 250) none.step(with(t, {}));
  CHECK(none.of<PersonaAway>().empty());
}

TEST_CASE("personas: a boss victory with a persona beside the Tarnished is FoughtBeside, by the persona only") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kFar, 2);
  const auto boss = chr(0x400, {15, 0, 0}, 6);
  const auto kale = chr(kKale, {10, 0, 0}, 1);
  const auto far = chr(kFar, {60, 0, 0}, 1);
  proto::BossBar bar;
  bar.handle = boss.handle;
  bar.name_id = 7777;
  Mono t = 0;
  for (; t <= 2000; t += 250) {
    auto s = with(t, {boss, kale, far});
    s.boss.active = true;
    (void)s.boss.bars.try_push_back(bar);
    rig.step(s);
  }
  auto s = with(t, {kale, far});
  s.ui.banner = 1;  // a victory banner of the tests' facts
  rig.step(s);
  for (t += 250; t <= 6000; t += 250) rig.step(with(t, {kale, far}));
  const auto fought = rig.of<FoughtBeside>();
  REQUIRE(fought.size() == 1);
  CHECK(std::get<FoughtBeside>(fought[0].kind).persona.index == 0);
  CHECK(std::get<FoughtBeside>(fought[0].kind).boss == 7777);
  CHECK(audience_of(fought[0]) == std::vector<std::pair<std::uint32_t, How>>{{0, How::Direct}});
  CHECK(rig.of<BossFightEnded>().size() == 1);
}

TEST_CASE("personas: a native talk with a persona within 3 m is P and the persona's; the world's stays T") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1);
  const auto kale = chr(kKale, {2, 0, 0}, 1);
  const auto keeper = chr(kKeeper, {2.5f, 0, 0}, 1);
  Mono t = 0;
  for (; t <= 1000; t += 250) rig.step(with(t, {kale, keeper}));
  for (; t <= 4000; t += 250) {
    auto s = with(t, {kale, keeper});
    s.ui.popup_talk_id = 12;
    rig.step(s);
  }
  for (; t <= 5500; t += 250) rig.step(with(t, {kale, keeper}));  // its end is held for a second
  const auto started = rig.of<NativeTalkStarted>();
  const auto ended = rig.of<NativeTalkEnded>();
  REQUIRE(started.size() == 2);
  REQUIRE(ended.size() == 2);
  const auto with_persona = [](const auto& v) {
    return std::count_if(v.begin(), v.end(), [](const Event& e) {
      return e.event_class == Class::P;
    });
  };
  CHECK(with_persona(started) == 1);
  CHECK(with_persona(ended) == 1);
  for (const Event& e : started) {
    if (e.event_class != Class::P) {
      CHECK_FALSE(std::get<NativeTalkStarted>(e.kind).persona.has_value());
      continue;
    }
    CHECK(std::get<NativeTalkStarted>(e.kind).persona == PersonaId{0});  // the nearer of the two
    CHECK(audience_of(e) == std::vector<std::pair<std::uint32_t, How>>{{0, How::Direct}});
  }
}

TEST_CASE("personas: a native talk is with whom the game's record names, never with who stands by at a foe's words") {
  constexpr std::uint64_t kThing = 0x400;  // something beside a persona, unknown here
  // The personas a talk was told of: two stand within 3 m, a third farther off, a foe between them.
  const auto partners = [&](std::optional<std::uint64_t> speaker, float foe_m, std::uint8_t team, bool bar) {
    Rig rig;
    rig.ctx.persona(kKale, 0);
    rig.ctx.persona(kKeeper, 1);
    rig.ctx.persona(kFar, 2);
    const std::vector<proto::Chr> all{chr(kKale, {1.5f, 0, 0}, 1), chr(kKeeper, {2.5f, 0, 0}, 1),
                                      chr(kFar, {9, 0, 0}, 1), chr(kSoldier, {foe_m, 0, 0}, team),
                                      chr(kThing, {2, 0, 0}, 1)};
    Mono t = 0;
    for (; t <= 1000; t += 250) rig.step(with(t, all));
    for (; t <= 3000; t += 250) {
      auto s = with(t, all);
      if (speaker) {
        s.ui.talk_speaker = ChrHandle{*speaker};
      } else {
        s.ui.subtitle = true;
      }
      if (bar) {
        s.boss.active = true;
        (void)s.boss.bars.try_push_back(proto::BossBar{ChrHandle{kSoldier}, 7777});
      }
      rig.step(s);
    }
    std::vector<std::uint32_t> who;
    for (const Event& e : rig.of<NativeTalkStarted>()) {
      if (const auto p = std::get<NativeTalkStarted>(e.kind).persona) who.push_back(p->index);
    }
    CHECK(rig.of<NativeTalkStarted>().size() == who.size() + 1);  // the world's own is told whoever speaks
    return who;
  };
  using Who = std::vector<std::uint32_t>;
  CHECK(partners(std::nullopt, 8, 6, false) == Who{0});  // no name: the nearest
  CHECK(partners(kKeeper, 8, 6, false) == Who{1});       // the one it names, not the nearer one
  CHECK(partners(kFar, 8, 6, false).empty());            // one who speaks from farther off
  CHECK(partners(kSoldier, 8, 6, false).empty());        // a foe
  CHECK(partners(kSoldier, 1, 6, false).empty());        // at arm's length too
  CHECK(partners(kSoldier, 8, 1, true).empty());         // the holder of a bar, whatever its team
  CHECK(partners(kThing, 8, 6, false) == Who{0});        // a thing one speaks through
  CHECK(partners(0x999, 8, 6, false) == Who{0});         // somebody not seen here
}

TEST_CASE("personas: a talk is with the one who spoke while its list stands, though another is nearer") {
  Rig rig;
  rig.ctx.persona(kKale, 0);
  rig.ctx.persona(kKeeper, 1);
  const std::vector<proto::Chr> all{chr(kKale, {1.5f, 0, 0}, 1), chr(kKeeper, {2.5f, 0, 0}, 1)};
  Mono t = 0;
  for (; t <= 1000; t += 250) rig.step(with(t, all));
  for (; t <= 6000; t += 250) {
    auto s = with(t, all);
    if (t <= 2000) s.ui.talk_speaker = ChrHandle{kKeeper};
    if (t > 2000) s.ui.talk_window = true;
    rig.step(s);
  }
  for (; t <= 6000 + 2 * kTalkHoldMs; t += 250) rig.step(with(t, all));
  const auto who = [](const std::vector<Event>& events, auto kind) {
    std::vector<std::uint32_t> out;
    for (const Event& e : events) {
      if (const auto p = std::get<decltype(kind)>(e.kind).persona) out.push_back(p->index);
    }
    return out;
  };
  CHECK(who(rig.of<NativeTalkStarted>(), NativeTalkStarted{}) == std::vector<std::uint32_t>{1});
  CHECK(who(rig.of<NativeTalkEnded>(), NativeTalkEnded{}) == std::vector<std::uint32_t>{1});
}

TEST_CASE("visible_to: the journey in view, the persona's own row, and nothing for the reserved kinds") {
  proto::StoredEvent ev;
  ev.id = (std::int64_t{1} << 33) + 5;
  ev.journey = 2;
  ev.kind = "PlayerSaid";
  ev.audience = {{"kale", How::Direct}, {"lantern_keeper", How::Overheard}};
  const auto kale = visible_to(ev, "kale", VisCtx{2});
  REQUIRE(kale);
  CHECK(kale->how == How::Direct);
  CHECK(kale->ev().id == ev.id);
  CHECK(visible_to(ev, "lantern_keeper", VisCtx{2})->how == How::Overheard);
  CHECK_FALSE(visible_to(ev, "boc", VisCtx{2}));
  CHECK_FALSE(visible_to(ev, "kale", VisCtx{1}));  // an earlier journey is never visible, nor a later one
  CHECK_FALSE(visible_to(ev, "kale", VisCtx{3}));
  ev.kind = "DecisionMade";
  CHECK_FALSE(visible_to(ev, "kale", VisCtx{2}));

  Event ram;
  ram.journey = 1;  // ng_lvl 1: journey 2
  ram.audience = {AudienceEntry{PersonaId{4}, How::Witnessed}};
  CHECK(visible_to(ram, PersonaId{4}, VisCtx{2})->how == How::Witnessed);
  CHECK_FALSE(visible_to(ram, PersonaId{4}, VisCtx{1}));
  CHECK_FALSE(visible_to(ram, PersonaId{5}, VisCtx{2}));
  ram.kind = NpcThought{};
  CHECK_FALSE(visible_to(ram, PersonaId{4}, VisCtx{2}));
}

TEST_CASE("stored_audience: each row by its profile id, a row with no name left out, nearest first kept") {
  Event ev;
  ev.audience = {AudienceEntry{PersonaId{1}, How::Direct}, AudienceEntry{PersonaId{9}, How::Overheard},
                 AudienceEntry{PersonaId{0}, How::Witnessed}};
  const auto rows = stored_audience(ev, [](PersonaId p) -> std::optional<std::string> {
    if (p.index == 0) return std::string("kale");
    if (p.index == 1) return std::string("lantern_keeper");
    return std::nullopt;
  });
  CHECK(rows == std::vector<proto::AudienceRow>{{"lantern_keeper", How::Direct}, {"kale", How::Witnessed}});
  CHECK(audience_size(ev) == 3);
}
