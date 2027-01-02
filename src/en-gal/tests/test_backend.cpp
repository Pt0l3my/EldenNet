// ErBackend over FakeSys (backend.hpp; ARCH §6.6 to §6.9, §7.1): the snapshot's fields from an invented world, phase A
// and phase B, R5's re-resolution with moving, nulled and repointed statics and vtable swaps, R11 while loading, the
// breakers on real faults, the inert task, the commands and the render feed. Everything in the world is invented.
#include <doctest.h>

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <set>

#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;
using en::proto::GameCommand;
using en::proto::Group;
using en::proto::GroupState;
using en::proto::Lifecycle;

namespace {

constexpr std::uint64_t kFrame = 16'667;  // 60 FPS

GroupState state_of(const Running& r, Group g) { return r.task.backend().book().state(g); }

std::shared_ptr<const std::vector<std::uint32_t>> watch(std::vector<std::uint32_t> ids) {
  return std::make_shared<const std::vector<std::uint32_t>>(std::move(ids));
}

}  // namespace

TEST_CASE("backend: at the title, phase A passes every group, and snapshots read the session and the lifecycle only") {
  Running r;
  r.start();
  REQUIRE(r.task.status().state.load() == TaskState::Running);
  CHECK(r.task.status().group_ok.load());
  for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
    INFO(en::proto::to_string(static_cast<Group>(g)));
    CHECK(state_of(r, static_cast<Group>(g)) == (static_cast<Group>(g) == Group::Status ? GroupState::Tripped : GroupState::Ok));
  }
  REQUIRE(r.io.count_life<Lifecycle::DataReady>() == 1);
  const auto& ready = std::get<Lifecycle::DataReady>(r.io.life[0].payload);
  CHECK(ready.build == r.d.profile().key());
  CHECK((ready.caps.groups & en::proto::bit_of(Group::World)) == en::proto::bit_of(Group::World));
  r.run(1.0, 60);
  const auto& s = r.io.last();
  CHECK(r.io.published >= 3);
  CHECK(s.life.screen == en::proto::Screen::Title);
  CHECK_FALSE(s.life.main_player);
  CHECK(s.session.lobby == en::proto::LobbyState::None);
  CHECK_FALSE(s.player.has_value());
  CHECK(s.chars.empty());
  CHECK(r.task.backend().last_mode() == ReadMode::Dormant);
}

TEST_CASE("backend: in the world, every group's fields come from the world as the layout places them") {
  Running r;
  r.start();
  r.w.world();
  r.io.push_command(GameCommand{GameCommand::SetWatchFlags{7, watch({100, 1234001, 5000005, 777000, 1234002})}});
  GameCommand::ResolveText text;
  text.fmg = 5;
  REQUIRE(text.ids.try_push_back(7001));
  REQUIRE(text.ids.try_push_back(7002));
  r.io.push_command(GameCommand{text});
  GameCommand::ResolveParams params;
  REQUIRE(params.ids.try_push_back(4100));
  REQUIRE(params.ids.try_push_back(4999));
  r.io.push_command(GameCommand{params});
  r.w.set_flag(5000005, true);
  r.run(2.0, 60);
  const auto& s = r.io.last();
  REQUIRE(s.player.has_value());
  const auto& p = *s.player;
  CHECK(p.handle.raw == r.w.player_handle);
  CHECK(p.level == 12);
  CHECK(p.runes_held == 4321);
  CHECK(p.archetype == 3);
  CHECK(p.body == en::proto::BodyType::B);
  CHECK(p.hp == en::proto::Meter{1100, 1200});
  CHECK(p.fp == en::proto::Meter{70, 80});
  CHECK(p.save_slot == 2);
  CHECK(p.deaths == 3);
  CHECK(p.play_time_ms > 1500);
  CHECK(p.gear == en::proto::Gear{1000000, 1001000, 1002000, 1003000, 1004000, 1005000});
  CHECK(p.pos == std::array<float, 3>{100.0f, 5.0f, 200.0f});
  CHECK_FALSE(p.riding);
  CHECK(s.session.role == en::proto::MultiplayRole::Host);
  CHECK(s.session.is_my_world);
  CHECK(s.session.player_set_len == 1);
  CHECK(s.life.screen == en::proto::Screen::InGame);
  CHECK(s.ui.hud == en::proto::HudState::Default);
  CHECK(s.ui.subtitles_on == std::optional<bool>(true));
  CHECK_FALSE(s.ui.talk_cam);
  CHECK_FALSE(s.ui.popup_talk_id.has_value());
  REQUIRE(s.boss.bars.size() == 1);
  CHECK(s.boss.bars[0].name_id == 9100);
  CHECK(s.boss.active);
  REQUIRE(s.place.has_value());
  CHECK(s.place->place_id == 6100100u);
  REQUIRE(s.clock.has_value());
  CHECK(s.clock->h == 9);
  CHECK(s.clock->m == 30);
  // Six characters, nearest first, with distances of our own.
  REQUIRE(s.chars.size() == 6);
  for (std::size_t i = 0; i < 6; ++i) {
    CHECK(s.chars[i].handle.raw == r.w.npc_handles[i]);
    CHECK(s.chars[i].dist_m == doctest::Approx(3.0 + 4.0 * static_cast<double>(i)));
    CHECK(s.chars[i].on_screen);
  }
  CHECK(s.chars[2].dead);
  CHECK(s.chars[2].hp.cur == 0);
  CHECK(s.chars[0].param == 4100);
  CHECK(std::isfinite(s.chars[0].bearing_deg));
  // The flags: on every fourth snapshot, valid where the group exists.
  CHECK(r.task.status().flag_frames.load() >= 1);
  std::optional<en::proto::FlagFrame> frame;
  for (int i = 0; i < 8 && !frame; ++i) {
    r.run(0.25, 60);
    frame = r.io.last().flags;
  }
  REQUIRE(frame.has_value());
  CHECK(frame->watch_version == 7);
  CHECK(frame->valid[0]);
  CHECK(frame->bits[0]);  // 100
  CHECK(frame->valid[1]);
  CHECK_FALSE(frame->bits[1]);  // 1234001
  CHECK(frame->valid[2]);
  CHECK(frame->bits[2]);  // 5000005, a block by address
  CHECK_FALSE(frame->valid[3]);  // 777000: no such group, reads false
  CHECK(frame->valid[4]);
  // The look-ups were answered once, within their caps (only ids and counts are the tests' concern).
  CHECK(r.io.count_life<Lifecycle::PlaythroughReady>() == 1);
  for (std::size_t i = 0; i < r.io.life_count; ++i) {
    if (const auto* pr = std::get_if<Lifecycle::PlaythroughReady>(&r.io.life[i].payload)) {
      CHECK(pr->slot == 2);
      CHECK(pr->name.size() == 13);
      CHECK(pr->keepsake == 2);
    }
  }
  CHECK(r.task.backend().book().state(Group::Text) == GroupState::Ok);
  CHECK(r.task.status().commands.load() == 3);
}

TEST_CASE("backend: the main player's lock is a handle; nothing and all ones are no lock") {
  // The twenty-third round in the game: unlocked, the field reads all ones, not nothing. Neither is a handle. A
  // handle is a lock whether or not a character near carries it: the one locked on to may be beyond the list.
  Running r;
  r.start();
  r.w.world();
  const std::uint64_t lock_at = r.w.player + 0x80;
  r.w.mem.put<std::uint64_t>(lock_at, 0);
  r.run(1.0, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->locked_on.has_value());
  r.w.mem.put<std::uint64_t>(lock_at, ~std::uint64_t{0});
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->locked_on.has_value());
  const std::uint64_t near = r.w.mem.get<std::uint64_t>(r.w.npcs.front() + 0x8);
  r.w.mem.put<std::uint64_t>(lock_at, near);
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  REQUIRE(r.io.last().player->locked_on.has_value());
  CHECK(r.io.last().player->locked_on->raw == near);
  r.w.mem.put<std::uint64_t>(lock_at, 0xFFF0'0000'DEAD'BEEFull);  // a handle of no character near
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  REQUIRE(r.io.last().player->locked_on.has_value());
  CHECK(r.io.last().player->locked_on->raw == 0xFFF0'0000'DEAD'BEEFull);
}

TEST_CASE("backend: who felled a character is read beside its death, apart from who last struck it") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  const std::uint64_t me = r.w.mem.get<std::uint64_t>(r.w.player + 0x8);
  const std::uint64_t foe = r.w.mem.get<std::uint64_t>(r.w.npcs.front() + 0x8);
  const auto front = [&]() -> const en::proto::Chr& {
    const auto& chars = r.io.last().chars;
    const auto it = std::find_if(chars.begin(), chars.end(), [&](const en::proto::Chr& c) { return c.handle.raw == foe; });
    REQUIRE(it != chars.end());
    return *it;
  };
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->felled_by.has_value());
  CHECK_FALSE(front().felled_by.has_value());
  // A blow alone fills the one, a death the other, and all ones is no one.
  r.w.mem.put<std::uint64_t>(r.w.npcs.front() + 0x28, me);
  r.w.mem.put<std::uint64_t>(r.w.player + 0x60, ~std::uint64_t{0});
  r.run(0.5, 60);
  CHECK(front().last_hit_by.has_value());
  CHECK_FALSE(front().felled_by.has_value());
  CHECK_FALSE(r.io.last().player->felled_by.has_value());
  r.w.mem.put<std::uint64_t>(r.w.npcs.front() + 0x60, me);
  r.w.mem.put<std::uint64_t>(r.w.player + 0x60, foe);
  r.run(0.5, 60);
  REQUIRE(front().felled_by.has_value());
  CHECK(front().felled_by->raw == me);
  REQUIRE(r.io.last().player->felled_by.has_value());
  CHECK(r.io.last().player->felled_by->raw == foe);
}

TEST_CASE("backend: a build with no place for who last struck reads the fight, and says that it is not known") {
  const auto told = [](bool strikers) {
    WorldOptions o;
    o.strikers = strikers;
    Running r(o);
    r.start();
    r.w.world();
    const std::uint64_t me = r.w.mem.get<std::uint64_t>(r.w.player + 0x8);
    r.w.mem.put<std::uint64_t>(r.w.npcs.front() + 0x28, me);
    r.w.mem.put<std::uint64_t>(r.w.player + 0x28, me);
    r.run(1.0, 60);
    CHECK(state_of(r, Group::Combat) == GroupState::Ok);  // the group reads either way
    const auto& s = r.io.last();
    CHECK(s.health.strikers_known == strikers);
    REQUIRE(s.player.has_value());
    CHECK(s.player->last_hit_by.has_value() == strikers);
    CHECK(std::any_of(s.chars.begin(), s.chars.end(), [](const auto& c) { return c.last_hit_by.has_value(); }) == strikers);
  };
  told(true);
  told(false);
}

TEST_CASE("backend: solo play is judged by what the layout carries of the three, and always by the player set (O230)") {
  // The three as the layout carries them, one bit each: the role, the own world, the lobby.
  for (int carried = 0; carried < 8; ++carried) {
    CAPTURE(carried);
    WorldOptions o;
    o.role = (carried & 1) != 0;
    o.my_world = (carried & 2) != 0;
    o.lobby = (carried & 4) != 0;
    Running r(o);
    r.start();
    r.w.world();
    r.run(0.5, 60);
    const auto& s = r.io.last();
    CHECK(state_of(r, Group::Session) == GroupState::Ok);
    CHECK(s.session.carries_role == o.role);
    CHECK(s.session.carries_my_world == o.my_world);
    CHECK(s.session.carries_lobby == o.lobby);
    // What it doesn't carry stays as nothing read.
    CHECK(s.session.role == (o.role ? en::proto::MultiplayRole::Host : en::proto::MultiplayRole::Unknown));
    CHECK(s.session.is_my_world == o.my_world);
    CHECK(s.session.lobby == (o.lobby ? en::proto::LobbyState::None : en::proto::LobbyState::Unknown));
    CHECK(s.session.player_set_len == 1);
    CHECK(s.player.has_value());
    CHECK(r.task.backend().last_mode() == ReadMode::Full);
    // Another in the set: no solo play, whatever the layout carries; and solo again once they have gone.
    const std::uint64_t roster = r.w.instance("characters");
    const std::uint64_t set = r.w.mem.get<std::uint64_t>(roster + 0x38);
    r.w.mem.put<std::uint64_t>(set + 0x8, r.w.npcs.front());
    r.run(0.3, 60);
    CHECK(r.io.last().session.player_set_len == 2);
    CHECK_FALSE(r.io.last().player.has_value());
    CHECK(r.task.backend().last_mode() == ReadMode::Dormant);
    CHECK(state_of(r, Group::Session) == GroupState::Ok);
    r.w.mem.put<std::uint64_t>(set + 0x8, 0);
    r.run(0.3, 60);
    CHECK(r.io.last().player.has_value());
    // One it carries that reads otherwise: no solo play. One it doesn't carry isn't looked at.
    const std::uint64_t save = r.w.instance("save_data");
    const std::uint64_t sheet = r.w.mem.get<std::uint64_t>(save + 0x20);
    const auto other = [&](bool asked, std::uint64_t at, std::uint8_t to) {
      const auto was = r.w.mem.get<std::uint8_t>(at);
      r.w.mem.put<std::uint8_t>(at, to);
      r.run(0.3, 60);
      CHECK(r.io.last().player.has_value() == !asked);
      r.w.mem.put<std::uint8_t>(at, was);
      r.run(0.3, 60);
      CHECK(r.io.last().player.has_value());
    };
    other(o.role, sheet + 0x13, 2);
    other(o.my_world, sheet + 0x14, 0);
    other(o.my_world, sheet + 0x14, 7);  // no value the layout allows
    other(o.lobby, r.w.instance("session") + 0x8, 1);
    // A value it carries and names no meaning of, or cannot read: a fault of the group, and never solo.
    r.w.mem.put<std::uint8_t>(sheet + 0x13, 99);
    r.w.mem.put<std::uint8_t>(r.w.instance("session") + 0x8, 99);
    r.run(0.1, 60);
    CHECK(r.io.last().player.has_value() == (!o.role && !o.lobby));
  }
}

TEST_CASE("backend: a sign of solo play the layout carries but the reader cannot use turns the session off (O230)") {
  // Another kind than the reader's: no absence, so the group has a gap and nothing passes for solo.
  FakeWorld w;
  const std::string mine = "is_my_world = { off = 0x14, ty = \"u8\"";
  const std::size_t at = w.layout.find(mine);
  REQUIRE(at != std::string::npos);
  w.layout.replace(at, w.layout.find('\n', at) - at, "is_my_world = { off = 0x14, ty = \"f32\", group = \"session\" }");
  const Discovery d = discovered(w);
  CHECK_FALSE(d.has(Group::Session));
  CHECK_FALSE(d.ready());
  CHECK(d.bound().carries(roles::Fld::MyWorld));
  CHECK(d.bound().field(roles::Fld::MyWorld) == nullptr);
}

TEST_CASE("backend: who struck the player last comes from the talk record, where the layout places it (K401)") {
  // As the game's table has it: no place for last_hit_by in a character, and one in the talk record for the player's.
  WorldOptions o;
  o.strikers = false;
  FakeWorld w(o);
  w.layout +=
      "\n[class.talk_world]\ncopy_size = 0x48\nstatus = \"confirmed\"\n[class.talk_world.fields]\n"
      "record = { off = 0x40, ty = \"ptr\", group = \"ui\" }\n"
      "\n[class.talk_record]\ncopy_size = 0\nstatus = \"confirmed\"\n[class.talk_record.fields]\n"
      "player_struck_by = { off = 0x508, ty = \"handle\", far = true, group = \"combat\" }\n";
  DiscoveryOptions options;
  options.static_slots.emplace_back("talk_world", static_cast<std::uint32_t>(w.at("st_talk_world") - w.base));
  const auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  const auto d = discover(*w.sys, *gated, w.patterns, w.layout, options);
  REQUIRE(d.has_value());
  REQUIRE(d->ready());
  FakeIo io;
  GalTask task(*w.sys, *d, io);
  REQUIRE(install_task(*w.sys, *d, task).has_value());
  const auto run = [&](int ticks) {
    for (int i = 0; i < ticks; ++i) {
      w.advance_play(16);
      w.sys->tick(16'667);
    }
  };
  w.world();
  run(60);
  // No record yet: the player's striker is not known, which is not "no one".
  REQUIRE(io.last().player.has_value());
  CHECK_FALSE(io.last().health.strikers_known);
  CHECK_FALSE(io.last().health.player_striker_known);
  CHECK_FALSE(io.last().player->last_hit_by.has_value());
  const std::uint64_t owner = w.mem.alloc(0x100), record = w.mem.alloc(0x600);
  w.mem.put<std::uint64_t>(w.at("st_talk_world"), owner);
  w.mem.put<std::uint64_t>(owner + 0x40, record);
  w.mem.put<std::uint64_t>(record + 0x508, ~std::uint64_t{0});  // no one has
  run(30);
  CHECK(io.last().health.player_striker_known);
  CHECK_FALSE(io.last().player->last_hit_by.has_value());
  const std::uint64_t foe = w.mem.get<std::uint64_t>(w.npcs.front() + 0x8);
  w.mem.put<std::uint64_t>(record + 0x508, foe);
  run(30);
  CHECK(io.last().health.player_striker_known);
  CHECK_FALSE(io.last().health.strikers_known);  // the others' still have no place
  REQUIRE(io.last().player->last_hit_by.has_value());
  CHECK(io.last().player->last_hit_by->raw == foe);
  // At a load nothing is read, and what was read before isn't kept.
  w.loading();
  run(30);
  CHECK_FALSE(io.last().health.player_striker_known);
}

TEST_CASE("backend: without the area's own number the place group reads the time of day, and names no place") {
  for (const bool numbered : {true, false}) {
    CAPTURE(numbered);
    WorldOptions o;
    o.place_id = numbered;
    Running r(o);
    r.start();
    r.w.world();
    r.run(1.0, 60);
    CHECK(state_of(r, Group::Place) == GroupState::Ok);
    REQUIRE(r.io.last().clock.has_value());
    CHECK(r.io.last().clock->h == 9);
    REQUIRE(r.io.last().place.has_value());
    CHECK(r.io.last().place->place_id.has_value() == numbered);
  }
}

TEST_CASE("backend: a character that reels says so, the player and those near") {
  Running r;
  r.start();
  r.w.world();
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->reels);
  for (const auto& c : r.io.last().chars) CHECK_FALSE(c.reels);
  const auto reaction = [&](std::uint64_t chr) {
    const auto parts = r.w.mem.get<std::uint64_t>(chr + r.d.bound().field(roles::Fld::ChrParts)->off);
    return r.w.mem.get<std::uint64_t>(parts + 0x10);
  };
  r.w.mem.put<std::int32_t>(reaction(r.w.player) + 0x4, 1);
  r.w.mem.put<std::int32_t>(reaction(r.w.npcs.front()) + 0x4, 3);
  r.run(0.3, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK(r.io.last().player->reels);
  const std::uint64_t handle = r.w.mem.get<std::uint64_t>(r.w.npcs.front() + 0x8);
  std::size_t reeling = 0;
  for (const auto& c : r.io.last().chars) {
    reeling += c.reels ? 1 : 0;
    CHECK(c.reels == (c.handle.raw == handle));
  }
  CHECK(reeling == 1);
  r.w.mem.put<std::int32_t>(reaction(r.w.player) + 0x4, 0);
  r.run(0.3, 60);
  CHECK_FALSE(r.io.last().player->reels);
}

TEST_CASE("backend: an all-ones handle is no one: not who last struck, and not a boss bar") {
  // As with the lock (the twenty-third round): all ones is no handle. Who last struck reads as nothing rather than
  // as an attacker unseen, and an empty bar slot reading all ones is no phantom bar holding the boss fight open.
  Running r;
  r.start();
  r.w.world();
  r.w.mem.put<std::uint64_t>(r.w.player + 0x28, ~std::uint64_t{0});
  r.run(1.0, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->last_hit_by.has_value());
  const std::uint64_t near = r.w.mem.get<std::uint64_t>(r.w.npcs.front() + 0x8);
  r.w.mem.put<std::uint64_t>(r.w.player + 0x28, near);
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  REQUIRE(r.io.last().player->last_hit_by.has_value());
  CHECK(r.io.last().player->last_hit_by->raw == near);
  const std::uint64_t hud = r.w.instance("hud");
  r.w.mem.put<std::uint64_t>(hud + 0x20, ~std::uint64_t{0});  // the second slot, empty, reads all ones
  r.run(0.5, 60);
  REQUIRE(r.io.last().boss.bars.size() == 1);
  CHECK(r.io.last().boss.bars[0].name_id == 9100);
  r.w.mem.put<std::uint64_t>(hud + 0x10, ~std::uint64_t{0});
  r.run(0.5, 60);
  CHECK(r.io.last().boss.bars.empty());
  CHECK_FALSE(r.io.last().boss.active);
}

TEST_CASE("backend: a layout without the journey's number or the banner's reads the first journey and no banner") {
  // The same world, on its third journey with a banner up, through the whole layout and through one that lacks both.
  for (const bool whole : {true, false}) {
    CAPTURE(whole);
    FakeWorld w;
    if (!whole) {
      for (const std::string_view field : {"\nng_level = ", "\nbanner_id = "}) {
        const std::size_t from = w.layout.find(field);
        REQUIRE(from != std::string::npos);
        w.layout.erase(from, w.layout.find('\n', from + 1) - from);
      }
    }
    const Discovery d = discovered(w);
    REQUIRE(d.ready());
    FakeIo io;
    GalTask task(*w.sys, d, io);
    REQUIRE(install_task(*w.sys, d, task).has_value());
    w.world();
    w.mem.put<std::uint32_t>(w.instance("save_data") + 0x18, 2);
    w.mem.put<std::int32_t>(w.instance("hud") + 0xC, 5);
    for (int i = 0; i < 120; ++i) w.sys->tick(kFrame);
    CHECK(task.backend().book().state(Group::Player) == GroupState::Ok);
    CHECK(task.backend().book().state(Group::Ui) == GroupState::Ok);
    REQUIRE(io.last().player.has_value());
    CHECK(io.last().player->ng_lvl == (whole ? 2 : 0));
    CHECK(io.last().ui.banner == (whole ? std::optional<std::uint16_t>(5) : std::nullopt));
  }
}

TEST_CASE("backend: a layout with no place for the subtitles' setting says that it was not read, never that it is off") {
  for (const int kept : {0, 1, 2}) {  // the setting on, off, and no place for it, as in a layout that is not whole yet
    CAPTURE(kept);
    FakeWorld w;
    if (kept == 2) {
      const std::size_t link = w.layout.find("\nsettings = ");
      REQUIRE(link != std::string::npos);
      w.layout.erase(link, w.layout.find('\n', link + 1) - link);
      const std::size_t from = w.layout.find("\n[class.settings]");
      REQUIRE(from != std::string::npos);
      w.layout.erase(from, w.layout.find("\n[", from + 1) - from);
    }
    const Discovery d = discovered(w);
    REQUIRE(d.ready());
    FakeIo io;
    GalTask task(*w.sys, d, io);
    REQUIRE(install_task(*w.sys, d, task).has_value());
    w.world();
    if (kept == 1) w.mem.put<std::uint8_t>(w.mem.get<std::uint64_t>(w.instance("save_data") + 0x28) + 0x3, 0);
    for (int i = 0; i < 120; ++i) w.sys->tick(kFrame);
    CHECK(task.backend().book().state(Group::Ui) == GroupState::Ok);
    REQUIRE(io.last().player.has_value());
    CHECK(io.last().ui.subtitles_on == (kept == 2 ? std::nullopt : std::optional<bool>(kept == 0)));
  }
}

TEST_CASE("backend: the main player's death is its health at nothing; the dead bit is the world's characters' alone") {
  // The twentieth round in the game (WHY§655, §657): the main player's health read nothing for eleven seconds with
  // the bit that marks a dead character of the world clear in every frame. So the player's death is read from its
  // health, with its object there; the bit decides nothing for the player, and decides alone for the others.
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->dead);
  REQUIRE_FALSE(r.io.last().chars.empty());
  CHECK_FALSE(r.io.last().chars[0].dead);
  const std::uint64_t parts = r.w.mem.get<std::uint64_t>(r.w.player + 0x30);
  const std::uint64_t vitals = r.w.mem.get<std::uint64_t>(parts + 0x0);
  // The dead bit set on the player with health left: not dead.
  r.w.mem.put<std::uint8_t>(r.w.player + 0x21, static_cast<std::uint8_t>(r.w.mem.get<std::uint8_t>(r.w.player + 0x21) | 0x20));
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK_FALSE(r.io.last().player->dead);
  // Its health at nothing with the bit clear: dead.
  r.w.mem.put<std::uint8_t>(r.w.player + 0x21, static_cast<std::uint8_t>(r.w.mem.get<std::uint8_t>(r.w.player + 0x21) & ~0x20));
  const std::int32_t before = r.w.mem.get<std::int32_t>(vitals + 0x0);
  r.w.mem.put<std::int32_t>(vitals + 0x0, 0);
  r.run(0.5, 60);
  REQUIRE(r.io.last().player.has_value());
  CHECK(r.io.last().player->dead);
  CHECK(r.io.last().player->hp.cur == 0);
  // Back with health: alive again.
  r.w.mem.put<std::int32_t>(vitals + 0x0, before);
  r.run(0.5, 60);
  CHECK_FALSE(r.io.last().player->dead);
  // A character of the world: dead by the bit and its health at nothing, and by neither alone.
  const std::uint64_t npc = r.w.npcs[0];
  const std::uint64_t npc_parts = r.w.mem.get<std::uint64_t>(npc + 0x30);
  const std::uint64_t npc_vitals = r.w.mem.get<std::uint64_t>(npc_parts + 0x0);
  const std::uint64_t handle = r.w.mem.get<std::uint64_t>(npc + 0x8);
  const auto of = [&]() -> const en::proto::Chr* {
    for (const en::proto::Chr& c : r.io.last().chars) {
      if (c.handle.raw == handle) return &c;
    }
    return nullptr;
  };
  r.w.mem.put<std::uint8_t>(npc + 0x21, static_cast<std::uint8_t>(r.w.mem.get<std::uint8_t>(npc + 0x21) | 0x20));
  r.run(0.5, 60);
  REQUIRE(of() != nullptr);
  CHECK(of()->hp.cur != 0);
  CHECK_FALSE(of()->dead);
  r.w.mem.put<std::int32_t>(npc_vitals + 0x0, 0);
  r.run(0.5, 60);
  REQUIRE(of() != nullptr);
  CHECK(of()->dead);
  r.w.mem.put<std::uint8_t>(npc + 0x21, static_cast<std::uint8_t>(r.w.mem.get<std::uint8_t>(npc + 0x21) & ~0x20));
  r.run(0.5, 60);
  REQUIRE(of() != nullptr);
  CHECK_FALSE(of()->dead);
}

TEST_CASE("backend: the core's text and param look-ups are answered in the snapshot") {
  Running r;
  r.start();
  r.w.world();
  r.run(0.3, 60);
  GameCommand::ResolveText text;
  text.fmg = 5;
  REQUIRE(text.ids.try_push_back(7001));
  REQUIRE(text.ids.try_push_back(7002));
  REQUIRE(text.ids.try_push_back(1));
  r.io.push_command(GameCommand{text});
  GameCommand::ResolveParams params;
  REQUIRE(params.ids.try_push_back(4100));
  REQUIRE(params.ids.try_push_back(4999));
  r.io.push_command(GameCommand{params});
  std::size_t texts = 0, rows = 0;
  for (int i = 0; i < 30 && (texts == 0 || rows == 0); ++i) {
    r.run(1.0 / 60, 60);
    texts = std::max(texts, r.io.last().new_text.size());
    rows = std::max(rows, r.io.last().new_params.size());
    if (texts == 3) {
      const auto& t = r.io.last().new_text;
      CHECK(t[0].id == 7001);
      REQUIRE(t[0].text.has_value());
      CHECK(t[0].text->size() == 11);
      CHECK_FALSE(t[1].text.has_value());  // the id's group holds no string for it
      CHECK_FALSE(t[2].text.has_value());  // no group holds the id
    }
    if (r.io.last().new_params.size() == 2) {
      const auto& p = r.io.last().new_params[0];
      CHECK(p.id == 4100);
      REQUIRE(p.fields.size() == 2);
      CHECK(p.fields[0].value == 9001);
      CHECK(p.fields[1].value == 11);
      // The table has no such row: answered, with no fields.
      CHECK(r.io.last().new_params[1].id == 4999);
      CHECK(r.io.last().new_params[1].fields.empty());
    }
  }
  CHECK(texts == 3);
  CHECK(rows == 2);
}

namespace {
// The param rows of `ids`, asked for and waited for, at most `ticks` of the task.
std::vector<en::proto::ParamRowInfo> rows_of(Running& r, std::initializer_list<std::uint32_t> ids, int ticks = 60) {
  GameCommand::ResolveParams ask;
  for (const std::uint32_t id : ids) REQUIRE(ask.ids.try_push_back(id));
  r.io.push_command(GameCommand{ask});
  std::vector<en::proto::ParamRowInfo> out;
  const std::uint64_t before = r.io.published;
  std::uint64_t seen = before;
  for (int i = 0; i < ticks && out.size() < ids.size(); ++i) {
    r.run(1.0 / 60, 60);
    if (r.io.published == seen) continue;
    seen = r.io.published;
    for (const auto& row : r.io.last().new_params) out.push_back(row);
  }
  return out;
}
// The text of one id, asked for and waited for: nothing where the answer has none, "?" where none came.
std::string text_of(Running& r, std::uint32_t table, std::uint32_t id) {
  GameCommand::ResolveText ask;
  ask.fmg = table;
  REQUIRE(ask.ids.try_push_back(id));
  r.io.push_command(GameCommand{ask});
  for (int i = 0; i < 60; ++i) {
    r.run(1.0 / 60, 60);
    for (const auto& t : r.io.last().new_text) {
      if (t.id == id) return t.text ? std::string(t.text->view()) : std::string();
    }
  }
  return "?";
}
}  // namespace

TEST_CASE("backend: the text tables are proved to be the layout's before the first look-up, or the text is off with a reason") {
  // Table 5's block: its groups' count, the entries' address, the first two groups (from 0x28, sixteen bytes each).
  constexpr std::uint64_t kLength = 0x4, kCount = 0xC, kEntries = 0x18, kGroups = 0x28, kStep = 0x10;
  constexpr std::uint32_t kMany = 300;  // several stretches of groups
  WorldOptions o;
  o.text_groups = kMany;
  const auto started = [&](const auto& change) {
    auto r = std::make_unique<Running>(o);
    change(r->w, r->w.text_block);
    r->start();
    CHECK(r->task.status().state.load() == TaskState::Running);
    return r;
  };
  const auto off = [&](TextMiss miss, const auto& change, std::uint32_t table = 5) {
    CAPTURE(to_string(miss));
    const auto r = started(change);
    CHECK(state_of(*r, Group::Text) == GroupState::Tripped);  // the text is off alone
    CHECK(state_of(*r, Group::Params) != GroupState::Tripped);
    CHECK(r->task.backend().book().why(Group::Text) == GroupWhy::Proof);
    CHECK(r->task.backend().text_miss() == miss);
    CHECK(r->task.backend().text_missed() == table);
  };
  const auto put32 = [](std::uint64_t at, std::uint32_t v) {
    return [=](FakeWorld& w, std::uint64_t t) { w.mem.put<std::uint32_t>(t + at, v); };
  };
  const std::uint64_t entries = kGroups + kStep * kMany;
  {
    const auto r = started([](FakeWorld&, std::uint64_t) {});
    CHECK(state_of(*r, Group::Text) != GroupState::Tripped);
    CHECK(r->task.backend().text_miss() == TextMiss::None);
    CHECK(r->task.status().abandoned.load() == 0);
  }
  off(TextMiss::Head, put32(kCount, 0x7FFF'FFFF));
  off(TextMiss::Head, put32(kLength, 0));
  off(TextMiss::Head, put32(kLength, static_cast<std::uint32_t>(entries - 8)));  // the entries begin past its end
  off(TextMiss::Head, put32(kLength, static_cast<std::uint32_t>(entries + 16 * kMany - 8)));  // or end there
  off(TextMiss::Strings, put32(kLength, static_cast<std::uint32_t>(entries + 16 * kMany)));   // the strings do
  off(TextMiss::Head, put32(kCount, kMany + 1));  // the entries would begin among the groups
  off(TextMiss::Head, [&](FakeWorld& w, std::uint64_t t) { w.mem.put<std::uint64_t>(t + kEntries, entries); });  // a place
  off(TextMiss::Head, [&](FakeWorld& w, std::uint64_t t) { w.mem.put<std::uint64_t>(t + kEntries, t + entries + 4); });
  off(TextMiss::Head, [&](FakeWorld& w, std::uint64_t t) { w.mem.put<std::uint64_t>(t + kEntries, t + 0x8000'0000ull); });
  off(TextMiss::Order, put32(kGroups + 299 * kStep + 4, 7001 + 2980));  // the last group's first id, among the ones before
  off(TextMiss::Order, put32(kGroups + 299 * kStep, 599));              // its first entry is not the next one
  off(TextMiss::Order, put32(kGroups + 8, 7000));                       // a last id below the first
  const auto entry = [&](std::uint64_t place) {
    return [=](FakeWorld& w, std::uint64_t t) { w.mem.put<std::uint64_t>(t + entries, place); };
  };
  off(TextMiss::Strings, entry(entries + 0x20));                // among the entries
  off(TextMiss::Strings, entry(entries + 16 * kMany + 1));      // an odd place
  off(TextMiss::Strings, entry(entries + 16 * kMany + 0x1000));  // past the table's end
  // Its own string's address, which is no place in the table (package 53's reader took it for the game's form).
  off(TextMiss::Strings, [&](FakeWorld& w, std::uint64_t t) {
    w.mem.put<std::uint64_t>(t + entries, t + entries + 16 * kMany);
  });
  off(TextMiss::Count, [](FakeWorld& w, std::uint64_t) { w.mem.put<std::int32_t>(w.mem.get<std::uint64_t>(w.at("st_messages")) + 0x10, 5000); }, 0);
  {  // Fewer tables than any game has: the store is still being filled, and the text waits for it.
    const auto r = started([](FakeWorld& w, std::uint64_t) { w.mem.put<std::int32_t>(w.mem.get<std::uint64_t>(w.at("st_messages")) + 0x10, 3); });
    CHECK(state_of(*r, Group::Text) == GroupState::Untested);
    CHECK(r->task.backend().text_miss() == TextMiss::None);
  }
  // A table that is not there is passed over: the names' other tables hold. None there at all is not another form.
  {
    const auto r = started([](FakeWorld& w, std::uint64_t) {
      const auto list = w.mem.get<std::uint64_t>(w.text_list + 0x8);
      w.mem.put<std::uint64_t>(list + 8 * 1, 0);
    });
    CHECK(state_of(*r, Group::Text) != GroupState::Tripped);
  }
  // An expansion's table that is not in the form (the layout names them before the game's own) is left out alone and
  // told, whatever refuses it: the game's own goes on, and no look-up reads the other.
  const auto without = [&](TextMiss miss, const auto& change) {
    CAPTURE(to_string(miss));
    const auto r = started([&](FakeWorld& w, std::uint64_t) {
      change(w, w.mem.get<std::uint64_t>(w.mem.get<std::uint64_t>(w.text_list + 0x8) + 8 * 1));
    });
    CHECK(state_of(*r, Group::Text) != GroupState::Tripped);
    CHECK(r->task.backend().text_miss() == miss);
    CHECK(r->task.backend().text_missed() == 1);
    r->w.world();
    r->run(0.3, 60);
    CHECK(text_of(*r, 5, 7001) == "Odd Lantern");
    CHECK(text_of(*r, 1, 7101) == "");
    CHECK(state_of(*r, Group::Text) != GroupState::Tripped);
  };
  // A string which lies in memory of its own, named by its address.
  without(TextMiss::Strings, [](FakeWorld& w, std::uint64_t t) {
    const std::uint64_t away = w.mem.alloc(0x40);
    w.mem.put_utf16(away, u"Elsewhere");
    w.mem.put<std::uint64_t>(t + 0x38, away);
  });
  without(TextMiss::Head, put32(kCount, 0x7FFF'FFFF));
  without(TextMiss::Order, put32(kGroups + 8, 7000));
  {
    const auto r = started([](FakeWorld& w, std::uint64_t) { w.mem.put<std::uint64_t>(w.text_list + 0x8, 0); });
    CHECK(state_of(*r, Group::Text) == GroupState::Untested);  // it waits: a game loads its text when it will
    CHECK(r->task.backend().text_miss() == TextMiss::None);
  }
}

TEST_CASE("backend: a param table is proved the layout's before its first look-up, or the params are off with a reason") {
  // Where the one block's numbers lie: its count, where the data begin and end, and the second row's reference.
  constexpr std::uint64_t kCount = 0x6, kName = 0x8, kData = 0x14, kEnd = 0x18, kSecond = 0x28 + 0x18;
  constexpr std::uint64_t kNameAt = 0x28 + 3 * 0x18 + 3 * 0x10;
  const auto off = [](ParamMiss miss, const auto& change) {
    Running r;
    change(r.w);
    r.start();
    CAPTURE(to_string(miss));
    CHECK(r.task.status().state.load() == TaskState::Running);  // the params are off alone
    CHECK(state_of(r, Group::Params) == GroupState::Tripped);
    CHECK(r.task.backend().book().why(Group::Params) == GroupWhy::Proof);
    CHECK(r.task.backend().param_miss() == miss);
    CHECK(r.task.backend().param_missed() == 0);
  };
  const auto put32 = [](std::uint64_t at, std::uint32_t v) {
    return [=](FakeWorld& w) { w.mem.put<std::uint32_t>(w.param_block + at, v); };
  };
  const auto put64 = [](std::uint64_t at, std::uint64_t v) {
    return [=](FakeWorld& w) { w.mem.put<std::uint64_t>(w.param_block + at, v); };
  };
  off(ParamMiss::Count, [](FakeWorld& w) { w.mem.put<std::uint16_t>(w.param_block + kCount, 4); });
  off(ParamMiss::Bounds, put32(kData, 0x28 + 3 * 0x18 - 8));        // the data begin among the references
  off(ParamMiss::Bounds, put64(kEnd, 0x28 + 3 * 0x18 + 3 * 0x10 - 1));  // the last row runs past the end
  off(ParamMiss::Bounds, put64(kEnd, 0xFFFF'FFFF'FFFF'FFF0ull));
  off(ParamMiss::Size, put64(kSecond + 8, 0x28 + 3 * 0x18 + 0x18));  // another step between two neighbours
  off(ParamMiss::Order, put32(kSecond, 4000));                       // an id twice
  off(ParamMiss::Order, put32(kSecond, 3999));
  off(ParamMiss::Type, put64(kName, 0));                              // its own name among the rows
  off(ParamMiss::Type, put64(kName, kNameAt + 1));                    // or another name
  off(ParamMiss::Type, put32(kNameAt + 4, 0x5359'4F42));
  off(ParamMiss::Type, [](FakeWorld& w) {  // or none that ends
    for (std::uint64_t i = 0; i < 64; ++i) w.mem.put<std::uint8_t>(w.param_block + kNameAt + i, 'A');
  });
  off(ParamMiss::Known, put32(kSecond, 4101));  // every row in order, and not the one the self-test knows
  // Nothing there at all is not another table: the params wait for it, as any group for its objects.
  Running none(WorldOptions{true, 6, false});
  none.start();
  CHECK(state_of(none, Group::Params) == GroupState::Untested);
  CHECK(none.task.backend().param_miss() == ParamMiss::None);
}

TEST_CASE("backend: a long param table is proved over several ticks, and its rows found") {
  WorldOptions o;
  o.param_rows = 7000;
  Running r(o);
  r.start();
  CHECK(state_of(r, Group::Params) != GroupState::Tripped);
  CHECK(r.task.backend().param_miss() == ParamMiss::None);
  r.w.world();
  r.run(0.3, 60);
  const auto rows = rows_of(r, {4000, 4100, 4000 + 100 * 6999, 4000 + 100 * 3500, 4001, 4000 + 100 * 7000});
  REQUIRE(rows.size() == 6);
  CHECK(rows[0].fields[0].value == 9000);
  CHECK(rows[1].fields[0].value == 9001);
  CHECK(rows[2].fields[0].value == 9000 + 6999);
  CHECK(rows[3].fields[0].value == 9000 + 3500);
  CHECK(rows[4].fields.empty());
  CHECK(rows[5].fields.empty());
  CHECK(r.task.status().abandoned.load() == 0);  // the proof keeps to what a tick's budget leaves
}

TEST_CASE("backend: a param table that moves is proved again; another in its place turns the params off") {
  Running r;
  r.start();
  r.w.world();
  r.run(0.3, 60);
  REQUIRE(rows_of(r, {4100}).size() == 1);
  // The same table elsewhere, with another number in the row asked for: read there.
  const std::uint64_t moved = r.w.make_params(3);
  r.w.mem.put<std::int32_t>(moved + 0x28 + 3 * 0x18 + 0x10, 9777);
  r.w.mem.put<std::uint64_t>(r.w.param_holder + 0x8, moved);
  const auto again = rows_of(r, {4100});
  REQUIRE(again.size() == 1);
  CHECK(again[0].fields[0].value == 9777);
  CHECK(state_of(r, Group::Params) == GroupState::Ok);
  // Another table: no row of it is told, and the params are off with the reason.
  r.w.mem.put<std::uint64_t>(r.w.param_holder + 0x8, r.w.make_params(4));
  CHECK(rows_of(r, {4100}).empty());
  CHECK(state_of(r, Group::Params) == GroupState::Tripped);
  CHECK(r.task.backend().book().why(Group::Params) == GroupWhy::Proof);
  CHECK(r.task.backend().param_miss() == ParamMiss::Count);
}

namespace {
// The two tables of places (WorldOptions::place_rows): a square of the open country, and the flags of group 1234.
constexpr std::uint32_t kSquareHere = 0x3C2A2400, kSquareEast = 0x3C2B2400;
void put_places(FakeWorld& w) {
  const std::array<FakeWorld::Spot, 3> points{{{1234010, kSquareHere, {30, 0, 0}, 501},
                                               {1234011, kSquareEast, {-126, 0, 0}, 502},
                                               {1234012, kSquareHere, {0, 0, 200}, 503}}};
  const std::array<FakeWorld::Spot, 2> graces{{{1234020, kSquareHere, {5, 0, 0}, 601, 701},
                                               {5000020, kSquareHere, {8, 0, 0}, 602, 702}}};
  w.put_table(5, w.make_spots(points, "SPOT_ROWS_ST"));
  w.put_table(6, w.make_spots(graces, "REST_ROWS_ST"));
}
}  // namespace

TEST_CASE("backend: the place is the nearest found point's, else the nearest lit grace's, by the two tables (K439)") {
  WorldOptions o;
  o.place_rows = true;
  Running r(o);
  put_places(r.w);
  r.start();
  r.w.world();
  r.w.stand(kSquareHere, {0, 0, 0});
  const auto place = [&]() -> std::optional<std::uint32_t> {
    r.run(1.5, 60);
    REQUIRE(r.io.last().place.has_value());
    CHECK(state_of(r, Group::Params) == GroupState::Ok);
    CHECK(state_of(r, Group::Flags) == GroupState::Ok);
    CHECK(state_of(r, Group::Place) == GroupState::Ok);
    return r.io.last().place->place_id;
  };
  // Nothing found: nothing told, though five rows lie near, and though the area's own number is there to read.
  // (The area's number is told all the same, by the nearest grace, lit or not: a key, and no place found.)
  CHECK_FALSE(place().has_value());
  CHECK(r.io.last().place->area_id == std::optional(701u));
  CHECK(r.io.last().place->area_m == std::optional(5.0f));
  CHECK_FALSE(r.io.last().place->place_kind);
  CHECK_FALSE(r.io.last().place->place_m);
  CHECK_FALSE(r.io.last().place->grace);
  // A lit grace; then a found point, which comes first though it lies farther off.
  r.w.set_flag(5000020, true);
  CHECK(place() == std::optional(602u));
  REQUIRE(r.io.last().place->grace.has_value());
  CHECK(r.io.last().place->grace->m == 8.0f);
  CHECK(r.task.backend().near_place()->kind == PlaceKind::Grace);
  CHECK(r.task.backend().near_place()->metres == 8.0f);
  CHECK(r.io.last().place->place_kind == std::optional(PlaceKind::Grace));
  CHECK(r.io.last().place->place_m == std::optional(8.0f));
  r.w.set_flag(1234010, true);
  CHECK(place() == std::optional(501u));
  CHECK(r.task.backend().near_place()->kind == PlaceKind::Point);
  // The lit grace is told beside it, and in the snapshot's own metres: from where the player reads as standing.
  REQUIRE(r.io.last().place->grace.has_value());
  REQUIRE(r.io.last().player.has_value());
  CHECK(r.io.last().place->grace->m == 8.0f);
  CHECK(r.io.last().place->grace->pos[0] == doctest::Approx(r.io.last().player->pos[0] + 8.0f));
  CHECK(r.io.last().place->grace->pos[2] == doctest::Approx(r.io.last().player->pos[2]));
  // Over the border's other side: the point of the next square is the nearest there, once found.
  r.w.stand(kSquareHere, {120, 0, 0});
  CHECK(place() == std::optional(501u));
  r.w.set_flag(1234011, true);
  CHECK(place() == std::optional(502u));
  CHECK(r.task.backend().near_place()->metres == 10.0f);
  CHECK_FALSE(r.io.last().place->grace);  // 112 m off: past a companion's reach
  // Out of reach of all, and on a map of its own.
  r.w.stand(kSquareHere, {0, 0, -110});
  CHECK_FALSE(place().has_value());
  CHECK(r.io.last().place->area_id == std::optional(701u));  // however far
  r.w.stand(0x1F050000, {0, 0, 0});
  CHECK_FALSE(place().has_value());
  CHECK_FALSE(r.io.last().place->area_id);
}

TEST_CASE("backend: a table of places that fails its proof is let be, and the other, the names and the clock go on") {
  for (const bool points : {true, false}) {
    CAPTURE(points);
    WorldOptions o;
    o.place_rows = true;
    Running r(o);
    put_places(r.w);
    const std::array<FakeWorld::Spot, 3> odd{{{1, 0, {}, 1}, {2, 0, {}, 2}, {3, 0, {}, 3}}};
    // Another table in its place, by its name's mark; or by its count of rows.
    r.w.put_table(points ? 5 : 6, r.w.make_spots(odd, points ? "REST_ROWS_ST" : "SPOT_ROWS_ST"));
    r.w.set_flag(1234010, true);
    r.w.set_flag(1234020, true);
    r.start();
    r.w.world();
    r.w.stand(kSquareHere, {0, 0, 0});
    r.run(1.5, 60);
    REQUIRE(r.io.last().place.has_value());
    CHECK(r.io.last().place->place_id == std::optional(points ? 601u : 501u));
    CHECK(r.io.last().clock.has_value());
    CHECK(rows_of(r, {4100}).size() == 1);
    CHECK(state_of(r, Group::Params) == GroupState::Ok);
    CHECK(state_of(r, Group::Place) == GroupState::Ok);
  }
}

TEST_CASE("backend: while loading only the lifecycle subset is read (R11)") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  r.w.loading();
  const std::uint64_t before = r.task.backend().reader().total_copies();
  const std::uint64_t snaps = r.task.status().snapshots.load();
  r.run(2.0, 60);
  const std::uint64_t built = r.task.status().snapshots.load() - snaps;
  REQUIRE(built >= 7);
  const auto& s = r.io.last();
  CHECK(s.life.screen == en::proto::Screen::Loading);
  CHECK(s.life.load_counter == 1u);
  CHECK_FALSE(s.player.has_value());
  CHECK(r.task.backend().last_mode() == ReadMode::Loading);
  CHECK(r.task.status().loading_only.load() >= built);
  // Three statics and three objects a snapshot: the characters (main player), the menus (screen) and the veil.
  CHECK((r.task.backend().reader().total_copies() - before) <= built * 6);
}

TEST_CASE("backend: statics that move, are nulled and repointed are re-read every tick (R5)") {
  for (const Move mode : {Move::Poison, Move::Free, Move::Keep}) {
    Running r;
    r.start();
    r.w.world();
    r.run(1.0, 60);
    for (int m = 0; m < 4; ++m) {
      r.w.move_all(mode);
      r.run(0.6, 60);
      const auto& s = r.io.last();
      REQUIRE(s.player.has_value());
      CHECK(s.player->level == 12);
      CHECK(s.chars.size() == 6);
      CHECK(s.place.has_value());
    }
    for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
      if (static_cast<Group>(g) == Group::Status) continue;
      INFO(en::proto::to_string(static_cast<Group>(g)));
      CHECK(state_of(r, static_cast<Group>(g)) == GroupState::Ok);
      CHECK(r.task.backend().book().breaker_total(static_cast<Group>(g)) == 0);
    }
    // A static nulled: its group reads nothing this tick, with no fault; repointed, it reads again.
    const std::uint64_t field = r.w.instance("field_area");
    r.w.mem.put<std::uint64_t>(r.w.at("st_field_area"), 0);
    r.run(0.3, 60);
    CHECK_FALSE(r.io.last().place.has_value());
    r.w.mem.put<std::uint64_t>(r.w.at("st_field_area"), field);
    r.run(0.3, 60);
    CHECK(r.io.last().place.has_value());
    CHECK(r.task.backend().book().breaker_total(Group::Place) == 0);
  }
}

TEST_CASE("backend: a vtable that does not match skips its group, and is a fault only on three ticks in a row") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  const std::uint64_t hud = r.w.instance("hud");
  r.w.set_vtable(hud, "tomb");
  r.run(0.3, 60);  // one snapshot
  CHECK(r.io.last().ui.hud == en::proto::HudState::Unknown);
  CHECK(r.task.backend().book().breaker_total(Group::Ui) == 0);
  r.w.set_vtable(hud, "hud");
  r.run(0.3, 60);
  CHECK(r.io.last().ui.hud == en::proto::HudState::Default);
  r.w.set_vtable(hud, "tomb");
  r.run(0.8, 60);  // three snapshots in a row
  CHECK(r.task.backend().book().breaker_total(Group::Ui) == 1);
  CHECK(r.task.backend().vtable_skips() >= 4);
  r.w.set_vtable(hud, "hud");
  // One entry of the near list whose vtable is no character's is dropped from the snapshot, softly.
  r.w.set_vtable(r.w.npcs[4], "prop");
  r.run(0.3, 60);
  CHECK(r.io.last().chars.size() == 5);
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
  CHECK(r.task.backend().soft_skips(Group::World) >= 1);
  // More than a quarter of them: a hard fault for world.
  r.w.set_vtable(r.w.npcs[0], "prop");
  r.w.set_vtable(r.w.npcs[1], "prop");
  r.run(0.3, 60);
  CHECK(r.task.backend().book().breaker_total(Group::World) == 1);
}

TEST_CASE("backend: whoever stands right before the player is told at less than zero, and is there like any other") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  REQUIRE(state_of(r, Group::World) == GroupState::Ok);
  const std::uint64_t run = r.w.mem.alloc(3 * 0x10);
  for (std::uint32_t i = 0; i < 3; ++i) {
    r.w.mem.put<std::uint64_t>(run + 0x10 * i, r.w.npcs[i]);
    r.w.mem.put<float>(run + 0x10 * i + 0x8, i == 0 ? -4.0f : 3.0f * static_cast<float>(i));
  }
  const std::uint64_t roster = r.w.instance("characters");
  r.w.mem.put<std::uint64_t>(roster + 0x20, run);
  r.w.mem.put<std::uint64_t>(roster + 0x28, run + 3 * 0x10);
  const auto before = r.task.backend().soft_skips(Group::World);
  r.run(1.0, 60);
  CHECK(r.io.last().chars.size() == 3);
  CHECK(r.task.backend().soft_skips(Group::World) == before);  // no slip in the list's order
}

TEST_CASE("backend: a near list longer than a snapshot walks is read for its nearest, and is no fault (WHY§572)") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  REQUIRE(state_of(r, Group::World) == GroupState::Ok);
  // 119 elements, as the game's in the open world: the characters nearest first, a metre and a half apart.
  const std::uint64_t roster = r.w.instance("characters");
  const std::uint64_t run = r.w.mem.alloc(119 * 0x10);
  r.w.crowd(119);
  for (std::uint32_t i = 0; i < 119; ++i) {
    r.w.mem.put<std::uint64_t>(run + 0x10 * i, r.w.npcs[i]);
    r.w.mem.put<float>(run + 0x10 * i + 0x8, 2.0f + 1.5f * static_cast<float>(i));
  }
  r.w.mem.put<std::uint64_t>(roster + 0x20, run);
  r.w.mem.put<std::uint64_t>(roster + 0x28, run + 119 * 0x10);
  r.run(1.0, 60);  // three snapshots
  CHECK(r.task.backend().near_all() == 119);
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
  CHECK(state_of(r, Group::World) == GroupState::Ok);
  CHECK(r.io.last().chars.size() == 26);  // those within 40 m
  // Bounds that make no sense are still a fault: the end before the start, three snapshots in a row.
  r.w.mem.put<std::uint64_t>(roster + 0x28, run - 0x10);
  r.run(1.0, 60);
  CHECK(r.task.backend().book().breaker_total(Group::World) >= 1);
}

namespace {

// The game's own list of who is near, laid anew: each character of the world by its place there, and how far it is said
// to be.
struct NearList {
  explicit NearList(Running& r) : r_(r), at_(r.w.mem.alloc(128 * 0x10)) {}
  void lay(std::initializer_list<std::pair<std::uint64_t, float>> all) { lay(std::vector(all)); }
  void lay(const std::vector<std::pair<std::uint64_t, float>>& all) {
    std::uint64_t n = 0;
    for (const auto& [body, far] : all) {
      r_.w.mem.put<std::uint64_t>(at_ + 0x10 * n, body);
      r_.w.mem.put<float>(at_ + 0x10 * n + 0x8, far);
      ++n;
    }
    const std::uint64_t roster = r_.w.instance("characters");
    r_.w.mem.put<std::uint64_t>(roster + 0x20, at_);
    r_.w.mem.put<std::uint64_t>(roster + 0x28, at_ + 0x10 * n);
  }

 private:
  Running& r_;
  std::uint64_t at_;
};

// EldenNet's own thread, as the DLL runs it: ten readings a second, each a steady one.
struct OwnThread : Running {
  OwnThread() : Running({}, own_thread_options(), own_thread_backend({})) {
    start();
    w.world();
    run(2.0, 10);
    REQUIRE(state_of(*this, Group::World) == GroupState::Ok);
    REQUIRE(w.npcs.size() >= 3);
  }
  [[nodiscard]] std::size_t near() { return io.last().chars.size(); }
};

}  // namespace

// The reader runs beside the game, which fills its list of who is near anew and then sorts it: a reading may fall in
// between (Lodestar 55; K1150: a giant gone for a moment, and the words over him in his lap).
TEST_CASE("backend: a near list caught before it is sorted hides nobody") {
  OwnThread r;
  NearList list(r);
  list.lay({{r.w.npcs[0], 90.0f}, {r.w.npcs[1], 6.0f}, {r.w.npcs[2], 3.0f}});
  r.run(1.0, 10);
  REQUIRE(r.near() == 2);
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
}

TEST_CASE("backend: whoever is missing from the near list for a reading or two is still told, and then no more") {
  OwnThread r;
  NearList list(r);
  list.lay({{r.w.npcs[0], 2.0f}, {r.w.npcs[1], 4.0f}, {r.w.npcs[2], 6.0f}});
  r.run(1.0, 10);
  REQUIRE(r.near() == 3);
  SUBCASE("one of them") {
    list.lay({{r.w.npcs[0], 2.0f}, {r.w.npcs[2], 6.0f}});
    r.run(0.1, 10);
    CHECK(r.near() == 3);
    r.run(1.0, 10);
    CHECK(r.near() == 2);  // gone, and not told for good
  }
  SUBCASE("everybody") {
    list.lay({});
    r.run(0.1, 10);
    CHECK(r.near() == 3);
    r.run(1.0, 10);
    CHECK(r.near() == 0);
  }
}

TEST_CASE("backend: a near list caught as it is sorted tells nobody twice") {
  OwnThread r;
  NearList list(r);
  list.lay({{r.w.npcs[0], 2.0f}, {r.w.npcs[1], 4.0f}, {r.w.npcs[2], 6.0f}});
  r.run(1.0, 10);
  REQUIRE(r.near() == 3);
  // One is copied to a new place before whom it stood in for is put down again (Engine Support's reading).
  SUBCASE("beside each other") { list.lay({{r.w.npcs[0], 2.0f}, {r.w.npcs[2], 6.0f}, {r.w.npcs[2], 6.0f}}); }
  SUBCASE("somebody between them") {
    list.lay({{r.w.npcs[2], 6.0f}, {r.w.npcs[0], 2.0f}, {r.w.npcs[1], 4.0f}, {r.w.npcs[2], 1.0f}});
  }
  r.run(0.1, 10);
  const auto& chars = r.io.last().chars;
  CHECK(chars.size() == 3);
  std::set<std::uint64_t> who;
  for (const auto& c : chars) who.insert(c.handle.raw);
  CHECK(who.size() == chars.size());
}

TEST_CASE("backend: whatever a reading catches of the near list being made, the nearest are told, each once") {
  for (const std::size_t people : {std::size_t{12}, std::size_t{48}}) {  // fewer than a snapshot tells, and more
    CAPTURE(people);
    OwnThread r;
    r.w.crowd(people);
    std::vector<std::pair<std::uint64_t, float>> whole;
    const auto word = [&](std::uint64_t at) { return r.w.mem.get<std::uint64_t>(at); };
    for (std::size_t i = 0; i < people; ++i) {  // where the list says that they stand
      const float far = 2.0f + 0.75f * static_cast<float>(i);
      r.w.mem.put<float>(word(word(r.w.npcs[i] + 0x30) + 0x8) + 0x10, 100.0f + far);
      whole.emplace_back(r.w.npcs[i], far);
    }
    const std::size_t told = std::min<std::size_t>(people, own_thread_backend({}).keep);
    std::set<std::uint64_t> nearest;
    for (std::size_t i = 0; i < told; ++i) nearest.insert(word(r.w.npcs[i] + 0x8));
    NearList list(r);
    list.lay(whole);
    r.run(1.0, 10);
    REQUIRE(r.near() == told);
    std::mt19937 dice(people);
    const auto up_to = [&](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n)(dice); };
    std::array<int, 6> wrong{};
    int in_a_row = 0;
    for (int look = 0; look < 1500; ++look) {
      auto now = whole;
      const std::size_t how = in_a_row == 2 || up_to(2) != 0 ? 0 : 1 + up_to(4);
      in_a_row = how == 0 ? 0 : in_a_row + 1;
      if (how >= 2) std::shuffle(now.begin(), now.end(), dice);
      if (how == 1 || how == 3) now.resize(up_to(now.size()));  // not yet all of them, sorted or not
      if (how == 4) now[up_to(now.size() - 1)] = now[up_to(now.size() - 1)];
      if (how == 5) now[up_to(now.size() - 1)] = {0, 0.0f};
      list.lay(now);
      r.run(0.1, 10);
      std::set<std::uint64_t> who;
      for (const auto& c : r.io.last().chars) who.insert(c.handle.raw);
      if (who != nearest || r.near() != told) ++wrong[how];
    }
    for (std::size_t how = 0; how < wrong.size(); ++how) {
      CAPTURE(how);
      CHECK(wrong[how] == 0);
    }
    CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
  }
}

TEST_CASE("backend: one body that can't be read hides nobody behind it") {
  OwnThread r;
  NearList list(r);
  list.lay({{r.w.npcs[0], 2.0f}, {r.w.npcs[1], 4.0f}, {r.w.npcs[2], 6.0f}});
  r.run(1.0, 10);
  REQUIRE(r.near() == 3);
  r.w.mem.release(r.w.npcs[0]);  // the game has let go of it, and its list still names it
  r.run(0.1, 10);
  CHECK(r.near() == 2);
}

TEST_CASE("backend: real faults trip an optional group's breaker (L3), and a structural one makes the task inert") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  // The HUD's object freed under its static: every read faults.
  r.w.mem.release(r.w.instance("hud"));
  r.run(1.0, 60);
  CHECK(state_of(r, Group::Ui) == GroupState::Tripped);
  CHECK(r.task.backend().book().why(Group::Ui) == GroupWhy::Breaker);
  CHECK(r.io.count_life<Lifecycle::GroupTripped>() == 1);
  CHECK(r.task.status().state.load() == TaskState::Running);
  CHECK(r.io.last().player.has_value());
  CHECK(r.io.last().health.of(Group::Ui).state == GroupState::Tripped);
  // The probe's injection on world: every read faults, three snapshots trip it, and the task goes inert (L1).
  r.task.backend().reader().inject(Injection{Group::World, 1, 0x0000'0123'0000'0000ull});
  r.run(1.5, 60);
  CHECK(state_of(r, Group::World) == GroupState::Tripped);
  CHECK(r.task.status().state.load() == TaskState::Inert);
  CHECK(r.task.status().inert_why.load() == InertWhy::Structural);
  const std::uint64_t steps = r.io.steps;
  r.w.sys->tick(16'667);
  CHECK(r.io.steps == steps);  // no step of an inert task is told
  // Inert: the closure returns at once; nothing more is read.
  const auto& copier = static_cast<const FakeCopier&>(r.w.sys->copier());
  const std::uint64_t copies = copier.copies;
  r.run(2.0, 60);
  CHECK(copier.copies == copies);
}

TEST_CASE("backend: a manager's fields far into a large object are read by copies of their own") {
  WorldOptions o;
  o.far_roster = true;  // the roster is 0x12000 bytes, its fields 0x10000 bytes in; the layout says each is far
  Running r(o);
  r.start();
  REQUIRE(r.task.status().state.load() == TaskState::Running);
  const ClassLayout* roster = r.d.layout().find_class("characters");
  REQUIRE(roster != nullptr);
  CHECK(roster->copy_size == 0x8u);  // the first word alone, for the class's check
  CHECK(roster->far_bytes == 40);    // a pointer, a vector's two, a pointer and a number, each at a multiple of 8
  r.w.world();
  r.run(2.0, 60);
  const auto& s = r.io.last();
  // The world and the session read as they do from a near roster: the main player, the near list, the player set.
  CHECK(s.life.main_player);
  REQUIRE(s.player.has_value());
  Running plain;  // the same world with the roster's fields at its start
  plain.start();
  plain.w.world();
  plain.run(2.0, 60);
  CHECK(s.chars.size() == plain.io.last().chars.size());
  CHECK(s.chars.size() >= r.w.npcs.size());
  CHECK(state_of(r, Group::World) == GroupState::Ok);
  CHECK(state_of(r, Group::Session) == GroupState::Ok);
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
  // Back at the title the far pointer reads empty, as a near one does.
  r.w.title();
  r.run(0.5, 60);
  CHECK_FALSE(r.io.last().life.main_player);
  CHECK(r.io.last().chars.empty());
}

TEST_CASE("backend: a clock kept as runs of bits in one word reads by the layout's shift and width") {
  WorldOptions o;
  o.clock_bits = true;
  Running r(o);
  r.start();
  r.w.world();
  r.run(1.0, 60);
  REQUIRE(r.io.last().clock.has_value());
  CHECK(r.io.last().clock->h == 9);  // the word's other bits are all set: only the two runs are read
  CHECK(r.io.last().clock->m == 30);
  r.w.set_hour(17);
  r.run(0.3, 60);
  REQUIRE(r.io.last().clock.has_value());
  CHECK(r.io.last().clock->h == 17);
  CHECK(r.io.last().clock->m == 30);
  r.w.set_hour(25);  // five bits hold it; a day does not
  r.run(0.3, 60);
  CHECK(r.task.backend().book().breaker_total(Group::Place) >= 1);
  CHECK_FALSE(r.io.last().clock.has_value());
}

TEST_CASE("backend: per-tick plausibility: a camera that is no rotation, an hour past the day, a session not solo") {
  Running r;
  r.start();
  r.w.world();
  r.run(1.0, 60);
  const std::uint64_t view = r.w.mem.get<std::uint64_t>(r.w.instance("camera") + 0x8);
  // A camera that passed its checks is the snapshot's, for the journey's pictures' crop (S14.3.e).
  REQUIRE(r.io.last().camera.has_value());
  for (std::size_t i = 0; i < 16; ++i) CHECK(r.io.last().camera->view[i] == r.w.mem.get<float>(view + i * 4));
  CHECK(r.io.last().camera->fov_rad == r.w.mem.get<float>(view + 0x40));
  CHECK(r.task.status().view_ends[0] == 0.25f);  // the two behind the width, for the log
  CHECK(r.task.status().view_ends[1] == 2'000.0f);
  r.w.mem.put<float>(view + 0x40, 0.05f);  // a filmed scene's long lens is a camera as any
  r.run(0.3, 60);
  REQUIRE(r.io.last().camera.has_value());
  CHECK(r.io.last().camera->fov_rad == 0.05f);
  CHECK(r.task.backend().book().breaker_total(Group::Camera) == 0);
  r.w.mem.put<float>(view + 0x40, 5.0f);  // a field of view past 2.5 rad
  r.w.set_hour(25);
  r.run(0.3, 60);
  CHECK_FALSE(r.io.last().camera.has_value());  // one that failed them is none
  CHECK(r.task.backend().book().breaker_total(Group::Camera) >= 1);
  CHECK(r.task.backend().book().breaker_total(Group::Camera) <= 2);
  CHECK(r.task.backend().book().breaker_total(Group::Place) >= 1);
  CHECK(r.task.backend().book().breaker_total(Group::Place) <= 2);
  CHECK_FALSE(r.io.last().clock.has_value());
  CHECK(std::isnan(r.io.last().chars[0].bearing_deg));
  r.w.mem.put<float>(view + 0x40, 0.9f);
  r.w.set_hour(10);
  r.w.set_lobby(1);  // hosting: Dormant, the session and the lifecycle only
  r.run(0.3, 60);
  CHECK(r.io.last().session.lobby == en::proto::LobbyState::Hosting);
  CHECK_FALSE(r.io.last().player.has_value());
  CHECK(r.task.backend().last_mode() == ReadMode::Dormant);
  r.w.set_lobby(9);  // no value the layout names
  r.run(0.3, 60);
  CHECK(r.task.backend().book().breaker_total(Group::Session) >= 1);
}

TEST_CASE("backend: the first tick checks the group by name, and phase A's structural failure makes the task inert") {
  {
    FakeWorld w;
    w.layout.replace(w.layout.find("index = 2"), 9, "index = 3");
    const Discovery d = discovered(w);
    FakeIo io;
    GalTask task(*w.sys, d, io);
    REQUIRE(install_task(*w.sys, d, task).has_value());
    for (int i = 0; i < 5; ++i) w.sys->tick(kFrame);
    CHECK(task.status().state.load() == TaskState::Inert);
    CHECK(task.status().inert_why.load() == InertWhy::GroupMismatch);
    CHECK(task.status().group_found_at.load() == 2);
    CHECK(io.published == 0);
  }
  {
    FakeWorld w;
    w.set_lobby(9);
    const Discovery d = discovered(w);
    FakeIo io;
    GalTask task(*w.sys, d, io);
    REQUIRE(install_task(*w.sys, d, task).has_value());
    for (int i = 0; i < 12; ++i) w.sys->tick(kFrame);
    CHECK(task.status().state.load() == TaskState::Inert);
    CHECK(task.status().inert_why.load() == InertWhy::PhaseA);
    CHECK(task.backend().book().why(Group::Session) == GroupWhy::PhaseA);
    CHECK(io.count_life<Lifecycle::DataReady>() == 0);
  }
  {
    // No text tables: the text group waits alone, and the task runs on without it (L3).
    Running r(WorldOptions{true, 6, true, false});
    r.start();
    CHECK(r.task.status().state.load() == TaskState::Running);
    CHECK(state_of(r, Group::Text) == GroupState::Untested);
    CHECK(state_of(r, Group::Session) == GroupState::Ok);
  }
}

TEST_CASE("backend: a spent budget abandons the snapshot, and the next one carries gap") {
  BackendOptions tight;
  tight.budget = ReadBudget{24, 1u << 16};
  Running r(WorldOptions{}, TaskOptions{}, tight);
  r.start();
  r.w.world();
  r.run(1.0, 60);
  CHECK(r.task.status().abandoned.load() >= 1);
  CHECK(r.io.dropped >= 1);
  // Never a hard fault for it: a spent budget is the snapshot's, not a group's.
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
}

TEST_CASE("backend: a flag frame with too little left of the budget is given up, and its reading stands") {
  // What a reading without its flags takes, at the most.
  std::uint32_t most = 0;
  {
    TaskOptions none;
    none.flag_frame_every = 0;
    Running r(WorldOptions{}, none);
    r.start();
    r.w.world();
    for (int i = 0; i < 120; ++i) {
      r.run(1.0 / 60, 60);
      most = std::max(most, r.task.backend().reader().copies());
    }
  }
  REQUIRE(most > 32);
  // As much again and a few more: enough for the reading, too little for a walk as deep as any.
  BackendOptions tight;
  tight.budget = ReadBudget{most + 32, 256u << 10};
  Running r(WorldOptions{}, TaskOptions{}, tight);
  r.start();
  r.w.world();
  r.io.push_command(GameCommand{GameCommand::SetWatchFlags{1, watch({100, 1234001, 5000005})}});
  r.run(3.0, 60);
  const TaskStatus& st = r.task.status();
  CHECK(st.flags_short.load() >= 2);  // every fourth of some twelve readings
  CHECK(st.flag_frames.load() == 0);
  CHECK(st.abandoned.load() == 0);
  CHECK(st.snapshots.load() >= 10);
  CHECK_FALSE(r.io.last().gap);
  CHECK(r.task.backend().book().state(Group::Flags) == GroupState::Ok);
  // With room for it every flag frame is told and none is given up.
  Running roomy;
  roomy.start();
  roomy.w.world();
  roomy.io.push_command(GameCommand{GameCommand::SetWatchFlags{1, watch({100, 1234001, 5000005})}});
  roomy.run(3.0, 60);
  CHECK(roomy.task.status().flags_short.load() == 0);
  CHECK(roomy.task.status().flag_frames.load() >= 2);
}

namespace {
// The flags' tree in the fake world, of three groups: the root is 1234's node, 0's lies left of it and 5000's right.
struct FlagNodes {
  explicit FlagNodes(FakeWorld& world)
      : w(world), marks(w.instance("event_flags")), head(at(marks + 0x10)), root(at(head + 0x8)), left(at(root)),
        right(at(root + 0x10)) {}
  std::uint64_t at(std::uint64_t address) const { return w.mem.get<std::uint64_t>(address); }
  // A record like the one at `from`, in memory of its own.
  std::uint64_t copy(std::uint64_t from) {
    const std::uint64_t to = w.mem.alloc(0x30);
    for (std::uint32_t k = 0; k < 0x30; k += 8) w.mem.put<std::uint64_t>(to + k, at(from + k));
    return to;
  }
  // A node made anew elsewhere, with flags in a block of their own, one of them set. The old one stands as it did, and
  // is in no tree any more.
  void move(std::uint64_t& node, std::uint64_t link, std::initializer_list<std::uint32_t> set) {
    const std::uint64_t block = w.mem.alloc(125);
    for (const std::uint32_t k : set) {
      const auto byte = w.mem.get<std::uint8_t>(block + k / 8);
      w.mem.put<std::uint8_t>(block + k / 8, static_cast<std::uint8_t>(byte | (1u << (7 - k % 8))));
    }
    node = copy(node);
    w.mem.put<std::uint32_t>(node + 0x1C, 2);  // the value is the block's address
    w.mem.put<std::uint64_t>(node + 0x20, block);
    w.mem.put<std::uint64_t>(link, node);
  }

  FakeWorld& w;
  std::uint64_t marks, head, root, left, right;
};
}  // namespace

TEST_CASE("backend: a flag's node is remembered, and believed only for as long as the game's tree still has it") {
  // How the game may leave the nodes of 0 and 5000 behind.
  enum class Left { Overwritten, Unreadable, AnewWithHead, AnewWithRoot, AnewWithCount, AnewWorld, Standing };
  for (const Left how : {Left::Overwritten, Left::Unreadable, Left::AnewWithHead, Left::AnewWithRoot,
                         Left::AnewWithCount, Left::AnewWorld, Left::Standing}) {
    // Three groups are watched, and one a frame, in its turn, is looked for from the root: at each of the three turns.
    for (int turn = 0; turn < 3; ++turn) {
      CAPTURE(static_cast<int>(how));
      CAPTURE(turn);
      Running r;
      r.start();
      r.w.world();
      r.io.push_command(GameCommand{GameCommand::SetWatchFlags{1, watch({100, 101, 1234001, 5000005})}});
      // Each flag frame of so many seconds (there is one a second): how many tell the old flags, how many the new.
      int old_told = 0, new_told = 0, last_old = 0;
      const auto frames = [&](double seconds) {
        old_told = new_told = last_old = 0;
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
          const std::uint64_t before = r.io.published;
          r.run(1.0 / 60, 60);
          if (r.io.published == before) continue;
          CHECK(r.io.last().health.of(Group::Flags).faults == 0);
          if (!r.io.last().flags) continue;
          const auto& f = *r.io.last().flags;
          CHECK(f.bits.test(0));
          CHECK(f.bits.test(1) == f.bits.test(3));  // never some of the old and some of the new
          (f.bits.test(3) ? new_told : old_told) += 1;
          if (!f.bits.test(3)) last_old = old_told + new_told;
        }
      };
      frames(4.0 + turn);
      REQUIRE(old_told >= 3);
      REQUIRE(new_told == 0);
      FlagNodes n(r.w);
      const std::uint64_t old_left = n.left, old_right = n.right;
      n.move(n.left, n.root, {100, 101});
      n.move(n.right, n.root + 0x10, {5});
      for (const std::uint64_t old : {old_left, old_right}) {
        if (how == Left::Overwritten) r.w.mem.put<std::uint32_t>(old + 0x18, 77);
        if (how == Left::Unreadable) r.w.mem.release(old);
      }
      if (how == Left::AnewWithHead) {
        const std::uint64_t head = n.copy(n.head);
        for (const std::uint64_t node : {n.left, n.right}) {
          r.w.mem.put<std::uint64_t>(node, head);
          r.w.mem.put<std::uint64_t>(node + 0x10, head);
        }
        r.w.mem.put<std::uint64_t>(n.marks + 0x10, head);
      }
      if (how == Left::AnewWithRoot) r.w.mem.put<std::uint64_t>(n.head + 0x8, n.copy(n.root));
      if (how == Left::AnewWithCount) r.w.mem.put<std::uint64_t>(n.marks + 0x18, 4);
      if (how == Left::AnewWorld) {
        r.w.title();
        r.run(1.0, 60);
        r.w.world();
      }
      frames(6.0);
      CHECK(new_told >= 2);
      // Told by the memory or the tree itself, at the next frame; where neither says anything, by the turns.
      CHECK(last_old <= (how == Left::Standing ? 2 : 0));
      CHECK(r.task.backend().book().state(Group::Flags) == GroupState::Ok);
      CHECK(r.task.status().abandoned.load() == 0);
    }
  }
}

TEST_CASE("backend: a flag set in the game is told at the next flag frame, its node remembered") {
  Running r;
  r.start();
  r.w.world();
  r.io.push_command(GameCommand{GameCommand::SetWatchFlags{1, watch({100, 1234001, 5000005})}});
  r.run(3.0, 60);
  for (int i = 0; i < 6; ++i) {
    CAPTURE(i);
    const bool on = i % 2 == 0;
    r.w.set_flag(1234001, on);
    r.w.set_flag(5000005, !on);
    r.run(1.25, 60);
    REQUIRE(r.io.last_flags.has_value());
    CHECK(r.io.last_flags->bits.test(1) == on);
    CHECK(r.io.last_flags->bits.test(2) == !on);
  }
}

TEST_CASE("backend: the render feed follows the tracked characters every frame") {
  Running r;
  r.start();
  r.w.world();
  r.run(0.5, 60);
  GameCommand::SetTracked tracked;
  REQUIRE(tracked.handles.try_push_back(en::proto::ChrHandle{r.w.npc_handles[1]}));
  REQUIRE(tracked.handles.try_push_back(en::proto::ChrHandle{0x1234}));
  r.io.push_command(GameCommand{tracked});
  const std::uint64_t before = r.io.renders;
  r.run(0.5, 60);
  CHECK(r.io.renders - before >= 29);
  REQUIRE(r.io.render.heads.size() == 2);
  CHECK(r.io.render.heads[0].present);
  CHECK(r.io.render.heads[0].pos[0] == doctest::Approx(107.0));
  CHECK(r.io.render.self_ok);  // the Tarnished's own feet beside them
  CHECK(r.io.render.self[0] == doctest::Approx(100.0));
  CHECK_FALSE(r.io.render.heads[1].present);
  CHECK(r.io.render.camera_ok);
  // The camera is this frame's, not the last snapshot's (four a second): it turns, and the very next feed has it. One
  // that is no rotation (a scene's cut, half written) is no camera for that frame alone, and no fault of the group's.
  const std::uint64_t snapshots = r.task.status().snapshots.load();
  const auto turn = [&](float right_x, float right_z, float fov) {
    r.w.mem.put<float>(r.w.view + 0x0, right_x);
    r.w.mem.put<float>(r.w.view + 0x8, right_z);
    r.w.mem.put<float>(r.w.view + 0x20, -right_z);
    r.w.mem.put<float>(r.w.view + 0x28, right_x);
    r.w.mem.put<float>(r.w.view + 0x40, fov);
    r.w.sys->tick(kFrame);
  };
  turn(0.6f, 0.8f, 0.7f);
  CHECK(r.io.render.camera_ok);
  CHECK(r.io.render.view[8] == doctest::Approx(-0.8));
  CHECK(r.io.render.fov_rad == doctest::Approx(0.7));
  turn(0.6f, 0.0f, 0.7f);
  CHECK_FALSE(r.io.render.camera_ok);
  turn(1.0f, 0.0f, 0.9f);
  CHECK(r.io.render.camera_ok);
  CHECK(r.io.render.view[8] == doctest::Approx(0.0));
  CHECK(r.task.status().snapshots.load() - snapshots <= 1);  // all within a snapshot's time
  CHECK(r.task.backend().book().breaker_total(Group::Camera) == 0);
  // Gone since the snapshot (freed): simply not present, and no fault is counted; another character at its address
  // (its handle differs) is not taken for it.
  r.w.mem.release(r.w.npcs[1]);
  const auto gt = en::proto::GameThread::issue();
  en::proto::RenderFeed feed;
  const en::proto::ChrHandle want[] = {en::proto::ChrHandle{r.w.npc_handles[1]}, en::proto::ChrHandle{r.w.npc_handles[2]}};
  r.w.mem.put<std::uint64_t>(r.w.npcs[2] + 0x8, 0x5151);
  REQUIRE(r.task.backend().render_feed(gt, want, feed).has_value());
  REQUIRE(feed.heads.size() == 2);
  CHECK_FALSE(feed.heads[0].present);
  CHECK_FALSE(feed.heads[1].present);
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
  // The Tarnished gone since the snapshot, as a world is unmade: no place, and no fault either.
  CHECK(feed.self_ok);
  r.w.mem.release(r.w.player);
  REQUIRE(r.task.backend().render_feed(gt, want, feed).has_value());
  CHECK_FALSE(feed.self_ok);
  CHECK(feed.self == std::array<float, 3>{});
  CHECK(r.task.backend().book().breaker_total(Group::Player) == 0);
}

// The joints of somebody of the common body: the way from the character to their table, and its two top rows.
struct Joints {
  Joints(FakeWorld& w, std::uint64_t who, float x, float y, float z) : mem(w.mem) {
    const std::uint64_t figure = mem.alloc(0x20), pose = mem.alloc(0x30);
    at = mem.alloc(0xD0);
    mem.put<std::uint32_t>(who + 0x14, 0);
    mem.put<std::uint64_t>(who + 0x70, figure);
    mem.put<std::uint64_t>(figure + 0x18, pose);
    mem.put<std::uint64_t>(pose + 0x28, at);
    row(0x60, x, y - 0.105f, z);
    row(0x90, x, y, z);
  }
  // A joint turned a quarter about the upright.
  void row(std::uint64_t off, float x, float y, float z) {
    const std::array<float, 12> r = {0, 0, 1, x, 0, 1, 0, y, -1, 0, 0, z};
    for (std::size_t i = 0; i < r.size(); ++i) mem.put<float>(at + off + 4 * i, r[i]);
  }
  FakeMemory& mem;
  std::uint64_t at = 0;
};

TEST_CASE("backend: the render feed tells where a common body's head is, by its own pose, and only what can be one") {
  WorldOptions wo;
  wo.joints = true;
  BackendOptions leads;
  leads.joint_leads = true;
  DiscoveryOptions dev;
  dev.mode = LayoutMode::Dev;
  Running r(wo, {}, leads, dev);
  r.start();
  r.w.world();
  r.run(0.5, 60);
  const std::uint64_t who = r.w.npcs[1];
  const auto gt = en::proto::GameThread::issue();
  const en::proto::ChrHandle want[] = {en::proto::ChrHandle{r.w.npc_handles[1]}};
  en::proto::RenderFeed feed;
  std::string_view ended;  // how the last look did: one look a frame for each, counted for the log
  const auto told = [&]() -> std::optional<std::array<float, 3>> {
    const JointCounts before = r.task.backend().joint_looks();
    REQUIRE(r.task.backend().render_feed(gt, want, feed).has_value());
    REQUIRE(feed.heads.size() == 1);
    REQUIRE(feed.heads[0].present);  // the place on the ground stays, whatever becomes of the head
    std::size_t looks = 0;
    for (std::size_t i = 0; i < kJointLooks; ++i) {
      if (r.task.backend().joint_looks()[i] == before[i]) continue;
      ++looks;
      ended = to_string(static_cast<JointLook>(i));
    }
    REQUIRE(looks == 1);
    return feed.heads[0].joint_known ? std::optional(feed.heads[0].joint) : std::nullopt;
  };
  CHECK_FALSE(told().has_value());
  CHECK(ended == "other_body");
  r.w.mem.put<std::uint32_t>(who + 0x14, 0);
  CHECK_FALSE(told().has_value());  // of the common body, and none made yet: the way leads nowhere
  CHECK(ended == "no_table");
  const std::array<float, 3> feet = feed.heads[0].pos;
  const float x = feet[0], y = feet[1], z = feet[2];
  Joints j(r.w, who, x + 0.1f, y + 1.48f, z);
  REQUIRE(told().has_value());
  CHECK((*told())[0] == doctest::Approx(x + 0.1f));
  CHECK((*told())[1] == doctest::Approx(y + 1.48f));
  CHECK((*told())[2] == doctest::Approx(z));
  CHECK(feed.heads[0].crown_m == doctest::Approx(0.2f));
  // They sit down: the words come down with the head at the next frame.
  const auto put = [&](float dx, float up, float neck = 0.105f) {
    j.row(0x60, x + dx, y + up - neck, z);
    j.row(0x90, x + dx, y + up, z);
  };
  put(0.0f, 0.65f);
  CHECK((*told())[1] == doctest::Approx(y + 0.65f));
  // What stands there is no neck and head of somebody at that place: too near each other or too far, over the roof,
  // under the ground, or somebody else's.
  struct Odd {
    float dx, up, neck;
    std::string_view why;
  };
  for (const Odd& o : {Odd{0.0f, 1.48f, 0.05f, "neck"}, Odd{0.0f, 1.48f, 0.3f, "neck"}, Odd{0.0f, 2.6f, 0.105f, "height"},
                       Odd{0.0f, 0.1f, 0.105f, "height"}, Odd{1.4f, 1.48f, 0.105f, "aside"}}) {
    CAPTURE(o.dx);
    CAPTURE(o.up);
    CAPTURE(o.neck);
    put(o.dx, o.up, o.neck);
    CHECK_FALSE(told().has_value());
    CHECK(ended == o.why);
  }
  put(0.0f, 1.48f);
  REQUIRE(told().has_value());
  CHECK(ended == "good");
  CHECK(r.task.backend().joint_seen() == JointSeen{1000, 1000, 1000, 0, 105, 1480, 1400});  // the last that was refused
  SUBCASE("somebody drawn taller and broader than the common body has a head as well") {
    const std::array<float, 12> wide = {0.12f, 0, 1.08f, x, 0, 1.15f, 0, y + 1.48f, -0.96f, 0, 0, z};
    for (std::size_t i = 0; i < wide.size(); ++i) r.w.mem.put<float>(j.at + 0x90 + 4 * i, wide[i]);
    REQUIRE(told().has_value());
    CHECK((*told())[1] == doctest::Approx(y + 1.48f));
  }
  SUBCASE("a row that holds nothing") {
    for (const std::size_t i : {0u, 1u, 2u}) r.w.mem.put<float>(j.at + 0x90 + 4 * i, 0.0f);
    CHECK_FALSE(told().has_value());
    CHECK(ended == "no_turn");
    CHECK(r.task.backend().joint_seen()[0] == 0);
    CHECK(r.task.backend().joint_seen()[1] == 1000);
  }
  SUBCASE("a number that is none") {
    r.w.mem.put<float>(j.at + 0x90 + 28, std::numeric_limits<float>::quiet_NaN());
    CHECK_FALSE(told().has_value());
  }
  SUBCASE("a body that the layout doesn't tell of") {
    r.w.mem.put<std::uint32_t>(who + 0x14, 4490);
    CHECK_FALSE(told().has_value());
    CHECK(ended == "other_body");
  }
  SUBCASE("a giant's joints are counted another way, and what holds for him is his own") {
    r.w.mem.put<std::uint32_t>(who + 0x14, 4711);
    CHECK_FALSE(told().has_value());  // no turn in the rows that are his
    CHECK(ended == "no_turn");
    j.row(0x30, x + 1.2f, y + 5.8f, z);
    j.row(0x00, x + 2.0f, y + 6.3f, z);  // bent forward: far in front of the feet, and higher than anybody else's head
    REQUIRE(told().has_value());
    CHECK((*told())[0] == doctest::Approx(x + 2.0f));
    CHECK((*told())[1] == doctest::Approx(y + 6.3f));
    CHECK(feed.heads[0].crown_m == doctest::Approx(1.1f));
    j.row(0x00, x + 1.2f, y + 5.905f, z);  // the neck of somebody of common build is none for him
    CHECK_FALSE(told().has_value());
    CHECK(ended == "neck");
  }
  SUBCASE("the way ends") {
    r.w.mem.release(j.at);
    CHECK_FALSE(told().has_value());
    CHECK(r.task.backend().book().breaker_total(Group::World) == 0);  // nobody's fault: only the height of words
  }
  SUBCASE("without the leave to use leads, a lead tells nothing") {
    Running plain(wo, {}, {}, dev);
    plain.start();
    plain.w.world();
    plain.run(0.5, 60);
    const en::proto::ChrHandle one[] = {en::proto::ChrHandle{plain.w.npc_handles[1]}};
    REQUIRE(plain.task.backend().render_feed(gt, one, feed).has_value());
    const std::array<float, 3> at = feed.heads[0].pos;
    const Joints there(plain.w, plain.w.npcs[1], at[0], at[1] + 1.48f, at[2]);
    REQUIRE(plain.task.backend().render_feed(gt, one, feed).has_value());
    CHECK(feed.heads[0].present);
    CHECK_FALSE(feed.heads[0].joint_known);
    CHECK(plain.task.backend().joint_looks() == JointCounts{});  // no look at all, and so no line in the log
  }
}

// The outline of the Tarnished, for a screen that stands in the world behind them (proposal 0024 §11): every rod of a
// body of their build, in the layout's order, or none at all.
TEST_CASE(
    "backend: the Tarnished's own outline is told whole while it is asked for, and not at all where a part is off") {
  WorldOptions wo;
  wo.joints = true;
  BackendOptions leads;
  leads.joint_leads = true;
  DiscoveryOptions dev;
  dev.mode = LayoutMode::Dev;
  Running r(wo, {}, leads, dev);
  r.start();
  r.w.world();
  r.run(0.5, 60);
  const auto gt = en::proto::GameThread::issue();
  ErBackend& b = r.task.backend();
  en::proto::RenderFeed feed;
  std::string_view ended;
  const auto rods = [&] {
    const FigureCounts before = b.figure_looks();
    REQUIRE(b.render_feed(gt, {}, feed).has_value());
    REQUIRE(feed.self_ok);  // where they stand is told whatever becomes of the outline
    ended = "none";
    for (std::size_t i = 0; i < kFigureLooks; ++i) {
      if (b.figure_looks()[i] != before[i]) ended = to_string(static_cast<FigureLook>(i));
    }
    return feed.figure.size();
  };
  REQUIRE(rods() == 0);
  const float x = feed.self[0], y = feed.self[1], z = feed.self[2];
  Joints j(r.w, r.w.player, x, y + 1.48f, z);
  const auto pose = [&] {
    j.row(0x00, x + 0.1f, y + 0.45f, z);  // a knee, the pelvis, the neck and the head
    j.row(0x30, x, y + 0.9f, z);
    j.row(0x60, x, y + 1.375f, z);
    j.row(0x90, x, y + 1.48f, z);
  };
  pose();
  CHECK(rods() == 0);  // nobody asked
  CHECK(ended == "none");
  GameCommand::SetTracked ask;
  ask.figure = true;
  REQUIRE(b.apply(gt, GameCommand{ask}).has_value());
  REQUIRE(rods() == 3);
  CHECK(ended == "good");
  // From the neck to the head, and 50 mm on past it.
  CHECK(feed.figure[0].a[1] == doctest::Approx(y + 1.375f));
  CHECK(feed.figure[0].b[1] == doctest::Approx(y + 1.53f));
  CHECK(feed.figure[0].radius == doctest::Approx(0.17f));
  CHECK(feed.figure[1].a[1] == doctest::Approx(y + 0.9f));
  CHECK(feed.figure[1].b[1] == doctest::Approx(y + 1.375f));
  CHECK(feed.figure[2].b[1] < y + 0.25f);  // on from the knee, down to the ground

  SUBCASE("a part longer than a body has one") {
    j.row(0x90, x, y + 1.8f, z);
    CHECK(rods() == 0);
    CHECK(ended == "length");
    pose();
    CHECK(rods() == 3);
  }
  SUBCASE("a row that holds no place") {
    for (std::size_t i = 0; i < 12; ++i) r.w.mem.put<float>(j.at + 4 * i, 0.0f);
    CHECK(rods() == 0);
    CHECK(ended == "no_place");
  }
  SUBCASE("somebody else's place") {
    for (const std::uint64_t off : {0x00u, 0x30u, 0x60u, 0x90u}) {
      const float up = off == 0x00 ? 0.45f : off == 0x30 ? 0.9f : off == 0x60 ? 1.375f : 1.48f;
      j.row(off, x + 9.0f, y + up, z);
    }
    CHECK(rods() == 0);
    CHECK(ended == "far");
  }
  SUBCASE("a body of another build has none") {
    r.w.mem.put<std::uint32_t>(r.w.player + 0x14, 4711);
    CHECK(rods() == 0);
    CHECK(ended == "none");
  }
  SUBCASE("the table gone") {
    r.w.mem.release(j.at);
    CHECK(rods() == 0);
    CHECK(ended == "no_place");
    CHECK(b.book().breaker_total(Group::World) == 0);  // nobody's fault
  }
  SUBCASE("and no more once nobody asks") {
    REQUIRE(b.apply(gt, GameCommand{GameCommand::SetTracked{}}).has_value());
    CHECK(rods() == 0);
  }
}

// The way a body faces, for the file that turns somebody (O261): where it stands, and the words that show it is theirs.
TEST_CASE("backend: where a body's facing stands, with its guards, and nothing where it isn't a standing body's") {
  WorldOptions wo;
  wo.joints = true;
  BackendOptions leads;
  leads.joint_leads = true;
  DiscoveryOptions dev;
  dev.mode = LayoutMode::Dev;
  Running r(wo, {}, leads, dev);
  r.start();
  r.w.world();
  r.run(0.5, 60);
  FakeMemory& mem = r.w.mem;
  const std::uint64_t who = r.w.npcs[1];
  const std::uint64_t parts = mem.get<std::uint64_t>(who + 0x30), motion = mem.get<std::uint64_t>(parts + 0x8);
  const en::proto::ChrHandle handle{r.w.npc_handles[1]};
  const auto turn = [&](std::array<float, 4> q) {
    for (std::size_t i = 0; i < 4; ++i) mem.put<float>(motion + 4 * i, q[i]);
  };
  const auto gt = en::proto::GameThread::issue();
  const auto told = [&] { return r.task.backend().body_facing(gt, handle); };
  turn({0, 0.6f, 0, 0.8f});
  const auto f = told();
  REQUIRE(f.has_value());
  CHECK(f->guard[0] == BodyFacing::Word{who + 0x8, handle.raw});
  CHECK(f->guard[1] == BodyFacing::Word{who + 0x30, parts});
  CHECK(f->guard[2] == BodyFacing::Word{parts + 0x8, motion});
  CHECK(f->address == motion);
  CHECK(f->is == std::array<float, 4>{0, 0.6f, 0, 0.8f});
  en::proto::RenderFeed feed;
  const en::proto::ChrHandle want[] = {handle};
  REQUIRE(r.task.backend().render_feed(gt, want, feed).has_value());
  CHECK(f->feet == feed.heads[0].pos);
  CHECK(feed.heads[0].way_known);  // which way they look, for what stands beside them
  CHECK(feed.heads[0].way == doctest::Approx(2 * std::atan2(0.6f, 0.8f)));
  // How high the head is: of the common body, once it has a pose, and of no other.
  CHECK_FALSE(f->head_m.has_value());
  const float x = f->feet[0], y = f->feet[1], z = f->feet[2];
  const std::uint32_t model = mem.get<std::uint32_t>(who + 0x14);
  mem.put<std::uint32_t>(who + 0x14, 0);
  CHECK_FALSE(told()->head_m.has_value());
  Joints j(r.w, who, x, y + 1.48f, z);
  CHECK(told()->head_m.value_or(0) == doctest::Approx(1.48f));
  j.row(0x60, x, y + 0.545f, z);
  j.row(0x90, x, y + 0.65f, z);
  CHECK(told()->head_m.value_or(0) == doctest::Approx(0.65f));
  mem.put<std::uint32_t>(who + 0x14, model);
  CHECK_FALSE(told()->head_m.has_value());

  turn({0.5f, 0.5f, 0.5f, 0.5f});  // lying, or carried
  CHECK_FALSE(told().has_value());
  REQUIRE(r.task.backend().render_feed(gt, want, feed).has_value());
  CHECK(feed.heads[0].present);
  CHECK_FALSE(feed.heads[0].way_known);
  turn({0, 0, 0, 0});  // nothing there
  CHECK_FALSE(told().has_value());
  turn({0, 1, 0, 0});
  CHECK(told().has_value());
  CHECK_FALSE(r.task.backend().body_facing(gt, en::proto::ChrHandle{0x5151}).has_value());  // nobody the snapshot found
  mem.put<std::uint64_t>(who + 0x8, 0x5151);  // somebody else stands there by now
  CHECK_FALSE(told().has_value());
  mem.put<std::uint64_t>(who + 0x8, handle.raw);
  CHECK(told().has_value());
  mem.release(motion);
  CHECK_FALSE(told().has_value());
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);  // nobody's fault
}

// Lodestar's round 60: two bodies whose rows are known in a table of the body's own axes alone. What is drawn over the
// head needs the world's: the place in the table, turned as the body is turned and put where it stands.
TEST_CASE("backend: a head whose place is told in the body's own axes is brought into the world by the body's turn") {
  WorldOptions wo;
  wo.joints = true;
  BackendOptions leads;
  leads.joint_leads = true;
  DiscoveryOptions dev;
  dev.mode = LayoutMode::Dev;
  Running r(wo, {}, leads, dev);
  r.start();
  r.w.world();
  r.run(0.5, 60);
  FakeMemory& mem = r.w.mem;
  const std::uint64_t who = r.w.npcs[1], figure = mem.alloc(0x20), rig = mem.alloc(0x20), table = mem.alloc(0x90);
  const std::uint64_t motion = mem.get<std::uint64_t>(mem.get<std::uint64_t>(who + 0x30) + 0x8);
  mem.put<std::uint32_t>(who + 0x14, 4712);
  mem.put<std::uint64_t>(who + 0x70, figure);
  mem.put<std::uint64_t>(figure + 0x10, rig);
  mem.put<std::uint64_t>(rig + 0x18, table);
  const auto row = [&](std::uint32_t k, std::array<float, 3> at, float size = 1.0f, float w = 1.0f) {
    const std::array<float, 12> v = {at[0], at[1], at[2], 1, 0, 0, 0, w, size, size, size, 1};
    for (std::size_t i = 0; i < v.size(); ++i) mem.put<float>(table + 0x30 * k + 4 * i, v[i]);
  };
  const auto turn = [&](std::array<float, 4> q) {
    for (std::size_t i = 0; i < 4; ++i) mem.put<float>(motion + 4 * i, q[i]);
  };
  const auto gt = en::proto::GameThread::issue();
  const en::proto::ChrHandle want[] = {en::proto::ChrHandle{r.w.npc_handles[1]}};
  en::proto::RenderFeed feed;
  std::string_view ended;
  const auto told = [&]() -> std::optional<std::array<float, 3>> {
    const JointCounts before = r.task.backend().joint_looks();
    REQUIRE(r.task.backend().render_feed(gt, want, feed).has_value());
    REQUIRE(feed.heads[0].present);
    for (std::size_t i = 0; i < kJointLooks; ++i) {
      if (r.task.backend().joint_looks()[i] != before[i]) ended = to_string(static_cast<JointLook>(i));
    }
    return feed.heads[0].joint_known ? std::optional(feed.heads[0].joint) : std::nullopt;
  };
  // The head 1.4 m in front of the feet and 5.5 over them, the neck three quarters of a metre behind and under it.
  row(1, {0.2f, 4.97f, 0.87f});
  row(2, {0.2f, 5.5f, 1.4f});
  turn({0, 0, 0, 1});
  REQUIRE(told().has_value());
  const std::array<float, 3> feet = feed.heads[0].pos;
  const auto stands_at = [&](float x, float up, float z) {
    const auto at = told();
    REQUIRE(at.has_value());
    CHECK((*at)[0] - feet[0] == doctest::Approx(x).epsilon(0.001));
    CHECK((*at)[1] - feet[1] == doctest::Approx(up).epsilon(0.001));
    CHECK((*at)[2] - feet[2] == doctest::Approx(z).epsilon(0.001));
    CHECK(ended == "good");
  };
  stands_at(0.2f, 5.5f, 1.4f);
  CHECK(feed.heads[0].crown_m == doctest::Approx(1.125f));
  // A quarter about the upright: what was in front lies along x now, and what was at the right behind.
  const float half = std::sqrt(0.5f);
  turn({0, half, 0, half});
  stands_at(1.4f, 5.5f, -0.2f);
  turn({0, 1, 0, 0});  // half round
  stands_at(-0.2f, 5.5f, -1.4f);
  turn({0, -half, 0, half});  // a quarter the other way
  stands_at(-1.4f, 5.5f, 0.2f);
  turn({half, 0, 0, half});  // on his face: the head is no head there, for it lies under the ground
  CHECK_FALSE(told().has_value());
  CHECK(ended == "height");
  turn({0, 0, 0, 1});
  SUBCASE("a body whose turn is none") {
    turn({0, 0, 0, 0});
    CHECK_FALSE(told().has_value());
    CHECK(ended == "no_turn");
  }
  SUBCASE("a row that holds nothing") {
    row(2, {0.2f, 5.5f, 1.4f}, 1.0f, 0.0f);
    CHECK_FALSE(told().has_value());
    CHECK(ended == "no_turn");
    row(2, {0.2f, 5.5f, 1.4f}, 0.0f);
    CHECK_FALSE(told().has_value());
    CHECK(ended == "no_turn");
  }
  SUBCASE("somebody else's neck") {
    row(1, {0.2f, 5.4f, 1.4f});
    CHECK_FALSE(told().has_value());
    CHECK(ended == "neck");
  }
  SUBCASE("a number that is none") {
    row(2, {0.2f, std::numeric_limits<float>::quiet_NaN(), 1.4f});
    CHECK_FALSE(told().has_value());
  }
  SUBCASE("no such table: the other one isn't asked in its place") {
    mem.put<std::uint64_t>(figure + 0x10, 0);
    CHECK_FALSE(told().has_value());
    CHECK(ended == "no_table");
  }
  CHECK(r.task.backend().book().breaker_total(Group::World) == 0);
}

TEST_CASE("backend: a replaced watch list goes back to the core, never freed on the game thread (C5)") {
  Running r;
  r.start();
  auto first = watch({100});
  std::weak_ptr<const std::vector<std::uint32_t>> first_weak = first;
  r.io.push_command(GameCommand{GameCommand::SetWatchFlags{1, std::move(first)}});
  r.w.sys->tick(kFrame);
  r.io.push_command(GameCommand{GameCommand::SetWatchFlags{2, watch({100, 200})}});
  r.w.sys->tick(kFrame);
  REQUIRE(r.io.retired_count == 1);
  CHECK(r.io.retired[0]->size() == 1);
  CHECK_FALSE(first_weak.expired());  // the core holds it now, and frees it on its own thread
  r.io.retired[0].reset();
  CHECK(first_weak.expired());
}

TEST_CASE("backend: the world's leads alone read through a layout that places them and little else") {
  // As the game's layout stands after the sixteenth read-only round: the items' statics, the characters manager's
  // far fields, a character's parts with the health and the position, the near list's element, the game's state's
  // slot, the flags; no other class. Discovery is not ready to start, and the world's and the player's groups are
  // not live; the backend reads their leads alone.
  WorldOptions wo;
  wo.far_roster = true;
  FakeWorld w(wo);
  w.world();
  const auto cut = [&](std::initializer_list<std::string_view> classes) {
    std::string layout;
    bool keep = true;
    for (std::size_t at = 0; at < w.layout.size();) {
      const std::size_t end = std::min(w.layout.find('\n', at), w.layout.size() - 1) + 1;
      const std::string_view line(w.layout.data() + at, end - at);
      if (line.starts_with("[")) {
        keep = !line.starts_with("[class.") && !line.starts_with("[gear]");  // the gear's places go with the sheet
        for (const std::string_view c : classes) {
          keep = keep || (c == "player_data" && line.starts_with("[gear]")) || line.starts_with("[class." + std::string(c) + "]") ||
                 line.starts_with("[class." + std::string(c) + ".");
        }
      }
      if (keep) layout.append(line);
      at = end;
    }
    return layout;
  };
  const std::string layout = cut({"characters", "near_entry", "character", "player_character", "character_parts",
                                  "vitals", "motion", "game_state", "event_flags", "flag_node", "world_clock",
                                  "save_data", "player_data", "item_id", "loading", "menus", "popup", "camera",
                                  "view"});
  REQUIRE(layout.find("[class.vitals]") != std::string::npos);
  REQUIRE(layout.find("[class.player_character]") != std::string::npos);  // since the twenty-third round: the lock
  REQUIRE(layout.find("[class.menus]") != std::string::npos);  // since the twenty-fifth round: the open kinds
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
  if (!d.has_value()) {
    for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
  }
  REQUIRE(d.has_value());
  CHECK_FALSE(d->report().ready);
  ErBackend backend(*w.sys, *d);
  CHECK_FALSE(backend.inert());
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  const std::uint64_t game = w.instance("game_state");
  const std::uint64_t parts = w.mem.get<std::uint64_t>(w.player + 0x30);
  const std::uint64_t vitals = w.mem.get<std::uint64_t>(parts + 0x0), motion = w.mem.get<std::uint64_t>(parts + 0x8);
  w.mem.put<std::int32_t>(game + 0x8, 6);
  w.mem.put<std::int32_t>(vitals + 0x0, 812);
  w.mem.put<std::int32_t>(vitals + 0x4, 1450);
  const auto n = static_cast<std::uint32_t>(w.npcs.size());
  REQUIRE(n >= 3);
  ErBackend::WorldAlone a = backend.world_alone(gt);
  CHECK(a.lacks == 0);
  CHECK(a.state);
  REQUIRE(a.save_slot.has_value());
  CHECK(*a.save_slot == 6);
  CHECK(a.characters);
  CHECK(a.player);
  REQUIRE(a.hp.has_value());
  CHECK(a.hp->cur == 812);
  CHECK(a.hp->max == 1450);
  REQUIRE(a.pos.has_value());
  CHECK((*a.pos)[0] == w.mem.get<float>(motion + 0x10));
  CHECK((*a.pos)[2] == w.mem.get<float>(motion + 0x18));
  CHECK(a.list);
  CHECK(a.near_all == n);
  CHECK(a.near_read == n);
  CHECK(a.near_chr == n);
  CHECK(a.near_distance == n);
  CHECK(a.near_rising == n);
  // A character's other fields, where asked for (the nineteenth round): each through the layout's own field, counted
  // over the list's characters that are not the main player, and none kept.
  using WA = ErBackend::WorldAlone;
  CHECK(a.fields_bound == (WA::kHandle | WA::kParam | WA::kModel | WA::kEntity | WA::kTeam | WA::kDead |
                           WA::kOnScreen | WA::kType | WA::kBlock));
  CHECK_FALSE(a.fields);
  CHECK(a.near_object == 0);
  for (std::uint32_t i = 0; i < n; ++i) {
    const std::uint64_t c = w.npcs[i];
    const std::uint32_t kind = 20'000'000 + 10'000 * (i / 2);
    w.mem.put<std::uint64_t>(c + 0x8, 0x00A0'0000'0000'1000ull + i);
    w.mem.put<std::uint32_t>(c + 0x10, kind);
    w.mem.put<std::uint32_t>(c + 0x14, i == 0 ? 7 : kind / 10'000);  // one whose model is not its kind's
    w.mem.put<std::uint32_t>(c + 0x18, i == 1 ? 0 : 5000 + i);       // one placed by no map
    w.mem.put<std::uint8_t>(c + 0x20, i == 0 ? 3 : 6);
    w.mem.put<std::uint8_t>(c + 0x21, static_cast<std::uint8_t>((i == 2 ? 0x20 : 0) | (i < 2 ? 0x02 : 0)));
    w.mem.put<std::int32_t>(c + 0x1C, i == 0 ? 9 : 5);                     // the type: one of another
    w.mem.put<std::uint32_t>(c + 0x24, i == 0 ? 0x3C2C'2500u : i == 1 ? 0xFFFF'FFFFu : 0x3C2C'2400u);  // the block
  }
  w.mem.put<std::int32_t>(w.player + 0x1C, 0);
  w.mem.put<std::uint32_t>(w.player + 0x24, 0x3C2C'2400u);
  w.mem.put<std::uint64_t>(w.player + 0x8, 0x00FF'0000'0000'0001ull);
  w.mem.put<std::uint32_t>(w.player + 0x10, 0);
  w.mem.put<std::uint8_t>(w.player + 0x20, 1);
  w.mem.put<std::uint8_t>(w.player + 0x21, 0);
  const WA f = backend.world_alone(gt, true);
  CHECK(f.fields);
  CHECK(f.near_chr == n);
  CHECK(f.near_self == 0);
  CHECK(f.near_object == n);
  CHECK(f.near_handle == n);
  CHECK(f.near_handles == n);
  CHECK(f.near_param == n);
  CHECK(f.near_kinds == (n + 1) / 2);
  CHECK(f.near_kin == n - 1);
  CHECK(f.near_entity == n - 1);
  CHECK(f.near_entities == n - 1);
  CHECK(f.near_teams == 2);
  CHECK(f.near_team_most == n - 1);
  CHECK(f.near_dead == 1);
  CHECK(f.near_on_screen == 2);
  // The mark alone: one who has it and health lives all the same, and no other is asked.
  const auto vitals_2 = w.mem.get<std::uint64_t>(w.mem.get<std::uint64_t>(w.npcs[2] + 0x30) + 0x0);
  const auto marked = [&](const WA& of) {
    std::vector<std::uint32_t> at;
    for (std::uint32_t i = 0; i < of.near_one_n; ++i) {
      if (!of.near_ones[i].dead) CHECK_FALSE(of.near_ones[i].lives);
      else at.push_back(of.near_ones[i].lives ? 1 : 0);
    }
    return at;
  };
  CHECK(marked(f) == std::vector<std::uint32_t>{w.mem.get<std::int32_t>(vitals_2) > 0 ? 1u : 0u});
  for (const std::int32_t hp : {0, 5}) {
    const std::int32_t was = w.mem.get<std::int32_t>(vitals_2);
    w.mem.put<std::int32_t>(vitals_2, hp);
    CHECK(marked(backend.world_alone(gt, true)) == std::vector<std::uint32_t>{hp > 0 ? 1u : 0u});
    w.mem.put<std::int32_t>(vitals_2, was);
  }
  CHECK(f.self_object);
  CHECK(f.self_handle);
  CHECK_FALSE(f.self_param);
  CHECK_FALSE(f.self_dead);
  CHECK(f.self_team_alone);
  // The type and the block: two types with all but one of one; a block that reads as one in all but the character
  // that has none, and the main player's own in the rest but one.
  CHECK(f.near_types == 2);
  CHECK(f.near_type_most == n - 1);
  CHECK(f.near_block == n - 1);
  CHECK(f.near_block_self == n - 2);
  CHECK(f.self_type_none);
  REQUIRE(f.self_block.has_value());
  CHECK(*f.self_block == 0x3C2C'2400u);
  // The clock and the play time, in every call, asked for the fields or not.
  const std::uint64_t clock_at = w.instance("world_clock"), save_at = w.instance("save_data");
  w.mem.put<std::uint8_t>(clock_at + 0x10, 21);
  w.mem.put<std::uint8_t>(clock_at + 0x11, 47);
  w.mem.put<std::uint32_t>(save_at + 0x10, 3'600'123);
  const WA timed = backend.world_alone(gt);
  REQUIRE(timed.clock.has_value());
  CHECK(timed.clock->h == 21);
  CHECK(timed.clock->m == 47);
  REQUIRE(timed.play_time.has_value());
  CHECK(*timed.play_time == 3'600'123);
  // The count of deaths beside it, and the main player's focus and stamina with the health (the twenty-second
  // round): each where the layout binds it.
  REQUIRE(timed.deaths.has_value());
  CHECK(*timed.deaths == 3);
  REQUIRE(timed.fp.has_value());
  CHECK(timed.fp->cur <= timed.fp->max);
  CHECK(timed.fp->max != 0);
  REQUIRE(timed.stamina.has_value());
  CHECK(timed.stamina->cur <= timed.stamina->max);
  // The main player's lock, where the layout binds it (the twenty-third round): read; a handle only while the
  // field holds one; and, in a call that reads the near characters' fields, whether it is one of theirs.
  CHECK(timed.lock_read);
  const std::uint64_t lock_at = w.player + 0x80;
  const std::uint64_t lock_before = w.mem.get<std::uint64_t>(lock_at);
  w.mem.put<std::uint64_t>(lock_at, ~std::uint64_t{0});  // "none", as all ones
  CHECK_FALSE(backend.world_alone(gt, true).lock_set);
  w.mem.put<std::uint64_t>(lock_at, 0);  // "none", as nothing
  CHECK_FALSE(backend.world_alone(gt, true).lock_set);
  w.mem.put<std::uint64_t>(lock_at, 0xFFF0'0000'DEAD'BEEFull);  // a handle of no character near
  const WA astray = backend.world_alone(gt, true);
  CHECK(astray.lock_set);
  CHECK_FALSE(astray.lock_near);
  w.mem.put<std::uint64_t>(lock_at, w.mem.get<std::uint64_t>(w.npcs.front() + 0x8));  // a near character's handle
  const WA locked = backend.world_alone(gt, true);
  CHECK(locked.lock_set);
  CHECK(locked.lock_near);
  CHECK_FALSE(backend.world_alone(gt, false).lock_near);  // told only with the near characters' fields
  w.mem.put<std::uint64_t>(lock_at, lock_before);
  // The count of loading screens and the main player's ride state (the twenty-fourth round), as read where the
  // layout binds them.
  REQUIRE(timed.load_counter.has_value());
  const std::uint64_t veil = w.instance("loading");
  w.mem.put<std::uint32_t>(veil + 0x8, *timed.load_counter + 1);
  const WA loaded = backend.world_alone(gt, false);
  REQUIRE(loaded.load_counter.has_value());
  CHECK(*loaded.load_counter == *timed.load_counter + 1);
  REQUIRE(timed.ride.has_value());
  CHECK(*timed.ride == 0);
  w.mem.put<std::uint8_t>(w.player + 0x88, 1);
  const WA riding = backend.world_alone(gt, false);
  REQUIRE(riding.ride.has_value());
  CHECK(*riding.ride == 1);
  w.mem.put<std::uint8_t>(w.player + 0x88, 0);
  // Which kinds of menus are up (the twenty-fifth round), as read; and the near characters one by one, in a call
  // that reads their fields: as many as were copied, each with its handle, its place and its type.
  REQUIRE(timed.open_kinds.has_value());
  CHECK(*timed.open_kinds == 0);
  w.mem.put<std::uint32_t>(w.instance("menus") + 0x18, 0x1004);
  const WA menus_up = backend.world_alone(gt, true);
  REQUIRE(menus_up.open_kinds.has_value());
  CHECK(*menus_up.open_kinds == 0x1004);
  w.mem.put<std::uint32_t>(w.instance("menus") + 0x18, 0);
  CHECK(menus_up.near_one_n == menus_up.near_object);
  REQUIRE(menus_up.near_one_n >= 3);
  for (std::uint32_t i = 0; i < menus_up.near_one_n; ++i) {
    const WA::NearOne& one = menus_up.near_ones[i];
    CHECK(std::find(w.npcs.begin(), w.npcs.end(), one.at) != w.npcs.end());
    CHECK(one.handle == w.mem.get<std::uint64_t>(one.at + 0x8));
    CHECK(one.has_type);
  }
  CHECK(backend.world_alone(gt, false).near_one_n == 0);  // only with the near characters' fields
  // The camera through the layout (the twenty-sixth round): the view's sixteen fractions and its field of view.
  REQUIRE(menus_up.camera.has_value());
  {
    const std::uint64_t view_at = w.mem.get<std::uint64_t>(w.instance("camera") + 0x8);
    for (std::size_t i = 0; i < 16; ++i) {
      CHECK(menus_up.camera->matrix[i] == w.mem.get<float>(view_at + i * 4));
    }
    CHECK(menus_up.camera->fov == w.mem.get<float>(view_at + 0x40));
  }
  // A layout that binds neither the count, nor the ride state, nor the lock (the player's own class left out, as
  // before the twenty-third round), nor the open kinds: none of them is read, and the rest reads as it does with
  // them.
  {
    const std::string bare = cut({"characters", "near_entry", "character", "character_parts", "vitals", "motion",
                                  "game_state", "event_flags", "flag_node", "world_clock", "save_data",
                                  "player_data", "item_id"});
    REQUIRE(bare.find("[class.loading]") == std::string::npos);
    REQUIRE(bare.find("[class.player_character]") == std::string::npos);
    const auto plain_found = discover(*w.sys, *gated, w.patterns, bare, options);
    REQUIRE(plain_found.has_value());
    ErBackend plain(*w.sys, *plain_found);
    (void)plain.first_tick(gt, false);
    const WA with = backend.world_alone(gt, true);
    const WA without = plain.world_alone(gt, true);
    CHECK_FALSE(without.load_counter.has_value());
    CHECK_FALSE(without.open_kinds.has_value());
    CHECK_FALSE(without.camera.has_value());
    REQUIRE(bare.find("[class.view]") == std::string::npos);
    REQUIRE(bare.find("[class.menus]") == std::string::npos);
    CHECK_FALSE(without.ride.has_value());
    CHECK_FALSE(without.lock_read);
    CHECK(without.lacks == with.lacks);
    CHECK(without.player == with.player);
    CHECK(without.hp == with.hp);
    CHECK(without.fp == with.fp);
    CHECK(without.stamina == with.stamina);
    CHECK(without.near_chr == with.near_chr);
    CHECK(without.near_handle == with.near_handle);
    CHECK(without.fields_bound == with.fields_bound);
    CHECK(without.clock.has_value() == with.clock.has_value());
    CHECK(without.deaths == with.deaths);
    CHECK(without.level == with.level);
  }
  // The sheet through the save data's own word: the level in its range, and a name of some letters (their count
  // is the caller's to hold against the call before, and no more).
  CHECK(timed.sheet);
  REQUIRE(timed.level.has_value());
  CHECK(*timed.level == 12);
  REQUIRE(timed.name_units.has_value());
  CHECK(*timed.name_units >= 1);
  CHECK(*timed.name_units <= 16);
  const std::uint64_t sheet_at = w.mem.get<std::uint64_t>(save_at + 0x20);
  w.mem.put<std::uint32_t>(sheet_at + 0x8, 9999);  // a level past the layout's range: none
  const WA odd = backend.world_alone(gt);
  CHECK(odd.sheet);
  CHECK_FALSE(odd.level.has_value());
  CHECK(odd.name_units == timed.name_units);
  w.mem.put<std::uint32_t>(sheet_at + 0x8, 12);
  w.mem.put<std::uint8_t>(clock_at + 0x10, 24);  // an hour that is none: no clock, and no fault
  CHECK_FALSE(backend.world_alone(gt).clock.has_value());
  w.mem.put<std::uint8_t>(clock_at + 0x10, 21);
  REQUIRE(f.hp.has_value());  // the rest reads as before
  CHECK(f.hp->cur == 812);
  // Two characters with one handle show as one handle fewer; the main player in the list is counted apart, and a
  // team it shares is not its alone.
  const std::uint64_t third = w.mem.get<std::uint64_t>(w.near + 0x10 * 2);
  w.mem.put<std::uint64_t>(w.npcs[1] + 0x8, w.mem.get<std::uint64_t>(w.npcs[0] + 0x8));
  w.mem.put<std::uint64_t>(w.near + 0x10 * 2, w.player);
  w.mem.put<std::uint8_t>(w.player + 0x20, 6);
  const WA g = backend.world_alone(gt, true);
  CHECK(g.near_self == 1);
  CHECK(g.near_object == n - 1);
  CHECK(g.near_handle == n - 1);
  CHECK(g.near_handles == n - 2);
  CHECK_FALSE(g.self_team_alone);
  w.mem.put<std::uint64_t>(w.near + 0x10 * 2, third);
  // What changes in the game shows at the next call; an element that holds no fraction, or no character, is counted
  // out by itself and the list is read on (WHY§569).
  w.mem.put<std::int32_t>(vitals + 0x0, 300);
  w.mem.put<float>(motion + 0x10, w.mem.get<float>(motion + 0x10) + 2.5f);
  w.mem.put<std::uint32_t>(w.near + 0x10 * 1 + 0x8, 0x7FC00000u);  // not a number
  w.mem.put<std::uint64_t>(w.near + 0x10 * 2, w.mem.alloc(0x40));  // an address of memory that is no character
  ErBackend::WorldAlone b = backend.world_alone(gt);
  REQUIRE(b.hp.has_value());
  CHECK(b.hp->cur == 300);
  REQUIRE(b.pos.has_value());
  CHECK((*b.pos)[0] == (*a.pos)[0] + 2.5f);
  CHECK(b.near_all == n);
  CHECK(b.near_read == n);
  CHECK(b.near_chr == n - 1);
  CHECK(b.near_distance == n - 1);
  // A list longer than a snapshot allows is told whole and read for its first kWalkEntries elements.
  const std::uint64_t roster = w.instance("characters");
  const std::uint64_t run = w.mem.alloc(119 * 0x10);
  for (std::uint32_t i = 0; i < 119; ++i) {
    w.mem.put<std::uint64_t>(run + 0x10 * i, w.npcs[i % w.npcs.size()]);
    w.mem.put<float>(run + 0x10 * i + 0x8, static_cast<float>(i));
  }
  w.mem.put<std::uint64_t>(roster + 0x10000 + 0x20, run);
  w.mem.put<std::uint64_t>(roster + 0x10000 + 0x28, run + 119 * 0x10);
  ErBackend::WorldAlone c = backend.world_alone(gt);
  CHECK(c.list);
  CHECK(c.near_all == 119);
  CHECK(c.near_read == 48);
  CHECK(c.near_chr == 48);
  CHECK(c.near_distance == 48);
  CHECK(c.near_rising == 48);
  // Bounds that make no sense are no list, and nothing is read through them.
  w.mem.put<std::uint64_t>(roster + 0x10000 + 0x28, run - 0x10);
  ErBackend::WorldAlone bad = backend.world_alone(gt);
  CHECK_FALSE(bad.list);
  CHECK(bad.near_all == 0);
  CHECK(bad.near_read == 0);
  CHECK(bad.player);  // the rest is read all the same
  // At the title: no main player, an empty list, and no save's slot.
  w.title();
  w.mem.put<std::int32_t>(game + 0x8, -1);
  ErBackend::WorldAlone t = backend.world_alone(gt);
  CHECK(t.state);
  REQUIRE(t.save_slot.has_value());
  CHECK(*t.save_slot == -1);
  CHECK(t.characters);
  CHECK_FALSE(t.player);
  CHECK_FALSE(t.hp.has_value());
  CHECK_FALSE(t.pos.has_value());
  // The game's state not there yet (its static empty): nothing of it, and no fault.
  w.mem.put<std::uint64_t>(w.at("st_game_state"), 0);
  ErBackend::WorldAlone none = backend.world_alone(gt);
  CHECK_FALSE(none.state);
  CHECK_FALSE(none.save_slot.has_value());
  CHECK(backend.reader().faults(FaultKind::Copy) == 0);
  CHECK_FALSE(backend.inert());
  // The snapshot itself reads none of it with such a layout.
  en::proto::WorldSnapshot whole;
  (void)backend.snapshot(gt, whole);
  CHECK_FALSE(whole.player.has_value());
}

TEST_CASE("backend: the world's leads alone read nothing of a part the layout does not bind, and say which") {
  WorldOptions wo;
  wo.far_roster = true;
  FakeWorld w(wo);
  w.world();
  const auto backend_of = [&](std::initializer_list<std::string_view> classes, auto&& then) {
    std::string layout;
    bool keep = true;
    for (std::size_t at = 0; at < w.layout.size();) {
      const std::size_t end = std::min(w.layout.find('\n', at), w.layout.size() - 1) + 1;
      const std::string_view line(w.layout.data() + at, end - at);
      if (line.starts_with("[")) {
        keep = !line.starts_with("[class.") && !line.starts_with("[gear]");  // the gear's places go with the sheet
        for (const std::string_view c : classes) {
          keep = keep || (c == "player_data" && line.starts_with("[gear]")) || line.starts_with("[class." + std::string(c) + "]") ||
                 line.starts_with("[class." + std::string(c) + ".");
        }
      }
      if (keep) layout.append(line);
      at = end;
    }
    auto gated = gate_image(*w.sys, w.builds);
    REQUIRE(gated.has_value());
    DiscoveryOptions options;
    options.frame = FrameProvider::OwnThread;
    options.partial = true;
    const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
    REQUIRE(d.has_value());
    ErBackend backend(*w.sys, *d);
    const auto gt = en::proto::GameThread::issue();
    (void)backend.first_tick(gt, false);
    then(backend.world_alone(gt), backend);
  };
  using WA = ErBackend::WorldAlone;
  // No field of a character but its parts: the others are not read, asked for or not.
  {
    const std::size_t from = w.layout.find("[class.character.fields]");
    REQUIRE(from != std::string::npos);
    const std::size_t to = w.layout.find("\n[", from + 1);
    std::string fields;
    for (std::size_t at = from; at < to;) {
      const std::size_t end = w.layout.find('\n', at) + 1;
      const std::string_view line(w.layout.data() + at, end - at);
      if (line.starts_with("[") || line.starts_with("parts ")) fields.append(line);
      at = end;
    }
    const std::string whole = w.layout;
    w.layout = whole.substr(0, from) + fields + whole.substr(to);
    backend_of({"characters", "near_entry", "character", "character_parts", "vitals", "motion", "game_state"},
               [&](const WA& a, ErBackend& backend) {
                 CHECK(a.lacks == (WA::kFields | WA::kClock | WA::kPlay | WA::kSheet));
                 CHECK_FALSE(a.sheet);
                 CHECK_FALSE(a.clock.has_value());
                 CHECK_FALSE(a.play_time.has_value());
                 CHECK(a.fields_bound == 0);
                 CHECK(a.hp.has_value());
                 const auto gt = en::proto::GameThread::issue();
                 const WA b = backend.world_alone(gt, true);
                 CHECK_FALSE(b.fields);
                 CHECK(b.near_object == 0);
                 CHECK_FALSE(b.self_object);
                 CHECK(b.near_chr == w.npcs.size());
               });
    w.layout = whole;
  }
  // No vitals: the parts are not read; the slot, the player's class and the list are.
  backend_of({"characters", "near_entry", "character", "character_parts", "motion", "game_state"},
             [&](const WA& a, ErBackend&) {
               CHECK(a.lacks == (WA::kParts | WA::kClock | WA::kPlay | WA::kSheet));
               CHECK(a.player);
               CHECK_FALSE(a.hp.has_value());
               CHECK_FALSE(a.pos.has_value());
               CHECK(a.save_slot.has_value());
               CHECK(a.near_all == w.npcs.size());
             });
  // No state and no element: the slot and the list are not read.
  backend_of({"characters", "character", "character_parts", "vitals", "motion"}, [&](const WA& a, ErBackend&) {
    CHECK(a.lacks == (WA::kSlot | WA::kNear | WA::kClock | WA::kPlay | WA::kSheet));
    CHECK_FALSE(a.state);
    CHECK(a.player);
    CHECK(a.hp.has_value());
    CHECK_FALSE(a.list);
  });
  // Nothing of it at all (the flags' layout): nothing is read, not even the statics.
  backend_of({"event_flags", "flag_node"}, [&](const WA& a, ErBackend& backend) {
    CHECK(a.lacks ==
          (WA::kSlot | WA::kPlayer | WA::kParts | WA::kNear | WA::kFields | WA::kClock | WA::kPlay | WA::kSheet));
    CHECK_FALSE(a.characters);
    CHECK(backend.reader().copies() == 0);
  });
}

TEST_CASE("backend: the flags group alone reads through a layout that places the flags and nothing else") {
  // As the game's layout stands after step L6: the items' statics, the event flags' store and the tree's records;
  // no other class. Discovery is not ready to start (the structural groups lack their fields), but the flags are
  // there, and the backend reads them alone.
  FakeWorld w;
  w.world();
  w.set_flag(5000005, true);
  std::string layout;
  bool keep = true;
  for (std::size_t at = 0; at < w.layout.size();) {
    const std::size_t end = std::min(w.layout.find('\n', at), w.layout.size() - 1) + 1;
    const std::string_view line(w.layout.data() + at, end - at);
    if (line.starts_with("[")) {
      keep = (!line.starts_with("[class.") && !line.starts_with("[gear]")) || line.starts_with("[class.event_flags") ||
             line.starts_with("[class.flag_node");
    }
    if (keep) layout.append(line);
    at = end;
  }
  REQUIRE(layout.find("[class.event_flags]") != std::string::npos);
  REQUIRE(layout.find("[class.characters]") == std::string::npos);
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
  if (!d.has_value()) {
    for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
  }
  REQUIRE(d.has_value());
  CHECK(d->has(Group::Flags));
  CHECK_FALSE(d->has(Group::Player));
  CHECK_FALSE(d->report().ready);
  ErBackend backend(*w.sys, *d);
  CHECK_FALSE(backend.inert());
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  REQUIRE(backend.apply(gt, GameCommand{GameCommand::SetWatchFlags{3, watch({100, 1234001, 5000005, 777000})}})
              .has_value());
  en::proto::WorldSnapshot out;
  const ErBackend::FlagsAlone done = backend.flags_alone(gt, out);
  CHECK(done.read);
  REQUIRE(done.known.has_value());
  CHECK(*done.known);  // flag 100, set in every playthrough
  REQUIRE(out.flags.has_value());
  CHECK(out.flags->watch_version == 3);
  CHECK(out.flags->valid[0]);
  CHECK(out.flags->bits[0]);        // 100
  CHECK(out.flags->valid[1]);
  CHECK_FALSE(out.flags->bits[1]);  // 1234001: its block lies by its index in the holder
  CHECK(out.flags->valid[2]);
  CHECK(out.flags->bits[2]);        // 5000005, a block by address
  CHECK_FALSE(out.flags->valid[3]); // 777000: no such group
  CHECK(backend.book().live(Group::Flags));  // untested by phase A, and not tripped
  // A thousand of them at a time, for a job's search: as they are, and a group the game does not keep.
  std::array<std::byte, 125> states{};
  CHECK(backend.flag_group(gt, 5000, states) == 1);
  CHECK((std::to_integer<unsigned>(states[0]) & (1u << (7 - 5))) != 0);
  CHECK(backend.flag_group(gt, 1234, states) == 1);
  CHECK(std::all_of(states.begin(), states.end(), [](std::byte b) { return b == std::byte{0}; }));
  CHECK(backend.flag_group(gt, 777, states) == 0);
  // A flag set in the game shows at the next call.
  w.set_flag(1234001, true);
  (void)backend.flags_alone(gt, out);
  REQUIRE(out.flags.has_value());
  CHECK(out.flags->bits[1]);
  // The snapshot itself reads no flags with such a layout: the groups its mode asks are tripped.
  en::proto::WorldSnapshot whole;
  (void)backend.snapshot(gt, whole);
  CHECK_FALSE(whole.flags.has_value());
}

TEST_CASE("backend: the summoned are read through the layout only where asked, and a refused read ends the look") {
  // The world's leads alone, with the twenty-eighth round's: the roster's pointer to the list of the summoned and
  // the two counts beside it; the list, a character at its start and three places after it; and the two bytes of
  // the subtitles' state in the menus' object. All at this fake world's own places.
  WorldOptions wo;
  wo.far_roster = true;
  FakeWorld w(wo);
  w.world();
  std::string layout = w.layout;
  const auto change = [&](const std::string& old, const std::string& now) {
    const std::size_t at = layout.find(old);
    REQUIRE(at != std::string::npos);
    REQUIRE(layout.find(old, at + 1) == std::string::npos);
    layout.replace(at, old.size(), now);
  };
  const std::string set_len = "player_set_len = { off = 0x10040, ty = \"u32\", far = true, group = \"session\" }\n";
  change(set_len, set_len + "summon_list = { off = 0x10048, ty = \"ptr\", far = true, group = \"world\" }\n"
                            "summon_groups = { off = 0x10050, ty = \"u32\", far = true, group = \"world\" }\n"
                            "summon_count = { off = 0x10054, ty = \"u32\", far = true, group = \"world\" }\n");
  const std::string kinds = "open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" }";
  change(kinds, kinds + ", subtitle_talk = { off = 0x1C, ty = \"u8\", group = \"ui\" }, "
                        "subtitle_event = { off = 0x1D, ty = \"u8\", group = \"ui\" }");
  layout += "\n[class.summons]\ncopy_size = 0x60\nstatus = \"confirmed\"\n[class.summons.fields]\n"
            "head = { off = 0x0, ty = \"ptr\", group = \"world\" }\n"
            "slots = { off = 0x20, ty = \"array\", elem = \"summon_slot\", len = 3, stride = 0x10, group = \"world\" }\n"
            "\n[class.summon_slot]\nstride = 0x10\nstatus = \"confirmed\"\n[class.summon_slot.fields]\n"
            "chr = { off = 0x0, ty = \"ptr\", group = \"world\" }\n";
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
  if (!d.has_value()) {
    for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
  }
  REQUIRE(d.has_value());
  ErBackend backend(*w.sys, *d);
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  using WA = ErBackend::WorldAlone;
  REQUIRE(w.npcs.size() >= 3);
  const std::uint64_t roster = w.instance("characters"), menus = w.instance("menus");
  const std::uint64_t list = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(roster + 0x10048, list);
  w.mem.put<std::uint32_t>(roster + 0x10050, 1);
  w.mem.put<std::uint32_t>(roster + 0x10054, 1);
  w.mem.put<std::uint64_t>(list + 0x0, w.npcs[0]);
  // Not asked: nothing of it is read, though the layout binds it: as many copies as a backend on a layout without
  // these leads takes. The subtitles' bytes are the menus' own copy.
  w.mem.put<std::uint8_t>(menus + 0x1C, 3);
  w.mem.put<std::uint8_t>(menus + 0x1D, 1);
  const std::uint64_t reads_before = backend.reader().total_copies();
  const WA plain = backend.world_alone(gt);
  const std::uint64_t plain_reads = backend.reader().total_copies() - reads_before;
  {
    const auto bare = discover(*w.sys, *gated, w.patterns, w.layout, options);
    REQUIRE(bare.has_value());
    ErBackend without(*w.sys, *bare);
    (void)without.first_tick(gt, false);
    const std::uint64_t before = without.reader().total_copies();
    (void)without.world_alone(gt);
    CHECK(without.reader().total_copies() - before == plain_reads);
  }
  CHECK_FALSE(plain.summons.has_value());
  REQUIRE(plain.subtitle_talk.has_value());
  CHECK(*plain.subtitle_talk == 3);
  REQUIRE(plain.subtitle_event.has_value());
  CHECK(*plain.subtitle_event == 1);
  // The snapshot's own word of it: a line stands while either place holds the value that says so (WHY§1748).
  const auto stands = [&](std::uint8_t talk, std::uint8_t event) {
    w.mem.put<std::uint8_t>(menus + 0x1C, talk);
    w.mem.put<std::uint8_t>(menus + 0x1D, event);
    auto s = std::make_unique<en::proto::WorldSnapshot>();
    REQUIRE(backend.snapshot(gt, *s).has_value());
    return s->ui.subtitle;
  };
  CHECK(stands(3, 1));
  CHECK(stands(1, 3));
  CHECK_FALSE(stands(1, 1));
  CHECK_FALSE(stands(0, 0));
  // Asked: the list with the one at its start, and the two counts.
  backend.set_summons(true);
  const std::uint64_t asked_before = backend.reader().total_copies();
  const WA none = backend.world_alone(gt);
  CHECK(backend.reader().total_copies() - asked_before > plain_reads);
  REQUIRE(none.summons.has_value());
  CHECK(none.summons->list);
  CHECK_FALSE(none.summons->failed);
  REQUIRE(none.summons->groups.has_value());
  CHECK(*none.summons->groups == 1);
  REQUIRE(none.summons->count.has_value());
  CHECK(*none.summons->count == 1);
  CHECK(none.summons->slots_set == 0);
  REQUIRE(none.summons->n == 1);
  CHECK(none.summons->ones[0].head);
  CHECK(none.summons->ones[0].handle == w.mem.get<std::uint64_t>(w.npcs[0] + 0x8));
  CHECK(none.summons->ones[0].has_type);
  CHECK(none.summons->ones[0].pos.has_value());
  // Two summoned in the places after it.
  w.mem.put<std::uint64_t>(list + 0x20, w.npcs[1]);
  w.mem.put<std::uint64_t>(list + 0x40, w.npcs[2]);
  w.mem.put<std::uint32_t>(roster + 0x10050, 2);
  w.mem.put<std::uint32_t>(roster + 0x10054, 3);
  const WA two = backend.world_alone(gt);
  REQUIRE(two.summons.has_value());
  CHECK(*two.summons->groups == 2);
  CHECK(*two.summons->count == 3);
  CHECK(two.summons->slots_set == 2);
  CHECK(two.summons->not_chr == 0);
  REQUIRE(two.summons->n == 3);
  CHECK(two.summons->ones[0].head);
  CHECK_FALSE(two.summons->ones[1].head);
  CHECK(two.summons->ones[1].handle == w.mem.get<std::uint64_t>(w.npcs[1] + 0x8));
  CHECK(two.summons->ones[2].handle == w.mem.get<std::uint64_t>(w.npcs[2] + 0x8));
  CHECK(two.summons->ones[2].pos.has_value());
  // Among the near ones where the caller asked for that too: first, once each, with what the near list's own have.
  {
    const WA apart = backend.world_alone(gt, true);
    for (std::uint32_t i = 0; i < apart.near_one_n; ++i) CHECK_FALSE(apart.near_ones[i].summoned);
    backend.set_summons(true, true);
    const WA joined = backend.world_alone(gt, true);
    CHECK(joined.near_object == apart.near_object);
    REQUIRE(joined.near_one_n == apart.near_one_n);  // (this world's near list holds the two all the same)
    for (std::uint32_t i = 0; i < joined.near_one_n; ++i) {
      const WA::NearOne& one = joined.near_ones[i];
      CHECK(one.summoned == (i < 2));
      const auto* const same = std::find_if(apart.near_ones.data(), apart.near_ones.data() + apart.near_one_n,
                                            [&](const WA::NearOne& other) { return other.handle == one.handle; });
      REQUIRE(same != apart.near_ones.data() + apart.near_one_n);
      CHECK(one.at == same->at);
      CHECK(one.param == same->param);
      CHECK(one.entity == same->entity);
      CHECK(one.type == same->type);
      CHECK(one.dead == same->dead);
      CHECK(one.on_screen == same->on_screen);
      const std::uint8_t felled = i < 2 ? std::uint8_t{WA::NearOne::kNotRead} : same->felled;
      CHECK(one.felled == felled);
      if (i < 2) CHECK(one.distance >= 0.0f);
    }
    CHECK(joined.near_ones[0].at == w.npcs[1]);
    CHECK(joined.near_ones[1].at == w.npcs[2]);
    CHECK(backend.world_alone(gt, false).near_one_n == 0);
    backend.set_summons(true);
  }
  // One who leaves the list while the look reads its characters is not told by what they became.
  const std::uint32_t kind = w.mem.get<std::uint32_t>(w.npcs[2] + 0x68);
  bool left = false;
  w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (!left && address == w.npcs[2]) {
      left = true;
      w.mem.put<std::uint64_t>(list + 0x40, 0);
      w.mem.put<std::uint32_t>(w.npcs[2] + 0x68, kind + 1);
    }
  };
  const WA leaving = backend.world_alone(gt);
  w.sys->fake_copier().before_copy = nullptr;
  w.mem.put<std::uint64_t>(list + 0x40, w.npcs[2]);
  w.mem.put<std::uint32_t>(w.npcs[2] + 0x68, kind);
  CHECK(left);
  REQUIRE(leaving.summons.has_value());
  CHECK_FALSE(leaving.summons->failed);
  REQUIRE(leaving.summons->n == 2);  // the one at the start and the first summoned
  CHECK(leaving.summons->ones[0].head);
  CHECK(leaving.summons->ones[1].handle == w.mem.get<std::uint64_t>(w.npcs[1] + 0x8));
  // Something listed that is no character is counted, and the look goes on.
  const std::uint64_t other = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(other, 0x1234);
  w.mem.put<std::uint64_t>(list + 0x20, other);
  const WA odd = backend.world_alone(gt);
  REQUIRE(odd.summons.has_value());
  CHECK(odd.summons->not_chr == 1);
  CHECK_FALSE(odd.summons->failed);
  CHECK(odd.summons->n == 2);
  // An address that cannot be read: the look ends there, and says so.
  w.mem.put<std::uint64_t>(list + 0x20, 0x0000'7000'0000'1000ull);
  const WA refused = backend.world_alone(gt);
  REQUIRE(refused.summons.has_value());
  CHECK(refused.summons->failed);
  CHECK(refused.summons->n == 1);  // the one at the start; the place after the refused one was not read
  CHECK(refused.summons->slots_set == 2);
  // No list: the counts alone. A pointer that is no address of an object: no walk.
  w.mem.put<std::uint64_t>(roster + 0x10048, 0);
  const WA gone = backend.world_alone(gt);
  REQUIRE(gone.summons.has_value());
  CHECK_FALSE(gone.summons->list);
  CHECK_FALSE(gone.summons->failed);
  CHECK(gone.summons->n == 0);
  CHECK(*gone.summons->count == 3);
  w.mem.put<std::uint64_t>(roster + 0x10048, list + 4);
  const WA bent = backend.world_alone(gt);
  REQUIRE(bent.summons.has_value());
  CHECK_FALSE(bent.summons->list);
  CHECK(bent.summons->n == 0);
  // The rest of the world's leads reads as it does without.
  CHECK(bent.lacks == plain.lacks);
  CHECK(bent.state == plain.state);
  CHECK(bent.pos.has_value());
}

TEST_CASE("backend: where a body's heading stands is told with the words that lead to it, the copies where the table "
          "has them, and no snapshot reads the way to them") {
  FakeWorld w;
  w.world();
  const auto swap = [](std::string& layout, const std::string& from, const std::string& to) {
    const std::size_t at = layout.find(from);
    REQUIRE(at != std::string::npos);
    layout.replace(at, from.size(), to);
  };
  const std::string turn = "{ off = 0x20, ty = \"array\", elem = \"turn\", len = 2, stride = 0x10, group = \"world\" }";
  std::string plain = w.layout;
  swap(plain, "[class.motion]\ncopy_size = 0x20", "[class.motion]\ncopy_size = 0x40");
  swap(plain, "fields = { pos = { off = 0x10, ty = \"vec3f\", group = \"world\" } }",
       "fields = { pos = { off = 0x10, ty = \"vec3f\", group = \"world\" }, turns = " + turn + " }");
  plain += "\n[class.turn]\ncopy_size = 0x10\nstatus = \"confirmed\"\n";
  std::string copies = plain;
  const std::string grip = "grip = { off = 0x18, ty = \"ptr\", group = \"combat\" }\n";
  swap(copies, grip, grip + "turn_copies = { off = 0x60, ty = \"ptr\", far = true, group = \"world\" }\n");
  copies += "\n[class.turn_copies]\ncopy_size = 0\nstatus = \"confirmed\"\n[class.turn_copies.fields]\n"
            "turns = { off = 0x3A0, ty = \"array\", far = true, elem = \"turn\", len = 2, stride = 0x10, group = \"world\" }\n";
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  // The second person's parts are longer, and their motion part too, with the two headings; and the other part.
  const std::uint64_t who = w.npcs[1], old_parts = w.mem.get<std::uint64_t>(who + 0x30), parts = w.mem.alloc(0x80);
  for (std::uint64_t at = 0; at < 0x28; at += 8) w.mem.put<std::uint64_t>(parts + at, w.mem.get<std::uint64_t>(old_parts + at));
  const std::uint64_t old_motion = w.mem.get<std::uint64_t>(old_parts + 0x8), motion = w.mem.alloc(0x40), copied = w.mem.alloc(0x400);
  for (std::uint64_t at = 0; at < 0x20; at += 8) w.mem.put<std::uint64_t>(motion + at, w.mem.get<std::uint64_t>(old_motion + at));
  w.mem.put<std::uint64_t>(parts + 0x8, motion);
  w.mem.put<std::uint64_t>(parts + 0x60, copied);
  w.mem.put<std::uint64_t>(who + 0x30, parts);
  const auto heading = [&](std::uint64_t at, float y, float z) {
    const std::array<float, 4> q{0.0f, y, 0.0f, z};
    for (std::size_t i = 0; i < 4; ++i) w.mem.put<float>(at + i * 4, q[i]);
  };
  heading(motion + 0x20, 0.6f, 0.8f);
  heading(motion + 0x30, 0.0f, 1.0f);
  heading(copied + 0x3A0, 0.8f, 0.6f);
  heading(copied + 0x3B0, 1.0f, 0.0f);
  const auto gt = en::proto::GameThread::issue();
  const auto with = [&](const std::string& layout, auto check) {
    const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
    if (!d.has_value()) {
      for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
    }
    REQUIRE(d.has_value());
    ErBackend backend(*w.sys, *d);
    (void)backend.first_tick(gt, false);
    check(backend);
  };
  with(copies, [&](ErBackend& backend) {
    const auto place = backend.turn_place(gt, who);
    REQUIRE(place.has_value());
    CHECK(place->handle == w.mem.get<std::uint64_t>(who + 0x8));
    CHECK(place->copies == 4);
    CHECK(place->at == std::array<std::uint64_t, 4>{motion + 0x20, motion + 0x30, copied + 0x3A0, copied + 0x3B0});
    CHECK(place->is[0] == std::array<float, 4>{0.0f, 0.6f, 0.0f, 0.8f});
    CHECK(place->is[3] == std::array<float, 4>{0.0f, 1.0f, 0.0f, 0.0f});
    CHECK(w.mem.get<std::uint64_t>(place->motion_at) == place->motion);
    CHECK(place->motion == motion);
    CHECK(w.mem.get<std::uint64_t>(place->copied_at) == place->copied);
    CHECK(place->copied == copied);
    CHECK(place->pos[0] == w.mem.get<float>(motion + 0x10));
    // The other part away, or what stands there no numbers: the two of the first part are told alone.
    w.mem.put<float>(copied + 0x3B0, std::numeric_limits<float>::quiet_NaN());
    auto two = backend.turn_place(gt, who);
    REQUIRE(two.has_value());
    CHECK(two->copies == 2);
    CHECK(two->copied == 0);
    // Noughts are no heading: a body that has no copies there.
    heading(copied + 0x3A0, 0.0f, 0.0f);
    heading(copied + 0x3B0, 0.0f, 0.0f);
    two = backend.turn_place(gt, who);
    REQUIRE(two.has_value());
    CHECK(two->copies == 2);
    CHECK(two->copied == 0);
    heading(copied + 0x3A0, 0.8f, 0.6f);
    heading(copied + 0x3B0, 1.0f, 0.0f);
    w.mem.put<std::uint64_t>(parts + 0x60, 0);
    two = backend.turn_place(gt, who);
    REQUIRE(two.has_value());
    CHECK(two->copies == 2);
    w.mem.put<std::uint64_t>(parts + 0x60, copied);
    // No numbers in the first part, or nobody: nothing.
    w.mem.put<float>(motion + 0x24, std::numeric_limits<float>::infinity());
    CHECK_FALSE(backend.turn_place(gt, who).has_value());
    heading(motion + 0x20, 0.6f, 0.8f);
    CHECK_FALSE(backend.turn_place(gt, 0x18).has_value());
  });
  // No other look reads the way to the copies: a word for it where nothing can be read costs the player's parts nothing.
  std::string away = copies;
  swap(away, "turn_copies = { off = 0x60,", "turn_copies = { off = 0xFF000,");
  with(away, [&](ErBackend& backend) {
    CHECK(backend.world_alone(gt).hp == en::proto::Meter{1100, 1200});
    const auto two = backend.turn_place(gt, who);
    REQUIRE(two.has_value());
    CHECK(two->copies == 2);
  });
  // A table that has one heading there, and not two, is not what this reads.
  std::string one_copied = copies;
  const std::string in_part = "turns = { off = 0x3A0, ty = \"array\", far = true, elem = \"turn\", len = ";
  swap(one_copied, in_part + "2", in_part + "1");
  with(one_copied, [&](ErBackend& backend) {
    const auto two = backend.turn_place(gt, who);
    REQUIRE(two.has_value());
    CHECK(two->copies == 2);
    CHECK(two->copied == 0);
  });
  std::string one = copies;
  const std::string in_motion = "turns = { off = 0x20, ty = \"array\", elem = \"turn\", len = ";
  swap(one, in_motion + "2", in_motion + "1");
  with(one, [&](ErBackend& backend) { CHECK_FALSE(backend.turn_place(gt, who).has_value()); });
  with(plain, [&](ErBackend& backend) {
    const auto place = backend.turn_place(gt, who);
    REQUIRE(place.has_value());
    CHECK(place->copies == 2);
  });
  with(w.layout, [&](ErBackend& backend) { CHECK_FALSE(backend.turn_place(gt, who).has_value()); });
}

TEST_CASE("backend: the leads beside the talk record (the fade, the offer, whom a character speaks to) are read "
          "through the layout, the offer only where the build places its two statics, and the snapshot carries "
          "the offer") {
  FakeWorld w;
  w.world();
  std::string layout = w.layout;
  // The fake world's character_parts gains the speech part's pointer, past its other rows.
  const std::string parts_rows = "grip = { off = 0x18, ty = \"ptr\", group = \"combat\" }\n";
  const std::size_t parts_at = layout.find(parts_rows);
  REQUIRE(parts_at != std::string::npos);
  layout.insert(parts_at + parts_rows.size(), "speech = { off = 0x28, ty = \"ptr\", group = \"world\" }\n");
  const std::string parts_size = "[class.character_parts]\ncopy_size = 0x28";
  const std::size_t size_at = layout.find(parts_size);
  REQUIRE(size_at != std::string::npos);
  layout.replace(size_at, parts_size.size(), "[class.character_parts]\ncopy_size = 0x30");
  // (Confirmed here: this library, built as a release build is, refuses a lead.)
  layout += "\n[class.talk_world]\ncopy_size = 0x48\nstatus = \"confirmed\"\n[class.talk_world.fields]\n"
            "record = { off = 0x40, ty = \"ptr\", group = \"ui\" }\n"
            "\n[class.talk_record]\ncopy_size = 0\nstatus = \"confirmed\"\n[class.talk_record.fields]\n"
            "speaker = { off = 0x4C0, ty = \"handle\", far = true, group = \"ui\" }\n"
            "line = { off = 0x4D0, ty = \"u32\", far = true, group = \"ui\" }\n"
            "fade = { off = 0x4E0, ty = \"f32\", far = true, group = \"ui\" }\n"
            "\n[class.speech_a]\ncopy_size = 0x60\nstatus = \"confirmed\"\n[class.speech_a.fields]\n"
            "offer_kind = { off = 0x2C, ty = \"u32\", group = \"ui\" }\n"
            "offer_shown = { off = 0x5C, ty = \"f32\", group = \"ui\" }\n"
            "\n[class.speech_b]\ncopy_size = 0x150\nstatus = \"confirmed\"\n[class.speech_b.fields]\n"
            "at_hand = { off = 0x148, ty = \"ptr\", group = \"ui\" }\n"
            "\n[class.speech]\ncopy_size = 0x38\nstatus = \"confirmed\"\n[class.speech.fields]\n"
            "spoken_to = { off = 0x28, ty = \"handle\", group = \"world\" }\n"
            "looks_at = { off = 0x30, ty = \"handle\", group = \"world\" }\n";
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  options.static_slots.emplace_back("talk_world", static_cast<std::uint32_t>(w.at("st_talk_world") - w.base));
  // The offer's two statics are items of the catalogue with no pattern: a build's table places them, or, as here,
  // a slot each.
  DiscoveryOptions unplaced = options;
  options.static_slots.emplace_back("speech_a", static_cast<std::uint32_t>(w.at("st_speech_a") - w.base));
  options.static_slots.emplace_back("speech_b", static_cast<std::uint32_t>(w.at("st_speech_b") - w.base));
  const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
  if (!d.has_value()) {
    for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
  }
  REQUIRE(d.has_value());
  ErBackend backend(*w.sys, *d);
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  using WA = ErBackend::WorldAlone;
  REQUIRE(w.npcs.size() >= 3);
  // The record, with the first NPC speaking; each NPC gets a speech part behind a longer parts block of its own.
  const std::uint64_t owner = w.mem.alloc(0x100), record = w.mem.alloc(0x600);
  w.mem.put<std::uint64_t>(w.at("st_talk_world"), owner);
  w.mem.put<std::uint64_t>(owner + 0x40, record);
  const std::uint64_t speaker = w.mem.get<std::uint64_t>(w.npcs[0] + 0x8);
  w.mem.put<std::uint64_t>(record + 0x4C0, speaker);
  w.mem.put<std::uint32_t>(record + 0x4D0, 7001);
  w.mem.put<float>(record + 0x4E0, 1.0f);
  // (Every character's parts block is as long as the layout now says, the player's too: the snapshot copies each.)
  std::array<std::uint64_t, 2> speech{};
  std::vector<std::uint64_t> everyone = w.npcs;
  everyone.push_back(w.player);
  for (std::size_t i = 0; i < everyone.size(); ++i) {
    const std::uint64_t old_parts = w.mem.get<std::uint64_t>(everyone[i] + 0x30), parts = w.mem.alloc(0x40);
    for (std::uint64_t at = 0; at < 0x28; at += 8) w.mem.put<std::uint64_t>(parts + at, w.mem.get<std::uint64_t>(old_parts + at));
    if (i < speech.size()) {
      speech[i] = w.mem.alloc(0x40);
      w.mem.put<std::uint64_t>(speech[i] + 0x28, ~0ull);
      w.mem.put<std::uint64_t>(parts + 0x28, speech[i]);
    }
    w.mem.put<std::uint64_t>(everyone[i] + 0x30, parts);
  }
  w.mem.put<std::uint64_t>(speech[0] + 0x28, w.player_handle);
  // The fade in every call; whom the speaker speaks to only in a call that copies the near characters.
  const WA plain = backend.world_alone(gt);
  REQUIRE(plain.talk.way);
  REQUIRE(plain.talk.fade.has_value());
  CHECK(*plain.talk.fade == 1.0f);
  CHECK_FALSE(plain.talk.spoken_read);
  // The offer's statics hold nothing yet: asked, nothing read, no fault.
  CHECK(plain.offer.asked);
  CHECK_FALSE(plain.offer.failed);
  CHECK_FALSE(plain.offer.kind.has_value());
  CHECK_FALSE(plain.offer.at_hand);
  const WA with = backend.world_alone(gt, true);
  REQUIRE(with.talk.spoken_read);
  REQUIRE(with.talk.spoken_to.has_value());
  CHECK(*with.talk.spoken_to == w.player_handle);
  CHECK(with.talk.spoken_self);
  // Where the speaker's look stands, by the character's own object, and the two words that tell whose it is.
  w.mem.put<std::uint64_t>(speech[0] + 0x30, 77);
  const auto place = backend.look_place(gt, w.npcs[0]);
  REQUIRE(place.has_value());
  CHECK(place->handle == speaker);
  CHECK(w.mem.get<std::uint64_t>(place->handle_at) == speaker);
  CHECK(place->speech == speech[0]);
  CHECK(w.mem.get<std::uint64_t>(place->speech_at) == speech[0]);
  CHECK(place->looks_at == speech[0] + 0x30);
  CHECK(place->looks == 77);
  CHECK(place->player == w.player_handle);
  CHECK_FALSE(place->dead);
  const auto life = w.mem.get<std::uint8_t>(w.npcs[0] + 0x21);
  w.mem.put<std::uint8_t>(w.npcs[0] + 0x21, static_cast<std::uint8_t>(life | 0x20));
  CHECK(backend.look_place(gt, w.npcs[0]).value().dead);
  w.mem.put<std::uint8_t>(w.npcs[0] + 0x21, life);
  CHECK_FALSE(backend.look_place(gt, w.npcs[2]).has_value());  // no speech part
  CHECK_FALSE(backend.look_place(gt, 0x18).has_value());
  // It names another: read, and not the player.
  w.mem.put<std::uint64_t>(speech[0] + 0x28, ~0ull);
  const WA other = backend.world_alone(gt, true);
  REQUIRE(other.talk.spoken_read);
  CHECK(*other.talk.spoken_to == ~0ull);
  CHECK_FALSE(other.talk.spoken_self);
  // No speaker: nobody's part is read.
  w.mem.put<std::uint64_t>(record + 0x4C0, ~0ull);
  w.mem.put<float>(record + 0x4E0, 0.25f);
  const WA silent = backend.world_alone(gt, true);
  CHECK_FALSE(silent.talk.spoken_read);
  CHECK(silent.talk.fade.value_or(0.0f) == 0.25f);
  // The offer: the two statics, each holding an object.
  REQUIRE(d->address(roles::Item::SpeechA).has_value());
  REQUIRE(d->address(roles::Item::SpeechB).has_value());
  const std::uint64_t slot_a = w.at("st_speech_a"), slot_b = w.at("st_speech_b");
  const std::uint64_t a = w.mem.alloc(0x80), b = w.mem.alloc(0x180);
  w.mem.put<std::uint64_t>(slot_a, a);
  w.mem.put<std::uint64_t>(slot_b, b);
  w.mem.put<std::uint32_t>(a + 0x2C, 0xFFFF'FFFFu);
  w.mem.put<float>(a + 0x5C, 0.0f);
  const WA no_offer = backend.world_alone(gt);
  CHECK(no_offer.offer.asked);
  CHECK_FALSE(no_offer.offer.failed);
  CHECK(no_offer.offer.kind.value_or(0) == 0xFFFF'FFFFu);
  CHECK(no_offer.offer.shown.value_or(-1.0f) == 0.0f);
  CHECK_FALSE(no_offer.offer.at_hand);
  // The snapshot says the same in its own words: no kind, not on screen, no one at hand.
  auto whole = std::make_unique<en::proto::WorldSnapshot>();
  REQUIRE(backend.snapshot(gt, *whole).has_value());
  CHECK_FALSE(whole->ui.offer_kind.has_value());
  CHECK(whole->ui.offer_shown == std::optional<bool>(false));
  CHECK_FALSE(whole->ui.offer_at_hand.has_value());
  // Offered with the second NPC, who speaks to no one yet.
  w.mem.put<std::uint32_t>(a + 0x2C, 3);
  w.mem.put<float>(a + 0x5C, 1.0f);
  w.mem.put<std::uint64_t>(b + 0x148, w.npcs[1]);
  const std::uint64_t second = w.mem.get<std::uint64_t>(w.npcs[1] + 0x8);
  const WA offered = backend.world_alone(gt);
  CHECK(offered.offer.kind.value_or(0) == 3);
  CHECK(offered.offer.shown.value_or(0.0f) == 1.0f);
  REQUIRE(offered.offer.at_hand);
  CHECK(offered.offer.at_hand_handle.value_or(0) == second);
  CHECK(offered.offer.at_hand_spoken.value_or(0) == ~0ull);
  REQUIRE(backend.snapshot(gt, *whole).has_value());
  CHECK(whole->ui.offer_kind == std::optional<std::uint32_t>(3));
  CHECK_FALSE(whole->ui.offer_talk.has_value());  // this layout names no number of a talk's
  CHECK(whole->ui.offer_shown == std::optional<bool>(true));
  REQUIRE(whole->ui.offer_at_hand.has_value());
  CHECK(whole->ui.offer_at_hand->raw == second);
  // The snapshot's reading does not ask whom the character at hand speaks to: two copies fewer than the frame's.
  {
    const std::uint64_t before = backend.reader().total_copies();
    const WA::OfferRead with_spoken = backend.offer_to_talk(gt, true);
    const std::uint64_t asked = backend.reader().total_copies() - before;
    const WA::OfferRead without_spoken = backend.offer_to_talk(gt);
    const std::uint64_t plain_cost = backend.reader().total_copies() - before - asked;
    CHECK(with_spoken.at_hand_spoken.has_value());
    CHECK_FALSE(without_spoken.at_hand_spoken.has_value());
    CHECK(plain_cost <= 6);
    CHECK(asked == plain_cost + 2);
  }
  // A fraction that is no number says nothing of the screen.
  w.mem.put<float>(a + 0x5C, std::numeric_limits<float>::quiet_NaN());
  REQUIRE(backend.snapshot(gt, *whole).has_value());
  CHECK_FALSE(whole->ui.offer_shown.has_value());
  CHECK(whole->ui.offer_kind == std::optional<std::uint32_t>(3));
  w.mem.put<float>(a + 0x5C, 1.0f);
  // A pointer to what is no character is not copied as one; an unaligned one is nothing.
  w.mem.put<std::uint64_t>(b + 0x148, owner);
  CHECK_FALSE(backend.world_alone(gt).offer.at_hand);
  REQUIRE(backend.snapshot(gt, *whole).has_value());
  CHECK_FALSE(whole->ui.offer_at_hand.has_value());
  w.mem.put<std::uint64_t>(b + 0x148, w.npcs[1] + 4);
  CHECK_FALSE(backend.world_alone(gt).offer.at_hand);
  // An object that cannot be read: told as failed, and the other part still read.
  w.mem.put<std::uint64_t>(slot_a, 0x0000'7000'0000'1000ull);
  w.mem.put<std::uint64_t>(b + 0x148, w.npcs[1]);
  const WA half = backend.world_alone(gt);
  CHECK(half.offer.failed);
  CHECK_FALSE(half.offer.kind.has_value());
  CHECK(half.offer.at_hand);
  REQUIRE(backend.snapshot(gt, *whole).has_value());
  CHECK_FALSE(whole->ui.offer_kind.has_value());
  CHECK_FALSE(whole->ui.offer_shown.has_value());
  CHECK(whole->ui.offer_at_hand.has_value());
  // A build that names the number of a talk's offer: whether it is one, as long as anything is offered.
  w.mem.put<std::uint64_t>(slot_a, a);
  {
    std::string named = layout;
    const std::string field = "offer_kind = { off = 0x2C, ty = \"u32\", group = \"ui\"";
    const std::size_t at = named.find(field);
    REQUIRE(at != std::string::npos);
    named.insert(at + field.size(), ", enum = \"offer\"");
    named += "\n[enum.offer]\nvalues = { 3 = \"talk\" }\n";
    const auto knows = discover(*w.sys, *gated, w.patterns, named, options);
    REQUIRE(knows.has_value());
    ErBackend sees(*w.sys, *knows);
    (void)sees.first_tick(gt, false);
    for (const auto& [number, talk] : {std::pair{3u, std::optional(true)}, std::pair{5u, std::optional(false)},
                                       std::pair{0xFFFF'FFFFu, std::optional<bool>()}}) {
      CAPTURE(number);
      w.mem.put<std::uint32_t>(a + 0x2C, number);
      REQUIRE(sees.snapshot(gt, *whole).has_value());
      CHECK(whole->ui.offer_talk == talk);
    }
  }
  // Not placed: nothing is asked, and the snapshot holds none of the three.
  {
    const auto bare = discover(*w.sys, *gated, w.patterns, layout, unplaced);
    REQUIRE(bare.has_value());
    CHECK_FALSE(bare->address(roles::Item::SpeechA).has_value());
    CHECK_FALSE(bare->address(roles::Item::SpeechB).has_value());
    ErBackend without(*w.sys, *bare);
    (void)without.first_tick(gt, false);
    CHECK_FALSE(without.world_alone(gt).offer.asked);
    REQUIRE(without.snapshot(gt, *whole).has_value());
    CHECK_FALSE(whole->ui.offer_kind.has_value());
    CHECK_FALSE(whole->ui.offer_shown.has_value());
    CHECK_FALSE(whole->ui.offer_at_hand.has_value());
  }
}

TEST_CASE("backend: a page that shows the player's name is up, by the layout's names for the open kinds (O265)") {
  const auto pages = [](const std::string& values, std::uint32_t up, bool any = false) {
    FakeWorld w;
    w.world();
    std::string layout = w.layout;
    if (!values.empty()) {
      const std::string kinds = "open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\"";
      const std::size_t at = layout.find(kinds);
      REQUIRE(at != std::string::npos);
      layout.insert(at + kinds.size(), ", bits = \"kinds\"");
      layout += "\n[bits.kinds.values]\n" + values;
    }
    auto gated = gate_image(*w.sys, w.builds);
    REQUIRE(gated.has_value());
    DiscoveryOptions options;
    options.frame = FrameProvider::OwnThread;
    const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
    if (!d.has_value()) {
      for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
    }
    REQUIRE(d.has_value());
    ErBackend backend(*w.sys, *d);
    const auto gt = en::proto::GameThread::issue();
    (void)backend.first_tick(gt, false);
    w.mem.put<std::uint32_t>(w.instance("menus") + 0x18, up);
    auto s = std::make_unique<en::proto::WorldSnapshot>();
    REQUIRE(backend.snapshot(gt, *s).has_value());
    return any ? s->ui.menu_page : s->ui.name_page;
  };
  using Page = std::optional<bool>;
  const std::string both = "4 = \"modal\"\n64 = \"status\"\n512 = \"system\"\n";
  CHECK(pages(both, 0) == Page(false));
  CHECK(pages(both, 4) == Page(false));
  CHECK(pages(both, 64 | 4) == Page(true));
  CHECK(pages(both, 512) == Page(true));
  CHECK(pages("4 = \"modal\"\n64 = \"status\"\n", 0) == Page());  // one alone can't say that no name is up
  CHECK(pages("", 64) == Page());                                   // and neither can a layout without the names
  // And any of the game's own pages, for what stands in the world beside somebody (the owner, 2027-01-01).
  const std::string every =
      "1 = \"page\"\n4 = \"modal\"\n16 = \"main\"\n256 = \"map\"\n4096 = \"grace\"\n512 = \"system\"\n";
  for (const std::uint32_t bit : {1u, 16u, 256u, 4096u, 512u}) CHECK(pages(every, bit, true) == Page(true));
  CHECK(pages(every, 0, true) == Page(false));
  CHECK(pages(every, 4, true) == Page(false));
  CHECK(pages(both, 512, true) == Page());  // without the main menu's own
}

TEST_CASE("backend: where the compass's switch stands, with the words that lead there; nothing without its two rows") {
  FakeWorld w;
  w.world();
  const std::string state = "\n[class.hud_leads]\ncopy_size = 0x80\nstatus = \"confirmed\"\n[class.hud_leads.fields]\n"
                            "hud_state = { off = 0x78, ty = \"u32\", group = \"ui\" }\n";
  const std::string on = "compass_on = { off = 0x1070, ty = \"u8\", far = true, group = \"ui\" }\n";
  const std::string cover = "compass_cover = { off = 0x1068, ty = \"u8\", far = true, group = \"ui\" }\n";
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  const std::uint64_t old = w.instance("hud"), hud = w.mem.alloc(0x1100);
  for (std::uint64_t at = 0; at < 0x50; at += 8) w.mem.put<std::uint64_t>(hud + at, w.mem.get<std::uint64_t>(old + at));
  w.mem.put<std::uint64_t>(w.at("st_hud"), hud);
  w.mem.put<std::uint8_t>(hud + 0x1070, 1);
  const auto gt = en::proto::GameThread::issue();
  const auto with = [&](const std::string& rows, auto check) {
    const auto d = discover(*w.sys, *gated, w.patterns, w.layout + state + rows, options);
    if (!d.has_value()) {
      for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
    }
    REQUIRE(d.has_value());
    ErBackend backend(*w.sys, *d);
    (void)backend.first_tick(gt, false);
    check(backend);
  };
  with(on + cover, [&](ErBackend& backend) {
    auto place = backend.switch_place(gt);
    REQUIRE(place.has_value());
    CHECK(place->object == hud);
    CHECK(w.mem.get<std::uint64_t>(place->object_at) == hud);
    CHECK(w.mem.get<std::uint64_t>(hud) == place->cls);
    CHECK(place->address == hud + 0x1070);
    CHECK(place->cover == hud + 0x1068);
    CHECK(place->is == 1);
    CHECK(place->covered == 0);
    w.mem.put<std::uint8_t>(hud + 0x1070, 0);
    w.mem.put<std::uint8_t>(hud + 0x1068, 1);
    place = backend.switch_place(gt);
    REQUIRE(place.has_value());
    CHECK(place->is == 0);
    CHECK(place->covered == 1);
    // No HUD (the title, a load), or an object without a first word: nothing.
    w.mem.put<std::uint64_t>(w.at("st_hud"), 0);
    CHECK_FALSE(backend.switch_place(gt).has_value());
    w.mem.put<std::uint64_t>(w.at("st_hud"), hud);
    const std::uint64_t cls = w.mem.get<std::uint64_t>(hud);
    w.mem.put<std::uint64_t>(hud, 0);
    CHECK_FALSE(backend.switch_place(gt).has_value());
    w.mem.put<std::uint64_t>(hud, cls);
    CHECK(backend.switch_place(gt).has_value());
  });
  with(on, [&](ErBackend& backend) { CHECK_FALSE(backend.switch_place(gt).has_value()); });
  with(cover, [&](ErBackend& backend) { CHECK_FALSE(backend.switch_place(gt).has_value()); });
}

TEST_CASE("backend: a talk's window is up, by the layout's names for the open kinds (O267)") {
  const auto window = [](const std::string& values, std::uint32_t up) {
    FakeWorld w;
    w.world();
    std::string layout = w.layout;
    const std::string kinds = "open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\"";
    const std::size_t at = layout.find(kinds);
    REQUIRE(at != std::string::npos);
    layout.insert(at + kinds.size(), ", bits = \"kinds\"");
    layout += "\n[bits.kinds.values]\n" + values;
    auto gated = gate_image(*w.sys, w.builds);
    REQUIRE(gated.has_value());
    DiscoveryOptions options;
    options.frame = FrameProvider::OwnThread;
    const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
    REQUIRE(d.has_value());
    ErBackend backend(*w.sys, *d);
    const auto gt = en::proto::GameThread::issue();
    (void)backend.first_tick(gt, false);
    w.mem.put<std::uint32_t>(w.instance("menus") + 0x18, up);
    auto s = std::make_unique<en::proto::WorldSnapshot>();
    REQUIRE(backend.snapshot(gt, *s).has_value());
    return s->ui.talk_window;
  };
  using Window = std::optional<bool>;
  const std::string both = "4 = \"modal\"\n32 = \"subtitle\"\n64 = \"grace\"\n128 = \"held\"\n";
  CHECK(window(both, 0) == Window(false));
  CHECK(window(both, 4) == Window(false));    // a prompt over the menus
  CHECK(window(both, 128) == Window(false));  // held for a moment of the game's own
  CHECK(window(both, 128 | 4) == Window(true));
  CHECK(window(both, 128 | 4 | 32) == Window(true));
  CHECK(window(both, 128 | 4 | 64) == Window(false));  // a grace's own menu
  CHECK(window("4 = \"modal\"\n", 4) == Window());  // both names, or nothing is told
}

TEST_CASE("backend: the three kept leads for the menus are read through the layout only where asked, the far one "
          "by a copy of its own and the HUD's through a class of its own") {
  FakeWorld w;
  w.world();
  std::string layout = w.layout;
  // The menus' class is copied further and gains two leads, one of them past the copy. The HUD's lead stands in
  // a class of its own.
  const auto change = [&](const std::string& from, const std::string& to) {
    const std::size_t at = layout.find(from);
    REQUIRE(at != std::string::npos);
    layout.replace(at, from.size(), to);
  };
  change("singleton = \"Menus\"\ncopy_size = 0x20", "singleton = \"Menus\"\ncopy_size = 0x60");
  change("open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" } }",
         "open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" }, "
         "menu_up = { off = 0x34, ty = \"u32\", group = \"ui\" }, "
         "npc_menu = { off = 0x200, ty = \"u32\", far = true, group = \"ui\" }, "
         "windows = { off = 0x208, ty = \"ptr\", far = true, group = \"ui\" } }");
  layout += "\n[class.windows]\ncopy_size = 0x60\nstatus = \"confirmed\"\n[class.windows.fields]\n"
            "window = { off = 0x10, ty = \"ptr\", group = \"ui\" }\nup = { off = 0x58, ty = \"u32\", group = \"ui\" }\n"
            "choice = { off = 0x178, ty = \"i32\", far = true, group = \"ui\" }\n";
  layout += "\n[class.window]\ncopy_size = 0x8\nstatus = \"confirmed\"\n[class.window.fields]\n"
            "kind = { off = 0x0, ty = \"ptr\", group = \"ui\", enum = \"talk_window\" }\n"
            "question = { off = 0x40, ty = \"ptr\", far = true, group = \"ui\" }\n"
            "list = { off = 0x80, ty = \"ptr\", far = true, group = \"ui\" }\n";
  for (const char* const of : {"window_list", "window_question"}) {
    layout += std::string("\n[class.") + of + "]\ncopy_size = 0x20\nstatus = \"confirmed\"\n[class." + of +
              ".fields]\ncount = { off = 0x18, ty = \"u32\", group = \"ui\" }\n"
              "lit = { off = 0x1C, ty = \"u32\", group = \"ui\" }\n";
  }
  layout += "\n[class.hud_leads]\ncopy_size = 0x80\nstatus = \"confirmed\"\n[class.hud_leads.fields]\n"
            "hud_state = { off = 0x78, ty = \"u32\", group = \"ui\" }\n";
  // A window's class, by the place in the image that its first word leads to; a shop's is neither kind's.
  layout += "\n[enum.talk_window]\nvalues = { 4096 = \"list\", 4352 = \"question\", 4608 = \"shop\" }\n";
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  const auto d = discover(*w.sys, *gated, w.patterns, layout, options);
  if (!d.has_value()) {
    for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
  }
  REQUIRE(d.has_value());
  // The menus' and the HUD's objects, each a longer one of the same class in the old one's place.
  const auto longer = [&](const char* item, std::uint64_t old_size, std::uint64_t size) {
    const std::uint64_t old = w.instance(item), now = w.mem.alloc(size);
    for (std::uint64_t at = 0; at < old_size; at += 8) w.mem.put<std::uint64_t>(now + at, w.mem.get<std::uint64_t>(old + at));
    w.mem.put<std::uint64_t>(w.at(std::string("st_") + item), now);
    return now;
  };
  const std::uint64_t menus = longer("menus", 0x20, 0x400), hud = longer("hud", 0x50, 0x100);
  w.mem.put<std::uint32_t>(menus + 0x34, 0x0100'0000u);
  w.mem.put<std::uint32_t>(menus + 0x200, 0xFFFF'FFFFu);
  w.mem.put<std::uint32_t>(hud + 0x78, 3);
  ErBackend backend(*w.sys, *d);
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  using WA = ErBackend::WorldAlone;
  using F = roles::Fld;
  static_assert(roles::kMenuLeadCount == 3);
  const auto at = [](F f) { return roles::index(f) - roles::index(F::MenuUp); };
  // Not asked: nothing of the leads is read, and no copy is spent on the far one or on the HUD's second reading.
  const WA plain = backend.world_alone(gt);
  CHECK_FALSE(plain.menu_leads.asked);
  for (const auto& v : plain.menu_leads.values) CHECK_FALSE(v.has_value());
  const std::uint64_t plain_copies = backend.reader().copies();
  // Asked: each lead by its row, as read.
  backend.set_menu_leads(true);
  const WA asked = backend.world_alone(gt);
  CHECK(asked.menu_leads.asked);
  CHECK_FALSE(asked.menu_leads.failed);
  const auto& v = asked.menu_leads.values;
  CHECK(v[at(F::MenuUp)] == std::optional<std::uint64_t>(0x0100'0000u));
  CHECK(v[at(F::NpcMenu)] == std::optional<std::uint64_t>(0xFFFF'FFFFu));
  CHECK(v[at(F::HudLeadState)] == std::optional<std::uint64_t>(3));
  // The far lead, the HUD's static and its object.
  CHECK(backend.reader().copies() == plain_copies + 3);
  // They change.
  w.mem.put<std::uint32_t>(menus + 0x34, 0x0200'0000u);
  w.mem.put<std::uint32_t>(menus + 0x200, 1);
  w.mem.put<std::uint32_t>(hud + 0x78, 0);
  const WA later = backend.world_alone(gt);
  CHECK(later.menu_leads.values[at(F::MenuUp)] == std::optional<std::uint64_t>(0x0200'0000u));
  CHECK(later.menu_leads.values[at(F::NpcMenu)] == std::optional<std::uint64_t>(1));
  CHECK(later.menu_leads.values[at(F::HudLeadState)] == std::optional<std::uint64_t>(0));
  // A HUD that is not there (the title, a load) is no fault: its lead has no value, the menus' are read as before.
  const std::uint64_t hud_static = w.at("st_hud");
  w.mem.put<std::uint64_t>(hud_static, 0);
  const WA none = backend.world_alone(gt);
  CHECK(none.menu_leads.asked);
  CHECK_FALSE(none.menu_leads.failed);
  CHECK_FALSE(none.menu_leads.values[at(F::HudLeadState)].has_value());
  CHECK(none.menu_leads.values[at(F::MenuUp)] == std::optional<std::uint64_t>(0x0200'0000u));
  // A HUD whose memory cannot be read: its lead has no value, the look says that it failed, and the others are
  // read as before.
  w.mem.put<std::uint64_t>(hud_static, 0x7000'0000'0000ull);
  const WA gone = backend.world_alone(gt);
  CHECK(gone.menu_leads.failed);
  CHECK_FALSE(gone.menu_leads.values[at(F::HudLeadState)].has_value());
  CHECK(gone.menu_leads.values[at(F::NpcMenu)] == std::optional<std::uint64_t>(1));
  // The snapshot is none the worse with the HUD back: the HUD's own class and the ui group read as before.
  w.mem.put<std::uint64_t>(hud_static, hud);
  en::proto::WorldSnapshot snap;
  REQUIRE(backend.snapshot(gt, snap).has_value());
  CHECK(backend.book().state(Group::Ui) != GroupState::Tripped);
  // The snapshot itself has the number of the entry chosen last only once the talk's words have been asked for.
  using Entry = std::optional<std::uint32_t>;
  CHECK(snap.ui.talk_entry == Entry());
  backend.set_menu_leads(false);
  CHECK(backend.ask_talk({}));
  const auto entry = [&](std::uint32_t number) {
    w.mem.put<std::uint32_t>(menus + 0x200, number);
    REQUIRE(backend.snapshot(gt, snap).has_value());
    return snap.ui.talk_entry;
  };
  CHECK(entry(en::proto::Ui::kNoEntry) == Entry(en::proto::Ui::kNoEntry));
  CHECK(entry(99) == Entry(99));
  CHECK(entry(0) == Entry(0));
  // And the talk's windows have their own, behind the menus; without them neither the entry nor the menus go.
  const std::uint64_t windows = w.mem.alloc(0x200);
  w.mem.put<std::uint64_t>(menus + 0x208, windows);
  w.mem.put<std::uint32_t>(windows + 0x178, 2);
  CHECK(entry(99) == Entry(99));
  CHECK(snap.ui.talk_choice == Entry(2));
  w.mem.put<std::uint32_t>(windows + 0x178, 0xFFFF'FFFFu);
  CHECK(entry(99) == Entry(99));
  CHECK(snap.ui.talk_choice == Entry(en::proto::Ui::kNoEntry));
  for (const std::uint64_t none : {std::uint64_t{0}, std::uint64_t{0x7000'0000'0000}}) {
    w.mem.put<std::uint64_t>(menus + 0x208, none);
    CHECK(entry(98) == Entry(98));
    CHECK(snap.ui.talk_choice == Entry());
  }
  // The window that is up tells its lines and which is lit, by the kind whose place holds something that can be that.
  using Lines = en::proto::Ui::Lines;
  using Told = std::pair<std::optional<Lines>, std::optional<Lines>>;
  const std::uint64_t window = w.mem.alloc(0x100), list = w.mem.alloc(0x40), question = w.mem.alloc(0x40);
  w.mem.put<std::uint64_t>(menus + 0x208, windows);
  w.mem.put<std::uint64_t>(windows + 0x10, window);
  const auto put = [&](std::uint64_t at, std::uint32_t count, std::uint32_t lit) {
    w.mem.put<std::uint32_t>(at + 0x18, count);
    w.mem.put<std::uint32_t>(at + 0x1C, lit);
  };
  const auto told = [&] {
    CHECK(entry(98) == Entry(98));
    CHECK(snap.ui.talk_kind == std::nullopt);
    return Told(snap.ui.talk_list, snap.ui.talk_question);
  };
  w.mem.put<std::uint64_t>(window + 0x80, list);
  put(list, 5, 2);
  CHECK(told() == Told());  // none is up, though the last one's pointer stays
  w.mem.put<std::uint32_t>(windows + 0x58, 1);
  CHECK(told() == Told(Lines{5, 2}, std::nullopt));
  CHECK(snap.ui.talk_window_number == 1);
  put(list, 5, 4);
  CHECK(told() == Told(Lines{5, 4}, std::nullopt));
  CHECK(snap.ui.talk_window_number == 1);
  w.mem.put<std::uint64_t>(window + 0x40, question);
  put(question, 2, 1);
  CHECK(told() == Told(Lines{5, 4}, Lines{2, 1}));  // which of them it is nobody can say yet
  put(list, 5, 5);
  CHECK(told() == Told(std::nullopt, Lines{2, 1}));
  for (const std::uint32_t none : {0u, 41u, 0xFFFF'FFFFu}) {
    put(question, none, 0);
    CHECK(told() == Told());
  }
  put(question, 40, 39);
  CHECK(told() == Told(std::nullopt, Lines{40, 39}));
  for (const std::uint64_t none : {std::uint64_t{0}, std::uint64_t{0x3F80'0000'3F80'0000}, window + 3}) {
    w.mem.put<std::uint64_t>(window + 0x40, none);
    CHECK(told() == Told());
  }
  w.mem.put<std::uint64_t>(window + 0x40, question);
  CHECK(snap.ui.talk_window_number == 1);
  w.mem.put<std::uint32_t>(windows + 0x58, 2);
  CHECK(told() == Told());
  CHECK(snap.ui.talk_window_number == 1);
  // Each that comes up has another number, at the same place after none was, or at another place at once.
  put(question, 2, 0);
  w.mem.put<std::uint32_t>(windows + 0x58, 1);
  CHECK(told() == Told(std::nullopt, Lines{2, 0}));
  CHECK(snap.ui.talk_window_number == 2);
  const std::uint64_t next = w.mem.alloc(0x100);
  w.mem.put<std::uint64_t>(next + 0x80, list);
  w.mem.put<std::uint64_t>(windows + 0x10, next);
  put(list, 3, 0);
  CHECK(told() == Told(Lines{3, 0}, std::nullopt));
  CHECK(snap.ui.talk_window_number == 3);
  // And which kind it is, by the place in the image that its first word leads to, and by that alone.
  using Kind = en::proto::Ui::Window;
  const auto kind = [&](std::uint64_t word) {
    w.mem.put<std::uint64_t>(next, word);
    CHECK(entry(98) == Entry(98));
    return snap.ui.talk_kind;
  };
  const std::uint64_t image = d->module_base();
  CHECK(kind(image + 4096) == Kind::List);
  CHECK(snap.ui.talk_class == 4096u);
  CHECK(kind(4096) == std::nullopt);
  CHECK(snap.ui.talk_class == std::nullopt);  // not in the image
  CHECK(kind(0x7000'0000'0000) == std::nullopt);
  CHECK(snap.ui.talk_class == std::nullopt);
  CHECK(kind(image + 4864) == std::nullopt);
  CHECK(snap.ui.talk_class == 4864u);  // a class that the layout doesn't name
  CHECK(kind(image) == std::nullopt);
  CHECK(snap.ui.talk_list == Lines{3, 0});
  CHECK(kind(image + 4352) == std::nullopt);  // a question's, with a list's lines
  CHECK(snap.ui.talk_list == Lines{3, 0});
  CHECK(kind(image + 4608) == std::nullopt);  // a shop's has none, whatever stands there
  CHECK(snap.ui.talk_list == std::nullopt);
  // With a question's lines beside them it is neither for certain, by whichever word; with those alone, a question.
  put(question, 2, 0);
  w.mem.put<std::uint64_t>(next + 0x40, question);
  for (const std::uint64_t word : {4096u, 4352u}) {
    CHECK(kind(image + word) == std::nullopt);
    CHECK(snap.ui.talk_list == Lines{3, 0});
    CHECK(snap.ui.talk_question == Lines{2, 0});
  }
  CHECK(kind(image + 4608) == std::nullopt);
  CHECK(snap.ui.talk_question == std::nullopt);
  w.mem.put<std::uint64_t>(next + 0x80, 0);
  CHECK(kind(image + 4096) == std::nullopt);
  CHECK(kind(image + 4352) == Kind::Question);
  w.mem.put<std::uint64_t>(next + 0x80, list);
  w.mem.put<std::uint64_t>(next + 0x40, 0);
  CHECK(kind(image + 4096) == Kind::List);
  put(list, 2, 0);
  CHECK(kind(image + 4096) == Kind::List);
  w.mem.put<std::uint32_t>(windows + 0x58, 0);  // gone: of no kind, though its pointer stays
  CHECK(kind(image + 4096) == std::nullopt);
  CHECK(snap.ui.talk_class == std::nullopt);
  CHECK(backend.book().state(Group::Ui) != GroupState::Tripped);
}

// The menus with a shop's page up: its cells, the row of its kinds and its own list, whose entries are `step` bytes long.
struct PageWorld {
  static WorldOptions options() {
    WorldOptions o;
    o.wares = true;  // for the kinds of the things in the player's own list
    o.own = true;
    return o;
  }
  FakeWorld w{options()};
  std::uint32_t step;
  std::optional<Discovery> found;  // the backend goes by it
  std::unique_ptr<ErBackend> backend;
  en::proto::GameThread gt = en::proto::GameThread::issue();
  std::uint64_t base = 0, menus = 0, windows = 0, window = 0, goods = 0, cells = 0, things = 0, kinds = 0, row = 0;
  en::proto::WorldSnapshot snap;

  explicit PageWorld(std::uint32_t entry) : step(entry) {
    w.world();
    std::string layout = w.layout;
    const auto change = [&](const std::string& from, const std::string& to) {
      const std::size_t at = layout.find(from);
      REQUIRE(at != std::string::npos);
      layout.replace(at, from.size(), to);
    };
    change("singleton = \"Menus\"\ncopy_size = 0x20", "singleton = \"Menus\"\ncopy_size = 0x60");
    change("open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" } }",
           "open_kinds = { off = 0x18, ty = \"u32\", group = \"ui\" }, "
           "npc_menu = { off = 0x200, ty = \"u32\", far = true, group = \"ui\" }, "
           "box = { off = 0x204, ty = \"u32\", far = true, group = \"ui\" }, "
           "windows = { off = 0x208, ty = \"ptr\", far = true, group = \"ui\" } }");
    const auto cls = [&](const std::string& name, const std::string& size, const std::string& fields) {
      layout += "\n[class." + name + "]\n" + size + "\nstatus = \"confirmed\"\n[class." + name + ".fields]\n" + fields;
    };
    cls("windows", "copy_size = 0x60",
        "window = { off = 0x10, ty = \"ptr\", group = \"ui\" }\nup = { off = 0x58, ty = \"u32\", group = \"ui\" }\n"
        "choice = { off = 0x178, ty = \"i32\", far = true, group = \"ui\" }\n");
    cls("window", "copy_size = 0x8",
        "kind = { off = 0x0, ty = \"ptr\", group = \"ui\", enum = \"talk_window\" }\n"
        "kinds = { off = 0x80, ty = \"ptr\", far = true, group = \"ui\" }\n"
        "goods = { off = 0x88, ty = \"ptr\", far = true, group = \"ui\" }\n");
    cls("window_goods", "copy_size = 0x10",
        "cells = { off = 0x8, ty = \"ptr\", group = \"ui\" }\n"
        "things = { off = 0x40, ty = \"ptr\", far = true, group = \"ui\" }\n");
    cls("goods_cells", "copy_size = 0x20",
        "count = { off = 0x10, ty = \"i32\", group = \"ui\" }\nlit = { off = 0x14, ty = \"i32\", group = \"ui\" }\n"
        "columns = { off = 0x18, ty = \"i32\", group = \"ui\" }\n");
    cls("page_things", "copy_size = 0x28",
        "first = { off = 0x18, ty = \"ptr\", group = \"ui\" }\nend = { off = 0x20, ty = \"ptr\", group = \"ui\" }\n");
    cls("page_thing", "stride = " + std::to_string(step),
        "many = { off = 0x0, ty = \"u32\", group = \"ui\" }\nthing = { off = 0xC, ty = \"u32\", group = \"ui\" }\n"
        "handle = { off = 0x10, ty = \"u32\", group = \"ui\" }\n");
    cls("window_kinds", "copy_size = 0x10", "row = { off = 0x8, ty = \"ptr\", group = \"ui\" }\n");
    cls("kinds_row", "copy_size = 0x8", "lit = { off = 0x4, ty = \"i32\", group = \"ui\" }\n");
    layout += "\n[enum.talk_window]\nvalues = { 4096 = \"list\", 4608 = \"shop\" }\n";
    auto gated = gate_image(*w.sys, w.builds);
    REQUIRE(gated.has_value());
    DiscoveryOptions options;
    options.frame = FrameProvider::OwnThread;
    options.partial = true;
    auto d = discover(*w.sys, *gated, w.patterns, layout, options);
    if (!d.has_value()) {
      for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
    }
    REQUIRE(d.has_value());
    const std::uint64_t old = w.instance("menus");
    menus = w.mem.alloc(0x400);
    for (std::uint64_t at = 0; at < 0x20; at += 8) {
      w.mem.put<std::uint64_t>(menus + at, w.mem.get<std::uint64_t>(old + at));
    }
    w.mem.put<std::uint64_t>(w.at("st_menus"), menus);
    found.emplace(std::move(*d));
    base = found->module_base();
    backend = std::make_unique<ErBackend>(*w.sys, *found);
    (void)backend->first_tick(gt, false);
    CHECK(backend->ask_talk({}));
    windows = w.mem.alloc(0x200);
    for (std::uint64_t* const of : {&window, &goods}) *of = w.mem.alloc(0x100);
    for (std::uint64_t* const of : {&cells, &things, &kinds, &row}) *of = w.mem.alloc(0x40);
    w.mem.put<std::uint64_t>(menus + 0x208, windows);
    w.mem.put<std::uint64_t>(windows + 0x10, window);
    w.mem.put<std::uint32_t>(windows + 0x58, 1);
    w.mem.put<std::uint64_t>(window, base + 4608);
    w.mem.put<std::uint64_t>(window + 0x80, kinds);
    w.mem.put<std::uint64_t>(window + 0x88, goods);
    w.mem.put<std::uint64_t>(goods + 0x8, cells);
    w.mem.put<std::uint64_t>(goods + 0x40, things);
    w.mem.put<std::uint64_t>(kinds + 0x8, row);
    w.mem.put<std::uint32_t>(row + 0x4, 12);
    w.mem.put<std::uint32_t>(cells + 0x18, 5);
  }
  void thing(std::uint64_t list, std::uint32_t at, std::uint32_t many, std::uint32_t number, std::uint32_t handle) {
    w.mem.put<std::uint32_t>(list + std::uint64_t{at} * step, many);
    w.mem.put<std::uint32_t>(list + std::uint64_t{at} * step + 0xC, number);
    w.mem.put<std::uint32_t>(list + std::uint64_t{at} * step + 0x10, handle);
  }
  // The page with that list, as many cells as it has entries, and the first of them lit.
  void show(std::uint64_t list, std::uint32_t count) {
    w.mem.put<std::uint64_t>(things + 0x18, list);
    w.mem.put<std::uint64_t>(things + 0x20, list + std::uint64_t{count} * step);
    w.mem.put<std::uint32_t>(cells + 0x10, count);
    w.mem.put<std::uint32_t>(cells + 0x14, 0);
  }
  const en::proto::Ui& look() {
    REQUIRE(backend->snapshot(gt, snap).has_value());
    return snap.ui;
  }
};

TEST_CASE("backend: a shop's page tells which cell is lit and, by the page's own list, what stands there") {
  constexpr std::uint32_t kStep = 0x18;
  PageWorld p(kStep);
  FakeWorld& w = p.w;
  ErBackend& backend = *p.backend;
  const auto& gt = p.gt;
  const std::uint64_t menus = p.menus, windows = p.windows, window = p.window, goods = p.goods, cells = p.cells,
                      things = p.things, row = p.row, list = w.mem.alloc(0x200);
  const auto thing = [&](std::uint32_t at, std::uint32_t many, std::uint32_t number, std::uint32_t handle) {
    p.thing(list, at, many, number, handle);
  };
  const auto length = [&](std::uint64_t bytes) { w.mem.put<std::uint64_t>(things + 0x20, list + bytes); };
  const auto put = [&](std::uint32_t count, std::uint32_t lit) {
    w.mem.put<std::uint32_t>(cells + 0x10, count);
    w.mem.put<std::uint32_t>(cells + 0x14, lit);
  };
  w.mem.put<std::uint64_t>(things + 0x18, list);
  thing(0, 1, 0x1000'2710u, 0x9080'00ECu);
  thing(1, 23, 0x4000'06A4u, 0xB000'06A4u);
  length(5 * kStep);
  put(5, 1);

  using Page = en::proto::Ui::Page;
  using Told = std::optional<Page>;
  en::proto::WorldSnapshot snap;
  const auto look = [&] {
    REQUIRE(backend.snapshot(gt, snap).has_value());
    Told told = snap.ui.shop_page;
    if (told) told->filled = told->counted = 0;  // (below)
    return told;
  };
  using en::proto::ItemKind;
  const auto page = [](std::uint16_t count, std::uint16_t lit, std::uint16_t listed) {
    return Page{count, lit, listed, 0, false, 5, 12};
  };
  const Page second{5, 1, 5, 0, false, 5, 12, false, true, ItemKind::Goods, 1700, 0xB000'06A4u, 23};
  CHECK(look() == Told(second));
  CHECK(snap.ui.talk_list == std::nullopt);
  put(5, 0);
  CHECK(look() == Told(Page{5, 0, 5, 0, false, 5, 12, false, true, ItemKind::Armour, 10000, 0x9080'00ECu, 1}));
  // An empty cell, by nothing or by all ones where its number would stand.
  Page empty = page(5, 2, 5);
  empty.told = true;
  for (const std::uint32_t none : {0u, 0xFFFF'FFFFu}) {
    thing(2, none, none, none);
    put(5, 2);
    CHECK(look() == Told(empty));
  }
  // A kind that no list has, and a thing of which there are none, are nothing that can be told.
  for (const auto& [number, many] : {std::pair{0x5000'2710u, 1u}, std::pair{0x4000'2710u, 0u}}) {
    thing(2, many, number, 0xB000'2710u);
    CHECK(look() == Told(page(5, 2, 5)));
  }
  // The box over the page, how many stand in a row, and the kind of things shown; none of them costs the cell.
  put(5, 1);
  w.mem.put<std::uint32_t>(menus + 0x204, 1);
  Page with = second;
  with.box = true;
  CHECK(look() == Told(with));
  w.mem.put<std::uint32_t>(menus + 0x204, 2);  // (no more than a mark that is there or isn't)
  CHECK(look() == Told(second));
  w.mem.put<std::uint32_t>(menus + 0x204, 0);
  for (const std::uint32_t none : {0u, 33u, 0xFFFF'FFFFu}) {
    w.mem.put<std::uint32_t>(cells + 0x18, none);
    with = second;
    with.across = 0;
    CHECK(look() == Told(with));
  }
  w.mem.put<std::uint32_t>(cells + 0x18, 5);
  for (const std::uint32_t none : {32u, 0xFFFF'FFFFu}) {
    w.mem.put<std::uint32_t>(row + 0x4, none);
    with = second;
    with.tab = en::proto::Ui::kNoTab;
    CHECK(look() == Told(with));
  }
  w.mem.put<std::uint32_t>(row + 0x4, 12);
  // A list that has more entries or fewer than the page has cells doesn't say what stands in one of them.
  for (const std::uint16_t n : {std::uint16_t{4}, std::uint16_t{6}, std::uint16_t{0}}) {
    length(n * kStep);
    CHECK(look() == Told(page(5, 1, n)));
  }
  // Nor does one whose end stands before its beginning, inside an entry, or farther away than any list goes.
  const std::uint64_t five = 5 * kStep;
  for (const std::uint64_t bytes : {0 - five, five + 8, std::uint64_t{4097 * kStep}}) {
    length(bytes);
    CHECK(look() == Told(page(5, 1, 0)));
  }
  length(5 * kStep);
  for (const std::uint64_t none : {std::uint64_t{0}, std::uint64_t{0x7000'0000'0000}, list + 4}) {
    w.mem.put<std::uint64_t>(things + 0x18, none);
    const Told told = look();
    REQUIRE(told.has_value());
    CHECK_FALSE(told->told);
    CHECK(told->number == 0);
    w.mem.put<std::uint64_t>(things + 0x18, list);
    w.mem.put<std::uint64_t>(goods + 0x40, none);
    CHECK(look() == Told(page(5, 1, 0)));
    w.mem.put<std::uint64_t>(goods + 0x40, things);
  }
  CHECK(look() == Told(second));
  // A page with nothing on it, whatever stands for the lit cell; and numbers that can be no cells.
  length(0);
  for (const std::uint32_t lit : {0u, 7u, 0xFFFF'FFFFu}) {
    put(0, lit);
    CHECK(look() == Told(page(0, 0, 0)));
  }
  length(5 * kStep);
  for (const auto& [count, lit] :
       {std::pair{5u, 5u}, std::pair{5u, 0xFFFF'FFFFu}, std::pair{4097u, 1u}, std::pair{0xFFFF'FFFFu, 1u}}) {
    put(count, lit);
    CHECK(look() == Told());
  }
  put(5, 1);
  for (const std::uint64_t none : {std::uint64_t{0}, std::uint64_t{0x7000'0000'0000}, cells + 4}) {
    w.mem.put<std::uint64_t>(goods + 0x8, none);
    CHECK(look() == Told());
  }
  w.mem.put<std::uint64_t>(goods + 0x8, cells);
  CHECK(look() == Told(second));
  // Another window has something else at those places, and one that has gone has anything there.
  w.mem.put<std::uint64_t>(window, p.base + 4096);
  CHECK(look() == Told());
  w.mem.put<std::uint64_t>(window, p.base + 4608);
  w.mem.put<std::uint32_t>(windows + 0x58, 0);
  CHECK(look() == Told());
  w.mem.put<std::uint32_t>(windows + 0x58, 1);
  CHECK(look() == Told(second));
  // The light that moves on, or another list in the page, while the entry is read: then this look doesn't say.
  auto& copier = w.sys->fake_copier();
  copier.before_copy = [&](std::uint64_t address) {
    if (address == list + kStep) w.mem.put<std::uint32_t>(cells + 0x14, 0);
  };
  CHECK(look() == Told(page(5, 1, 5)));
  w.mem.put<std::uint32_t>(cells + 0x14, 1);
  copier.before_copy = [&](std::uint64_t address) {
    if (address == list + kStep) w.mem.put<std::uint64_t>(things + 0x18, list + kStep);
  };
  CHECK(look() == Told(page(5, 1, 5)));
  w.mem.put<std::uint64_t>(things + 0x18, list);
  copier.before_copy = nullptr;
  CHECK(look() == Told(second));
  // How many of its cells hold a thing is told once the whole list was looked through, four pieces a look.
  const auto counted = [&]() -> std::optional<std::uint32_t> {
    REQUIRE(backend.snapshot(gt, snap).has_value());
    if (!snap.ui.shop_page || !snap.ui.shop_page->counted) return std::nullopt;
    return snap.ui.shop_page->filled;
  };
  using Count = std::optional<std::uint32_t>;
  thing(2, 0, 0, 0);
  CHECK(counted() == Count(2));
  thing(2, 1, 0x4000'2710u, 1);
  CHECK(counted() == Count(3));
  const std::uint64_t more = w.mem.alloc(1600 * kStep);
  for (std::uint32_t i = 0; i < 1300; ++i) w.mem.put<std::uint32_t>(more + i * kStep + 0xC, 0x4000'1000u + i);
  w.mem.put<std::uint32_t>(more + 1300 * kStep + 0xC, 0xFFFF'FFFFu);
  w.mem.put<std::uint64_t>(things + 0x18, more);
  w.mem.put<std::uint64_t>(things + 0x20, more + 1600 * kStep);
  put(1600, 1);
  CHECK(counted() == std::nullopt);  // 680 of them, and then 1,360
  CHECK(counted() == std::nullopt);
  CHECK(counted() == Count(1300));
  w.mem.put<std::uint32_t>(more + 1300 * kStep + 0xC, 0x4000'2000u);
  CHECK(counted() == Count(1300));
  CHECK(counted() == Count(1300));
  CHECK(counted() == Count(1301));
  w.mem.put<std::uint32_t>(row + 0x4, 13);  // another tab: from the beginning, though the list stands where it stood
  CHECK(counted() == std::nullopt);
  CHECK(counted() == std::nullopt);
  CHECK(counted() == Count(1301));
  w.mem.put<std::uint32_t>(windows + 0x58, 0);
  CHECK(counted() == std::nullopt);
  w.mem.put<std::uint32_t>(windows + 0x58, 1);
  CHECK(counted() == std::nullopt);
  CHECK(counted() == std::nullopt);
  CHECK(counted() == Count(1301));
  // The same list with fewer, and another list with as many: each from the beginning.
  w.mem.put<std::uint64_t>(things + 0x20, more + 800 * kStep);
  put(800, 1);
  CHECK(counted() == std::nullopt);
  CHECK(counted() == Count(800));
  const std::uint64_t other = w.mem.alloc(800 * kStep);
  for (std::uint32_t i = 0; i < 50; ++i) w.mem.put<std::uint32_t>(other + i * kStep + 0xC, 0x4000'1000u + i);
  w.mem.put<std::uint64_t>(things + 0x18, other);
  w.mem.put<std::uint64_t>(things + 0x20, other + 800 * kStep);
  CHECK(counted() == std::nullopt);
  CHECK(counted() == Count(50));
  CHECK(backend.book().state(Group::Ui) != GroupState::Tripped);
}

TEST_CASE("backend: what stands in each cell of a shop's page is told once the whole list read the same twice") {
  PageWorld p(0xD8);  // 18 entries to a piece, 72 to a look
  using en::proto::ItemKind;
  using en::proto::page_thing;
  using en::proto::PageThing;
  using Things = std::vector<PageThing>;
  const auto told = [&]() -> Things {
    const auto& ui = p.look();
    return {ui.page_things.begin(), ui.page_things.end()};
  };
  const auto after = [&](int looks) {  // what each look but the last tells is nothing
    for (int i = 1; i < looks; ++i) CHECK(told().empty());
    return told();
  };
  // A thing of each kind, between empty cells told by nothing and by all ones.
  const std::uint64_t five = p.w.mem.alloc(8 * 0xD8);
  p.thing(five, 0, 3, 0x4000'06A4u, 0xB000'06A4u);
  p.thing(five, 1, 0, 0, 0x1234u);
  p.thing(five, 2, 1, 0x000F'4240u, 0x8080'0001u);
  p.thing(five, 3, 1, 0xFFFF'FFFFu, 0xFFFF'FFFFu);
  p.thing(five, 4, 1, 0x1000'2710u, 0x9080'00ECu);
  p.thing(five, 5, 1, 0x2000'03E8u, 0xA080'0002u);
  p.thing(five, 6, 1, 0x8000'2710u, 0xC080'0003u);
  p.thing(five, 7, 9, 0x4000'06A4u, 0);
  p.show(five, 8);
  const Things all{{page_thing(ItemKind::Goods, 1700), 0xB000'06A4u},
                   {},
                   {page_thing(ItemKind::Weapon, 1'000'000), 0x8080'0001u},
                   {},
                   {page_thing(ItemKind::Armour, 10'000), 0x9080'00ECu},
                   {page_thing(ItemKind::Talisman, 1000), 0xA080'0002u},
                   {page_thing(ItemKind::Ash, 10'000), 0xC080'0003u},
                   {page_thing(ItemKind::Goods, 1700), 0}};
  CHECK(after(2) == all);
  CHECK(told() == all);
  CHECK(p.snap.ui.shop_page->filled == 6);
  // How many there are, and which cell is lit, are no part of it.
  p.w.mem.put<std::uint32_t>(five, 2);
  p.w.mem.put<std::uint32_t>(p.cells + 0x14, 4);
  CHECK(told() == all);
  // Two things that change places, with everything else as it was; a handle alone; and a cell that empties.
  p.thing(five, 4, 1, 0x2000'03E8u, 0xA080'0002u);
  p.thing(five, 5, 1, 0x1000'2710u, 0x9080'00ECu);
  Things now = all;
  std::swap(now[4], now[5]);
  CHECK(after(2) == now);
  p.w.mem.put<std::uint32_t>(five + 7 * 0xD8 + 0x10, 77);
  now[7].one = 77;
  CHECK(after(2) == now);
  p.thing(five, 2, 0, 0, 0);
  now[2] = {};
  CHECK(after(2) == now);
  p.w.mem.put<std::uint32_t>(five + 0x10, 78);  // the first of them: the rest of that round reads as before
  now[0].one = 78;
  CHECK(after(2) == now);
  // A kind that no list has, or a number of nothing, at one place: the page isn't told at all.
  for (const std::uint32_t odd : {0x5000'2710u, 0x3000'0001u, 0x4000'0000u, 0x1000'0000u}) {
    p.thing(five, 2, 1, odd, 5);
    CHECK(after(4).empty());
    CHECK(p.snap.ui.shop_page->filled == 6);
  }
  p.thing(five, 2, 0, 0, 0);
  CHECK(after(2) == now);
  // Another tab, another window, and a list that has gone elsewhere: each from the beginning.
  p.w.mem.put<std::uint32_t>(p.row + 0x4, 3);
  CHECK(after(2) == now);
  p.w.mem.put<std::uint32_t>(p.windows + 0x58, 0);
  CHECK(told().empty());
  p.w.mem.put<std::uint32_t>(p.windows + 0x58, 1);
  CHECK(after(2) == now);
  const std::uint64_t moved = p.w.mem.alloc(8 * 0xD8);
  for (std::uint64_t at = 0; at < 8 * 0xD8; at += 8) p.w.mem.put(moved + at, p.w.mem.get<std::uint64_t>(five + at));
  p.show(moved, 8);
  CHECK(after(2) == now);
  // Nothing where the page has more cells than its list has entries, and nothing on a page that is empty.
  p.w.mem.put<std::uint32_t>(p.cells + 0x10, 10);
  CHECK(after(3).empty());
  p.show(moved, 0);
  CHECK(after(3).empty());

  // As many as there is room for, in six looks a round; one more, and nothing is told of it but the count.
  const std::uint64_t many = p.w.mem.alloc(401 * 0xD8);
  Things long_one;
  for (std::uint32_t i = 0; i < 401; ++i) {
    p.thing(many, i, 1, 0x4000'1000u + i, 0xB000'1000u + i);
    if (i < 400) long_one.push_back({page_thing(ItemKind::Goods, 0x1000 + i), 0xB000'1000u + i});
  }
  p.show(many, 401);
  CHECK(after(32).empty());
  CHECK(p.snap.ui.shop_page->filled == 401);
  p.show(many, 400);
  CHECK(after(12) == long_one);
  CHECK(told() == long_one);
  // A list that is sorted anew while it is looked through: never half old and half new, wherever the look stands.
  for (int lead = 0; lead < 6; ++lead) {
    CAPTURE(lead);
    for (int i = 0; i < lead; ++i) CHECK(told() == long_one);
    for (std::uint32_t i = 0; i < 400; ++i) p.thing(many, i, 1, 0x4000'1000u + 399 - i, 0xB000'1000u + 399 - i);
    Things other(long_one.rbegin(), long_one.rend());
    int looks = 0;
    for (; looks < 20; ++looks) {
      if (const Things t = told(); !t.empty()) {
        CHECK(t == other);
        break;
      }
    }
    CHECK(looks >= 11);
    CHECK(looks <= 12);
    for (std::uint32_t i = 0; i < 400; ++i) p.thing(many, i, 1, 0x4000'1000u + i, 0xB000'1000u + i);
    while (told() != long_one) REQUIRE(++looks < 60);
  }
  // The list goes elsewhere, or gets longer, in the middle of a look: what was read then may be anything.
  auto& copier = p.w.sys->fake_copier();
  for (const std::uint64_t which : {p.things + 0x18, p.things + 0x20}) {
    const auto was = p.w.mem.get<std::uint64_t>(which);
    int seen = 0;
    copier.before_copy = [&](std::uint64_t address) {
      if (address >= many && address < many + 400 * 0xD8 && ++seen == 2) p.w.mem.put<std::uint64_t>(which, was + 0xD8);
    };
    CHECK(told().empty());
    copier.before_copy = nullptr;
    p.w.mem.put<std::uint64_t>(which, was);
    CHECK(after(12) == long_one);
  }
  CHECK(p.backend->book().state(Group::Ui) != GroupState::Tripped);
}

TEST_CASE("backend: the game's talk record is read through the layout only where the build places the talks' "
          "static, and has no value where its way leads nowhere") {
  FakeWorld w;
  w.world();
  std::string layout = w.layout;
  layout += "\n[class.talk_world]\ncopy_size = 0x48\nstatus = \"confirmed\"\n[class.talk_world.fields]\n"
            "record = { off = 0x40, ty = \"ptr\", group = \"ui\" }\n"
            "\n[class.talk_record]\ncopy_size = 0\nstatus = \"confirmed\"\n[class.talk_record.fields]\n"
            "speaker = { off = 0x4C0, ty = \"handle\", far = true, group = \"ui\" }\n"
            "last_speaker = { off = 0x4C8, ty = \"handle\", far = true, group = \"ui\" }\n"
            "line = { off = 0x4D0, ty = \"u32\", far = true, group = \"ui\" }\n";
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  // The talks' static is an item of the catalogue with no pattern: a build's table places it, or, as here, a slot.
  DiscoveryOptions placed = options;
  placed.static_slots.emplace_back("talk_world", static_cast<std::uint32_t>(w.at("st_talk_world") - w.base));
  const auto d = discover(*w.sys, *gated, w.patterns, layout, placed);
  if (!d.has_value()) {
    for (const auto& e : d.error()) MESSAGE(e.where << ": " << e.problem);
  }
  REQUIRE(d.has_value());
  REQUIRE(d->address(roles::Item::TalkWorld).has_value());
  ErBackend backend(*w.sys, *d);
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  using WA = ErBackend::WorldAlone;
  // The static, its owner object and the record behind the owner's pointer.
  const std::uint64_t slot = w.at("st_talk_world"), owner = w.mem.alloc(0x100), record = w.mem.alloc(0x600);
  w.mem.put<std::uint64_t>(slot, owner);
  w.mem.put<std::uint64_t>(owner + 0x40, record);
  w.mem.put<std::uint64_t>(record + 0x4C0, 0x0B0A00001040001Cull);
  w.mem.put<std::uint64_t>(record + 0x4C8, ~0ull);
  w.mem.put<std::uint32_t>(record + 0x4D0, 7001);
  // Not placed: nothing is read for it, as many copies as on a layout without the rows.
  std::uint64_t plain_reads = 0;
  {
    const auto unplaced = discover(*w.sys, *gated, w.patterns, layout, options);
    REQUIRE(unplaced.has_value());
    CHECK_FALSE(unplaced->address(roles::Item::TalkWorld).has_value());
    ErBackend plain(*w.sys, *unplaced);
    (void)plain.first_tick(gt, false);
    const std::uint64_t before = plain.reader().total_copies();
    const WA read = plain.world_alone(gt);
    plain_reads = plain.reader().total_copies() - before;
    CHECK_FALSE(read.talk.asked);
    CHECK_FALSE(read.talk.way);
    const auto bare = discover(*w.sys, *gated, w.patterns, w.layout, options);
    REQUIRE(bare.has_value());
    ErBackend without(*w.sys, *bare);
    (void)without.first_tick(gt, false);
    const std::uint64_t b = without.reader().total_copies();
    (void)without.world_alone(gt);
    CHECK(without.reader().total_copies() - b == plain_reads);
    // Placed, on a layout without the rows: still nothing.
    const auto rowless = discover(*w.sys, *gated, w.patterns, w.layout, placed);
    REQUIRE(rowless.has_value());
    ErBackend bound_to_none(*w.sys, *rowless);
    (void)bound_to_none.first_tick(gt, false);
    const std::uint64_t b2 = bound_to_none.reader().total_copies();
    const WA none = bound_to_none.world_alone(gt);
    CHECK(bound_to_none.reader().total_copies() - b2 == plain_reads);
    CHECK_FALSE(none.talk.asked);
  }
  // Placed: the three values, by five copies more at the most (the static, the owner, the three far fields).
  const std::uint64_t b3 = backend.reader().total_copies();
  const WA read = backend.world_alone(gt);
  const std::uint64_t more = backend.reader().total_copies() - b3 - plain_reads;
  CHECK(more >= 3);
  CHECK(more <= 5);
  CHECK(read.talk.asked);
  REQUIRE(read.talk.way);
  CHECK_FALSE(read.talk.failed);
  REQUIRE(read.talk.speaker.has_value());
  CHECK(*read.talk.speaker == 0x0B0A00001040001Cull);
  REQUIRE(read.talk.last_speaker.has_value());
  CHECK(*read.talk.last_speaker == ~0ull);
  REQUIRE(read.talk.line.has_value());
  CHECK(*read.talk.line == 7001);
  // The next line.
  w.mem.put<std::uint32_t>(record + 0x4D0, 7002);
  CHECK(backend.world_alone(gt).talk.line.value_or(0) == 7002);
  // The snapshot carries the two: who speaks and the line's id; each empty where the record holds none.
  {
    auto whole = std::make_unique<en::proto::WorldSnapshot>();
    (void)backend.snapshot(gt, *whole);
    REQUIRE(whole->ui.talk_speaker.has_value());
    CHECK(whole->ui.talk_speaker->raw == 0x0B0A00001040001Cull);
    CHECK(whole->ui.talk_line == std::optional<std::uint32_t>(7002));
    w.mem.put<std::uint32_t>(record + 0x4D0, 0xFFFF'FFFFu);
    (void)backend.snapshot(gt, *whole);
    CHECK(whole->ui.talk_speaker.has_value());
    CHECK_FALSE(whole->ui.talk_line.has_value());
    w.mem.put<std::uint64_t>(record + 0x4C0, ~0ull);
    (void)backend.snapshot(gt, *whole);
    CHECK_FALSE(whole->ui.talk_speaker.has_value());
    w.mem.put<std::uint64_t>(record + 0x4C0, 0x0B0A00001040001Cull);
    w.mem.put<std::uint32_t>(record + 0x4D0, 7002);
  }
  // The owner's pointer is nothing: asked, no way, no failure, and no copy of a record.
  w.mem.put<std::uint64_t>(owner + 0x40, 0);
  const WA null_ptr = backend.world_alone(gt);
  CHECK(null_ptr.talk.asked);
  CHECK_FALSE(null_ptr.talk.way);
  CHECK_FALSE(null_ptr.talk.failed);
  CHECK_FALSE(null_ptr.talk.line.has_value());
  // An unaligned pointer, and one that leads nowhere readable: no way; the second is told as failed.
  w.mem.put<std::uint64_t>(owner + 0x40, record + 3);
  CHECK_FALSE(backend.world_alone(gt).talk.way);
  w.mem.put<std::uint64_t>(owner + 0x40, 0x7FFF'0000'0000ull);
  const WA bad = backend.world_alone(gt);
  CHECK_FALSE(bad.talk.way);
  CHECK(bad.talk.failed);
  // The static holds nothing (the title): asked, no way, no failure.
  w.mem.put<std::uint64_t>(slot, 0);
  const WA title = backend.world_alone(gt);
  CHECK(title.talk.asked);
  CHECK_FALSE(title.talk.way);
  CHECK_FALSE(title.talk.failed);
}


TEST_CASE("backend: the foes watch's look finds where the HUD's object, or an object one word behind it, names a "
          "character near by, by its handle, its address or its entity number") {
  FakeWorld w;
  w.world();
  auto gated = gate_image(*w.sys, w.builds);
  REQUIRE(gated.has_value());
  DiscoveryOptions options;
  options.frame = FrameProvider::OwnThread;
  options.partial = true;
  const auto d = discover(*w.sys, *gated, w.patterns, w.layout, options);
  REQUIRE(d.has_value());
  ErBackend backend(*w.sys, *d);
  const auto gt = en::proto::GameThread::issue();
  (void)backend.first_tick(gt, false);
  REQUIRE(w.npcs.size() >= 3);
  using en::gal::FoesLook;
  // The HUD's object, a longer one in the old one's place, with unmapped room after it: one whole copy of the
  // head and one sixteenth of the next are read. Its old bar names the farthest character by its handle.
  const std::uint64_t old = w.instance("hud"), hud = w.mem.alloc(0x1100);
  for (std::uint64_t at = 0; at < 0x50; at += 8) w.mem.put<std::uint64_t>(hud + at, w.mem.get<std::uint64_t>(old + at));
  w.mem.put<std::uint64_t>(w.at("st_hud"), hud);
  const std::uint64_t far_handle = w.mem.get<std::uint64_t>(w.npcs.back() + 0x8);
  REQUIRE(w.mem.get<std::uint64_t>(hud + 0x10) == far_handle);
  // One character has an entity number large enough to look for.
  w.mem.put<std::uint32_t>(w.npcs[1] + 0x18, 14000800);
  // Behind the head: an object that names one character by its entity number and another by its address (named
  // by two of the head's words, and read once); a short one that names the main player; one that cannot be read.
  const std::uint64_t child = w.mem.alloc(0x400), small = w.mem.alloc(0x100), gone = w.mem.alloc(0x40);
  w.mem.release(gone);
  w.mem.put<std::uint64_t>(hud + 0x200, child);
  w.mem.put<std::uint64_t>(hud + 0x208, child);
  w.mem.put<std::uint64_t>(hud + 0x300, small);
  w.mem.put<std::uint64_t>(hud + 0x500, gone);
  w.mem.put<std::uint32_t>(child + 0x44, 14000800);
  w.mem.put<std::uint64_t>(child + 0x80, w.npcs[0]);
  w.mem.put<std::uint64_t>(small + 0x10, w.mem.get<std::uint64_t>(w.player + 0x8));
  // In the head itself: a word that is a character's address (the character's own object is not searched for
  // itself), and, in the last sixteenth, the main player's.
  w.mem.put<std::uint64_t>(hud + 0x400, w.npcs[2]);
  w.mem.put<std::uint64_t>(hud + 0x1008, w.player);
  // Text beside two of the hits (invented, as all of this world is): a label before the entity number behind the
  // head, and the main player's own name before the address in the head. The text rule takes both out.
  w.mem.put_utf16(child + 0x20, u"Loud Ox");
  w.mem.put_utf16(hud + 0x3D0, u"Tess Wayfarer");

  // Whom three of them name as who felled them: the main player, one near by its kind, and one who isn't here.
  using One = ErBackend::WorldAlone::NearOne;
  w.mem.put<std::uint64_t>(w.npcs[0] + 0x60, w.mem.get<std::uint64_t>(w.player + 0x8));
  w.mem.put<std::uint64_t>(w.npcs[1] + 0x60, w.mem.get<std::uint64_t>(w.npcs[2] + 0x8));
  w.mem.put<std::uint64_t>(w.npcs[2] + 0x60, 0x1234'5678'9ABC'DEF0ull);
  const ErBackend::WorldAlone world = backend.world_alone(gt, true);
  REQUIRE(world.near_one_n >= 3);
  std::array<std::uint32_t, 5> felled{};
  for (std::uint32_t i = 0; i < world.near_one_n; ++i) {
    const One& one = world.near_ones[i];
    ++felled[one.felled];
    CHECK(one.felled_kind == (one.felled == One::kByNear ? w.mem.get<std::uint32_t>(w.npcs[2] + 0x10) : 0));
  }
  CHECK(felled == std::array<std::uint32_t, 5>{0, world.near_one_n - 3, 1, 1, 1});
  const std::uint64_t dead_handle = w.mem.get<std::uint64_t>(w.npcs[2] + 0x8);
  const std::array<std::uint64_t, 2> watched = {dead_handle, 0x1234};
  auto look = std::make_unique<FoesLook>();
  backend.foes_look(gt, world, watched, *look);
  CHECK(look->asked);
  REQUIRE(look->read);
  CHECK(look->head_bytes == 0x1100);
  CHECK(look->children == 2);
  CHECK(look->children_more == 0);
  CHECK(look->self_hits == 2);
  CHECK(look->bars == 1);
  CHECK(look->more == 0);
  REQUIRE(look->hit_n == 4);
  // The text rule ran over the hits' words: one run of text and one name went, and nothing of an account.
  CHECK(look->words_guarded);
  CHECK(look->words_text == 1);
  CHECK(look->words_name == 1);
  CHECK(look->words_account == 0);
  const std::size_t last = w.npcs.size() - 1;
  // The head's bar: by handle, with the words around it (the name's number two words on), and its health.
  const FoesLook::Hit& bar = look->hits[0];
  CHECK(bar.behind == -1);
  CHECK(bar.at == 0x10);
  CHECK(bar.kind == FoesLook::kHandle);
  CHECK(bar.handle == far_handle);
  CHECK(bar.entity == 30000 + static_cast<std::uint32_t>(last) + 1);
  CHECK(bar.hp_read);
  CHECK(bar.hp == 380 + 150 * static_cast<std::uint32_t>(last));
  CHECK(bar.hp_max == 400 + 150 * static_cast<std::uint32_t>(last));
  CHECK(bar.words_have == 0xFFFF'F000u);  // the object starts 0x10 before the hit
  CHECK(bar.words[16] == static_cast<std::uint32_t>(far_handle));
  CHECK(bar.words[18] == 9100);
  CHECK(bar.words_out == 0);
  // The head's word that is a character's address.
  const FoesLook::Hit& by_address = look->hits[1];
  CHECK(by_address.behind == -1);
  CHECK(by_address.at == 0x400);
  CHECK(by_address.kind == FoesLook::kAddress);
  CHECK(by_address.handle == dead_handle);
  CHECK(by_address.dead);
  CHECK(by_address.hp_read);
  CHECK(by_address.hp == 0);
  CHECK(by_address.words_have == 0xFFFF'FFFFu);
  // The name stood from 0x3D0 (the words' fifth) for thirteen letters: seven words read nothing now, and say so;
  // the address itself, the hit's own word, stays.
  CHECK(by_address.words_out == 0x0000'07F0u);
  for (std::size_t i = 4; i <= 10; ++i) CHECK(by_address.words[i] == 0);
  CHECK(by_address.words[16] == static_cast<std::uint32_t>(w.npcs[2]));
  CHECK(by_address.words[17] == static_cast<std::uint32_t>(w.npcs[2] >> 32));
  // Behind the head's word at 0x200: one by its entity number, one by its address.
  const FoesLook::Hit& by_entity = look->hits[2];
  CHECK(by_entity.behind == 0x200);
  CHECK(by_entity.at == 0x44);
  CHECK(by_entity.kind == FoesLook::kEntity);
  CHECK(by_entity.handle == w.mem.get<std::uint64_t>(w.npcs[1] + 0x8));
  CHECK(by_entity.entity == 14000800);
  CHECK(by_entity.words[16] == 14000800);
  // The label stood from 0x20 of the object, the words' eighth: seven letters, four words.
  CHECK(by_entity.words_out == 0x0000'0780u);
  for (std::size_t i = 7; i <= 10; ++i) CHECK(by_entity.words[i] == 0);
  const FoesLook::Hit& behind = look->hits[3];
  CHECK(behind.behind == 0x200);
  CHECK(behind.at == 0x80);
  CHECK(behind.kind == FoesLook::kAddress);
  CHECK(behind.handle == w.mem.get<std::uint64_t>(w.npcs[0] + 0x8));
  // The characters asked about: one near, dead, with no health; one that is not near.
  REQUIRE(look->watched_n == 2);
  CHECK(look->watched[0].nearby);
  CHECK(look->watched[0].dead);
  CHECK(look->watched[0].hp_read);
  CHECK(look->watched[0].hp == 0);
  CHECK_FALSE(look->watched[1].nearby);
  // Every one near, by its dead bit and its health: one is dead, and the two agree of all.
  CHECK(look->dead_health == std::array<std::uint32_t, 4>{0, static_cast<std::uint32_t>(w.npcs.size()) - 1, 1, 0});
  CHECK(look->odd_n == 0);
  // The bit on one with health left is told apart, with where it stood.
  const std::uint8_t bits = w.mem.get<std::uint8_t>(w.npcs[0] + 0x21);
  w.mem.put<std::uint8_t>(w.npcs[0] + 0x21, static_cast<std::uint8_t>(bits | 0x20));
  auto odd = std::make_unique<FoesLook>();
  backend.foes_look(gt, backend.world_alone(gt, true), {}, *odd);
  CHECK(odd->dead_health == std::array<std::uint32_t, 4>{0, static_cast<std::uint32_t>(w.npcs.size()) - 2, 1, 1});
  REQUIRE(odd->odd_n == 1);
  CHECK(odd->odd[0].handle == w.mem.get<std::uint64_t>(w.npcs[0] + 0x8));
  CHECK(odd->odd[0].dead);
  CHECK(odd->odd[0].hp > 0);
  CHECK(odd->odd[0].hp <= odd->odd[0].hp_max);
  CHECK(odd->odd[0].dist_dm != FoesLook::kNoDistance);
  w.mem.put<std::uint8_t>(w.npcs[0] + 0x21, bits);

  // Nothing of it charged a group, and nothing is read where the walk read no fields (no character to name).
  CHECK_FALSE(backend.inert());
  const ErBackend::WorldAlone bare = backend.world_alone(gt, false);
  backend.foes_look(gt, bare, {}, *look);
  CHECK(look->read);
  CHECK(look->hit_n == 0);
  CHECK(look->self_hits == 0);
  CHECK(look->children == 2);
  CHECK(look->bars == 1);  // and the bar is up all the same, whoever holds it
  // Where the sheet gives no name, the text rule cannot run: the hits are told, and none keeps a word.
  const std::uint64_t save_at = w.instance("save_data"), sheet_at = w.mem.get<std::uint64_t>(save_at + 0x20);
  w.mem.put<std::uint64_t>(save_at + 0x20, 0);
  const ErBackend::WorldAlone unnamed = backend.world_alone(gt, true);
  backend.foes_look(gt, unnamed, watched, *look);
  CHECK(look->read);
  REQUIRE(look->hit_n == 4);
  CHECK_FALSE(look->words_guarded);
  for (std::uint32_t i = 0; i < look->hit_n; ++i) {
    CHECK(look->hits[i].words_have == 0);
    CHECK(look->hits[i].words_out == 0);
    CHECK(look->hits[i].words[16] == 0);
  }
  CHECK(look->hits[0].handle == far_handle);
  w.mem.put<std::uint64_t>(save_at + 0x20, sheet_at);
  // No HUD (the title, a load): asked, and nothing read.
  w.mem.put<std::uint64_t>(w.at("st_hud"), 0);
  const ErBackend::WorldAlone again = backend.world_alone(gt, true);
  backend.foes_look(gt, again, watched, *look);
  CHECK(look->asked);
  CHECK_FALSE(look->read);
  CHECK(look->hit_n == 0);
  CHECK(look->bars == 0);
  REQUIRE(look->watched_n == 2);
  CHECK(look->watched[0].nearby);  // the characters asked about are still told
}
