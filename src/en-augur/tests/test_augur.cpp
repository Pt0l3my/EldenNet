// Augur::step with the shipped rules (ARCH §8.4 to §8.9): each v0.1 event from the snapshots that make it, the
// modifiers, the audience, the interrupts, and the ordering and determinism properties of §8.12.
#include <doctest.h>

#include <string>

#include "en/augur/probe_rules.hpp"
#include "helpers.hpp"

namespace en::augur {
namespace {

using test::chr;
using test::kPlayer;
using test::Rig;
using test::snap;

constexpr std::uint64_t kFoe = 0x200, kFoe2 = 0x201, kFoe3 = 0x202, kAlly = 0x300;

proto::WorldSnapshot with_foe(Mono t, float x, std::uint32_t hp = 1000) {
  proto::WorldSnapshot s = snap(t);
  (void)s.chars.try_push_back(chr(kFoe, {x, 0, 0}, 6, hp));
  return s;
}

TEST_CASE("Struck: the Tarnished's hit, merged per pair over 2.5 s, hard on 30% within 3 s, salient re-emits") {
  Rig r;
  r.step(with_foe(0, 5));
  proto::WorldSnapshot s = with_foe(250, 5, 900);
  s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
  r.step(s);
  s = with_foe(500, 5, 850);
  s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
  r.step(s);  // merged into the first: no new event
  s = with_foe(750, 5, 600);
  s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
  r.step(s);  // 40% within 3 s: hard turns true, a salient change: re-emitted, merged
  const auto struck = r.of<Struck>();
  REQUIRE(struck.size() == 2);
  const auto& a = std::get<Struck>(struck[0].kind);
  REQUIRE(a.att);
  CHECK(a.att->kind == ActorRef::Kind::Player);
  CHECK_FALSE(a.hard);
  CHECK(*struck[0].key == "hit:player:#200");
  CHECK_FALSE(struck[0].merged);
  const auto& b = std::get<Struck>(struck[1].kind);
  CHECK(b.hard);
  CHECK(b.count == 3);
  CHECK(b.frac_total == doctest::Approx(0.4));
  CHECK(struck[1].merged);
  CHECK(struck[1].count == 3);
  REQUIRE(r.augur.kstore().entries().size() >= 1);
}

TEST_CASE("a character the game has switched off is in no tracker until it is there") {
  Rig r;
  proto::WorldSnapshot s = with_foe(0, 5);
  s.chars[0].off = true;
  r.step(s);
  CHECK(r.augur.world().trackers().empty());
  s = with_foe(250, 5);
  s.chars[0].off = false;
  r.step(s);
  REQUIRE(r.augur.world().trackers().size() == 1);
  CHECK(r.augur.world().trackers()[0].present);
}

TEST_CASE("Struck on the Tarnished: its attacker from its own last_hit_by; unseen beyond 20 m; unknown unread") {
  Rig r;
  proto::WorldSnapshot s = with_foe(0, 5);
  (void)s.chars.try_push_back(chr(kFoe2, {30, 0, 0}));
  r.step(s);
  s = with_foe(250, 5);
  (void)s.chars.try_push_back(chr(kFoe2, {30, 0, 0}));
  s.player->hp.cur = 900;
  s.player->last_hit_by = proto::ChrHandle{kFoe};
  r.step(s);
  s = with_foe(3250, 5);
  (void)s.chars.try_push_back(chr(kFoe2, {30, 0, 0}));
  s.player->hp.cur = 900;
  s.player->last_hit_by = proto::ChrHandle{kFoe};
  r.step(s);
  s = with_foe(3500, 5);
  (void)s.chars.try_push_back(chr(kFoe2, {30, 0, 0}));
  s.player->hp.cur = 800;
  s.player->last_hit_by = proto::ChrHandle{kFoe2};  // 30 m away: unseen
  r.step(s);
  // An NPC hitting an NPC: last_hit_by names another NPC, unread until S7: att unknown, not unseen.
  s = with_foe(3750, 5, 900);
  (void)s.chars.try_push_back(chr(kFoe2, {30, 0, 0}));
  s.player->hp.cur = 800;
  s.chars[0].last_hit_by = proto::ChrHandle{kFoe2};
  r.step(s);
  const auto struck = r.of<Struck>();
  REQUIRE(struck.size() == 3);
  const auto& first = std::get<Struck>(struck[0].kind);
  REQUIRE(first.att);
  CHECK(first.att->handle.raw == kFoe);
  CHECK(first.vic.kind == ActorRef::Kind::Player);
  const auto& second = std::get<Struck>(struck[1].kind);
  CHECK(second.unseen);
  CHECK_FALSE(second.att);
  CHECK(*struck[1].key == "hit:unseen:player");
  const auto& third = std::get<Struck>(struck[2].kind);
  CHECK_FALSE(third.unseen);
  CHECK_FALSE(third.att);
}

TEST_CASE("LowHp below 25%, re-armed above 35%") {
  Rig r;
  for (const auto& [t, hp] : std::vector<std::pair<Mono, std::uint32_t>>{
           {0, 1000}, {250, 200}, {500, 300}, {750, 200}, {1000, 400}, {1250, 100}}) {
    r.step(with_foe(t, 40, hp));
  }
  CHECK(r.of<LowHp>().size() == 2);
}

TEST_CASE("PlayerDied: the dead bit, the death count and banner 5 give one event, and in_boss") {
  Rig r;
  proto::WorldSnapshot s = with_foe(0, 5);
  r.step(s);
  s = with_foe(250, 5);
  s.player->dead = true;
  s.player->hp.cur = 0;
  s.player->deaths = 1;
  s.player->last_hit_by = proto::ChrHandle{kFoe};
  s.ui.banner = 5;
  r.step(s);
  s.mono_ms = 500;
  s.player->play_time_ms = 100500;
  r.step(s);
  const auto died = r.of<PlayerDied>();
  REQUIRE(died.size() == 1);
  const auto& d = std::get<PlayerDied>(died[0].kind);
  REQUIRE(d.killer);
  CHECK(d.killer->handle.raw == kFoe);
  CHECK_FALSE(d.in_boss);
  CHECK(any(died[0].interrupts & InterruptSet::OwnLinesExceptPlayerFell));
  CHECK(r.augur.stats().by_dedup >= 2);
}

TEST_CASE("PlayerDied: one a death, however late its other signs come; the next is told; a rise of the count alone too") {
  Rig r;
  Mono t = 0;
  std::uint32_t deaths = 0;
  const auto at = [&](Mono next, bool dead, std::optional<std::uint16_t> banner = std::nullopt) {
    t = next;
    proto::WorldSnapshot s = with_foe(t, 5);
    s.player->play_time_ms = 100000 + t;
    s.player->dead = dead;
    if (dead) s.player->hp.cur = 0;
    s.player->deaths = deaths;
    s.ui.banner = banner;
    r.step(s);
    return r.of<PlayerDied>().size();
  };
  (void)at(0, false);
  CHECK(at(250, true) == 1);
  for (Mono u = 500; u < 6250; u += 250) CHECK(at(u, true) == 1);
  deaths = 1;
  CHECK(at(6250, true, 5) == 1);  // the count and the banner, 6 s after the fall: of the same death
  CHECK(at(12000, true) == 1);
  CHECK(at(15000, false) == 1);
  CHECK(at(23500, true) == 2);  // the next, whose count never rises
  CHECK(at(38000, false) == 2);
  deaths = 2;
  CHECK(at(50000, false) == 3);  // a fall nobody saw: the count alone tells it
  CHECK(at(50250, false) == 3);
}

TEST_CASE("PlayerDied: the death's own mark names the killer, over whoever struck last") {
  const auto killer = [](std::optional<std::uint32_t> felled) {
    Rig r;
    r.step(with_foe(0, 5));
    proto::WorldSnapshot s = with_foe(250, 5);
    (void)s.chars.try_push_back(chr(kFoe2, {6, 0, 0}, 6, 1000));
    s.player->dead = true;
    s.player->hp.cur = 0;
    s.player->last_hit_by = proto::ChrHandle{kFoe2};
    if (felled) s.player->felled_by = proto::ChrHandle{*felled};
    r.step(s);
    const auto died = r.of<PlayerDied>();
    REQUIRE(died.size() == 1);
    const auto& d = std::get<PlayerDied>(died[0].kind);
    REQUIRE(d.killer);
    return d.killer->handle.raw;
  };
  CHECK(killer(kFoe) == kFoe);
  CHECK(killer(std::nullopt) == kFoe2);  // a build that does not tell: the last blow's
}

proto::WorldSnapshot boss(Mono t, bool active, std::optional<std::uint16_t> banner = std::nullopt) {
  proto::WorldSnapshot s = snap(t);
  s.boss.active = active;
  if (active) (void)s.boss.bars.try_push_back(proto::BossBar{proto::ChrHandle{kFoe3}, 904, 0});
  s.ui.banner = banner;
  return s;
}

TEST_CASE("BossFightEnded: Victory on its banner, Death on PlayerDied, Left once 10 s pass") {
  SUBCASE("Victory") {
    Rig r;
    r.step(boss(0, false));
    r.step(boss(250, true));
    r.step(boss(5000, true, 1));
    r.step(boss(5250, false, 1));
    for (Mono t = 5500; t <= 7000; t += 250) r.step(boss(t, false));
    REQUIRE(r.of<BossFightStarted>().size() == 1);
    const auto ended = r.of<BossFightEnded>();
    REQUIRE(ended.size() == 1);
    CHECK(std::get<BossFightEnded>(ended[0].kind).outcome == BossOutcome::Victory);
    CHECK(ended[0].t_mono_ms == 6250);  // the falling edge debounced 1 s
    CHECK(*ended[0].key == "boss_end:1");
    CHECK(std::get<BossFightEnded>(ended[0].kind).bars.size() == 1);
  }
  SUBCASE("Death") {
    Rig r;
    r.step(boss(0, false));
    r.step(boss(250, true));
    proto::WorldSnapshot s = boss(4000, true);
    s.player->dead = true;
    r.step(s);
    s = boss(4250, false);
    s.player->dead = true;
    r.step(s);
    for (Mono t = 4500; t <= 6000; t += 250) {
      s = boss(t, false);
      s.player->dead = true;
      r.step(s);
    }
    REQUIRE(r.of<PlayerDied>().size() == 1);
    CHECK(std::get<PlayerDied>(r.of<PlayerDied>()[0].kind).in_boss);
    const auto ended = r.of<BossFightEnded>();
    REQUIRE(ended.size() == 1);
    CHECK(std::get<BossFightEnded>(ended[0].kind).outcome == BossOutcome::Death);
  }
  SUBCASE("Left, at the first whole second after the window, on the timer") {
    Rig r;
    const auto stands = [](proto::WorldSnapshot s) {  // the foe, seen all the while
      (void)s.chars.try_push_back(chr(kFoe3, {10, 0, 0}, 6));
      return s;
    };
    r.step(stands(boss(0, false)));
    r.step(stands(boss(250, true)));
    r.step(stands(boss(2000, false)));
    for (Mono t = 2250; t <= 11500; t += 250) r.step(stands(boss(t, false)));
    CHECK(r.of<BossFightEnded>().empty());
    r.tick(12100);  // 2000 + 10 s, then the whole second 12 crossed
    const auto ended = r.of<BossFightEnded>();
    REQUIRE(ended.size() == 1);
    CHECK(std::get<BossFightEnded>(ended[0].kind).outcome == BossOutcome::Left);
    CHECK(ended[0].source == SourceId::Timer);
  }
}

// The shipped table has no place for the banner's number: a won fight is seen by its fallen then.
TEST_CASE("BossFightEnded: with no banner, Victory once everyone a bar has shown is dead, or the game marks the fall") {
  struct Shown {
    std::uint64_t handle;
    bool bar;
    bool dead;
  };
  const auto at = [](Mono t, std::initializer_list<Shown> who) {
    proto::WorldSnapshot s = snap(t);
    for (const Shown& w : who) {
      proto::Chr c = chr(w.handle, {10, 0, 0}, 6);
      c.dead = w.dead;
      if (w.dead) c.hp.cur = 0;
      (void)s.chars.try_push_back(c);
      if (w.bar) (void)s.boss.bars.try_push_back(proto::BossBar{proto::ChrHandle{w.handle}, 904, 0});
    }
    s.boss.active = !s.boss.bars.empty();
    return s;
  };
  const auto outcome = [](Rig& r) {
    const auto ended = r.of<BossFightEnded>();
    REQUIRE(ended.size() == 1);
    return std::get<BossFightEnded>(ended[0].kind).outcome;
  };
  Rig r;
  r.step(at(0, {}));
  SUBCASE("one foe, whose body goes with its bar") {
    r.step(at(250, {{kFoe3, true, false}}));
    r.step(at(4000, {{kFoe3, true, true}}));
    for (Mono t = 4250; t <= 6000; t += 250) r.step(at(t, {}));
    CHECK(outcome(r) == BossOutcome::Victory);
  }
  SUBCASE("two foes, the second one's bar shown later: both have to fall") {
    r.step(at(250, {{kFoe3, true, false}}));
    r.step(at(4000, {{kFoe3, true, true}}));
    r.step(at(4250, {{kFoe2, true, false}}));
    for (Mono t = 4500; t <= 9000; t += 250) r.step(at(t, {{kFoe2, true, false}}));
    r.step(at(9250, {{kFoe2, false, true}}));
    for (Mono t = 9500; t <= 11000; t += 250) r.step(at(t, {{kFoe2, false, true}}));
    CHECK(outcome(r) == BossOutcome::Victory);
  }
  SUBCASE("two foes, one still standing when the bars go: Left") {
    r.step(at(250, {{kFoe3, true, false}, {kFoe2, true, false}}));
    r.step(at(4000, {{kFoe3, true, true}, {kFoe2, true, false}}));
    for (Mono t = 4250; t <= 14000; t += 250) r.step(at(t, {{kFoe2, false, false}}));
    r.tick(15100);
    CHECK(outcome(r) == BossOutcome::Left);
  }
  // A body may leave the characters at the blow that fells it, its bar still up, with health left and no dead bit.
  SUBCASE("a foe lost to sight, and the game's own mark of its fall: Victory") {
    r.step(at(250, {{kFoe3, true, false}}));
    const auto bar_alone = [&](Mono t) {
      proto::WorldSnapshot s = at(t, {});
      (void)s.boss.bars.try_push_back(proto::BossBar{proto::ChrHandle{kFoe3}, 904, 0});
      s.boss.active = true;
      return s;
    };
    for (Mono t = 4000; t <= 9000; t += 250) r.step(bar_alone(t));
    r.augur.note_great_fall();
    for (Mono t = 9250; t <= 11000; t += 250) r.step(at(t, {}));
    CHECK(outcome(r) == BossOutcome::Victory);
    CHECK(r.of<BossFightEnded>()[0].t_mono_ms == 10250);  // as the bar's going is told: nothing left to wait for
  }
  SUBCASE("a foe lost to sight, and no mark: how it ended isn't known") {
    r.step(at(250, {{kFoe3, true, false}}));
    proto::WorldSnapshot s = at(4000, {});
    (void)s.boss.bars.try_push_back(proto::BossBar{proto::ChrHandle{kFoe3}, 904, 0});
    s.boss.active = true;
    r.step(s);
    for (Mono t = 4250; t <= 14000; t += 250) r.step(at(t, {}));
    CHECK(r.of<BossFightEnded>().empty());
    r.tick(15100);
    CHECK(outcome(r) == BossOutcome::Unknown);
  }
  SUBCASE("a foe lost to sight that stands there again when the bar goes: Left") {
    r.step(at(250, {{kFoe3, true, false}}));
    proto::WorldSnapshot s = at(4000, {});
    (void)s.boss.bars.try_push_back(proto::BossBar{proto::ChrHandle{kFoe3}, 904, 0});
    s.boss.active = true;
    r.step(s);
    for (Mono t = 4250; t <= 14000; t += 250) r.step(at(t, {{kFoe3, false, false}}));
    r.tick(15100);
    CHECK(outcome(r) == BossOutcome::Left);
  }
  SUBCASE("a mark of an earlier fall is no part of the next fight") {
    r.augur.note_great_fall();
    r.step(at(100, {}));
    r.step(at(250, {{kFoe3, true, false}}));
    for (Mono t = 4000; t <= 14000; t += 250) r.step(at(t, {{kFoe3, false, false}}));
    r.tick(15100);
    CHECK(outcome(r) == BossOutcome::Left);
  }
  SUBCASE("the Tarnished falls first, and the foe after: Death") {
    r.step(at(250, {{kFoe3, true, false}}));
    auto s = at(4000, {{kFoe3, true, false}});
    s.player->dead = true;
    r.step(s);
    s = at(4250, {{kFoe3, true, true}});
    s.player->dead = true;
    r.step(s);
    for (Mono t = 4500; t <= 6000; t += 250) {
      s = at(t, {});
      s.player->dead = true;
      r.step(s);
    }
    CHECK(outcome(r) == BossOutcome::Death);
  }
}

TEST_CASE("PlaceEntered: stable 2 s, deduplicated per place for 10 min of play") {
  Rig r;
  const auto at = [&](Mono t, std::optional<std::uint32_t> place) {
    proto::WorldSnapshot s = snap(t);
    s.place->place_id = place;
    r.step(s);
  };
  Mono t = 0;
  at(t, 7001);
  for (int i = 0; i < 4; ++i) at(t += 250, 7002);  // 1 s only
  for (int i = 0; i < 12; ++i) at(t += 250, 7001);
  for (int i = 0; i < 12; ++i) at(t += 250, 7003);  // stable: entered
  for (int i = 0; i < 12; ++i) at(t += 250, std::nullopt);  // no place: nothing entered
  for (int i = 0; i < 12; ++i) at(t += 250, 7004);
  for (int i = 0; i < 12; ++i) at(t += 250, 7003);  // back within 10 min: deduplicated
  const auto entered = r.of<PlaceEntered>();
  REQUIRE(entered.size() == 2);
  CHECK(std::get<PlaceEntered>(entered[0].kind).place_id == 7003);
  CHECK(*std::get<PlaceEntered>(entered[0].kind).prev == 7001);
  CHECK(std::get<PlaceEntered>(entered[1].kind).place_id == 7004);
  CHECK(r.augur.stats().by_dedup == 1);
}

TEST_CASE("MountChanged, NativeTalk, JourneyChanged") {
  Rig r;
  proto::WorldSnapshot s = snap(0);
  r.step(s);
  s = snap(250);
  s.player->riding = true;
  s.ui.popup_talk_id = 4400;
  r.step(s);
  s = snap(1250);
  s.player->ng_lvl = 1;
  r.step(s);
  CHECK(r.of<NativeTalkEnded>().empty());  // over once nothing of it was seen for a second
  s = snap(1250 + kTalkHoldMs);
  s.player->ng_lvl = 1;
  r.step(s);
  CHECK(r.of<MountChanged>().size() == 2);
  REQUIRE(r.of<NativeTalkStarted>().size() == 1);
  CHECK(std::get<NativeTalkStarted>(r.of<NativeTalkStarted>()[0].kind).signals.popup);
  CHECK(any(r.of<NativeTalkStarted>()[0].interrupts & InterruptSet::OwnLinesWithin20m));
  REQUIRE(r.of<NativeTalkEnded>().size() == 1);
  CHECK(std::get<NativeTalkEnded>(r.of<NativeTalkEnded>()[0].kind).held_ms == 1000);  // until it was gone, the hold left out
  REQUIRE(r.of<JourneyChanged>().size() == 1);
  CHECK(*r.of<JourneyChanged>()[0].key == "journey:1");
}

TEST_CASE("the talk record is a talk signal beside the popup and the talk camera") {
  Rig r;
  proto::WorldSnapshot s = snap(0);
  r.step(s);
  s = snap(250);
  s.ui.talk_speaker = ChrHandle{0x777};
  s.ui.talk_line = 41001;
  r.step(s);
  s = snap(500);
  s.ui.talk_speaker = ChrHandle{0x777};  // between two lines: the speaker stays, the line is none
  r.step(s);
  s = snap(1750);
  r.step(s);
  s = snap(1750 + kTalkHoldMs);
  r.step(s);
  REQUIRE(r.of<NativeTalkStarted>().size() == 1);
  const NativeTalkStarted started = std::get<NativeTalkStarted>(r.of<NativeTalkStarted>()[0].kind);
  CHECK(started.signals.record);
  CHECK_FALSE(started.signals.popup);
  CHECK_FALSE(started.signals.talk_cam);
  REQUIRE(r.of<NativeTalkEnded>().size() == 1);
  CHECK(std::get<NativeTalkEnded>(r.of<NativeTalkEnded>()[0].kind).held_ms == 1500);
  // No shipped rule emits the lines: the probe build's rule does.
  CHECK(r.of<NativeLineHeard>().empty());
}

TEST_CASE("a subtitle of the game's own is a talk signal, and the talk lasts until the later of the two is gone") {
  Rig r;
  r.step(snap(0));
  proto::WorldSnapshot s = snap(250);
  s.ui.talk_speaker = ChrHandle{0x777};
  s.ui.subtitle = true;
  r.step(s);
  s = snap(500);
  s.ui.subtitle = true;  // the speaker is gone from the record, the words still stand on the screen
  r.step(s);
  s = snap(500 + kTalkHoldMs);
  s.ui.subtitle = true;
  r.step(s);
  CHECK(r.of<NativeTalkEnded>().empty());
  r.step(snap(750 + kTalkHoldMs));
  r.step(snap(750 + 2 * kTalkHoldMs));
  REQUIRE(r.of<NativeTalkStarted>().size() == 1);
  CHECK(std::get<NativeTalkStarted>(r.of<NativeTalkStarted>()[0].kind).signals.subtitle);
  REQUIRE(r.of<NativeTalkEnded>().size() == 1);
  CHECK(std::get<NativeTalkEnded>(r.of<NativeTalkEnded>()[0].kind).held_ms == 500 + kTalkHoldMs);
}

TEST_CASE("a talk is not over while its list or its question stands, however long the player reads") {
  for (const int told_by : {0, 1, 2}) {  // the menus' open kinds, the list's lines, the question's
    CAPTURE(told_by);
    Rig r;
    r.step(snap(0));
    proto::WorldSnapshot s = snap(250);
    s.ui.talk_speaker = ChrHandle{0x777};
    s.ui.talk_line = 41001;
    r.step(s);
    for (Mono t = 500; t <= 20'000; t += 250) {
      s = snap(t);
      if (told_by == 0) s.ui.talk_window = true;
      if (told_by == 1) s.ui.talk_list = proto::Ui::Lines{5, 0};
      if (told_by == 2) s.ui.talk_question = proto::Ui::Lines{2, 0};
      r.step(s);
    }
    s = snap(20'250);
    s.ui.talk_speaker = ChrHandle{0x777};  // the words of what was chosen
    r.step(s);
    CHECK(r.of<NativeTalkEnded>().empty());
    r.step(snap(20'500));
    r.step(snap(20'500 + kTalkHoldMs));
    REQUIRE(r.of<NativeTalkStarted>().size() == 1);
    REQUIRE(r.of<NativeTalkEnded>().size() == 1);
    CHECK(std::get<NativeTalkEnded>(r.of<NativeTalkEnded>()[0].kind).held_ms == 20'250);
  }
  // A page of the game's menus may leave anything where the lines are read.
  Rig r;
  r.step(snap(0));
  proto::WorldSnapshot s = snap(250);
  s.ui.talk_list = proto::Ui::Lines{5, 0};
  s.ui.menu_page = true;
  r.step(s);
  CHECK(r.of<NativeTalkStarted>().empty());
}

TEST_CASE("NativeLineHeard: a change of the talk record's line ends the line before and starts the new one") {
  const RuleFile probe{std::string(kProbeRuleFile), std::string(kProbeRules), false};
  std::vector<RuleFile> files = test::shipped_files();
  files.push_back(probe);
  static const test::TestCompiler compiler;
  const auto set = RuleSet::load(files, compiler);
  REQUIRE(set.has_value());
  Rig r(*set);
  const std::uint64_t smith = 0x777, other = 0x888;
  const auto at = [&](Mono t, std::optional<std::uint64_t> speaker, std::optional<std::uint32_t> line) {
    proto::WorldSnapshot s = snap(t);
    (void)s.chars.try_push_back(chr(smith, {2, 0, 0}));
    (void)s.chars.try_push_back(chr(other, {4, 0, 0}));
    if (speaker) s.ui.talk_speaker = ChrHandle{*speaker};
    s.ui.talk_line = line;
    return r.step(s);
  };
  // One step's events in the words of this test: a talk's start or end, a line's start or end.
  const auto told = [](const EventBatch& batch) {
    std::vector<std::string> out;
    for (const Event& e : batch) {
      if (std::holds_alternative<NativeTalkStarted>(e.kind)) out.emplace_back("talk+");
      else if (std::holds_alternative<NativeTalkEnded>(e.kind)) out.emplace_back("talk-");
      else if (const auto* h = std::get_if<NativeLineHeard>(&e.kind)) out.emplace_back(h->phase == LinePhase::Started ? "line+" : "line-");
      else out.emplace_back("other");
    }
    return out;
  };
  using Told = std::vector<std::string>;
  at(0, std::nullopt, std::nullopt);
  // The order within one step (Engine's K211): opens outermost first, closes innermost first.
  CHECK(told(at(100, smith, 41001)) == Told{"talk+", "line+"});  // the talk starts, then its first line
  CHECK(at(200, smith, 41001).empty());                            // the same line
  CHECK(told(at(300, smith, 41002)) == Told{"line-", "line+"});  // straight to the next: one ends, then one starts
  CHECK(told(at(400, smith, std::nullopt)) == Told{"line-"});    // a pause between lines
  CHECK(told(at(500, smith, 41003)) == Told{"line+"});
  CHECK(told(at(600, std::nullopt, std::nullopt)) == Told{"line-"});  // the talk is held for a second
  CHECK(told(at(700, smith, 41003)) == Told{"line+"});                  // its next part, and no second talk
  CHECK(told(at(800, std::nullopt, std::nullopt)) == Told{"line-"});
  CHECK(at(1700, std::nullopt, std::nullopt).empty());
  CHECK(told(at(1800, std::nullopt, std::nullopt)) == Told{"talk-"});
  CHECK(told(at(1900, other, 52000)) == Told{"talk+", "line+"});  // another speaker's talk: a step that starts both
  CHECK(told(at(2000, std::nullopt, std::nullopt)) == Told{"line-"});
  CHECK(told(at(3000, std::nullopt, std::nullopt)) == Told{"talk-"});
  // A half with no line on its side is no event and no refusal: the first line ended nothing, the last started none.
  CHECK(r.augur.stats().refused == 0);
  const auto heard = r.of<NativeLineHeard>();
  REQUIRE(heard.size() == 10);
  const auto line = [&](std::size_t i) { return std::get<NativeLineHeard>(heard[i].kind); };
  const std::array<std::pair<LinePhase, std::uint32_t>, 10> want = {{
      {LinePhase::Started, 41001}, {LinePhase::Ended, 41001}, {LinePhase::Started, 41002}, {LinePhase::Ended, 41002},
      {LinePhase::Started, 41003}, {LinePhase::Ended, 41003}, {LinePhase::Started, 41003}, {LinePhase::Ended, 41003},
      {LinePhase::Started, 52000}, {LinePhase::Ended, 52000}}};
  for (std::size_t i = 0; i < want.size(); ++i) {
    INFO(i);
    CHECK(line(i).phase == want[i].first);
    REQUIRE(line(i).talk_id.has_value());
    CHECK(*line(i).talk_id == want[i].second);
    REQUIRE(line(i).speaker.has_value());
    CHECK(line(i).speaker->handle == ChrHandle{i < 8 ? smith : other});
    CHECK(heard[i].event_class == Class::T);
  }
  // A line's start interrupts as a native talk's does; its end interrupts nothing.
  CHECK(any(heard[0].interrupts & InterruptSet::OwnLinesWithin20m));
  CHECK(heard[1].interrupts == InterruptSet::None);
  CHECK(r.of<NativeTalkStarted>().size() == 2);
  CHECK(r.of<NativeTalkEnded>().size() == 2);
  // The golden form names the phase and the line.
  CHECK(r.golden().find("\"phase\":\"Started\"") != std::string::npos);
  CHECK(r.golden().find("\"talk_id\":41003") != std::string::npos);
}

TEST_CASE("NativeLineHeard has a builder for each half, and a rule must name which") {
  static const test::TestCompiler compiler;
  const auto load = [&](const std::string& payload_line) {
    std::string text(kProbeRules);
    const std::string named = "payload = \"native_line_ended\"\n";
    const std::size_t at = text.find(named);
    REQUIRE(at != std::string::npos);
    text.replace(at, named.size(), payload_line);
    std::vector<RuleFile> files = test::shipped_files();
    files.push_back(RuleFile{std::string(kProbeRuleFile), text, false});
    return RuleSet::load(files, compiler);
  };
  CHECK(load("payload = \"native_line_ended\"\n").has_value());
  CHECK(load("payload = \"native_line_started\"\n").has_value());
  const auto unnamed = load("");
  REQUIRE_FALSE(unnamed.has_value());
  REQUIRE_FALSE(unnamed.error().empty());
  CHECK(unnamed.error()[0].problem.find("needs its payload named") != std::string::npos);
  const auto other = load("payload = \"native_talk_start\"\n");
  REQUIRE_FALSE(other.has_value());
  // The probe's two rules sit either side of the world's talk rules.
  const auto set = load("payload = \"native_line_ended\"\n");
  REQUIRE(set.has_value());
  std::optional<std::uint8_t> ended, started, talk_start, talk_end;
  for (const Rule& rule : (*set)->rules()) {
    if (*rule.id == "native_line_ended") ended = rule.priority;
    if (*rule.id == "native_line_started") started = rule.priority;
    if (*rule.id == "native_talk_started") talk_start = rule.priority;
    if (*rule.id == "native_talk_ended") talk_end = rule.priority;
  }
  REQUIRE((ended && started && talk_start && talk_end));
  CHECK(*ended < *talk_end);
  CHECK(*started > *talk_start);
}

TEST_CASE("CritLanded, AllyDied's witnesses on its side within 20 m, and no witness, no event") {
  Rig r;
  proto::WorldSnapshot s = with_foe(0, 3);
  (void)s.chars.try_push_back(chr(kFoe2, {8, 0, 0}));     // the same team, 5 m from the victim
  (void)s.chars.try_push_back(chr(kAlly, {6, 0, 0}, 2));  // another team
  r.step(s);
  s = with_foe(250, 3);
  (void)s.chars.try_push_back(chr(kFoe2, {8, 0, 0}));
  (void)s.chars.try_push_back(chr(kAlly, {6, 0, 0}, 2));
  s.player->throw_state = 3;
  s.chars[0].throw_state = 4;
  r.step(s);
  s.mono_ms = 500;
  s.chars[0].dead = true;
  s.chars[0].hp.cur = 0;
  s.chars[2].dead = true;  // the other team's: no witness on its side
  r.step(s);
  CHECK(r.of<CritLanded>().size() == 1);
  const auto died = r.of<AllyDied>();
  REQUIRE(died.size() == 1);
  const auto& d = std::get<AllyDied>(died[0].kind);
  CHECK(d.victim.handle.raw == kFoe);
  CHECK(d.side == SideId{SideId::Kind::Team, 6});
  REQUIRE(d.witnesses.size() == 1);
  CHECK(d.witnesses[0].raw == kFoe2);
  CHECK(r.augur.stats().refused >= 1);
}

// v0.4 (DESIGN 6.5; ARCH 8.2): IdleNear, a card's idle check every 30 s in its phase second, while it is unengaged, on
// screen and 8 to 30 m away; never for a character that is no card.
TEST_CASE("IdleNear: once every 30 s for a card at 8 to 30 m, on screen, unengaged; never for any other") {
  Rig r;
  Subject card;
  card.kind = Subject::Kind::Card;
  card.card.index = 2;
  r.ctx.classes[kFoe] = card;
  r.ctx.classes[kFoe2] = card;
  r.ctx.classes[kFoe3] = card;
  for (Mono t = 0; t <= 91000; t += 250) {
    proto::WorldSnapshot s = snap(t);
    (void)s.chars.try_push_back(chr(kFoe, {12, 0, 0}, 1));     // a friendly card at 12 m
    (void)s.chars.try_push_back(chr(kFoe2, {6, 0, 0}, 1));     // too near
    proto::Chr off = chr(kFoe3, {0, 15, 0}, 1);                // off screen
    off.on_screen = false;
    (void)s.chars.try_push_back(off);
    (void)s.chars.try_push_back(chr(kAlly, {0, -12, 0}, 1));   // no card
    r.step(s);
  }
  const auto idle = r.of<IdleNear>();
  REQUIRE(idle.size() == 3);  // its phase second in each 30 s (its handle's phase is not 0 or 1: no fourth)
  for (const Event& e : idle) {
    CHECK(e.subject->handle.raw == kFoe);
    CHECK(std::get<IdleNear>(e.kind).subject.kind == ActorRef::Kind::Card);
    CHECK(e.event_class == Class::T);
    CHECK((e.t_mono_ms / 1000 + idle_phase(ChrHandle{kFoe})) % kIdlePeriodS == 0);
  }
  CHECK(idle[1].t_mono_ms - idle[0].t_mono_ms == 30000);
  // Engaged (a hostile card within 8 m), it has no idle check.
  Rig f;
  f.ctx.classes[kFoe] = card;
  for (Mono t = 0; t <= 61000; t += 250) {
    proto::WorldSnapshot s = snap(t);
    (void)s.chars.try_push_back(chr(kFoe, {5, 0, 0}, 6));
    f.step(s);
  }
  CHECK(f.of<IdleNear>().empty());
}

TEST_CASE("Healed only in combat") {
  Rig r;
  r.step(with_foe(0, 50, 300));
  r.step(with_foe(250, 50, 700));  // no combat: nothing
  r.step(with_foe(500, 5, 300));   // within 8 m: engaged (Near, 0.6), the Tarnished in combat
  r.step(with_foe(750, 5, 300));
  r.step(with_foe(1000, 5, 700));
  const auto healed = r.of<Healed>();
  REQUIRE(healed.size() == 1);
  CHECK(std::get<Healed>(healed[0].kind).frac == doctest::Approx(0.4));
}

TEST_CASE("a `requires` that is false suppresses the fire and consumes its edge; cooldowns suppress") {
  const char* rule = R"(
[[rule]]
id = "talk"
emits = "NativeTalkStarted"
subjects = { kinds = ["world"] }
signal = "native_talk"
detect = { kind = "rising_edge" }
class = "T"
requires = "%s"
cooldown_s = %s
)";
  const auto make = [&](const char* req, const char* cool) {
    char buf[512];
    std::snprintf(buf, sizeof buf, rule, req, cool);
    return test::rules_of(buf);
  };
  const auto talk = [](Rig& r) {
    for (int i = 0; i < 12; ++i) {  // three talks, each over for longer than its hold before the next
      proto::WorldSnapshot s = snap(static_cast<Mono>(i) * 600);
      if (i % 4 == 1) s.ui.talk_cam = true;
      r.step(s);
    }
  };
  Rig never(make("never", "0"));
  talk(never);
  CHECK(never.of<NativeTalkStarted>().empty());
  CHECK(never.augur.stats().by_requires == 3);
  Rig cooled(make("always", "60"));
  talk(cooled);
  CHECK(cooled.of<NativeTalkStarted>().size() == 1);
  CHECK(cooled.augur.stats().by_cooldown == 2);
}

TEST_CASE("the audience: profiled NPCs in range and in the same area, how they perceived it, at most 16") {
  Rig r;
  r.ctx.persona(0x400, 1);              // 4 m from the foe: witnessed
  r.ctx.persona(0x401, 2);              // 30 m: beyond the witness radius
  r.ctx.persona(0x402, 3, false);       // may not perceive (dead, muted)
  r.ctx.persona(0x403, 4);              // another block, in the open world
  for (std::uint64_t i = 0; i < 20; ++i) r.ctx.persona(0x500 + i, 100 + static_cast<std::uint32_t>(i));
  const auto scene = [&](Mono t, std::uint32_t hp) {
    proto::WorldSnapshot s = with_foe(t, 5, hp);
    (void)s.chars.try_push_back(chr(0x400, {9, 0, 0}, 2));
    (void)s.chars.try_push_back(chr(0x401, {35, 0, 0}, 2));
    (void)s.chars.try_push_back(chr(0x402, {6, 0, 0}, 2));
    proto::Chr other = chr(0x403, {7, 0, 0}, 2);
    other.block = proto::BlockId::of(60, 9, 9, 0);
    (void)s.chars.try_push_back(other);
    for (std::uint64_t i = 0; i < 20; ++i) (void)s.chars.try_push_back(chr(0x500 + i, {5, 1.0f + static_cast<float>(i) * 0.5f, 0}, 2));
    if (hp < 1000) s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
    return s;
  };
  r.step(scene(0, 1000));
  r.step(scene(250, 900));
  const auto struck = r.of<Struck>();
  REQUIRE(struck.size() == 1);
  const auto& aud = struck[0].audience;
  CHECK(aud.size() == kMaxAudience);
  CHECK(visible_to(struck[0], PersonaId{1}));  // 4 m from the foe: among the 16 nearest
  CHECK(visible_to(struck[0], PersonaId{4}));  // another block, the same area byte of the open world
  // Nearest first: the row of twenty starts 1 m from the foe.
  CHECK(aud[0].persona.index == 100);
  CHECK(aud[0].how == How::Witnessed);
  CHECK_FALSE(visible_to(struck[0], PersonaId{2}));
  CHECK_FALSE(visible_to(struck[0], PersonaId{3}));
  // A persona that is the subject perceives directly.
  Rig d;
  d.ctx.persona(kFoe, 9);
  d.step(with_foe(0, 5));
  proto::WorldSnapshot s = with_foe(250, 5, 900);
  s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
  d.step(s);
  REQUIRE(d.of<Struck>().size() == 1);
  REQUIRE(d.of<Struck>()[0].audience.size() == 1);
  CHECK(d.of<Struck>()[0].audience[0].how == How::Direct);
  CHECK(d.of<Struck>()[0].subject->kind == ActorRef::Kind::Persona);
  // just_now: at most three, the persona's own (its Engaged and its Struck).
  CHECK(d.augur.kstore().just_now(PersonaId{9}).size() == 2);
  CHECK(d.augur.kstore().just_now(PersonaId{8}).empty());
  // A Forget (MEM §9.5): it perceived none of them; the entries stay for whoever else did.
  d.augur.forget(PersonaId{8});
  CHECK(d.augur.kstore().just_now(PersonaId{9}).size() == 2);
  const std::size_t entries = d.augur.kstore().entries().size();
  d.augur.forget(PersonaId{9});
  CHECK(d.augur.kstore().just_now(PersonaId{9}).empty());
  CHECK(d.augur.kstore().entries().size() == entries);
  d.augur.forget(std::nullopt);
  CHECK(d.augur.kstore().entries().empty());
}

TEST_CASE("the audience of one with no body (O242): the Tarnished's deeds, near or not, and speech only where they are") {
  Rig r;
  r.ctx.persona(0x400, 1);                                           // a person, 9 m off
  r.ctx.bodiless(0x700, 2, Subject::Body::AtGrace);                  // at a grace 3 m off
  r.ctx.bodiless(0x701, 3, Subject::Body::WithTarnished);
  r.ctx.along.push_back(PersonaId{4});                               // travels along, and no grace is near
  r.ctx.perceivers.insert(4);
  r.ctx.along.push_back(PersonaId{5});                               // may not perceive (muted)
  const auto how = [](const Event& e, std::uint32_t id) -> std::optional<How> {
    for (const AudienceEntry& a : e.audience) {
      if (a.persona.index == id) return a.how;
    }
    return std::nullopt;
  };
  const auto scene = [&](Mono t, std::uint32_t hp) {
    proto::WorldSnapshot s = with_foe(t, 5, hp);
    (void)s.chars.try_push_back(chr(0x400, {9, 0, 0}, 2));
    (void)s.chars.try_push_back(chr(0x700, {3, 0, 0}, 0, 1, 1));
    (void)s.chars.try_push_back(chr(0x701, {0, 0, 0}, 0, 1, 1));
    if (hp < 1000) s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
    return s;
  };
  r.step(scene(0, 1000));
  r.step(scene(250, 900));
  const auto struck = r.of<Struck>();
  REQUIRE(struck.size() == 1);
  REQUIRE(struck[0].audience.size() == 4);
  CHECK(struck[0].audience[0].persona.index == 1);  // those who were there first
  for (const std::uint32_t id : {2u, 3u, 4u}) {
    CHECK(how(struck[0], id) == std::optional(How::Witnessed));
  }
  CHECK_FALSE(visible_to(struck[0], PersonaId{5}));
  // A place reached: theirs too, and nobody else's.
  Mono t = 500;
  for (int i = 0; i < 14; ++i) {
    proto::WorldSnapshot s = scene(t += 250, 900);
    s.place->place_id = 7003;
    r.step(s);
  }
  const auto entered = r.of<PlaceEntered>();
  REQUIRE(entered.size() == 1);
  REQUIRE(entered[0].audience.size() == 3);
  CHECK_FALSE(visible_to(entered[0], PersonaId{1}));
  CHECK(visible_to(entered[0], PersonaId{4}));
  // What one of them says, and what is said to one, is heard by that one and by the Tarnished alone; what a person near
  // is told reaches those who are there.
  const auto said = [&](EventKind kind, ActorRef from, std::optional<ActorRef> to) {
    Event e;
    e.kind = std::move(kind);
    e.subject = from;
    e.object = to;
    e.radius = Radius::Speech;
    r.augur.resolve_audience(e, r.ctx);
    return e;
  };
  const ActorRef shade{ActorRef::Kind::Persona, proto::ChrHandle{0x700}, 2, 0};
  const ActorRef person{ActorRef::Kind::Persona, proto::ChrHandle{0x400}, 1, 0};
  const Event hers = said(NpcSaid{}, shade, ActorRef::player());
  REQUIRE(hers.audience.size() == 1);
  CHECK(hers.audience[0].persona.index == 2);
  CHECK(hers.audience[0].how == How::Direct);
  CHECK(hers.seen);
  const Event to_her = said(PlayerSaid{}, ActorRef::player(), shade);
  REQUIRE(to_her.audience.size() == 1);
  CHECK(to_her.audience[0].persona.index == 2);
  const Event to_him = said(PlayerSaid{}, ActorRef::player(), person);
  CHECK(how(to_him, 1) == std::optional(How::Direct));
  CHECK(how(to_him, 2) == std::optional(How::Overheard));
  CHECK(visible_to(to_him, PersonaId{3}));
  CHECK_FALSE(visible_to(to_him, PersonaId{4}));  // no grace near: she is not there to hear
}

TEST_CASE("the Tarnished's words reach whoever may notice them, in view; anybody else's reach 16 m (the owner, 2026-12-26)") {
  Rig r;
  for (std::uint32_t id = 1; id <= 4; ++id) r.ctx.persona(0x400 + id, id);
  proto::WorldSnapshot s = snap(0);
  const auto stand = [&](std::uint64_t handle, float z, bool on_screen) {
    proto::Chr c = chr(handle, {0, 0, z}, 2);
    c.on_screen = on_screen;
    (void)s.chars.try_push_back(c);
  };
  stand(0x401, 14, false);
  stand(0x402, 24, true);
  stand(0x403, 20, false);
  stand(0x404, 26, true);
  r.step(s);
  const auto heard = [&] {
    std::vector<std::uint32_t> out;
    for (const PersonaId p : r.augur.in_hearing(std::nullopt, r.ctx)) out.push_back(p.index);
    return out;
  };
  CHECK(heard() == std::vector<std::uint32_t>{1, 2});
  r.augur.set_tuning(Tuning{8.0f, 120});  // the player's own setting; 16 m as ever
  CHECK(heard() == std::vector<std::uint32_t>{1});
  r.augur.set_tuning(Tuning{});
  Event e;
  e.kind = NpcSaid{};
  e.subject = ActorRef{ActorRef::Kind::Persona, proto::ChrHandle{0x401}, 1, 0};
  e.radius = Radius::Speech;
  r.augur.resolve_audience(e, r.ctx);
  CHECK(visible_to(e, PersonaId{3}));  // 6 m from the speaker
  CHECK(visible_to(e, PersonaId{4}));
  e.subject = ActorRef{ActorRef::Kind::Persona, proto::ChrHandle{0x404}, 4, 0};
  s.chars[s.chars.size() - 1].pos = {0, 0, 31};
  r.step(s);
  r.augur.resolve_audience(e, r.ctx);
  CHECK_FALSE(visible_to(e, PersonaId{1}));  // 17 m
}

TEST_CASE("one with no body is no sight, no comrade and no witness of a death near it") {
  Rig r;
  r.ctx.bodiless(0x701, 3, Subject::Body::WithTarnished);
  r.ctx.bodiless(0x700, 2, Subject::Body::AtGrace);
  Mono t = 0;
  for (int i = 0; i < 40; ++i) {
    proto::WorldSnapshot s = snap(t += 250);
    (void)s.chars.try_push_back(chr(0x701, {0, 0, 0}, 0, 1, 1));
    if (i > 10) (void)s.chars.try_push_back(chr(0x700, {3, 0, 0}, 0, 1, 1));
    r.step(s);
  }
  CHECK(r.of<PersonaSeen>().empty());
  const auto came = r.of<CameNear>();  // the Tarnished came to the grace; nobody came near the one who travels along
  REQUIRE(came.size() == 1);
  CHECK(came[0].subject->id == 2);
}

TEST_CASE("indoors the same full block counts; in the open world the area byte") {
  Rig r;
  r.ctx.persona(0x400, 1);
  r.ctx.persona(0x401, 2);
  const auto scene = [&](Mono t, std::uint32_t hp) {
    proto::WorldSnapshot s = with_foe(t, 5, hp);
    s.chars[0].block = proto::BlockId::of(12, 1, 0, 0);
    proto::Chr a = chr(0x400, {6, 0, 0}, 2);
    a.block = proto::BlockId::of(12, 1, 0, 0);
    proto::Chr b = chr(0x401, {6, 1, 0}, 2);
    b.block = proto::BlockId::of(12, 2, 0, 0);
    (void)s.chars.try_push_back(a);
    (void)s.chars.try_push_back(b);
    if (hp < 1000) s.chars[0].last_hit_by = proto::ChrHandle{kPlayer};
    return s;
  };
  r.step(scene(0, 1000));
  r.step(scene(250, 900));
  REQUIRE(r.of<Struck>().size() == 1);
  CHECK(visible_to(r.of<Struck>()[0], PersonaId{1}));
  CHECK_FALSE(visible_to(r.of<Struck>()[0], PersonaId{2}));
}

TEST_CASE("a loading screen clears engagements, squads and the K store, silently") {
  Rig r;
  r.step(with_foe(0, 5));
  r.step(with_foe(250, 5));
  REQUIRE(r.of<Engaged>().size() == 1);
  CHECK_FALSE(r.augur.kstore().entries().empty());
  proto::WorldSnapshot load = snap(500);
  load.player.reset();
  load.life.main_player = false;
  load.life.screen = proto::Screen::Loading;
  r.step(load, {LifeFact{FactKind::LoadingStarted, 0, {}}});
  CHECK(r.augur.kstore().entries().empty());
  CHECK(r.augur.world().squads().empty());
  CHECK(r.of<Disengaged>().empty());
  REQUIRE(r.of<LoadingStarted>().size() == 1);
  CHECK(r.of<LoadingStarted>()[0].interrupts == kInterruptAll);
}

TEST_CASE("the title clears them too, where no loading screen was seen before it") {
  Rig r;
  r.step(with_foe(0, 5));
  r.step(with_foe(250, 5));
  REQUIRE(r.of<Engaged>().size() == 1);
  proto::WorldSnapshot title = snap(500);
  title.player.reset();
  title.life.main_player = false;
  title.life.screen = proto::Screen::Title;
  r.step(title, {LifeFact{FactKind::TitleReached, 0, {}}});
  CHECK(r.augur.kstore().entries().empty());
  CHECK(r.augur.world().squads().empty());
  CHECK(r.of<Disengaged>().empty());
}

TEST_CASE("Engaged within 25 m at 0.6 or more interrupts chat input, ambient and autonomous lines") {
  Rig r;
  r.step(with_foe(0, 5));
  r.step(with_foe(250, 5));
  const auto e = r.of<Engaged>();
  REQUIRE(e.size() == 1);
  CHECK(e[0].interrupts == (InterruptSet::ChatInput | InterruptSet::Ambient | InterruptSet::Autonomous));
  CHECK(e[0].confidence == doctest::Approx(0.6f));
}

// ---- Seeded properties (§8.12) ----

// A busy random fight: n foes moving and trading hits with the Tarnished, some dying.
std::vector<proto::WorldSnapshot> fight(std::uint64_t seed, std::size_t foes, Mono length) {
  test::Rng rng(seed);
  std::vector<proto::WorldSnapshot> out;
  std::vector<std::array<float, 3>> pos(foes);
  std::vector<std::uint32_t> hp(foes, 1000);
  for (std::size_t i = 0; i < foes; ++i) pos[i] = {static_cast<float>(rng.below(40)), static_cast<float>(rng.below(20)), 0};
  std::uint32_t php = 1000;
  for (Mono t = 0; t < length; t += 250) {
    proto::WorldSnapshot s = snap(t, php);
    for (std::size_t i = 0; i < foes; ++i) {
      pos[i][0] = std::clamp(pos[i][0] + static_cast<float>(rng.unit() - 0.5) * 3, -45.0f, 45.0f);
      proto::Chr c = chr(0x1000 + i, pos[i], rng.chance(0.8) ? 6 : 2, hp[i]);
      if (hp[i] > 0 && rng.chance(0.08)) {
        hp[i] = hp[i] > 150 ? hp[i] - static_cast<std::uint32_t>(rng.below(150)) : 0;
        c.hp.cur = hp[i];
        c.last_hit_by = proto::ChrHandle{kPlayer};
      }
      c.dead = hp[i] == 0;
      (void)s.chars.try_push_back(c);
    }
    if (rng.chance(0.05) && php > 100) {
      php -= 60;
      s.player->hp.cur = php;
      s.player->last_hit_by = proto::ChrHandle{0x1000 + rng.below(foes)};
    }
    if (rng.chance(0.03)) s.player->locked_on = proto::ChrHandle{0x1000 + rng.below(foes)};
    out.push_back(s);
  }
  return out;
}

TEST_CASE("property: ordering: dispatch order is the sort by (priority, distance, handle) within each source batch") {
  for (std::uint64_t seed = 1; seed <= 20; ++seed) {
    CAPTURE(seed);
    Rig r;
    for (const auto& s : fight(seed, 12, 20000)) {
      const EventBatch batch = r.step(s);
      for (std::size_t i = 1; i < batch.size(); ++i) {
        const Event& a = batch[i - 1];
        const Event& b = batch[i];
        CHECK(a.id.index + 1 == b.id.index);
        if (a.source != b.source) {
          CHECK(static_cast<int>(a.source) <= static_cast<int>(b.source));
          continue;
        }
        if (std::holds_alternative<BossFightEnded>(b.kind)) continue;  // resolved after its batch
        const bool ordered = a.priority < b.priority ||
                             (a.priority == b.priority && (a.distance_m < b.distance_m ||
                                                           (a.distance_m == b.distance_m && a.order_handle <= b.order_handle)));
        CHECK(ordered);
      }
    }
  }
}

TEST_CASE("property: determinism: the same inputs give byte-identical events over 10 runs") {
  for (std::uint64_t seed = 1; seed <= 5; ++seed) {
    CAPTURE(seed);
    const auto snaps = fight(seed, 16, 30000);
    std::string first;
    for (int run = 0; run < 10; ++run) {
      Rig r;
      for (const auto& s : snaps) r.step(s);
      const std::string g = r.golden();
      if (run == 0) {
        first = g;
        CHECK_FALSE(first.empty());
      } else {
        CHECK(g == first);
      }
    }
  }
}

TEST_CASE("property: hysteresis through Augur: never two LowHp for a subject without a re-arm between") {
  for (std::uint64_t seed = 1; seed <= 20; ++seed) {
    CAPTURE(seed);
    Rig r;
    const auto snaps = fight(seed, 8, 30000);
    for (const auto& s : snaps) r.step(s);
    std::map<std::uint64_t, Mono> last;
    for (const Event& e : r.of<LowHp>()) {
      const std::uint64_t h = e.subject->handle.raw;
      if (last.count(h) != 0) {
        bool rearmed = false;
        for (const auto& s : snaps) {
          if (s.mono_ms <= last[h] || s.mono_ms >= e.t_mono_ms) continue;
          for (const auto& c : s.chars) {
            if (c.handle.raw == h && static_cast<double>(c.hp.cur) / c.hp.max > 0.35) rearmed = true;
          }
        }
        CHECK(rearmed);
      }
      last[h] = e.t_mono_ms;
    }
  }
}

}  // namespace
}  // namespace en::augur
