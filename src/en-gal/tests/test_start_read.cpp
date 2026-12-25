// A real game's start, loads and quits as a reader on a thread of our own meets them, with the shipped table's shape:
// what is late, gone for a while, half filled or of a number no round has met is waited for and turns nothing off.
// Written to what should happen, from the independent read of the start's mend (K675).
#include <doctest.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "start_rig.hpp"

using namespace en::gal;
using namespace en::gal::test;
using en::proto::Group;
using en::proto::GroupState;
using en::proto::Screen;
using L = en::proto::Lifecycle;

namespace {

// Whether the core's gate would call a reading clean (gate.cpp's rule, without the marks that the DLL adds): the title,
// or a world whose player is alone in it.
bool clean(const en::proto::WorldSnapshot& s) {
  const en::proto::Session& on = s.session;
  const GroupState session = s.health.of(Group::Session).state;
  const bool waits = session == GroupState::Untested && !s.life.main_player && !on.carries_lobby;
  if (session != GroupState::Ok && !waits) return false;
  if (on.carries_lobby && on.lobby != en::proto::LobbyState::None) return false;
  if (!s.life.main_player) return s.life.screen == Screen::Title;
  return (!on.carries_role || on.role == en::proto::MultiplayRole::Host) && (!on.carries_my_world || on.is_my_world) &&
         on.player_set_len == 1;
}

}  // namespace

TEST_CASE("start: a character who has no name yet is waited for, however long the making takes") {
  Start r;
  r.title();
  r.seconds(3);
  r.put_name(u"");
  r.load();
  r.seconds(60);
  CHECK(r.off() == "");
  CHECK(r.running());
  CHECK(r.io.count_life<L::PlaythroughReady>() == 0);
  r.put_name(u"Tess");
  r.seconds(5);
  CHECK(r.all_well());
  CHECK(r.io.count_life<L::PlaythroughReady>() == 1);
  CHECK(r.last_name_told() == "Tess");
}

TEST_CASE("start: in a good world any manager may be gone for a while and come back") {
  for (const double gone : {0.3, 0.5, 1.0, 3.0, 20.0}) {
    for (const char* const item : kManagers) {
      CAPTURE(gone);
      CAPTURE(std::string(item));
      Start r;
      r.good_world();
      r.w.hide({item});
      r.seconds(gone);
      CHECK(r.off() == "");
      r.w.show();
      r.seconds(5);
      CHECK(r.all_well());
    }
  }
}

TEST_CASE("start: a quit takes the managers away before the body and the screen go") {
  Start r;
  r.good_world();
  r.w.hide({"game_state", "hud", "world_clock"});
  r.seconds(2);
  r.title();
  r.seconds(20);
  CHECK(r.off() == "");
  CHECK(r.running());
  r.load();
  r.seconds(5);
  CHECK(r.all_well());
  CHECK(r.io.count_life<L::PlaythroughReady>() == 2);
}

TEST_CASE("start: a screen's or a HUD's number that no round has met turns nothing off") {
  struct Odd {
    const char* item;
    std::int32_t odd, known;
  };
  for (const Odd& o : {Odd{"menus", 7, 0}, Odd{"hud", 9, 3}}) {
    CAPTURE(std::string(o.item));
    const auto put = [&](Start& r, std::int32_t raw) { r.w.mem.put<std::int32_t>(r.w.instance(o.item) + 0x8, raw); };
    {
      // From the world's first reading on.
      Start r;
      r.title();
      r.seconds(3);
      r.load();
      put(r, o.odd);
      r.seconds(0.5);
      put(r, o.known);
      r.seconds(10);
      CHECK(r.off() == "");
      CHECK(r.all_well());
    }
    for (const double s : {1.0, 30.0}) {
      // In a world well begun: a menu we don't know, for a moment and for long.
      CAPTURE(s);
      Start r;
      r.good_world();
      put(r, o.odd);
      r.seconds(s);
      CHECK(r.off() == "");
      put(r, o.known);
      r.seconds(5);
      CHECK(r.all_well());
    }
  }
  {
    // Before the title, while nothing has passed.
    Start r;
    r.title();
    r.w.mem.put<std::int32_t>(r.w.instance("menus") + 0x8, 7);
    r.seconds(2);
    r.w.mem.put<std::int32_t>(r.w.instance("menus") + 0x8, 2);
    r.seconds(3);
    r.load();
    r.seconds(5);
    CHECK(r.all_well());
  }
}

TEST_CASE("start: the menus' object comes eight seconds into the world") {
  Start r;
  r.title();
  r.w.hide({"menus"});
  r.seconds(3);
  r.w.show();
  r.w.world();
  r.w.hide({"menus"});
  r.seconds(8);
  CHECK(r.off() == "");
  r.w.show();
  r.seconds(5);
  CHECK(r.all_well());
}

TEST_CASE("start: an object still being filled at the title, or a static that points nowhere yet, is not a wrong one") {
  {
    Start r;
    r.title();
    r.w.mem.put<std::uint32_t>(r.w.instance("event_flags") + 0x8, 0);  // the divisor
    r.seconds(2);
    CHECK(r.off() == "");
    r.w.mem.put<std::uint32_t>(r.w.instance("event_flags") + 0x8, 1000);
    r.seconds(3);
    r.load();
    r.seconds(5);
    CHECK(r.all_well());
  }
  for (const char* const item : {"camera", "event_flags", "save_data"}) {
    CAPTURE(std::string(item));
    Start r;
    r.title();
    r.w.show({"game_state"});
    const std::uint64_t slot = r.w.at(std::string("st_") + item);
    const std::uint64_t own = r.w.mem.get<std::uint64_t>(slot);
    r.w.mem.put<std::uint64_t>(slot, 0x7FF0'0000'0000);
    r.seconds(2);
    CHECK(r.off() == "");
    r.w.mem.put<std::uint64_t>(slot, own);
    r.seconds(3);
    r.load();
    r.seconds(5);
    CHECK(r.all_well());
  }
}

TEST_CASE("start: a second character whose sheet follows the body is told by their own name") {
  Start r;
  r.good_world();
  const std::string first = r.last_name_told();
  r.title();
  r.seconds(3);
  r.load(60);  // a slow disk
  r.seconds(1);
  r.put_name(u"Second");
  r.seconds(10);
  CHECK(r.all_well());
  CHECK(first != "Second");
  CHECK(r.last_name_told() == "Second");
}

TEST_CASE("start: the same character again is told again, though their sheet comes eight seconds into the world") {
  Start r;
  r.good_world();
  const std::string first = r.last_name_told();
  r.title();
  r.seconds(3);
  // The core forgets who it was at the title: what has been told once is told anew for each world, however late.
  r.w.loading();
  r.seconds(1);
  r.w.show();
  r.w.world();
  r.w.hide({"save_data"});
  r.seconds(8);
  r.w.show();
  r.seconds(10);
  CHECK(r.all_well());
  CHECK(r.io.count_life<L::PlaythroughReady>() >= 2);
  CHECK(r.last_name_told() == first);
}

TEST_CASE("start: a world whose characters' static stays empty is waited for") {
  Start r;
  r.title();
  r.seconds(3);
  r.load();
  r.w.hide({"characters"});
  r.seconds(180);
  CHECK(r.off() == "");
  CHECK(r.running());
  CHECK_FALSE(r.io.last().life.main_player);
  r.w.show();
  r.seconds(5);
  CHECK(r.all_well());
}

TEST_CASE("start: the set of players that never holds one is no player, and no fault") {
  Start r;
  r.title();
  r.seconds(3);
  r.load();
  const std::uint64_t at = r.w.instance("characters") + 0x38;
  const std::uint64_t set = r.w.mem.get<std::uint64_t>(at);
  r.w.mem.put<std::uint64_t>(at, 0);
  r.seconds(60);
  CHECK(r.off() == "");
  CHECK(r.io.last().session.player_set_len == 0);
  CHECK_FALSE(clean(r.io.last()));
  CHECK(r.io.count_life<L::PlaythroughReady>() == 0);
  r.w.mem.put<std::uint64_t>(at, set);
  r.seconds(5);
  CHECK(r.all_well());
  CHECK(r.io.count_life<L::PlaythroughReady>() == 1);
}

TEST_CASE("start: what has passed in one world is waited for in the next, on a disk as slow as it likes") {
  for (const char* const item : {"world_clock", "camera", "event_flags", "hud", "messages", "param_store"}) {
    CAPTURE(std::string(item));
    Start r;
    r.good_world();
    r.load();
    r.w.hide({item});
    r.seconds(30);
    CHECK(r.off() == "");
    r.w.show();
    r.seconds(5);
    CHECK(r.all_well());
  }
}

TEST_CASE("start: the texts come ten seconds into the first world, the clock just before five") {
  {
    Start r;
    r.title();
    r.w.hide({"messages"});
    r.seconds(3);
    r.load();
    r.w.hide({"messages"});
    r.seconds(10);
    r.w.show();
    r.seconds(5);
    CHECK(r.all_well());
  }
  {
    Start r;
    r.title();
    r.seconds(3);
    r.load();
    r.w.hide({"world_clock"});
    r.seconds(4.7);
    r.w.show();
    r.seconds(5);
    CHECK(r.all_well());
  }
}

TEST_CASE(
    "start: an object of another class in a good world: a moment of it is nothing, a minute turns its group off") {
  struct Of {
    const char* item;
    Group group;
  };
  for (const Of& o : {Of{"camera", Group::Camera}, Of{"event_flags", Group::Flags}, Of{"hud", Group::Ui}}) {
    CAPTURE(std::string(o.item));
    Start r;
    r.good_world();
    const std::uint64_t at = r.w.instance(o.item);
    const std::uint64_t own = r.w.mem.get<std::uint64_t>(at);
    r.w.set_vtable(at, "tomb");
    r.steps(4);  // two readings at the most
    r.w.mem.put<std::uint64_t>(at, own);
    r.seconds(5);
    CHECK(r.all_well());
    r.w.set_vtable(at, "tomb");
    r.seconds(60);
    CHECK(r.of(o.group) == GroupState::Tripped);
    CHECK(r.io.count_life<L::GroupTripped>() == 1);  // and it is told
  }
}

TEST_CASE("start: a set of players that holds one who is not the player is not play alone") {
  Start r;
  r.good_world();
  REQUIRE(clean(r.io.last()));
  const std::uint64_t set = r.w.mem.alloc(0x100);
  for (std::size_t i = 0; i < 4; ++i) r.w.mem.put<std::uint64_t>(set + 8 * i, i == 1 ? r.w.npcs[1] : 0);
  r.w.mem.put<std::uint64_t>(r.w.instance("characters") + 0x38, set);
  r.w.mem.put<std::uint32_t>(r.w.instance("characters") + 0x40, 4);
  r.seconds(5);
  CHECK(r.io.last().life.main_player);
  CHECK(r.io.last().session.player_set_len != 1);
  CHECK_FALSE(clean(r.io.last()));
  r.w.mem.put<std::uint64_t>(set, r.w.player);  // the two of them: a guest is there
  r.seconds(1);
  CHECK(r.io.last().session.player_set_len == 2);
  CHECK_FALSE(clean(r.io.last()));
  r.w.mem.put<std::uint64_t>(set + 8, 0);
  r.seconds(1);
  CHECK(clean(r.io.last()));
}

// The one that must never fail: starts at random, whose truth the test knows. Objects are gone, come, or are others for
// a while; players join and leave; loads and quits come in any order. No reading may look like play alone where it
// isn't.
TEST_CASE("start: no reading of a world with others in it looks like play alone") {
  enum class True : std::uint8_t { Nothing, Title, Loading, World };
  for (const bool classes : {true, false}) {
    CAPTURE(classes);
    std::uint64_t wrong = 0, readings = 0, alone = 0;
    std::string first_wrong;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
      std::mt19937 rng(seed);
      const auto roll = [&](std::size_t n) { return static_cast<std::size_t>(rng() % n); };
      WorldOptions o = as_shipped();
      o.lobby = seed % 4 == 0;
      o.role = seed % 7 == 0;
      Start r(o, classes);
      True where = True::Nothing;
      std::size_t players = 0;
      const char* item = "";
      const std::uint64_t roster = r.w.instance("characters");
      const std::uint64_t set = r.w.mem.alloc(0x100);
      const auto put_players = [&](std::size_t n) {
        players = n;
        for (std::size_t i = 0; i < 4; ++i) {
          r.w.mem.put<std::uint64_t>(set + 8 * i, i >= n ? 0 : i == 0 ? r.w.player : r.w.npcs[i]);
        }
        r.w.mem.put<std::uint64_t>(roster + 0x38, set);
        r.w.mem.put<std::uint32_t>(roster + 0x40, 4);
        if (o.lobby) r.w.set_lobby(n > 1 ? 1 : 0);
      };
      r.on_published = [&] {
        ++readings;
        if (!clean(r.io.last())) return;
        if (where == True::Title || (where == True::World && players == 1)) {
          ++alone;
        } else if (++wrong == 1) {
          first_wrong = "seed " + std::to_string(seed) + ", " + item + ", " + std::to_string(players) +
                        " players, screen " + std::to_string(static_cast<int>(r.io.last().life.screen));
        }
      };
      for (const char* const m : kManagers) r.w.hide({m});
      r.steps(static_cast<int>(roll(90)));
      for (int part = 0; part < 8; ++part) {
        switch (roll(3)) {
          case 0:
            where = True::Title;
            r.title();
            break;
          case 1:
            where = True::Loading;
            r.w.loading();
            break;
          default:
            where = True::World;
            r.w.show();
            r.w.world();
            put_players(1 + roll(3));
            break;
        }
        for (int k = 0; k < 6; ++k) {
          item = kManagers[!classes && roll(3) == 0 ? 0 : roll(kManagers.size())];  // the characters' more often
          const std::string_view what = item;
          const std::uint64_t slot = r.w.at(std::string("st_") + item);
          const std::uint64_t own = r.w.mem.get<std::uint64_t>(slot);
          const std::size_t act = roll(5);
          if (act == 0) r.w.hide({item});
          std::uint64_t word = 0;
          // Another object behind the static. With the shipped table nothing tells it from the manager but its numbers,
          // so the menus' is left alone there: it alone says that this is the title.
          const bool other = act == 1 && own != 0 && (classes || what != "menus");
          if (other && classes) {
            word = r.w.mem.get<std::uint64_t>(own);
            r.w.set_vtable(own, "tomb");
          } else if (other) {
            const std::uint64_t stranger = r.w.mem.alloc(0x200);
            const std::array<std::uint64_t, 12> pool = {0,   0,          1,           2,           256,      4,
                                                        set, r.w.player, r.w.npcs[1], r.w.npcs[2], stranger, roster};
            for (std::uint64_t q = 0; q < 0x40; ++q) {
              // The characters' is half its own words: a stranger near enough to be believed.
              const bool alike = what == "characters" && q < 0x10 && roll(2) == 0;
              r.w.mem.put<std::uint64_t>(stranger + 8 * q,
                                         alike ? r.w.mem.get<std::uint64_t>(own + 8 * q) : pool[roll(pool.size())]);
            }
            // The very set of players with a false length is no stranger's: nothing could tell it.
            if (r.w.mem.get<std::uint64_t>(stranger + 0x38) == set) r.w.mem.put<std::uint32_t>(stranger + 0x40, 4);
            r.w.mem.put<std::uint64_t>(slot, stranger);
          }
          if (act == 2 && where == True::World) put_players(1 + roll(3));
          r.steps(static_cast<int>(roll(2) == 0 ? 1 + roll(12) : 30 + roll(240)));
          if (other && classes) r.w.mem.put<std::uint64_t>(own, word);
          if (other && !classes) r.w.mem.put<std::uint64_t>(slot, own);
          if (act == 0 && !(where == True::Title && (what == "characters" || what == "hud"))) r.w.show({item});
        }
      }
    }
    CAPTURE(first_wrong);
    CHECK(wrong == 0);
    CHECK(readings > 100'000);
    CHECK(alone > 10'000);  // and the reader did read: play alone was seen as such
  }
}

TEST_CASE("start: a structure that changes while it is read is read again at once, and nothing is told as lost") {
  // A reading marked with a gap shuts the gate for five seconds (ARCH §5.1), so one torn reading in a hundred would
  // keep EldenNet quiet for nearly half of the time.
  Start r;
  r.good_world();
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t manager = r.w.instance("characters");
  std::mt19937 rng(7);
  int torn_now = 0;
  bool always = false;
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (torn_now == 2) r.w.mem.put<std::uint64_t>(slot, manager);  // the game puts it back
    if (torn_now == 2) torn_now = 0;
    if (torn_now == 1 && address == slot) torn_now = 2;  // seen changed by the look at the end of the reading
    if (torn_now == 0 && address == r.w.near && (always || rng() % 100 == 0)) {
      torn_now = 1;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
  };
  int gaps = 0;
  r.on_published = [&] { gaps += r.io.last().gap ? 1 : 0; };
  const std::uint64_t torn = r.task.status().torn.load();
  r.seconds(120);
  CHECK(r.task.status().torn.load() > torn);
  CHECK(gaps == 0);
  CHECK(r.all_well());
  // One that is torn each time it is read is dropped, and the next one says so.
  always = true;
  const std::uint64_t published = r.io.published;
  r.seconds(1);
  CHECK(r.io.published == published);
  r.w.sys->fake_copier().before_copy = nullptr;
  r.w.mem.put<std::uint64_t>(slot, manager);
  r.seconds(1);
  CHECK(gaps == 1);
  CHECK(r.all_well());
}

TEST_CASE("start: what the game takes longer to change than three readings is read at the next step, and not lost") {
  // The owner's evening (K807): beside 21,519 good readings some 34 were lost, each torn three times running, and that is
  // a third to a half of all that were torn once: a look again at once is no look at another moment.
  Start r;
  r.good_world();
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t manager = r.w.instance("characters");
  int torn_now = 0, left = 0;
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (torn_now == 2) r.w.mem.put<std::uint64_t>(slot, manager);
    if (torn_now == 2) torn_now = 0;
    if (torn_now == 1 && address == slot) torn_now = 2;
    if (torn_now == 0 && address == r.w.near && left > 0) {
      --left;
      torn_now = 1;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
  };
  int gaps = 0;
  std::uint64_t last_ms = r.io.last().mono_ms, longest = 0;
  r.on_published = [&] {
    gaps += r.io.last().gap ? 1 : 0;
    longest = std::max(longest, r.io.last().mono_ms - last_ms);
    last_ms = r.io.last().mono_ms;
  };
  const std::uint64_t lost = r.task.status().abandoned.load();
  for (const int readings : {3, 6}) {  // one step's, two steps'
    longest = 0;
    left = readings;
    r.seconds(2);
    CHECK(left == 0);
    CHECK(gaps == 0);
    CHECK(longest <= 200);  // the period, and what is left of the next one
  }
  CHECK(r.task.status().put_off.load() == 3);
  CHECK(r.task.status().abandoned.load() == lost);
  // Three steps of it are a period unseen, and that is said.
  left = 9;
  r.seconds(2);
  CHECK(left == 0);
  CHECK(gaps == 1);
  CHECK(r.task.status().abandoned.load() == lost + 1);
  CHECK(r.all_well());
}

TEST_CASE("start: readings torn and read again are not a slow PC: a step's last reading alone counts for the throttle") {
  Start r;
  r.good_world();
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t manager = r.w.instance("characters");
  int torn_now = 0;
  bool every = false, tear = true;
  std::uint64_t readings = 0;
  r.w.sys->clock_step_us = 100;  // and 400 µs for a reading, within the bound of 500; two of them are past it
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (torn_now == 2) r.w.mem.put<std::uint64_t>(slot, manager);
    if (torn_now == 2) torn_now = 0;
    if (torn_now == 1 && address == slot) torn_now = 2;
    if (torn_now != 0 || address != r.w.near) return;
    ++readings;
    for (int i = 0; i < 3; ++i) (void)r.w.sys->now_us();
    if (every || tear) {
      torn_now = 1;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
    tear = !tear;
  };
  const std::uint64_t lost = r.task.status().abandoned.load();
  const std::uint64_t good = r.task.status().snapshots.load();
  r.seconds(3);  // each step: torn once, then read
  CHECK(r.task.status().snapshots.load() - good >= 25);
  CHECK(readings >= 2 * (r.task.status().snapshots.load() - good) - 2);
  CHECK(r.task.status().abandoned.load() == lost);
  CHECK(r.task.status().build_us.percentile_us(900) > 500);  // (the start before them took no time at all)
  CHECK(r.task.status().throttle_entries.load() == 0);
  every = true;
  r.seconds(2);  // and torn to the end, step after step: said to be lost, and no reason to read less often
  CHECK(r.task.status().abandoned.load() > lost);
  CHECK(r.task.status().throttle_entries.load() == 0);
}

TEST_CASE("start: a name asked for while a structure changes is answered by the first reading that stands") {
  Start r;
  r.good_world();
  const std::uint64_t slot = r.w.at("st_characters");
  const std::uint64_t manager = r.w.instance("characters");
  int torn_now = 0;
  int left = 9;  // three periods, each read three times
  r.w.sys->fake_copier().before_copy = [&](std::uint64_t address) {
    if (torn_now == 2) r.w.mem.put<std::uint64_t>(slot, manager);
    if (torn_now == 2) torn_now = 0;
    if (torn_now == 1 && address == slot) torn_now = 2;
    if (torn_now == 0 && address == r.w.near && left > 0) {
      --left;
      torn_now = 1;
      r.w.mem.put<std::uint64_t>(slot, 0);
    }
  };
  bool answered = false;
  r.on_published = [&] {
    for (const auto& t : r.io.last().new_text) answered = answered || (t.id == 7001 && t.text.has_value());
  };
  en::proto::GameCommand::ResolveText ask;
  ask.fmg = 5;
  REQUIRE(ask.ids.try_push_back(7001));
  r.io.push_command(en::proto::GameCommand{ask});
  r.seconds(3);
  CHECK(left == 0);
  CHECK(answered);
}

namespace {

// A world as dear as the game's: a tree of flags of its size, texts of thousands of groups, twelve points and twelve
// graces within reach, each with its flag in a group of its own and none of them found, 48 characters for `crowd()`.
struct Dear {
  static constexpr std::uint32_t kSquare = 0x3C2A2400, kPlaces = 12;
  static constexpr std::uint32_t kLit = 5;  // the grace that light() lights: the last of the six that are asked for

  static WorldOptions world() {
    WorldOptions o = as_shipped();
    o.place_rows = true;
    o.place_points = o.place_graces = kPlaces;
    o.text_groups = 5000;
    return o;
  }
  static BackendOptions budget(std::uint32_t copies) {
    BackendOptions b = own_thread_backend();
    b.budget.copies = copies;
    return b;
  }

  explicit Dear(std::uint32_t copies, std::size_t lean = 2) : r(world(), true, budget(copies)) {
    std::array<FakeWorld::Spot, kPlaces> points{}, graces{};
    for (std::uint32_t i = 0; i < kPlaces; ++i) {
      const float far = 5.0F + static_cast<float>(i);
      points[i] = {1000 * (3'500 + 7 * 311 * i), kSquare, {far, 0, 0}, static_cast<std::int32_t>(501 + i)};
      graces[i] = {1000 * (42'000 + 7 * 313 * i), kSquare, {0, 0, far}, static_cast<std::int32_t>(601 + i), 701};
    }
    r.w.put_table(5, r.w.make_spots(points, "SPOT_ROWS_ST"));
    r.w.put_table(6, r.w.make_spots(graces, "REST_ROWS_ST"));
    for (std::uint32_t k = 1; k <= 33; ++k) ids.push_back(k * 2'401'000 + k);
    blocks = flags_as_many_as_the_games(r.w, ids, lean);
    few = r.w.npcs.size();
    for (std::size_t i = 0; r.w.npcs.size() < 48; ++i) r.w.npcs.push_back(r.w.npcs[i]);
    r.io.push_command(en::proto::GameCommand{
        en::proto::GameCommand::SetWatchFlags{1, std::make_shared<const std::vector<std::uint32_t>>(ids)}});
    r.title();
    r.seconds(3);
    r.load();
    r.w.stand(kSquare, {0, 0, 0});
    crowd(false);
    // The first reading of the world is dropped, whatever the budget (its second sighting), and the next one tells it.
    const std::uint64_t was = r.io.published;
    for (int i = 0; i < 60 && r.io.published == was; ++i) r.steps(1);
    REQUIRE(r.io.last().gap);
  }

  void crowd(bool near) {
    for (std::size_t i = 0; i < 48; ++i)
      r.w.mem.put<float>(r.w.near + 0x10 * i + 8, (i < few || near ? 3.0F : 300.0F) + 0.5F * static_cast<float>(i));
  }
  void light() { r.w.mem.put<std::uint8_t>(blocks.at(42'000 + 7 * 313 * kLit), 0x80); }
  bool placed() const {
    const auto& p = r.io.last().place;
    return p && p->place_id == std::optional(601u + kLit);
  }

  Start r;
  std::vector<std::uint32_t> ids{100};
  std::map<std::uint32_t, std::uint64_t> blocks;
  std::size_t few = 0;
};

}  // namespace

TEST_CASE("start: what can wait never spends the budget: the flags, the place's flags, the names and rows asked for") {
  // With each budget from what a bare reading of a crowd needs to what a full one takes, no reading is lost.
  for (std::uint32_t copies = 420; copies <= 1'300; copies += 40) {
    CAPTURE(copies);
    Dear dear(copies);
    Start& r = dear.r;
    dear.crowd(true);
    std::size_t texts = 0, rows = 0, gaps = 0;
    r.on_published = [&] {
      texts += r.io.last().new_text.size();
      rows += r.io.last().new_params.size();
      gaps += r.io.last().gap ? 1 : 0;
    };
    const std::uint64_t before = r.task.status().abandoned.load();
    r.seconds(3);
    dear.light();
    for (int k = 0; k < 2; ++k) {
      en::proto::GameCommand::ResolveText ask;
      ask.fmg = 5;
      for (std::uint32_t j = 0; j < 8; ++j) REQUIRE(ask.ids.try_push_back(7001 + 10 * (k * 8 + j) * 311));
      r.io.push_command(en::proto::GameCommand{ask});
    }
    en::proto::GameCommand::ResolveParams rows_ask;
    for (const std::uint32_t id : {4000u, 4100u, 4200u}) REQUIRE(rows_ask.ids.try_push_back(id));
    r.io.push_command(en::proto::GameCommand{rows_ask});
    r.seconds(12);
    CHECK(r.task.status().abandoned.load() == before);
    CHECK(gaps == 0);
    CHECK(texts <= 16);
    // The smallest leave them for good; from some size on each is told, over as many readings as it takes.
    if (copies >= 640) {
      CHECK(dear.placed());
      REQUIRE(r.io.last_flags.has_value());
      CHECK(r.io.last_flags->valid.count() == dear.ids.size());
    }
    if (copies >= 500) {
      CHECK(texts == 16);
      CHECK(rows == 3);
    }
  }
}

TEST_CASE("start: a place that was found stands while a crowd leaves too little to look for it again") {
  std::size_t found = 0;
  for (std::uint32_t copies = 420; copies <= 720; copies += 12) {
    CAPTURE(copies);
    Dear dear(copies);
    dear.light();
    dear.r.seconds(6);
    if (!dear.placed()) continue;
    ++found;
    std::size_t lost = 0;
    dear.r.on_published = [&] { lost += dear.placed() ? 0 : 1; };
    dear.crowd(true);
    dear.r.seconds(6);
    CHECK(lost == 0);
  }
  CHECK(found > 20);
}

TEST_CASE("start: the first look for a place takes no more than is left, however far its flags are from the root") {
  // No node is remembered at the first look: with a tree that leans it takes more than is kept back after it.
  for (std::uint32_t copies = 240; copies <= 480; copies += 6) {
    CAPTURE(copies);
    Dear dear(copies, 4);
    dear.light();
    const std::uint64_t before = dear.r.task.status().abandoned.load();
    dear.r.seconds(5);
    CHECK(dear.r.task.status().abandoned.load() == before);
    CHECK((dear.placed() || copies < 360));
  }
}
