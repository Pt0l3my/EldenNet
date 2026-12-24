#pragma once
// A game's start, loads and quits as a reader on a thread of our own meets them: a FakeWorld in the shipped table's
// shape, read by the task as it runs in the game (own_thread_options), with a clock of the test's. For the reader's own
// cases (test_start_read.cpp) and for the reader and the core together (tests/seam).
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include "en/gal/backend.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/task.hpp"
#include "fake_world.hpp"
#include "rig_gal.hpp"

namespace en::gal::test {

// Every manager of the fake game's but the task hub: none is there in the game's first seconds.
inline constexpr std::array<const char*, 13> kManagers = {
    "characters", "session",     "event_flags", "hud",       "menus",      "loading",   "world_clock",
    "camera",     "param_store", "messages",    "save_data", "game_state", "field_area"};
inline constexpr std::uint64_t kStep = 33'333;  // of the test's clock, in microseconds

inline WorldOptions as_shipped() {
  WorldOptions o;
  o.role = o.my_world = o.lobby = false;
  return o;
}

// The table cut as the shipped one is: it knows the class of characters, and of no manager. What stands behind a
// manager's static is then read as that manager, whatever it is.
inline FakeWorld& forget_the_managers_classes(FakeWorld& w) {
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

// The event flags as the game holds them: a tree of 11,928 groups of a thousand (the ninth read-only round counted
// them) in the place of the rig's three, the groups of `ids` among them. The game's is a red-black tree and this one is
// as flat as a tree can be, which is within half a step of it. Flag 100, the known one, is set and every other clear.
// With `lean` above 2 the higher groups lie deeper, as the game's may. Answers where each group's flags are.
inline std::map<std::uint32_t, std::uint64_t> flags_as_many_as_the_games(FakeWorld& w,
                                                                         const std::vector<std::uint32_t>& ids,
                                                                         std::size_t lean = 2) {
  constexpr std::uint32_t kGroups = 11'928, kNode = 0x30, kBlock = 125;
  std::vector<std::uint32_t> groups{0};
  for (const std::uint32_t id : ids) groups.push_back(id / 1000);
  for (std::uint32_t more = 1; more <= kGroups; ++more) groups.push_back(more * 7);
  std::ranges::sort(groups);
  groups.erase(std::ranges::unique(groups).begin(), groups.end());
  const std::uint64_t head = w.mem.alloc((groups.size() + 1) * kNode), blocks = w.mem.alloc(groups.size() * kBlock);
  const std::function<std::uint64_t(std::size_t, std::size_t, std::uint64_t)> put =
      [&](std::size_t from, std::size_t to, std::uint64_t parent) -> std::uint64_t {
    if (from == to) return head;  // a leaf points at the head
    const std::size_t mid = from + (to - from) / lean;
    const std::uint64_t at = head + (mid + 1) * kNode;
    w.mem.put<std::uint64_t>(at + 0x0, put(from, mid, at));
    w.mem.put<std::uint64_t>(at + 0x8, parent);
    w.mem.put<std::uint64_t>(at + 0x10, put(mid + 1, to, at));
    w.mem.put<std::uint32_t>(at + 0x18, groups[mid]);
    w.mem.put<std::uint32_t>(at + 0x1C, 1);  // the value is the block's index in the holder
    w.mem.put<std::uint64_t>(at + 0x20, mid);
    return at;
  };
  w.mem.put<std::uint64_t>(head + 0x8, put(0, groups.size(), head));
  w.mem.put<std::uint8_t>(blocks + 100 / 8, 1u << (7 - 100 % 8));
  const std::uint64_t flags = w.instance("event_flags");
  w.mem.put<std::uint64_t>(flags + 0x10, head);
  w.mem.put<std::uint64_t>(flags + 0x18, groups.size());
  w.mem.put<std::uint64_t>(flags + 0x20, blocks);
  std::map<std::uint32_t, std::uint64_t> at;
  for (std::size_t i = 0; i < groups.size(); ++i) at[groups[i]] = blocks + i * kBlock;
  return at;
}

struct Start {
  explicit Start(const WorldOptions& o = as_shipped(), bool managers_classes = true,
                 const BackendOptions& backend = own_thread_backend())
      : w(o),
        d(discovered(managers_classes ? w : forget_the_managers_classes(w), options())),
        task(*w.sys, d, io, own_thread_options(), backend),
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
    REQUIRE(io.count_life<proto::Lifecycle::PlaythroughReady>() == 1);
  }

  proto::GroupState of(proto::Group g) const { return task.backend().book().state(g); }
  bool running() const { return task.status().state.load() == TaskState::Running; }
  // The groups that are off, by name; the ones the layout has no rows for were never on.
  std::string off() const {
    std::string names;
    for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
      if (d.report().groups[g] != GroupWhy::None || of(static_cast<proto::Group>(g)) != proto::GroupState::Tripped)
        continue;
      names += (names.empty() ? "" : " ") + std::string(proto::to_string(static_cast<proto::Group>(g)));
    }
    return names;
  }
  // In the world with every group read, and a player told.
  bool all_well() const {
    if (!running()) return false;
    for (std::size_t g = 0; g < proto::kGroupCount; ++g) {
      if (d.report().groups[g] == GroupWhy::None && of(static_cast<proto::Group>(g)) != proto::GroupState::Ok)
        return false;
    }
    return io.last().life.screen == proto::Screen::InGame && io.last().player.has_value();
  }
  std::string last_name_told() const {
    std::string name;
    for (std::size_t i = 0; i < io.life_count; ++i) {
      if (const auto* p = std::get_if<proto::Lifecycle::PlaythroughReady>(&io.life[i].payload))
        name = std::string(p->name.view());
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

}  // namespace en::gal::test
