// The gate's predicate and hysteresis (ARCH §5.1).
#include <doctest.h>

#include "en/core/gate.hpp"
#include "snapshots.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

TEST_CASE("judge: a solo world of one's own and a quiet title are clean; each clause fails on its own") {
  CHECK(judge(world(0), false) == Verdict{true, Unclean::None});
  CHECK(judge(title(0), false) == Verdict{true, Unclean::None});

  auto s = world(0);
  s.gap = true;
  CHECK(judge(s, false).why == Unclean::Gap);
  CHECK(judge(world(0), true).why == Unclean::SessionFailed);
  // A set of players that does not hold the player (the reader counts it as none, O230): not clean, and nothing that
  // says that others are here.
  s = world(0);
  s.session.player_set_len = 0;
  CHECK(judge(s, false) == Verdict{false, Unclean::Unread});
  s = world(0);
  s.health.of(proto::Group::Session).state = proto::GroupState::Untested;
  CHECK(judge(s, false) == Verdict{false, Unclean::Unread});
  s.health.of(proto::Group::Session).state = proto::GroupState::Tripped;
  CHECK(judge(s, false) == Verdict{false, Unclean::SessionFailed});
  // The title, untested (the owner's first start, 2026-12-24): what tests the group is made when a save is loaded, so a
  // table without the lobby's state lets the title pass by its screen, and nothing else; one with it does not.
  proto::WorldSnapshot t = title(0);
  t.health.of(proto::Group::Session).state = proto::GroupState::Untested;
  t.session.carries_lobby = false;
  t.session.lobby = proto::LobbyState::Unknown;
  CHECK(judge(t, false) == Verdict{true, Unclean::None});
  CHECK(judge(t, true).why == Unclean::SessionFailed);
  t.life.screen = proto::Screen::Loading;
  CHECK(judge(t, false).why == Unclean::Loading);
  t.life.screen = proto::Screen::Title;
  t.session.ersc_loaded = true;
  CHECK(judge(t, false).why == Unclean::CoopMod);
  t.session.ersc_loaded = false;
  t.health.of(proto::Group::Session).state = proto::GroupState::Tripped;
  CHECK(judge(t, false).why == Unclean::SessionFailed);
  t.health.of(proto::Group::Session).state = proto::GroupState::Untested;
  t.session.carries_lobby = true;
  t.session.lobby = proto::LobbyState::None;
  CHECK(judge(t, false).why == Unclean::Unread);
  s = world(0);
  s.session.anticheat = true;
  CHECK(judge(s, false).why == Unclean::AntiCheat);

  s = world(0);
  s.session.ersc_loaded = true;  // a co-op mod, though the player is alone (O230)
  CHECK(judge(s, false).why == Unclean::CoopMod);
  s = title(0);
  s.session.ersc_loaded = true;
  CHECK(judge(s, false).why == Unclean::CoopMod);

  // Each part of solo_world, alone.
  s = world(0);
  s.session.role = proto::MultiplayRole::Cooperator;
  CHECK(judge(s, false).why == Unclean::NotSolo);
  s = world(0);
  s.session.is_my_world = false;
  CHECK(judge(s, false).why == Unclean::NotSolo);
  s = world(0);
  s.session.lobby = proto::LobbyState::Hosting;
  CHECK(judge(s, false).why == Unclean::NotSolo);
  s = world(0);
  s.session.player_set_len = 2;
  CHECK(judge(s, false).why == Unclean::NotSolo);
  s = world(0);
  s.session.player_set_len = 0;
  CHECK(judge(s, false) == Verdict{false, Unclean::Unread});

  // Values not read are never clean.
  s = world(0);
  s.session.role = proto::MultiplayRole::Unknown;
  CHECK(judge(s, false).why == Unclean::NotSolo);
  s = world(0);
  s.session.lobby = proto::LobbyState::Unknown;
  CHECK(judge(s, false).why == Unclean::NotSolo);
  s = title(0);
  s.session.lobby = proto::LobbyState::Unknown;
  CHECK(judge(s, false).why == Unclean::Lobby);
  s = title(0);
  s.session.lobby = proto::LobbyState::Joined;
  CHECK(judge(s, false).why == Unclean::Lobby);
  s = title(0);
  s.life.screen = proto::Screen::Unknown;
  CHECK(judge(s, false).why == Unclean::Loading);
  CHECK(judge(loading(0), false).why == Unclean::Loading);

  // At the title no role is read, and none is asked for.
  s = title(0);
  s.session.role = proto::MultiplayRole::Unknown;
  s.session.is_my_world = false;
  CHECK(judge(s, false).clean);
  // The world's clause, not the title's, once the main player is there, whatever the screen says.
  s = world(0);
  s.life.screen = proto::Screen::Title;
  s.session.player_set_len = 2;
  CHECK(judge(s, false).why == Unclean::NotSolo);
}

TEST_CASE("judge: what the game's table does not carry is not asked for, and what it carries must read as solo (O230)") {
  // None of the three carried, as the first table has it: the module checks and the player set decide.
  auto s = world(0);
  s.session.role = proto::MultiplayRole::Unknown;
  s.session.is_my_world = false;
  s.session.lobby = proto::LobbyState::Unknown;
  CHECK(judge(s, false).why == Unclean::NotSolo);  // carried and not read: never clean
  s.session.carries_role = s.session.carries_my_world = s.session.carries_lobby = false;
  CHECK(judge(s, false).clean);
  for (const std::uint8_t n : {std::uint8_t{0}, std::uint8_t{2}, std::uint8_t{4}}) {
    auto t = s;
    t.session.player_set_len = n;
    CHECK(judge(t, false) == Verdict{false, n == 0 ? Unclean::Unread : Unclean::NotSolo});
  }
  auto t = s;
  t.session.anticheat = true;
  CHECK(judge(t, false).why == Unclean::AntiCheat);
  t = s;
  t.session.ersc_loaded = true;
  CHECK(judge(t, false).why == Unclean::CoopMod);
  CHECK(judge(s, true).why == Unclean::SessionFailed);

  // Each one carried again, alone: asked for again.
  t = s;
  t.session.carries_role = true;
  CHECK(judge(t, false).why == Unclean::NotSolo);
  t = s;
  t.session.carries_my_world = true;
  CHECK(judge(t, false).why == Unclean::NotSolo);
  t = s;
  t.session.carries_lobby = true;
  CHECK(judge(t, false).why == Unclean::NotSolo);

  // At the title only the lobby could be asked for.
  s = title(0);
  s.session.lobby = proto::LobbyState::Unknown;
  CHECK(judge(s, false).why == Unclean::Lobby);
  s.session.carries_lobby = false;
  CHECK(judge(s, false).clean);
}

TEST_CASE("the gate opens after 5,000 ms of clean snapshots, not before, and closes on the first unclean one") {
  Gate g;
  CHECK_FALSE(g.open());
  for (Mono t = 0; t < 5000; t += 250) {
    CHECK_FALSE(g.step(world(t)));
    CHECK_FALSE(g.open());
  }
  CHECK(g.step(world(5000)));  // held for exactly 5,000 ms
  CHECK(g.open());
  CHECK_FALSE(g.step(world(5250)));

  auto coop = world(5500);
  coop.session.player_set_len = 2;
  CHECK(g.step(coop));  // at once, on the same snapshot (C4)
  CHECK_FALSE(g.open());
  CHECK(g.why() == Unclean::NotSolo);
  CHECK_FALSE(g.clean_since().has_value());

  // Alone again: the badge's wait, 5 s from the first clean snapshot.
  for (Mono t = 5750; t < 10750; t += 250) CHECK_FALSE(g.step(world(t)));
  CHECK(g.clean_since() == Mono{5750});
  CHECK(g.step(world(10750)));
}

TEST_CASE("a gap between snapshots longer than 1,000 ms starts the hold again") {
  Gate g;
  for (Mono t = 0; t <= 4000; t += 250) g.step(world(t));
  CHECK_FALSE(g.open());
  // 1,000 ms exactly is no gap.
  g.step(world(5000));
  CHECK(g.open());

  Gate h;
  for (Mono t = 0; t <= 3000; t += 250) h.step(world(t));
  h.step(world(4001));  // 1,001 ms after the last: the hold starts here
  CHECK(h.clean_since() == Mono{4001});
  for (Mono t = 4250; t < 9001; t += 250) h.step(world(t));
  CHECK_FALSE(h.open());
  h.step(world(9001));
  CHECK(h.open());

  // A clock that goes back starts the hold again too.
  Gate k;
  for (Mono t = 10000; t <= 13000; t += 250) k.step(world(t));
  k.step(world(9000));
  CHECK(k.clean_since() == Mono{9000});
}

TEST_CASE("a lost reading closes the gate only once more than 1,000 ms went unseen (WHY§1840)") {
  const auto lost_before = [](Mono t) {
    auto s = world(t);
    s.gap = true;
    return s;
  };
  Gate g;
  for (Mono t = 0; t <= 5000; t += 250) g.step(world(t));
  REQUIRE(g.open());
  SUBCASE("within it the next reading is judged on what it says") {
    CHECK_FALSE(g.step(lost_before(5500)));
    CHECK_FALSE(g.step(lost_before(6500)));  // 1,000 ms exactly
    CHECK(g.open());
    CHECK(g.why() == Unclean::None);
    CHECK(g.clean_since() == Mono{0});
    auto s = lost_before(7000);  // company came in the moment that was not seen: closed at once, for that
    s.session.player_set_len = 2;
    CHECK(g.step(s));
    CHECK(g.why() == Unclean::NotSolo);
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("past it the gate closes, and the hold starts again") {
    CHECK(g.step(lost_before(6001)));
    CHECK(g.why() == Unclean::Gap);
    g.step(world(6250));
    CHECK(g.clean_since() == Mono{6250});
  }
  SUBCASE("the hold before an opening takes it the same way") {
    Gate h;
    for (Mono t = 0; t <= 2000; t += 250) h.step(world(t));
    h.step(lost_before(2500));
    CHECK(h.clean_since() == Mono{0});
    for (Mono t = 2750; t <= 5000; t += 250) h.step(world(t));
    CHECK(h.open());
  }
  SUBCASE("the first reading of all has none before it") {
    Gate h;
    h.step(lost_before(0));
    CHECK(h.why() == Unclean::Gap);
  }
}

TEST_CASE("a closure caused by a gap alone is remembered until the gate opens or another clause fails (S14.1.q)") {
  const auto opened = [] {
    Gate g;
    for (Mono t = 0; t <= 5000; t += 250) g.step(world(t));
    REQUIRE(g.open());
    return g;
  };
  const auto gap = [](Mono t) {
    auto s = world(t);
    s.gap = true;
    return s;
  };
  SUBCASE("a gap closes it; the clean snapshots of the hold keep the memory; the opening clears it") {
    Gate g = opened();
    CHECK_FALSE(g.gap_alone());
    g.step(gap(6250));
    CHECK(g.gap_alone());
    for (Mono t = 6500; t < 11500; t += 250) g.step(world(t));
    CHECK_FALSE(g.open());
    CHECK(g.gap_alone());
    g.step(world(11500));
    CHECK(g.open());
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("a second gap during the hold keeps it") {
    Gate g = opened();
    g.step(gap(6250));
    g.step(world(6500));
    g.step(gap(7750));
    CHECK(g.why() == Unclean::Gap);
    CHECK(g.gap_alone());
  }
  SUBCASE("another clause failing during the hold ends it, and a later gap does not bring it back") {
    Gate g = opened();
    g.step(gap(6250));
    auto s = world(6500);
    s.session.player_set_len = 2;
    g.step(s);
    CHECK(g.why() == Unclean::NotSolo);
    CHECK_FALSE(g.gap_alone());
    g.step(gap(7750));
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("a gap on a snapshot that fails another clause too is not a gap alone") {
    Gate g = opened();
    auto s = gap(6250);
    s.session.anticheat = true;
    g.step(s);
    CHECK(g.why() == Unclean::Gap);  // the first clause that fails names the closing
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("a gap while it was closed for another reason, and a failed session") {
    Gate g;
    g.step(world(0));
    g.step(gap(1250));  // closed from the start: the hold, not the gap, keeps it shut
    CHECK_FALSE(g.gap_alone());
    Gate h = opened();
    h.step(gap(6250));
    REQUIRE(h.gap_alone());
    h.session_failed_now();
    CHECK_FALSE(h.gap_alone());
  }
}

TEST_CASE("readings that stop shut the gate after 5,000 ms, as a gap does; one shut for another reason keeps it") {
  const auto opened = [] {
    Gate g;
    for (Mono t = 0; t <= 5000; t += 250) g.step(world(t));
    REQUIRE(g.open());
    return g;
  };
  SUBCASE("open: shut at 5,000 ms and not before, once, and open again after the whole hold") {
    Gate g = opened();
    CHECK_FALSE(g.silence(4000));  // a tick's time before the last snapshot's
    CHECK_FALSE(g.silence(5000 + kGateSilenceMs - 1));
    CHECK(g.open());
    CHECK(g.silence(5000 + kGateSilenceMs));
    CHECK_FALSE(g.open());
    CHECK(g.why() == Unclean::Gap);
    CHECK(g.gap_alone());  // a conversation holds through it (S14.1.q)
    CHECK_FALSE(g.silence(60000));
    g.step(world(60000));
    CHECK(g.why() == Unclean::None);
    CHECK(g.gap_alone());
    for (Mono t = 60250; t < 65000; t += 250) g.step(world(t));
    CHECK_FALSE(g.open());
    CHECK(g.step(world(65000)));
    CHECK(g.open());
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("what the first reading after it shows counts at once: others came meanwhile") {
    Gate g = opened();
    g.silence(10000);
    auto s = world(10100);
    s.session.player_set_len = 2;
    g.step(s);
    CHECK(g.why() == Unclean::NotSolo);
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("in its hold: the hold starts again, and nothing is a gap alone, for it was never open") {
    Gate g;
    g.step(world(0));
    CHECK_FALSE(g.silence(5000));
    CHECK(g.why() == Unclean::Gap);
    CHECK_FALSE(g.clean_since());
    CHECK_FALSE(g.gap_alone());
  }
  SUBCASE("a loading screen in which no reading comes stays a loading screen, and a start before the first is none") {
    Gate g = opened();
    auto s = world(5250);
    s.life.main_player = false;
    s.life.screen = proto::Screen::Loading;
    CHECK(g.step(s));
    CHECK_FALSE(g.silence(60000));
    CHECK(g.why() == Unclean::Loading);
    CHECK_FALSE(g.gap_alone());
    Gate none;
    CHECK_FALSE(none.silence(60000));
    CHECK(none.why() == Unclean::Loading);
  }
  SUBCASE("a failed session stays that") {
    Gate g = opened();
    g.session_failed_now();
    CHECK_FALSE(g.silence(60000));
    CHECK(g.why() == Unclean::SessionFailed);
  }
}

TEST_CASE("a failed session is failed for the session, even if a later snapshot reads it Ok") {
  Gate g;
  for (Mono t = 0; t <= 5000; t += 250) g.step(world(t));
  REQUIRE(g.open());
  auto s = world(5250);
  s.health.of(proto::Group::Session).state = proto::GroupState::Tripped;
  CHECK(g.step(s));
  CHECK(g.session_failed());
  for (Mono t = 5500; t <= 20000; t += 250) g.step(world(t));
  CHECK_FALSE(g.open());
  CHECK(g.why() == Unclean::SessionFailed);

  Gate h;
  for (Mono t = 0; t <= 5000; t += 250) h.step(world(t));
  CHECK(h.session_failed_now());
  CHECK_FALSE(h.session_failed_now());  // already closed: no change
  h.step(world(5250));
  CHECK_FALSE(h.open());
}

TEST_CASE("the title clause: clean at a quiet title, closed through a loading screen, and the hold again after it") {
  Gate g;
  for (Mono t = 0; t <= 5000; t += 250) g.step(title(t));
  CHECK(g.open());
  CHECK(g.step(loading(5250)));
  CHECK(g.why() == Unclean::Loading);
  for (Mono t = 5500; t < 10500; t += 250) g.step(world(t));
  CHECK_FALSE(g.open());
  g.step(world(10500));
  CHECK(g.open());
}

TEST_CASE("the reasons' names") {
  CHECK(std::string(to_string(Unclean::None)) == "none");
  CHECK(std::string(to_string(Unclean::NotSolo)) == "not_solo");
  CHECK(std::string(to_string(Unclean::CoopMod)) == "coop_mod");
  CHECK(std::string(to_string(Unclean::SessionFailed)) == "session_failed");
}
