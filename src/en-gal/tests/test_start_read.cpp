// A real game's start, loads and quits as a reader on a thread of our own meets them, with the shipped table's shape:
// what is late, gone for a while, half filled or of a number no round has met is waited for and turns nothing off.
// Written to what should happen, from the independent read of the start's mend (K675).
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <variant>

#include "en/gal/backend.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/task.hpp"
#include "fake_world.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;
using en::proto::Group;
using en::proto::GroupState;
using en::proto::Screen;
using L = en::proto::Lifecycle;

namespace {

// Every manager of the fake game's but the task hub: none is there in the game's first seconds.
constexpr std::array<const char*, 13> kManagers = {
    "characters", "session",     "event_flags", "hud",       "menus",      "loading",   "world_clock",
    "camera",     "param_store", "messages",    "save_data", "game_state", "field_area"};
constexpr std::uint64_t kStep = 33'333;  // of the test's clock, in microseconds

WorldOptions as_shipped() {
  WorldOptions o;
  o.role = o.my_world = o.lobby = false;
  return o;
}

// The table cut as the shipped one is: it knows the class of characters, and of no manager. What stands behind a
// manager's static is then read as that manager, whatever it is.
FakeWorld& forget_the_managers_classes(FakeWorld& w) {
  std::string out;
  std::string cls;
  for (std::size_t from = 0; from < w.layout.size();) {
    const std::size_t end = std::min(w.layout.find('\n', from), w.layout.size() - 1);
    const std::string line = w.layout.substr(from, end + 1 - from);
    from = end + 1;
    if (line.starts_with("[class.")) cls = line;
    const bool person = cls.starts_with("[class.character]") || cls.starts_with("[class.player_character]");
    if (!line.starts_with("rtti") || person) out += line;
  }
  w.layout = out;
  return w;
}

struct Start {
  explicit Start(const WorldOptions& o = as_shipped(), bool managers_classes = true)
      : w(o),
        d(discovered(managers_classes ? w : forget_the_managers_classes(w), options())),
        task(*w.sys, d, io, own_thread_options(), own_thread_backend()),
        loop(*w.sys, task, kStep) {
    REQUIRE(d.ready());
  }
  static DiscoveryOptions options() {
    DiscoveryOptions o;
    o.frame = FrameProvider::OwnThread;
    return o;
  }

  void steps(int n) {
    for (int i = 0; i < n; ++i) {
      now += kStep;
      w.sys->set_now_us(now);
      w.advance_play(kStep / 1000);
      const std::uint64_t before = io.published;
      (void)loop.step();
      if (io.published != before && on_published) on_published();
    }
  }
  void seconds(double s) { steps(static_cast<int>(s * 30)); }

  // The title as the game has it: four managers are not there before a save is loaded, nor after a quit.
  void title() {
    w.title();
    w.show();
    w.hide({"characters", "hud", "game_state", "world_clock"});
  }
  void load(double s = 1) {
    w.loading();
    seconds(s);
    w.show();
    w.world();
  }
  // The title for a while, a load, and a world that has gone well for ten seconds.
  void good_world() {
    title();
    seconds(3);
    load();
    seconds(10);
    REQUIRE(all_well());
    REQUIRE(io.count_life<L::PlaythroughReady>() == 1);
  }

  GroupState of(Group g) const { return task.backend().book().state(g); }
  bool running() const { return task.status().state.load() == TaskState::Running; }
  // The groups that are off, by name; the ones the layout has no rows for were never on.
  std::string off() const {
    std::string names;
    for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
      if (d.report().groups[g] != GroupWhy::None || of(static_cast<Group>(g)) != GroupState::Tripped) continue;
      names += (names.empty() ? "" : " ") + std::string(en::proto::to_string(static_cast<Group>(g)));
    }
    return names;
  }
  // In the world with every group read, and a player told.
  bool all_well() const {
    if (!running()) return false;
    for (std::size_t g = 0; g < en::proto::kGroupCount; ++g) {
      if (d.report().groups[g] == GroupWhy::None && of(static_cast<Group>(g)) != GroupState::Ok) return false;
    }
    return io.last().life.screen == Screen::InGame && io.last().player.has_value();
  }
  std::string last_name_told() const {
    std::string name;
    for (std::size_t i = 0; i < io.life_count; ++i) {
      if (const auto* p = std::get_if<L::PlaythroughReady>(&io.life[i].payload)) name = std::string(p->name.view());
    }
    return name;
  }
  std::uint64_t sheet() const { return w.mem.get<std::uint64_t>(w.instance("save_data") + 0x20); }
  void put_name(const char16_t* name) { w.mem.put_utf16(sheet() + 0x20, name); }

  FakeWorld w;
  Discovery d;
  FakeIo io;
  GalTask task;
  ReaderLoop loop;
  std::function<void()> on_published;
  std::uint64_t now = 1'000'000;
};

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
