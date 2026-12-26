// The slice's lifecycle, ladder and Dormant (ARCH §6.8, §9), driven as the shell drives it: C2's messages, then C1's
// snapshots, at 4 Hz.
#include <doctest.h>

#include <algorithm>
#include <string>

#include "en/core/core.hpp"
#include "snapshots.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

bool has_phase_change(const Outputs& o, Phase from, Phase to) {
  return std::any_of(o.changes.begin(), o.changes.end(), [&](const Change& c) {
    return c.what == Change::What::Phase && c.from == static_cast<std::uint8_t>(from) &&
           c.to == static_cast<std::uint8_t>(to);
  });
}

bool tracks_none(const Outputs& o) {
  return std::any_of(o.game.begin(), o.game.end(), [](const proto::GameCommand& c) {
    const auto* t = std::get_if<proto::GameCommand::SetTracked>(&c.payload);
    return t != nullptr && t->handles.empty();
  });
}

// From boot to the title, then into a world: the usual start.
struct Session {
  Core core;
  Mono t = 0;

  Outputs snap(const proto::WorldSnapshot& s) {
    t = s.mono_ms;
    return core.step(in(s), t);
  }
  Outputs life(const proto::Lifecycle& l) { return core.step(in(l), t); }
  void to_title() {
    life(data_ready());
    for (int i = 0; i < 8; ++i) snap(title(t + 250));
  }
  // Enters the world: the PlaythroughReady first (C2 before C1), then snapshots until the play time has risen.
  Outputs to_world(const char* name = "Vessel") {
    life(playthrough_ready(3, name));
    snap(world(t + 250));
    return snap(world(t + 250));
  }
};

}  // namespace

TEST_CASE("boot: Gate, then DataReady makes Ready and L2; a quiet title opens the gate after 5 s but stays Dormant") {
  Core core;
  CHECK(core.state().phase == Phase::Gate);
  CHECK(core.state().level == Level::Starting);
  auto o = core.step(in(data_ready()), 100);
  CHECK(o.state.phase == Phase::Ready);
  CHECK(o.state.level == Level::L2);
  CHECK(core.caps().groups == proto::FlagSetTraits<proto::GroupSet>::all);
  CHECK_FALSE(o.ai_allowed);

  o = core.step(in(title(250)), 250);
  CHECK(o.state.phase == Phase::Title);
  CHECK(has_phase_change(o, Phase::Ready, Phase::Title));
  for (Mono t = 500; t < 5250; t += 250) o = core.step(in(title(t)), t);
  CHECK_FALSE(o.state.gate_open);
  o = core.step(in(title(5250)), 5250);
  CHECK(o.state.gate_open);
  CHECK(o.ai_allowed);     // the title clause: the wizard's and the self-test's calls
  CHECK(o.state.dormant);  // but no speech at the title (§6.8)
  CHECK_FALSE(o.state.badge);
}

TEST_CASE("Title → Playthrough → InWorld: needs the identity, phase B, a slot 0–9 and the play time rising") {
  Session s;
  s.to_title();
  // No PlaythroughReady yet: the world alone is not enough.
  auto o = s.snap(world(s.t + 250));
  o = s.snap(world(s.t + 250));
  CHECK(o.state.phase == Phase::Title);

  s.life(playthrough_ready(3, "Vessel"));
  // Phase B not yet passed.
  auto w = world(s.t + 250, 700000);
  w.health = healthy(false);
  o = s.snap(w);
  CHECK(o.state.phase == Phase::Title);
  // The play time not rising (the same on two snapshots).
  o = s.snap(world(s.t + 250, 700000));
  CHECK(o.state.phase == Phase::Title);
  // A slot the identity does not name.
  w = world(s.t + 250);
  w.player->save_slot = 4;
  o = s.snap(w);
  CHECK(o.state.phase == Phase::Title);
  // All present (the play time rose since the last snapshot): the playthrough starts, and with no store the world
  // follows on the same step.
  o = s.snap(world(s.t + 250));
  CHECK(o.state.phase == Phase::InWorld);
  CHECK(has_phase_change(o, Phase::Title, Phase::Playthrough));
  CHECK(has_phase_change(o, Phase::Playthrough, Phase::InWorld));
  CHECK(o.state.playthroughs == 1);
  REQUIRE(s.core.playthrough().has_value());
  CHECK(s.core.playthrough()->slot == 3);
  CHECK(s.core.playthrough()->name == std::string_view("Vessel"));
}

TEST_CASE("a slot outside 0–9 or an empty name never starts a playthrough") {
  Session s;
  s.to_title();
  s.life(playthrough_ready(12, "Vessel"));
  auto w = world(s.t + 250);
  w.player->save_slot = 12;
  s.snap(w);
  w = world(s.t + 250);
  w.player->save_slot = 12;
  CHECK(s.snap(w).state.phase == Phase::Title);

  Session e;
  e.to_title();
  e.life(playthrough_ready(3, ""));
  e.snap(world(e.t + 250));
  CHECK(e.snap(world(e.t + 250)).state.phase == Phase::Title);
}

TEST_CASE("another character named in a world under way: a playthrough of its own, never the first one's (Quarry's read)") {
  Session s;
  s.to_title();
  CHECK(s.to_world("Vessel").state.phase == Phase::InWorld);
  // The same one told again, as at each world's start: nothing changes, now or at a later load.
  s.life(playthrough_ready(3, "Vessel"));
  CHECK(s.snap(world(s.t + 250)).state.phase == Phase::InWorld);
  CHECK(s.core.state().playthroughs == 1);
  // The sheet lagged behind the body: the reader names whom it holds now.
  s.life(playthrough_ready(3, "Wanderer"));
  auto o = s.snap(world(s.t + 250));
  CHECK(o.state.phase == Phase::Loading);
  for (int i = 0; i < 3; ++i) o = s.snap(world(s.t + 250));
  CHECK(o.state.phase == Phase::InWorld);
  CHECK(o.state.playthroughs == 2);
  REQUIRE(s.core.playthrough().has_value());
  CHECK(s.core.playthrough()->name == std::string_view("Wanderer"));
}

TEST_CASE("a screen that can't be read, or has no word yet, ends no world while the body stays; a loading screen does") {
  Session s;
  s.to_title();
  CHECK(s.to_world().state.phase == Phase::InWorld);
  for (int i = 0; i < 8; ++i) {
    auto w = world(s.t + 250);
    w.life.screen = proto::Screen::Unknown;
    CHECK(s.snap(w).state.phase == Phase::InWorld);
  }
  CHECK(s.snap(world(s.t + 250)).state.phase == Phase::InWorld);
  CHECK(s.core.state().playthroughs == 1);
  auto w = world(s.t + 250);
  w.life.screen = proto::Screen::Unknown;
  w.life.load_counter = w.life.load_counter.value_or(0) + 1;
  CHECK(s.snap(w).state.phase == Phase::Loading);
  for (int i = 0; i < 3; ++i) s.snap(world(s.t + 250));
  CHECK(s.core.state().phase == Phase::InWorld);
  w = world(s.t + 250);
  w.life.screen = proto::Screen::Loading;
  CHECK(s.snap(w).state.phase == Phase::Loading);
}

TEST_CASE("a world shown for half a minute and not read: the state says that it still waits, until it is read") {
  // The screen shows the world, and no player's body can be read in it.
  Session s;
  s.to_title();
  const auto bare = [](Mono t) {
    auto w = world(t);
    w.life.main_player = false;
    w.player.reset();
    return w;
  };
  const Mono from = s.t + 250;
  while (s.t + 250 < from + kWaitsLongMs) CHECK_FALSE(s.snap(bare(s.t + 250)).state.waits_long);
  CHECK(s.snap(bare(s.t + 250)).state.waits_long);
  // A loading screen is no world, however long.
  CHECK_FALSE(s.snap(loading(s.t + 250)).state.waits_long);
  for (int i = 0; i < 200; ++i) CHECK_FALSE(s.snap(loading(s.t + 250)).state.waits_long);
  CHECK_FALSE(s.to_world().state.waits_long);
  for (int i = 0; i < 200; ++i) CHECK_FALSE(s.snap(world(s.t + 250)).state.waits_long);
  // In the world, a group that a conversation needs is still untested: the same.
  Outputs o;
  for (int i = 0; i < 125; ++i) {
    auto w = world(s.t + 250);
    w.health.groups[static_cast<std::size_t>(proto::Group::Place)].state = proto::GroupState::Untested;
    o = s.snap(w);
  }
  CHECK(o.state.waits_long);
  CHECK_FALSE(s.snap(world(s.t + 250)).state.waits_long);
}

TEST_CASE("a world read well and a gate that never opens for readings lost: still waiting; others and co-op are not") {
  Session s;
  s.to_title();
  CHECK_FALSE(s.to_world().state.waits_long);
  // Every fourth reading comes after more than a second of lost ones: it carries the gap, too long a time went unseen,
  // and the gate's five seconds begin again.
  Outputs o;
  const Mono from = s.t - 250;  // the world's first reading, of the two that to_world() makes
  for (int i = 0; s.t < from + kWaitsLongMs + 1000; ++i) {
    auto w = world(s.t + (i % 4 == 0 ? 1250 : 250));
    w.gap = i % 4 == 0;
    o = s.snap(w);
    CHECK_FALSE(o.state.gate_open);
    if (s.t < from + kWaitsLongMs) CHECK_FALSE(o.state.waits_long);
  }
  CHECK(o.state.waits_long);
  // The gate opens: the wait is over.
  for (int i = 0; i < 24; ++i) o = s.snap(world(s.t + 250));
  CHECK(o.state.gate_open);
  CHECK_FALSE(o.state.waits_long);
  // With others in the world it is shut for a reason of its own, however long.
  for (int i = 0; i < 200; ++i) {
    auto w = world(s.t + 250);
    w.session.player_set_len = 2;
    o = s.snap(w);
    CHECK_FALSE(o.state.waits_long);
  }
  CHECK(o.state.badge);
}

TEST_CASE("in the world, no reading for 5 s: no model is called until they come again and have held; no badge") {
  Session s;
  s.to_title();
  Outputs o = s.to_world();
  for (int i = 0; i < 24; ++i) o = s.snap(world(s.t + 250));
  REQUIRE(o.ai_allowed);
  const Mono last = s.t;
  std::size_t told = 0;
  for (Mono t = last + 100; t <= last + 20000; t += 100) {
    o = s.core.step(CoreInput{CoreInput::Tick{}}, t);
    CHECK(o.state.gate_open == (t < last + kGateSilenceMs));
    CHECK(o.ai_allowed == o.state.gate_open);
    CHECK(o.state.dormant != o.state.gate_open);
    CHECK_FALSE(o.state.badge);  // nobody is said to be there
    for (const Change& c : o.changes) {
      CHECK(c.what == Change::What::GateClosed);
      CHECK(c.from == static_cast<std::uint8_t>(Unclean::Gap));
      ++told;
    }
  }
  CHECK(told == 1);
  s.t = last + 20000;
  for (int i = 0; i < 20; ++i) CHECK_FALSE(s.snap(world(s.t + 250)).ai_allowed);
  CHECK(s.snap(world(s.t + 250)).ai_allowed);

  // A replay holds no tick: the same silence is told with the reading that ends it, once, and the hold goes again.
  o = s.snap(world(s.t + 7000));
  CHECK_FALSE(o.ai_allowed);
  REQUIRE(o.changes.size() == 1);
  CHECK(o.changes[0].what == Change::What::GateClosed);
  CHECK(o.changes[0].from == static_cast<std::uint8_t>(Unclean::Gap));
}

TEST_CASE("in the world: Dormant until the gate has held 5 s; then speech; co-op closes it at once with the badge") {
  Session s;
  s.to_title();
  auto o = s.to_world();
  REQUIRE(o.state.phase == Phase::InWorld);
  CHECK(o.state.dormant);
  for (int i = 0; i < 24; ++i) o = s.snap(world(s.t + 250));
  CHECK(o.state.gate_open);
  CHECK_FALSE(o.state.dormant);
  CHECK(o.ai_allowed);

  auto coop = world(s.t + 250);
  coop.session.player_set_len = 2;
  o = s.snap(coop);
  CHECK_FALSE(o.state.gate_open);
  CHECK(o.state.dormant);
  CHECK_FALSE(o.ai_allowed);
  CHECK(o.state.badge);
  CHECK(tracks_none(o));
  CHECK(std::count_if(o.game.begin(), o.game.end(), [](const auto&) { return true; }) == 1);
  CHECK(std::any_of(o.changes.begin(), o.changes.end(), [](const Change& c) {
    return c.what == Change::What::GateClosed && c.from == static_cast<std::uint8_t>(Unclean::NotSolo);
  }));

  // Alone again: the badge stays until the 5 s window completes.
  for (int i = 0; i < 20; ++i) {
    o = s.snap(world(s.t + 250));
    CHECK(o.state.badge);
  }
  o = s.snap(world(s.t + 250));
  CHECK(o.state.gate_open);
  CHECK_FALSE(o.state.badge);
  CHECK_FALSE(o.state.dormant);
}

TEST_CASE("a loading screen: Loading at once (SetTracked{}), back in the same world once the counter holds") {
  Session s;
  s.to_title();
  s.to_world();
  for (int i = 0; i < 24; ++i) s.snap(world(s.t + 250));
  REQUIRE(s.core.state().gate_open);

  auto o = s.snap(loading(s.t + 250, 8));
  CHECK(o.state.phase == Phase::Loading);
  CHECK(tracks_none(o));
  CHECK(o.game.size() == 1);  // one SetTracked{} for the world left and the gate closed together
  CHECK(o.state.dormant);
  CHECK_FALSE(o.state.badge);  // a loading screen raises no multiplayer badge
  // The new world: the counter must hold over two snapshots, and the same character returns.
  s.life(playthrough_ready(3, "Vessel"));
  o = s.snap(world(s.t + 250, 0, 8));
  CHECK(o.state.phase == Phase::Loading);
  o = s.snap(world(s.t + 250, 0, 8));
  CHECK(o.state.phase == Phase::InWorld);
  CHECK(o.state.playthroughs == 1);
  CHECK_FALSE(o.state.badge);
  CHECK(o.state.dormant);  // the gate's hold again after the loading screen
}

TEST_CASE("InWorld → Loading on each of its signs: no main player, the counter moved, the screen not InGame") {
  for (int sign = 0; sign < 3; ++sign) {
    Session s;
    s.to_title();
    s.to_world();
    auto w = world(s.t + 250);
    if (sign == 0) w.life.main_player = false;
    if (sign == 1) w.life.load_counter = 99;
    if (sign == 2) w.life.screen = proto::Screen::Loading;
    CHECK(s.snap(w).state.phase == Phase::Loading);
  }
}

TEST_CASE("Loading → Playthrough: another character comes back from the loading screen") {
  Session s;
  s.to_title();
  s.to_world("Vessel");
  s.snap(loading(s.t + 250, 9));
  s.life(playthrough_ready(3, "Wanderer"));
  s.snap(world(s.t + 250, 0, 9));
  auto o = s.snap(world(s.t + 250, 0, 9));
  CHECK(has_phase_change(o, Phase::Loading, Phase::Playthrough));
  CHECK(o.state.phase == Phase::InWorld);
  CHECK(o.state.playthroughs == 2);
  CHECK(s.core.playthrough()->name == std::string_view("Wanderer"));
}

TEST_CASE("Loading with no new identity: the same slot and class return to the world; another waits for one") {
  Session s;
  s.to_title();
  s.to_world();
  s.snap(loading(s.t + 250, 9));
  s.snap(world(s.t + 250, 0, 9));
  CHECK(s.snap(world(s.t + 250, 0, 9)).state.phase == Phase::InWorld);

  Session d;
  d.to_title();
  d.to_world();
  d.snap(loading(d.t + 250, 9));
  auto w = world(d.t + 250, 0, 9);
  w.player->archetype = 9;
  d.snap(w);
  w.mono_ms = d.t + 250;
  CHECK(d.snap(w).state.phase == Phase::Loading);
}

TEST_CASE("back to the title: the playthrough ends, and the next is a new one") {
  Session s;
  s.to_title();
  s.to_world();
  auto o = s.snap(title(s.t + 250));
  CHECK(o.state.phase == Phase::Title);
  CHECK(tracks_none(o));
  CHECK_FALSE(s.core.playthrough().has_value());
  // The same character again counts as a new playthrough: the store would open its database again.
  o = s.to_world();
  CHECK(o.state.phase == Phase::InWorld);
  CHECK(o.state.playthroughs == 2);

  // And from a loading screen too.
  s.snap(loading(s.t + 250));
  CHECK(s.snap(title(s.t + 250)).state.phase == Phase::Title);
}

TEST_CASE("very late load: Ready with the main player present goes to the world; during a loading screen to Loading") {
  Session s;
  s.life(data_ready());
  s.life(playthrough_ready());
  s.snap(world(250));
  auto o = s.snap(world(500));
  CHECK(has_phase_change(o, Phase::Ready, Phase::Playthrough));
  CHECK(o.state.phase == Phase::InWorld);

  Session l;
  l.life(data_ready());
  CHECK(l.snap(loading(250)).state.phase == Phase::Loading);
  l.life(playthrough_ready());
  l.snap(world(500, 0, 8));
  CHECK(l.snap(world(750, 0, 8)).state.phase == Phase::InWorld);
}

TEST_CASE("T1's banners: L1, the banner kept, the gate's effects off; the texts") {
  Core core;
  auto o = core.step(CoreInput{BootBanner{BannerReason::DiscoveryFailed, "a required item was not found"}}, 10);
  CHECK(o.state.phase == Phase::Banner);
  CHECK(o.state.level == Level::L1);
  CHECK(o.state.banner == BannerReason::DiscoveryFailed);
  CHECK(core.banner_detail() == "a required item was not found");
  // Nothing more happens: snapshots (should any arrive) change neither the phase nor the level.
  for (Mono t = 250; t <= 8000; t += 250) o = core.step(in(world(t)), t);
  CHECK(o.state.phase == Phase::Banner);
  CHECK(o.state.level == Level::L1);
  CHECK_FALSE(o.ai_allowed);

  CHECK(banner_text(BannerReason::UnknownBuild, "2.0.0.1", "") ==
        "EldenNet inactive: game build 2.0.0.1 not supported yet");
  // A build in the table that EldenNet cannot read: what failed, in plain words, no code (O114).
  CHECK(banner_text(BannerReason::DiscoveryFailed, "2.0.0.1", "gal_files") ==
        "EldenNet inactive: its files for game build 2.0.0.1 are incomplete. Reinstall EldenNet, or look for an update.");
  for (const char* files : {"files", "builds_file", "no_builds_file"}) {
    CHECK(banner_text(BannerReason::DiscoveryFailed, "2.0.0.1", files) ==
          banner_text(BannerReason::DiscoveryFailed, "2.0.0.1", "gal_files"));
  }
  CHECK(banner_text(BannerReason::UnknownBuild, "unknown", "image") ==
        "EldenNet inactive: this game build not supported yet");
  CHECK(banner_text(BannerReason::DiscoveryFailed, "2.0.0.1", "layout") ==
        "EldenNet inactive: it cannot read game build 2.0.0.1 yet. Look for an update of EldenNet.");
  CHECK(banner_text(BannerReason::DiscoveryFailed, "2.0.0.1", "a required item was not found") ==
        "EldenNet inactive: it cannot read game build 2.0.0.1 yet. Look for an update of EldenNet.");
  CHECK(banner_text(BannerReason::RegisterFaulted, "2.0.0.1", "") ==
        "EldenNet inactive: it cannot read game build 2.0.0.1 yet. Look for an update of EldenNet.");
  CHECK(banner_text(BannerReason::SessionFailed, "2.0.0.1", "") ==
        "EldenNet inactive: it could not confirm this is an offline solo session (game build 2.0.0.1).");
  CHECK(banner_text(BannerReason::AntiCheat, "", "").rfind("EldenNet inactive: Easy Anti-Cheat is running.", 0) == 0);
  CHECK(banner_text(BannerReason::TaskTripped, "", "") ==
        "EldenNet stopped reading the game after an error. Your game is not affected.");
  CHECK(banner_text(BannerReason::NotStarted, "", "") == "EldenNet inactive: the game did not finish starting");
  CHECK(banner_text(BannerReason::SpikeRun, "2.0.0.1", "s0e") == "EldenNet test run: it makes no call into the game");
  CHECK(std::string(to_string(BannerReason::SpikeRun)) == "spike_run");
  CHECK(banner_text(BannerReason::CoreFault, "2.0.0.1", "") ==
        "EldenNet stopped after an internal error. Your game is not affected.");
  CHECK(std::string(to_string(BannerReason::CoreFault)) == "core_fault");
}

TEST_CASE("a fault outside every part leaves the step, and is told by its class alone (ARCH R8)") {
  Core core;
  CHECK_THROWS_AS((void)core.step(CoreInput{CoreInput::Break{}}, 10), std::logic_error);
  const auto word_of = [](auto&& f) {
    try {
      f();
    } catch (...) {
      return fault_word();
    }
    return std::string("none");
  };
  using nlohmann::json;
  CHECK(word_of([] { (void)json("words that were typed").get<int>(); }) == "json.302");
  CHECK(word_of([] { (void)std::stoi("words that were typed"); }) == "invalid_argument");
  CHECK(word_of([] { (void)std::vector<int>{}.at(1); }) == "out_of_range");
  CHECK(word_of([] { (void)std::optional<int>{}.value(); }) == "bad_optional");
  CHECK(word_of([] { throw std::runtime_error("words that were typed"); }) == "runtime_error");
  CHECK(word_of([] { throw 7; }) == "unknown");
}

TEST_CASE("the core the shell puts in a stopped one's place: the banner, no input held, no call allowed") {
  Core core;
  const auto o = core.step(CoreInput{BootBanner{BannerReason::CoreFault, ""}}, 10);
  CHECK(o.state.phase == Phase::Banner);
  CHECK(o.state.level == Level::L1);
  CHECK(o.state.banner == BannerReason::CoreFault);
  CHECK_FALSE(o.ai_allowed);
  CHECK_FALSE(o.state.gate_open);
  CHECK(o.ui.chat.view == proto::BoxView::Closed);
  CHECK_FALSE(o.ui.page.has_value());
}

TEST_CASE("a spike run's banner (S0-E, S4): L1 at once, as any of T1's banners") {
  Core core;
  auto o = core.step(CoreInput{BootBanner{BannerReason::SpikeRun, "s4"}}, 10);
  CHECK(o.state.phase == Phase::Banner);
  CHECK(o.state.level == Level::L1);
  CHECK(o.state.banner == BannerReason::SpikeRun);
  CHECK(core.banner_detail() == "s4");
  CHECK_FALSE(o.ai_allowed);
}

TEST_CASE("a structural trip is L1 for the session; an optional one changes neither level nor gate") {
  Session s;
  s.to_title();
  s.to_world();
  for (int i = 0; i < 24; ++i) s.snap(world(s.t + 250));
  REQUIRE(s.core.state().gate_open);

  auto o = s.life(tripped(proto::Group::Camera));
  CHECK(o.state.level == Level::L2);
  CHECK(o.ai_allowed);
  CHECK_FALSE(o.state.banner.has_value());

  o = s.life(tripped(proto::Group::World));
  CHECK(o.state.level == Level::L1);
  CHECK(o.state.banner == BannerReason::TaskTripped);
  CHECK_FALSE(o.ai_allowed);
  // The gate may still read clean, but L1 keeps every network call off.
  o = s.snap(world(s.t + 250));
  CHECK(o.state.gate_open);
  CHECK_FALSE(o.ai_allowed);
}

TEST_CASE("the session group tripping closes the gate for good, with its banner") {
  Session s;
  s.to_title();
  s.to_world();
  for (int i = 0; i < 24; ++i) s.snap(world(s.t + 250));
  auto o = s.life(tripped(proto::Group::Session));
  CHECK_FALSE(o.state.gate_open);
  CHECK(o.state.banner == BannerReason::SessionFailed);
  CHECK(tracks_none(o));
  for (int i = 0; i < 40; ++i) o = s.snap(world(s.t + 250));
  CHECK_FALSE(o.state.gate_open);
  CHECK(o.state.gate_why == Unclean::SessionFailed);
}

TEST_CASE("C2 lost: DataReady and a trip are rebuilt from the snapshots' health") {
  Core core;
  auto o = core.step(in(title(250)), 250);
  CHECK(o.state.phase == Phase::Title);  // Gate → Ready → Title on one snapshot
  CHECK(o.state.level == Level::L2);
  CHECK(has_phase_change(o, Phase::Gate, Phase::Ready));

  auto t = title(500);
  t.health.of(proto::Group::Player).state = proto::GroupState::Tripped;
  o = core.step(in(t), 500);
  CHECK(o.state.level == Level::L1);
  CHECK(o.state.banner == BannerReason::TaskTripped);

  // Before phase A has passed nothing is rebuilt.
  Core early;
  auto u = title(250);
  u.health.of(proto::Group::World).state = proto::GroupState::Untested;
  CHECK(early.step(in(u), 250).state.phase == Phase::Gate);
}

TEST_CASE("a later anti-cheat hit: banner, L1, the gate closed") {
  Session s;
  s.to_title();
  s.to_world();
  for (int i = 0; i < 24; ++i) s.snap(world(s.t + 250));
  auto w = world(s.t + 250);
  w.session.anticheat = true;
  auto o = s.snap(w);
  CHECK(o.state.banner == BannerReason::AntiCheat);
  CHECK(o.state.level == Level::L1);
  CHECK_FALSE(o.state.gate_open);
  CHECK_FALSE(o.state.badge);  // the banner says it; no badge besides
}

TEST_CASE("a co-op mod: the gate never opens, with no banner or badge, and danger is still claimed (O230)") {
  Session s;
  s.to_title();
  s.to_world();
  std::uint32_t hp = 900;
  const auto beside_mod = [&] {
    auto w = world(s.t + 250);
    w.session.ersc_loaded = true;
    w.player->hp.cur = hp;
    w.player->hp.max = 900;
    return s.snap(w);
  };
  Outputs o;
  for (int i = 0; i < 40; ++i) o = beside_mod();
  CHECK_FALSE(o.state.gate_open);
  CHECK(o.state.gate_why == Unclean::CoopMod);
  CHECK(o.state.dormant);
  CHECK_FALSE(o.ai_allowed);
  CHECK_FALSE(o.state.banner.has_value());
  CHECK_FALSE(o.state.badge);  // it says "multiplayer", and the player is alone
  CHECK_FALSE(s.core.conversation().danger());
  hp -= 200;  // struck: GraceUI's menu must close, whatever EldenNet itself may do
  beside_mod();
  CHECK(s.core.conversation().danger());
}

TEST_CASE("a null snapshot and a tick change nothing") {
  Session s;
  s.to_title();
  const State before = s.core.state();
  auto o = s.core.step(CoreInput{std::unique_ptr<proto::WorldSnapshot>{}}, 99999);
  CHECK(o.state == before);
  o = s.core.step(CoreInput{CoreInput::Tick{}}, s.t + 100);  // much later it is a silence (above)
  CHECK(o.state == before);
  CHECK(o.changes.empty());
}

TEST_CASE("names") {
  CHECK(std::string(to_string(Phase::InWorld)) == "in_world");
  CHECK(std::string(to_string(Level::L2)) == "L2");
  CHECK(std::string(to_string(BannerReason::SessionFailed)) == "session_failed");
  CHECK(std::string(to_string(Change::What::GateClosed)) == "gate_closed");
}
