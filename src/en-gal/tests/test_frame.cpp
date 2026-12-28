// The frame service's own-thread provider (task.hpp's ReaderLoop; backend.hpp's steady reading; proposal 0005 §9.4 and
// §10; O101 (b)): the reading runs on a thread of our own, at a fixed rate, with no call into the game. Since the game
// may change what is being read, a reading whose structure changed while it was read is dropped; a change of the
// lifecycle is published at its second sighting; and a group's fault counts only when it comes twice running. On
// FakeSys, a process of the tests' own bytes, with the clock the tests set.
#include <doctest.h>

#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/task.hpp"
#include "en/proto/lifecycle.hpp"
#include "fake_world.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;
using en::proto::Group;

namespace {

DiscoveryOptions own_thread_discovery() {
  DiscoveryOptions o;
  o.frame = FrameProvider::OwnThread;
  return o;
}

// A FakeWorld read from "a thread of our own": discovered for it, never registered with the fake game, stepped by the
// test with the clock moved between steps.
struct Reading {
  explicit Reading(bool steady = true, std::uint64_t tick_us = 33'333, const WorldOptions& o = {})
      : w(o),
        d(discovered(w, own_thread_discovery())),
        task(*w.sys, d, io, own_thread_options(), steady ? own_thread_backend() : BackendOptions{}),
        loop(*w.sys, task, tick_us),
        tick(tick_us) {
    REQUIRE(d.ready());
  }
  void steps(int n) {
    for (int i = 0; i < n; ++i) {
      now += tick;
      w.sys->set_now_us(now);
      w.advance_play(static_cast<std::uint32_t>(tick / 1000));
      (void)loop.step();
    }
  }
  // Steps until the task reads (past its first tick and phase A).
  void start() {
    for (int i = 0; i < 12 && task.status().state.load() != TaskState::Running &&
                    task.status().state.load() != TaskState::Inert;
         ++i) {
      steps(1);
    }
    REQUIRE(task.status().state.load() == TaskState::Running);
  }
  // Steps until `n` more readings have been tried (published or dropped).
  void readings(std::uint64_t n) {
    const std::uint64_t until = io.begun + n;
    for (int i = 0; i < 400 && io.begun < until; ++i) steps(1);
    REQUIRE(io.begun == until);
  }

  FakeWorld w;
  Discovery d;
  FakeIo io;
  GalTask task;
  ReaderLoop loop;
  std::uint64_t tick;
  std::uint64_t now = 1'000'000;
};

}  // namespace

TEST_CASE("frame: a reader on a thread of our own reads about ten times a second, and calls nothing of the game") {
  Reading r;
  r.start();
  r.w.world();
  const std::uint64_t before = r.io.published;
  r.steps(90);  // three seconds at about 30 steps a second
  const std::uint64_t made = r.io.published - before;
  CHECK(made >= 27);
  CHECK(made <= 31);
  CHECK(r.loop.steps() >= 90);
  CHECK(r.task.status().state.load() == TaskState::Running);
  CHECK(r.io.last().chars.size() == 6);
  CHECK(r.io.last().life.main_player);
  // Nothing was registered with the game and no getter was called: the reading is all there is.
  CHECK_FALSE(r.w.sys->registration.has_value());
  CHECK(r.w.sys->getter_calls == 0);
  // It is in no group of the game's: the first tick checked none.
  CHECK(r.task.status().group_ok.load());
  CHECK(r.task.status().torn.load() == 0);
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    CHECK(r.task.backend().book().breaker_total(static_cast<Group>(g)) == 0);
  }
}

namespace {

// A game that shows `rate` frames a second, whose camera turns in each at `camera_at` of the frame and whose people move
// at its start, read as the DLL's thread reads it: what was given, and when.
struct Watching {
  struct Given {
    std::uint64_t us;
    float turn;
  };
  Watching() {
    r.start();
    r.w.world();
    r.steps(12);
    en::proto::GameCommand::SetTracked tracked;
    REQUIRE(tracked.handles.try_push_back(en::proto::ChrHandle{r.w.npc_handles[1]}));
    r.io.push_command(en::proto::GameCommand{tracked});
    r.steps(1);
    motion = r.w.mem.get<std::uint64_t>(r.w.mem.get<std::uint64_t>(r.w.npcs[1] + 0x30) + 0x8);
    at = r.now;
  }
  void camera(float a) {
    r.w.mem.put<float>(r.w.view + 0x0, std::cos(a));
    r.w.mem.put<float>(r.w.view + 0x8, std::sin(a));
    r.w.mem.put<float>(r.w.view + 0x20, -std::sin(a));
    r.w.mem.put<float>(r.w.view + 0x28, std::cos(a));
  }
  // `ms` more of it. `late`: how much later than asked each step of ours comes, in turns of 0 to 0.9 ms.
  void play(std::uint64_t ms, double rate, double camera_at, bool turns, bool walks) {
    const std::uint64_t until = at + ms * 1000;
    while (at < until) {
      const double frame = 1e6 / rate, t = static_cast<double>(at - 1'000'000) / frame;
      if (turns) camera(0.01f * static_cast<float>(std::floor(t - camera_at)));
      if (walks) r.w.mem.put<float>(motion + 0x10, 107.0f + 0.01f * static_cast<float>(std::floor(t)));
      r.w.sys->set_now_us(at);
      r.w.advance_play(0);
      const std::uint64_t n = r.io.renders;
      const std::uint64_t wait = r.loop.step();
      CHECK(r.io.renders - n <= 1);
      if (r.io.renders != n) given.push_back({at, std::asin(r.io.render.view[2])});
      at += wait + 300 * (step++ % 4);
    }
  }
  Reading r;
  std::uint64_t motion = 0;  // where the tracked one stands
  std::uint64_t at = 0;
  std::uint32_t step = 0;
  std::vector<Given> given;
};

}  // namespace

TEST_CASE("frame: while somebody is tracked the camera's every frame is given once, soon after the game has moved it") {
  for (const double rate : {60.0, 120.0, 30.0}) {
    for (const double camera_at : {0.0, 0.3, 0.7}) {
      CAPTURE(rate);
      CAPTURE(camera_at);
      Watching w;
      w.play(100, rate, camera_at, true, true);
      w.given.clear();
      const std::uint64_t runs = w.r.loop.steps();
      w.play(1000, rate, camera_at, true, true);
      // One for each frame of the game's, none twice, each within a look of the moment it was there.
      CHECK(w.given.size() >= static_cast<std::size_t>(rate) - 1);
      CHECK(w.given.size() <= static_cast<std::size_t>(rate) + 1);
      for (std::size_t i = 1; i < w.given.size(); ++i) {
        CHECK(std::abs(w.given[i].turn - w.given[i - 1].turn) == doctest::Approx(0.01f).epsilon(0.02));
        const double frame = 1e6 / rate;
        const double since = std::fmod(static_cast<double>(w.given[i].us - 1'000'000) - camera_at * frame, frame);
        CHECK(since < 4'000.0);
      }
      // What else the reader does keeps its thirty a second, whatever is given between.
      CHECK(w.r.loop.steps() - runs >= 28);
      CHECK(w.r.loop.steps() - runs <= 31);
      CHECK(w.r.task.status().looks_torn.load() == 0);
    }
  }
}

TEST_CASE("frame: with the camera still, whoever moves is given once a frame, and what stands still ten times a second") {
  Watching w;
  w.play(100, 60, 0, false, true);
  w.given.clear();
  w.play(1000, 60, 0, false, true);
  CHECK(w.given.size() >= 58);
  CHECK(w.given.size() <= 61);
  w.play(100, 60, 0, false, false);
  w.given.clear();
  w.play(1000, 60, 0, false, false);
  CHECK(w.given.size() >= 9);
  CHECK(w.given.size() <= 11);
  // Nobody tracked: no look and no feed, and the loop waits for its next run.
  w.r.io.push_command(en::proto::GameCommand{en::proto::GameCommand::SetTracked{}});
  w.play(100, 60, 0, true, true);
  w.given.clear();
  const std::uint64_t looks = w.r.task.status().looks.load();
  w.play(500, 60, 0, true, true);
  CHECK(w.given.empty());
  CHECK(w.r.task.status().looks.load() == looks);
  CHECK(w.r.loop.step() > 10'000);
}

namespace {

// The game's own start, as Lodestar's rounds and the owner's first start of EldenNet found it (2026-12-24): in its first
// seconds no manager is there but the task hub; at the title some still are not, before a save is loaded and after a
// quit.
void nothing_yet(FakeWorld& w) {
  w.hide({"characters", "session", "event_flags", "hud", "menus", "loading", "world_clock", "camera", "param_store",
          "messages", "save_data", "game_state", "field_area"});
}
constexpr std::initializer_list<const char*> kAtTitleGone = {"characters", "hud", "game_state", "world_clock"};
void title_of_the_game(FakeWorld& w) {
  w.title();
  w.show();
  w.hide(kAtTitleGone);
}

// As the shipped layout: without the lobby, the role and one's own world.
WorldOptions as_shipped() {
  WorldOptions o;
  o.role = o.my_world = o.lobby = false;
  return o;
}

en::proto::GroupState group_of(const Reading& r, Group g) { return r.task.backend().book().state(g); }
// How many of the groups that the layout has rows for are in a state; the others are off before the first reading.
std::size_t groups_in(const Reading& r, en::proto::GroupState s) {
  std::size_t n = 0;
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    const bool has = r.d.report().groups[g] == GroupWhy::None;
    n += has && group_of(r, static_cast<Group>(g)) == s ? 1 : 0;
  }
  return n;
}
std::size_t groups_of_the_layout(const Reading& r) {
  std::size_t n = 0;
  for (const GroupWhy why : r.d.report().groups) n += why == GroupWhy::None ? 1 : 0;
  return n;
}

}  // namespace

TEST_CASE("frame: the start waits for the game: nothing there at first, some of it only once a save is loaded") {
  using en::proto::GroupState;
  using L = en::proto::Lifecycle;
  Reading r(true, 33'333, as_shipped());
  nothing_yet(r.w);
  r.steps(300);  // ten seconds of the game's own start, far past phase A's ticks
  REQUIRE(r.task.status().state.load() == TaskState::Running);
  CHECK(groups_in(r, GroupState::Untested) == groups_of_the_layout(r));
  CHECK(r.io.published > 50);
  CHECK_FALSE(r.io.last().life.main_player);
  const auto there = [&](roles::Item i) { return (r.task.status().objects.load() >> roles::index(i) & 1u) != 0; };
  const auto placed = [&](roles::Item i) { return (r.task.status().objects.load() >> (32 + roles::index(i)) & 1u) != 0; };
  CHECK(there(roles::Item::TaskHub));
  CHECK(placed(roles::Item::Menus));
  CHECK_FALSE(there(roles::Item::Menus));
  CHECK_FALSE(placed(roles::Item::RegisterTask));

  // The title, for a minute: what is there passes, and what is not waits. Nothing is off.
  title_of_the_game(r.w);
  r.steps(1800);
  CHECK(r.io.last().life.screen == en::proto::Screen::Title);
  CHECK(group_of(r, Group::Camera) == GroupState::Ok);
  CHECK(group_of(r, Group::Text) == GroupState::Ok);
  CHECK(group_of(r, Group::Params) == GroupState::Ok);
  CHECK(group_of(r, Group::Session) == GroupState::Untested);
  CHECK(groups_in(r, GroupState::Tripped) == 0);
  CHECK(there(roles::Item::Menus));
  CHECK_FALSE(there(roles::Item::Characters));
  CHECK(r.io.count_life<L::PlaythroughReady>() == 0);

  // A save is loaded: every group passes, the playthrough starts once, and the world is read.
  r.w.loading();
  r.steps(30);
  r.w.show();
  r.w.world();
  r.steps(60);
  CHECK(groups_in(r, GroupState::Ok) == groups_of_the_layout(r));
  CHECK(r.io.count_life<L::PlaythroughReady>() == 1);
  CHECK(r.io.last().chars.size() == 6);
  CHECK(r.io.last().player.has_value());
  CHECK(there(roles::Item::Characters));

  // In the world the HUD's object goes for half a second at a time: no fault of its group's.
  for (int i = 0; i < 5; ++i) {
    r.w.hide({"hud"});
    r.steps(18);
    r.w.show();
    r.steps(18);
  }
  CHECK(groups_in(r, GroupState::Ok) == groups_of_the_layout(r));

  // A quit to the title, and another load: the second playthrough starts as the first did.
  title_of_the_game(r.w);
  r.steps(300);
  CHECK(groups_in(r, GroupState::Tripped) == 0);
  r.w.loading();
  r.steps(30);
  r.w.show();
  r.w.world();
  r.steps(60);
  CHECK(r.io.count_life<L::PlaythroughReady>() == 2);
  CHECK(groups_in(r, GroupState::Ok) == groups_of_the_layout(r));
  CHECK(r.io.count_life<L::GroupTripped>() == 0);
}

TEST_CASE("frame: a world whose first readings are not whole starts its playthrough when they are") {
  using en::proto::GroupState;
  using L = en::proto::Lifecycle;
  Reading r(true, 33'333, as_shipped());
  title_of_the_game(r.w);
  r.steps(60);
  // The player's body is there before their name, the clock and the event flags' known one.
  const std::uint64_t sheet = r.w.mem.get<std::uint64_t>(r.w.instance("save_data") + 0x20);
  r.w.mem.put_utf16(sheet + 0x20, u"");
  r.w.set_flag(100, false);
  r.w.show();
  r.w.hide({"world_clock"});
  r.w.world();
  r.steps(45);
  CHECK(r.io.last().life.main_player);
  CHECK(r.io.count_life<L::PlaythroughReady>() == 0);
  CHECK_FALSE(r.io.last().flags);  // no flag is told before the known one reads as it must
  CHECK(groups_in(r, GroupState::Tripped) == 0);
  r.w.mem.put_utf16(sheet + 0x20, u"Tess Wayfarer");
  r.w.set_flag(100, true);
  r.w.show();
  r.steps(45);
  CHECK(r.io.count_life<L::PlaythroughReady>() == 1);
  CHECK(groups_in(r, GroupState::Ok) == groups_of_the_layout(r));
}

TEST_CASE("frame: what never comes in a world is waited for, alone; a wrong object is off once it has stood for a while") {
  using en::proto::GroupState;
  using L = en::proto::Lifecycle;
  {
    Reading r(true, 33'333, as_shipped());
    title_of_the_game(r.w);
    r.steps(60);
    r.w.show();
    r.w.hide({"world_clock"});
    r.w.world();
    r.steps(30);
    CHECK(r.io.count_life<L::PlaythroughReady>() == 1);  // the place is no part of a playthrough's start
    CHECK(group_of(r, Group::Place) == GroupState::Untested);
    r.steps(1800);  // a minute, far past world_readings: it is not there, which is no fault of its group's
    CHECK(group_of(r, Group::Place) == GroupState::Untested);
    CHECK(groups_in(r, GroupState::Tripped) == 0);
    CHECK(r.task.status().state.load() == TaskState::Running);
    CHECK((r.task.status().in_world.load() >> static_cast<unsigned>(Group::Player) & 1u) != 0);
    CHECK((r.task.status().in_world.load() >> static_cast<unsigned>(Group::Place) & 1u) == 0);
    r.w.show();  // and it is read as soon as it comes
    r.steps(15);
    CHECK(group_of(r, Group::Place) == GroupState::Ok);
    CHECK((r.task.status().in_world.load() >> static_cast<unsigned>(Group::Place) & 1u) != 0);
  }
  {
    // Another class behind the camera's static for two seconds, then its own: it passes. For good: it is off, alone.
    Reading r(true, 33'333, as_shipped());
    nothing_yet(r.w);
    r.steps(60);
    title_of_the_game(r.w);
    const std::uint64_t camera = r.w.instance("camera");
    const std::uint64_t own = r.w.mem.get<std::uint64_t>(camera);
    r.w.set_vtable(camera, "tomb");
    r.readings(20);
    CHECK(group_of(r, Group::Camera) == GroupState::Untested);
    r.w.mem.put<std::uint64_t>(camera, own);
    r.steps(60);
    CHECK(group_of(r, Group::Camera) == GroupState::Ok);
  }
  {
    Reading r(true, 33'333, as_shipped());
    title_of_the_game(r.w);
    r.w.set_vtable(r.w.instance("camera"), "tomb");
    r.steps(150);
    CHECK(group_of(r, Group::Camera) == GroupState::Tripped);
    CHECK(groups_in(r, GroupState::Tripped) == 1);
    CHECK(r.task.status().state.load() == TaskState::Running);
  }
}

TEST_CASE("frame: a text table that comes after the title is proved before it is used") {
  using en::proto::GroupState;
  const auto run = [](bool whole) {
    auto r = std::make_unique<Reading>(true, 33'333, as_shipped());
    const std::uint64_t list = r->w.mem.get<std::uint64_t>(r->w.text_list + 0x8);
    const std::uint64_t five = r->w.mem.get<std::uint64_t>(list + 8 * 5);
    r->w.mem.put<std::uint64_t>(list + 8 * 5, 0);
    title_of_the_game(r->w);
    r->steps(60);
    CHECK(group_of(*r, Group::Text) == GroupState::Ok);  // by the others
    r->w.mem.put<std::uint64_t>(list + 8 * 5, five);
    if (!whole) r->w.mem.put<std::uint32_t>(five + 0xC, 0x7FFF'FFFF);
    r->w.show();
    r->w.world();
    r->steps(180);  // six seconds: a table is off once it has failed its proof for three
    return r;
  };
  CHECK(group_of(*run(true), Group::Text) == GroupState::Ok);
  const auto off = run(false);
  CHECK(group_of(*off, Group::Text) == GroupState::Tripped);
  CHECK(off->task.backend().book().why(Group::Text) == GroupWhy::Proof);
  CHECK(groups_in(*off, GroupState::Tripped) == 1);
}

TEST_CASE("frame: discovery for a thread of our own needs no registration, no task hub and no [task] in the layout") {
  FakeWorld w;
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  // patterns.toml without the registration's pattern: refused for the game's task, read for a thread of our own.
  const std::size_t a = w.patterns.find("[[pattern]]\nid = \"register_task\"");
  REQUIRE(a != std::string::npos);
  const std::size_t b = w.patterns.find("[[pattern]]", a + 5);
  REQUIRE(b != std::string::npos);
  std::string no_register = w.patterns;
  no_register.erase(a, b - a);
  CHECK_FALSE(discover(*w.sys, *gated, no_register, w.layout).has_value());
  const auto d = discover(*w.sys, *gated, no_register, w.layout, own_thread_discovery());
  if (!d.has_value()) {
    for (const SchemaError& e : d.error()) MESSAGE(describe(e));
  }
  REQUIRE(d.has_value());
  CHECK(d->ready());
  CHECK(d->report().items[roles::index(roles::Item::RegisterTask)].status == ItemStatus::Missing);
  // And without the layout's [task]: the same.
  const std::size_t t = w.layout.find("[task]");
  REQUIRE(t != std::string::npos);
  const std::size_t after = w.layout.find("\n[", t + 1);
  REQUIRE(after != std::string::npos);
  std::string no_task = w.layout;
  no_task.erase(t, after + 1 - t);
  CHECK_FALSE(discover(*w.sys, *gated, w.patterns, no_task).has_value());
  const auto bare = discover(*w.sys, *gated, no_register, no_task, own_thread_discovery());
  if (!bare.has_value()) {
    for (const SchemaError& e : bare.error()) MESSAGE(describe(e));
  }
  REQUIRE(bare.has_value());
  CHECK(bare->ready());
}

TEST_CASE("frame: a reading whose structure changed while it was read is dropped, and counts against no group") {
  Reading r;
  r.start();
  r.w.world();
  r.readings(4);
  const std::uint64_t published = r.io.published;
  // In the middle of a reading, as the near list is copied, "the game" clears the characters' static: what the
  // reading rests on is no longer what it read.
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t instance = r.w.instance("characters");
  bool fired = false;
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (!fired && address == r.w.near) {
      fired = true;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
  };
  r.readings(1);
  CHECK(fired);
  CHECK(r.task.status().torn.load() == 1);
  CHECK(r.io.published == published);  // nothing of that reading reached the core
  CHECK(r.io.dropped >= 1);
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    CHECK(r.task.backend().book().breaker_total(static_cast<Group>(g)) == 0);
  }
  // The game puts it back: the next reading is whole, and says that the one before it was lost; the ones after do
  // not.
  r.w.sys->fake_copier().before_copy = nullptr;
  r.w.mem.put<std::uint64_t>(slot, instance);
  r.readings(1);
  CHECK(r.io.published == published + 1);
  CHECK(r.io.last().gap);
  CHECK(r.io.last().chars.size() == 6);
  r.readings(2);
  CHECK(r.io.published == published + 3);
  CHECK_FALSE(r.io.last().gap);
  CHECK(r.task.status().torn.load() == 1);
  CHECK(r.task.status().state.load() == TaskState::Running);
}

TEST_CASE("frame: without steady reading the same change is taken as it comes") {
  // The control: the game's own task reads in step with the frame, so nothing changes under it and nothing is read
  // twice. Here the same mid-reading change goes unnoticed by a reader that does not read steadily.
  Reading r(false);
  r.start();
  r.w.world();
  r.readings(4);
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t instance = r.w.instance("characters");
  bool fired = false;
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (!fired && address == r.w.near) {
      fired = true;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
  };
  const std::uint64_t published = r.io.published;
  r.readings(1);
  CHECK(fired);
  CHECK(r.task.status().torn.load() == 0);
  CHECK(r.io.published == published + 1);
  r.w.mem.put<std::uint64_t>(slot, instance);
}

TEST_CASE("frame: a change of the lifecycle is published at its second sighting, and a blip of one reading never") {
  Reading r;
  r.start();
  r.w.world();
  r.readings(4);
  REQUIRE(r.io.last().life.main_player);
  const std::uint64_t held = r.task.status().held.load();
  // A loading screen: the first reading that shows it is dropped, the second publishes it.
  r.w.loading();
  std::uint64_t published = r.io.published;
  r.readings(1);
  CHECK(r.io.published == published);
  CHECK(r.task.status().held.load() == held + 1);
  CHECK(r.io.last().life.screen != en::proto::Screen::Loading);
  r.readings(1);
  CHECK(r.io.published == published + 1);
  CHECK(r.io.last().life.screen == en::proto::Screen::Loading);
  // Back in the world, the same way.
  r.w.world();
  published = r.io.published;
  r.readings(1);
  CHECK(r.io.published == published);
  r.readings(1);
  CHECK(r.io.published == published + 1);
  CHECK(r.io.last().life.screen == en::proto::Screen::InGame);
  CHECK(r.io.last().life.main_player);
  // A blip: one reading at a loading screen, then the world again. Nothing of it is published.
  const std::uint64_t held2 = r.task.status().held.load();
  r.w.loading();
  r.readings(1);
  r.w.world();
  published = r.io.published;
  r.readings(2);
  CHECK(r.task.status().held.load() == held2 + 1);
  CHECK(r.io.published == published + 2);
  CHECK(r.io.last().life.screen == en::proto::Screen::InGame);
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    CHECK(r.task.backend().book().breaker_total(static_cast<Group>(g)) == 0);
  }
}

TEST_CASE("frame: a group's fault counts only when it comes in two readings running") {
  Reading r;
  r.start();
  r.w.world();
  r.readings(4);
  // One reading with a lobby value the layout does not name, then the true one again: seen, not counted.
  r.w.set_lobby(9);
  r.readings(1);
  r.w.set_lobby(0);
  r.readings(2);
  CHECK(r.task.backend().book().breaker_total(Group::Session) == 0);
  CHECK(r.task.status().unconfirmed_faults.load() == 1);
  // Two readings running: the second counts.
  r.w.set_lobby(9);
  r.readings(2);
  CHECK(r.task.backend().book().breaker_total(Group::Session) == 1);
  r.w.set_lobby(0);
  r.readings(2);
  CHECK(r.task.backend().book().breaker_total(Group::Session) == 1);
  // The control, without steady reading: the first one counts at once.
  Reading plain(false);
  plain.start();
  plain.w.world();
  plain.readings(4);
  plain.w.set_lobby(9);
  plain.readings(1);
  CHECK(plain.task.backend().book().breaker_total(Group::Session) == 1);
}

TEST_CASE("frame: the loop waits the tick less what a step took, and a slow step starts no burst") {
  Reading r(true, 33'333);
  r.now += 33'333;
  r.w.sys->set_now_us(r.now);
  CHECK(r.loop.step() == 33'333);  // a step that took no time on the clock
  // A step during which the clock moves: every reading of the clock advances it.
  r.w.sys->clock_step_us = 2'000;
  r.now += 33'333;
  r.w.sys->set_now_us(r.now);
  const std::uint64_t wait = r.loop.step();
  CHECK(wait < 33'333);
  CHECK(wait >= 1'000);
  r.w.sys->clock_step_us = 40'000;  // a step slower than the tick
  r.now += 33'333;
  r.w.sys->set_now_us(r.now);
  CHECK(r.loop.step() == 1'000);
  // A tick under a millisecond is taken as a millisecond.
  ReaderLoop quick(*r.w.sys, r.task, 10);
  r.w.sys->clock_step_us = 0;
  CHECK(quick.step() == 1'000);
}

TEST_CASE("frame: the options for a thread of our own") {
  const TaskOptions t = own_thread_options();
  CHECK(t.provider == FrameProvider::OwnThread);
  CHECK(t.period_us == 100'000);
  CHECK(t.throttled_period_us == 200'000);
  CHECK(TaskOptions{}.provider == FrameProvider::GameTask);
  BackendOptions base;
  base.keep = 12;
  const BackendOptions b = own_thread_backend(base);
  CHECK(b.steady);
  CHECK(b.keep == 12);
  CHECK_FALSE(BackendOptions{}.steady);
}
