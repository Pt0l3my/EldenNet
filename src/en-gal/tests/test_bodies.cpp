// A character by its handle, near or not (Engine's K767; [chr_sets], backend_bodies.cpp): the sets of the characters'
// manager as a table may place them, and what a snapshot follows through them.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "en/gal/backend.hpp"
#include "fake_world.hpp"
#include "rig_gal.hpp"

using namespace en::gal;
using namespace en::gal::test;
using en::proto::GameThread;

namespace {

constexpr std::uint32_t kRecords = 0x1000, kBlocks = 0x2000, kPairs = 0x4000, kPairsLen = 0x1180;
constexpr std::uint64_t kField = 0x3C292600ull << 32, kPlace = 0x0A000000ull << 32;

std::string sets_text(const char* status, const char* more = "") {
  return std::string("\n[chr_sets]\nrecords = 0x1000\nrecord_step = 0x58\nfirst = 0x6F\ncount = 4\nblocks = 0x2000\n"
                     "block_step = 0x160\nnumber = 0x8\nblock = 0xC\nslots_len = 0x10\nslots = 0x18\nslot_step = 0x10\n"
                     "pairs = 0x4000\npairs_len = 0x1180\nmost = 1500\nsummoned = 0x71\nstatus = \"") +
         status + "\"\n" + more;
}

// A world with four others near and the manager's sets, all empty at first.
struct Sets {
  // `switched`: the status of the mark for who is switched on; none: the table doesn't place it.
  // `more`: what else the sets' table says. `actors`: the others near.
  explicit Sets(const char* status = "confirmed", const BackendOptions& options = {}, const char* switched = nullptr,
                const char* more = "", std::uint32_t actors = 4) {
    WorldOptions o;
    o.far_roster = true;  // the manager's object is large enough for the sets
    o.actors = actors;
    w = std::make_unique<FakeWorld>(o);
    w->layout += sets_text(status, more);
    if (switched != nullptr) {
      const std::string before = "on_screen = { off = 0x21, ty = \"bit\", bit = 1, group = \"world\" }\n";
      const std::size_t at = w->layout.find(before);
      REQUIRE(at != std::string::npos);
      w->layout.insert(at + before.size(),
                       "switched_on = { off = 0x21, ty = \"bit\", bit = 3, group = \"world\", status = \"" +
                           std::string(switched) + "\" }\n");
    }
    DiscoveryOptions read;
    if (std::string(status) == "lead" || (switched != nullptr && std::string(switched) == "lead")) {
      read.mode = LayoutMode::Dev;
      read.frame = FrameProvider::OwnThread;  // as a job's reader runs
    }
    d = std::make_unique<Discovery>(discovered(*w, read));
    backend = std::make_unique<ErBackend>(*w->sys, *d, options);
    w->world();
    manager = w->instance("characters");
    for (std::uint32_t n = 0x6F; n < 0x73; ++n) record(kRecords + (n - 0x6F) * 0x58, n, 0xFFFF'FFFFu, 80);
    (void)backend->first_tick(gt, false);
    for (int i = 0; i < 12; ++i) (void)look();
    REQUIRE(look().chars.size() == actors);
  }
  // A set's record, with slots of its own, all empty.
  std::uint64_t record(std::uint32_t at, std::uint32_t number, std::uint32_t block, std::uint32_t len) {
    const std::uint64_t slots = w->mem.alloc(std::size_t{len} * 0x10);
    w->mem.put<std::uint32_t>(manager + at + 0x8, number);
    w->mem.put<std::uint32_t>(manager + at + 0xC, block);
    w->mem.put<std::uint32_t>(manager + at + 0x10, len);
    w->mem.put<std::uint64_t>(manager + at + 0x18, slots);
    return slots;
  }
  [[nodiscard]] std::uint64_t slots_of(std::uint32_t number) const {
    return w->mem.get<std::uint64_t>(manager + kRecords + (number - 0x6F) * 0x58 + 0x18);
  }
  // The pairs of the open field, in the handles' order.
  void pairs(std::vector<std::array<std::uint64_t, 2>> all) {
    std::sort(all.begin(), all.end());
    for (std::size_t i = 0; i < all.size(); ++i) {
      w->mem.put<std::uint64_t>(manager + kPairs + i * 16, all[i][0]);
      w->mem.put<std::uint64_t>(manager + kPairs + i * 16 + 8, all[i][1]);
    }
    w->mem.put<std::uint32_t>(manager + kPairsLen, static_cast<std::uint32_t>(all.size()));
  }
  // The near list ends before its last `n`, and has for longer than those it leaves out are told all the same
  // (kNearKeptMs): they stand where they stood, and nobody near carries their handles.
  void leave_out(std::size_t n) {
    w->mem.put<std::uint64_t>(manager + 0x10028, w->near + 0x10 * (w->npcs.size() - n));
    wait(en::gal::kNearKeptMs + 100);
  }
  void rename(std::size_t npc, std::uint64_t handle) { w->mem.put<std::uint64_t>(w->npcs[npc] + 0x8, handle); }
  // What tells a helper whose type stays an ordinary one: the team, and whether the game has them switched on.
  void stands(std::size_t npc, std::uint8_t team, bool on, std::int32_t type = 5) {
    const std::uint64_t c = w->npcs[npc];
    w->mem.put<std::int32_t>(c + 0x1C, type);
    w->mem.put<std::uint8_t>(c + 0x20, team);
    // Alive, whoever of the invented world this is: neither mark of the dead, and some health.
    const auto marks = static_cast<std::uint8_t>(w->mem.get<std::uint8_t>(c + 0x21) & ~0x28);
    w->mem.put<std::uint8_t>(c + 0x21, static_cast<std::uint8_t>(marks | (on ? 0x08 : 0)));
    const std::uint64_t vitals = w->mem.get<std::uint64_t>(w->mem.get<std::uint64_t>(c + 0x30));
    w->mem.put<std::int32_t>(vitals, w->mem.get<std::int32_t>(vitals + 0x4));
  }
  void wait(std::uint64_t ms) { w->sys->set_now_us(w->sys->now_us() + ms * 1000); }
  void looks(int n) {
    for (int i = 0; i < n; ++i) (void)look();
  }
  void bar(std::uint64_t handle) { w->mem.put<std::uint64_t>(w->instance("hud") + 0x10, handle); }
  const en::proto::WorldSnapshot& look() {
    if (backend->snapshot(gt, *out)) ++stood;
    return *out;
  }
  [[nodiscard]] const en::proto::Chr* one(std::uint64_t handle) const {
    for (const auto& c : out->chars) {
      if (c.handle.raw == handle) return &c;
    }
    return nullptr;
  }
  [[nodiscard]] std::uint32_t world_faults() const { return static_cast<std::uint32_t>(backend->book().breaker_total(en::proto::Group::World)); }

  GameThread gt = GameThread::issue();
  std::unique_ptr<FakeWorld> w;
  std::unique_ptr<Discovery> d;
  std::unique_ptr<ErBackend> backend;
  std::unique_ptr<en::proto::WorldSnapshot> out = std::make_unique<en::proto::WorldSnapshot>();
  std::uint64_t manager = 0;
  int stood = 0;
};

}  // namespace

TEST_CASE("bodies: the holder of a great foe's bar is followed by its handle once the near list has lost it") {
  Sets r;
  const std::uint64_t foe = kPlace | 0x1000'0018u;  // the place with number 0, slot 0x18
  const std::uint64_t slots = r.record(kBlocks, 0, 0x0A00'0000u, 0x40);
  r.rename(3, foe);
  r.bar(foe);
  r.w->mem.put<std::uint64_t>(slots + 0x18 * 0x10, r.w->npcs[3]);
  // Near: it is one of those near, with no mark.
  REQUIRE(r.look().chars.size() == 4);
  REQUIRE(r.one(foe) != nullptr);
  CHECK_FALSE(r.one(foe)->followed);
  const en::proto::Chr was = *r.one(foe);
  // Left out of the near list: the same body, read the same way, with the mark.
  r.leave_out(1);
  REQUIRE(r.look().chars.size() == 4);
  REQUIRE(r.one(foe) != nullptr);
  CHECK(r.one(foe)->followed);
  en::proto::Chr now = *r.one(foe);
  now.followed = false;
  CHECK(now == was);
  // It falls: its health at nothing and the dead bit, told still.
  r.w->mem.put<std::int32_t>(r.w->mem.get<std::uint64_t>(r.w->mem.get<std::uint64_t>(r.w->npcs[3] + 0x30)), 0);
  r.w->mem.put<std::uint8_t>(r.w->npcs[3] + 0x21, (1u << 1) | (1u << 5));
  (void)r.look();
  REQUIRE(r.one(foe) != nullptr);
  CHECK(r.one(foe)->dead);
  // Another stands at its address by now, by the handle: nobody is told.
  r.rename(3, foe + 1);
  CHECK(r.look().chars.size() == 3);
  r.rename(3, foe);
  CHECK(r.look().chars.size() == 4);
  // The place has gone and its number is another's.
  r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0xC, 0x0B00'0000u);
  CHECK(r.look().chars.size() == 3);
  r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0xC, 0x0A00'0000u);
  // The set says all ones while the place comes in; a slot past its end; an empty one; an address that is none.
  r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0x8, 0xFFFF'FFFFu);
  CHECK(r.look().chars.size() == 3);
  r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0x8, 0);
  r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0x10, 0x18);
  CHECK(r.look().chars.size() == 3);
  r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0x10, 0x40);
  for (const std::uint64_t at : {std::uint64_t{0}, std::uint64_t{0x1234}, r.w->npcs[3] + 1, std::uint64_t{0x7FFF'0000'0000}}) {
    r.w->mem.put<std::uint64_t>(slots + 0x18 * 0x10, at);
    CHECK(r.look().chars.size() == 3);
  }
  // No group is charged for any of it, and every reading stood.
  CHECK(r.world_faults() == 0);
  CHECK(r.backend->book().state(en::proto::Group::World) == en::proto::GroupState::Ok);
  // The render feed follows the body too.
  r.w->mem.put<std::uint64_t>(slots + 0x18 * 0x10, r.w->npcs[3]);
  CHECK(r.look().chars.size() == 4);
}

TEST_CASE("bodies: in the open field the manager's own pairs are halved, whatever their number") {
  Sets r;
  const std::uint64_t foe = kField | 0x1730'0040u;
  r.rename(3, foe);
  r.bar(foe);
  r.leave_out(1);
  CHECK(r.look().chars.size() == 3);
  for (const std::uint32_t others : {0u, 1u, 2u, 7u, 63u, 400u, 1499u}) {
    CAPTURE(others);
    std::vector<std::array<std::uint64_t, 2>> all{{foe, r.w->npcs[3]}};
    // As many others, on both sides of it: of this block and of one before and one behind.
    for (std::uint32_t i = 0; i < others; ++i) {
      const std::uint64_t block = i % 3 == 0 ? kField : i % 3 == 1 ? kField - (0x100ull << 32) : kField + (0x100ull << 32);
      all.push_back({block | (0x1730'0000u + 0x100 + i), r.w->npcs[0]});
    }
    r.pairs(all);
    (void)r.look();
    REQUIRE(r.one(foe) != nullptr);
    CHECK(r.one(foe)->followed);
  }
  // It alone is not among them: the next pair is not taken for it.
  std::vector<std::array<std::uint64_t, 2>> without{{foe - 1, r.w->npcs[3]}, {foe + 1, r.w->npcs[3]}};
  r.pairs(without);
  CHECK(r.look().chars.size() == 3);
  // All ones where the length stands, as while the world loads, or more than the set has: nothing is looked for.
  r.pairs({{foe, r.w->npcs[3]}});
  CHECK(r.look().chars.size() == 4);
  for (const std::uint32_t len : {0u, 1501u, 0xFFFF'FFFFu}) {
    r.w->mem.put<std::uint32_t>(r.manager + kPairsLen, len);
    CHECK(r.look().chars.size() == 3);
  }
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: the summoned are followed, eight at the most, each among the others by its distance") {
  Sets r;
  const std::uint64_t slots = r.slots_of(0x71);
  const auto handle = [](std::uint32_t slot) { return 0xFFFF'FFFFull << 32 | 0x1710'0000u | slot; };
  // The one at the set's start is left out: somebody always stands there.
  r.rename(3, handle(0));
  r.w->mem.put<std::uint64_t>(slots, r.w->npcs[3]);
  r.bar(0);
  r.leave_out(2);
  CHECK(r.look().chars.size() == 2);
  // Two of them, the farther one first in the set: nearest first in the snapshot all the same.
  r.rename(3, handle(0x14));
  r.rename(2, handle(0x15));
  r.w->mem.put<std::uint64_t>(slots, 0);
  r.w->mem.put<std::uint64_t>(slots + 0x14 * 0x10, r.w->npcs[3]);
  r.w->mem.put<std::uint64_t>(slots + 0x15 * 0x10, r.w->npcs[2]);
  const auto& s = r.look();
  REQUIRE(s.chars.size() == 4);
  CHECK(s.chars[2].handle.raw == handle(0x15));
  CHECK(s.chars[3].handle.raw == handle(0x14));
  CHECK(s.chars[2].followed);
  CHECK_FALSE(s.chars[1].followed);
  for (std::size_t i = 1; i < s.chars.size(); ++i) CHECK(s.chars[i - 1].dist_m <= s.chars[i].dist_m);
  // One of them near as well is told once, and one whose handle names another set not at all.
  r.leave_out(0);
  CHECK(r.look().chars.size() == 4);
  r.leave_out(2);
  r.rename(2, kPlace | 0x1000'0015u);
  CHECK(r.look().chars.size() == 3);
  // A set that is full: eight are told.
  std::vector<std::uint64_t> bodies;
  for (std::uint32_t k = 1; k < 20; ++k) {
    const std::uint64_t c = r.w->mem.alloc(0x80);
    for (std::uint32_t off = 0; off < 0x80; off += 8) r.w->mem.put<std::uint64_t>(c + off, r.w->mem.get<std::uint64_t>(r.w->npcs[0] + off));
    r.w->mem.put<std::uint64_t>(c + 8, handle(k));
    r.w->mem.put<std::uint64_t>(slots + k * 0x10, c);
  }
  CHECK(r.look().chars.size() == 2 + 8);
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: whoever is called to a great foe's fight is found in the slots of its place, and followed") {
  constexpr std::int32_t kCalled = 19;
  const auto type = [](Sets& r, std::size_t npc, std::int32_t t) { r.w->mem.put<std::int32_t>(r.w->npcs[npc] + 0x1C, t); };
  const auto rounds = [](Sets& r, int n) {
    for (int i = 0; i < n; ++i) (void)r.look();
  };
  SUBCASE("in a place with a set of its own") {
    Sets r;
    const std::uint64_t foe = kPlace | 0x1000'0018u, friendly = kPlace | 0x1000'0002u, other = kPlace | 0x1000'0014u;
    const std::uint64_t slots = r.record(kBlocks, 0, 0x0A00'0000u, 0x40);
    const auto put = [&](std::uint32_t slot, std::uint64_t at) { r.w->mem.put<std::uint64_t>(slots + slot * 0x10, at); };
    r.rename(0, foe);
    r.rename(2, other);
    r.rename(3, friendly);
    put(0x18, r.w->npcs[0]);
    put(0x14, r.w->npcs[2]);
    put(0x2, r.w->npcs[3]);
    type(r, 3, kCalled);
    r.leave_out(2);
    r.bar(0);
    // No bar: nobody is looked for.
    rounds(r, 30);
    CHECK(r.look().chars.size() == 2);
    r.bar(foe);
    rounds(r, 2);
    REQUIRE(r.one(friendly) != nullptr);
    CHECK(r.one(friendly)->followed);
    CHECK(r.one(friendly)->kind == kCalled);
    CHECK(r.one(other) == nullptr);  // whoever else stands there is nobody's business
    CHECK(r.backend->odd_slots() == 0);
    // Two passes of eight looks each with nobody new, and the look ends: one who comes later is not met.
    rounds(r, 30);
    type(r, 2, kCalled);
    rounds(r, 30);
    CHECK(r.one(other) == nullptr);
    CHECK(r.one(friendly) != nullptr);  // the one met is followed all the same
    // Four seconds later another pass begins, for whoever is called while the fight goes on.
    r.wait(4'000);
    rounds(r, 9);
    CHECK(r.one(other) != nullptr);
    type(r, 2, 2);
    (void)r.look();
    // Those met stay a minute after the bar; then it is over, and the next fight looks anew.
    r.bar(0);
    r.wait(59'000);
    CHECK(r.look().chars.size() == 3);
    r.wait(2'000);
    CHECK(r.look().chars.size() == 2);
    type(r, 2, kCalled);
    r.bar(foe);
    rounds(r, 8);
    CHECK(r.look().chars.size() == 4);
    // Gone home: the same body with another type is not told.
    type(r, 3, 2);
    (void)r.look();
    CHECK(r.one(friendly) == nullptr);
    CHECK(r.one(other) != nullptr);
    // A place that has gone.
    r.w->mem.put<std::uint32_t>(r.manager + kBlocks + 0xC, 0x0B00'0000u);
    CHECK(r.look().chars.size() == 2);
    CHECK(r.world_faults() == 0);
  }
  SUBCASE("a slot whose body carries another slot's handle is passed over, and counted") {
    Sets r;
    const std::uint64_t foe = kPlace | 0x1000'0018u;
    const std::uint64_t slots = r.record(kBlocks, 0, 0x0A00'0000u, 0x8);
    r.rename(0, foe);
    r.rename(3, kPlace | 0x1000'0003u);
    type(r, 3, kCalled);
    r.w->mem.put<std::uint64_t>(slots + 2 * 0x10, r.w->npcs[3]);
    r.leave_out(1);
    r.bar(foe);
    rounds(r, 10);
    CHECK(r.look().chars.size() == 3);
    CHECK(r.backend->odd_slots() == 2);  // once a pass, two passes
    CHECK(r.world_faults() == 0);
  }
  SUBCASE("in the open field, among those of the foe's own block") {
    Sets r;
    const std::uint64_t foe = kField | 0x1730'0040u, friendly = kField | 0x1730'00F0u;
    r.rename(0, foe);
    r.rename(3, friendly);
    type(r, 3, kCalled);
    type(r, 2, kCalled);
    r.leave_out(2);
    std::vector<std::array<std::uint64_t, 2>> all{{foe, r.w->npcs[0]}, {friendly, r.w->npcs[3]}};
    // Others of the block and of its neighbours; one of them is called too, to a fight that is not this one.
    const std::uint64_t far_off = kField - (0x100ull << 32) + 0x1730'0001u;
    r.rename(2, far_off);
    all.push_back({far_off, r.w->npcs[2]});
    std::vector<std::uint64_t> crowd;
    for (std::uint32_t i = 0; i < 30; ++i) {
      const std::uint64_t c = r.w->mem.alloc(0x80), h = (i % 2 == 0 ? kField : kField + (0x100ull << 32)) | (0x1730'0080u + i);
      r.w->mem.put<std::uint64_t>(c + 8, h);
      all.push_back({h, c});
    }
    r.pairs(all);
    r.bar(foe);
    rounds(r, 6);
    REQUIRE(r.one(friendly) != nullptr);
    CHECK(r.one(friendly)->followed);
    CHECK(r.one(far_off) == nullptr);
    CHECK(r.backend->odd_slots() == 0);
    CHECK(r.world_faults() == 0);
  }
}

TEST_CASE("bodies: a helper who keeps an ordinary type is told by the team and the switch, from the call to the end") {
  const std::uint64_t foe = kPlace | 0x1000'0018u, first = kPlace | 0x1000'0002u, second = kPlace | 0x1000'0014u;
  const std::uint64_t bystander = kPlace | 0x1000'0011u;
  const auto placed = [&](Sets& r) {
    const std::uint64_t slots = r.record(kBlocks, 0, 0x0A00'0000u, 0x20);
    const auto put = [&](std::size_t npc, std::uint64_t handle) {
      r.rename(npc, handle);
      r.w->mem.put<std::uint64_t>(slots + (handle & 0xFFFFF) * 0x10, r.w->npcs[npc]);
    };
    put(0, foe);
    put(1, bystander);
    put(2, first);
    put(3, second);
    r.stands(0, 6, true);
    r.stands(1, 0, true);   // one who takes no part, though the game has them there
    r.stands(2, 2, false);  // beside the sign, not called yet
    r.stands(3, 0, true);   // as the helpers of a great open field stand before their call
    r.leave_out(3);
  };
  const auto is = [](const en::proto::Chr* c) { return c != nullptr && en::proto::is_called(*c); };
  SUBCASE("called one after another, one falls and is called again, and the fight is won") {
    Sets r("confirmed", {}, "confirmed");
    placed(r);
    r.bar(foe);
    r.looks(12);
    CHECK(r.look().chars.size() == 1);
    r.stands(2, 2, true);
    r.wait(4'000);
    r.looks(5);
    REQUIRE(is(r.one(first)));
    CHECK(r.one(first)->called);
    CHECK(r.one(first)->followed);
    CHECK(r.one(first)->kind == 5);
    CHECK(r.one(first)->off == false);
    // The second, much later.
    r.looks(20);
    CHECK(r.one(second) == nullptr);
    r.stands(3, 2, true);
    r.wait(4'000);
    r.looks(5);
    CHECK(is(r.one(second)));
    CHECK(r.one(bystander) == nullptr);
    // The first falls: neither mark of the dead, only the team. Called again, he is there at the next look.
    r.stands(2, 0, true);
    (void)r.look();
    CHECK(r.one(first) == nullptr);
    CHECK(is(r.one(second)));
    r.stands(2, 2, true);
    (void)r.look();
    CHECK(is(r.one(first)));
    // He falls once more, and the foe does: the second's team goes too, and he stays the one who was called.
    r.stands(2, 0, true);
    (void)r.look();
    r.bar(0);
    r.stands(3, 0, true);
    (void)r.look();
    CHECK(is(r.one(second)));
    CHECK(r.one(first) == nullptr);
    r.wait(41'000);
    r.stands(3, 0, false);
    (void)r.look();
    CHECK(r.one(second) == nullptr);
    CHECK(r.world_faults() == 0);
  }
  SUBCASE("sent home by a type of its own, and forgotten a minute after the bar") {
    Sets r("confirmed", {}, "confirmed");
    placed(r);
    r.stands(2, 2, true);
    r.stands(3, 2, true);
    r.bar(foe);
    r.looks(8);
    CHECK(is(r.one(first)));
    CHECK(is(r.one(second)));
    r.bar(0);
    r.stands(2, 2, true, 9);
    (void)r.look();
    CHECK(r.one(first) == nullptr);
    CHECK(is(r.one(second)));
    r.wait(61'000);
    (void)r.look();
    CHECK(r.one(second) == nullptr);
  }
  SUBCASE("near, he is marked where he stands in the list, during the fight and after it, and never without one") {
    Sets r("confirmed", {}, "confirmed");
    placed(r);
    r.leave_out(0);
    r.bar(0);
    r.wait(61'000);
    r.stands(2, 2, true);
    r.looks(3);
    REQUIRE(r.one(first) != nullptr);
    CHECK_FALSE(is(r.one(first)));  // no great foe's fight: the team alone says nothing
    r.bar(foe);
    r.looks(3);
    CHECK(is(r.one(first)));
    CHECK_FALSE(r.one(first)->followed);
    CHECK_FALSE(is(r.one(bystander)));
    CHECK_FALSE(is(r.one(second)));
    CHECK(r.out->chars.size() == 4);
    r.bar(0);
    r.stands(2, 0, true);
    (void)r.look();
    CHECK(is(r.one(first)));
    CHECK_FALSE(is(r.one(second)));
    r.stands(2, 0, false);
    (void)r.look();
    CHECK_FALSE(is(r.one(first)));
    r.stands(2, 0, true);
    r.wait(61'000);
    (void)r.look();
    CHECK_FALSE(is(r.one(first)));
  }
  SUBCASE("a spirit, of the set of the summoned, is none of them") {
    Sets r("confirmed", {}, "confirmed");
    placed(r);
    const std::uint64_t spirit = 0xFFFF'FFFFull << 32 | 0x1710'0001u;
    r.rename(3, spirit);
    r.stands(3, 2, true);
    r.w->mem.put<std::uint64_t>(r.slots_of(0x71) + 0x10, r.w->npcs[3]);
    r.bar(foe);
    r.looks(12);
    REQUIRE(r.one(spirit) != nullptr);
    CHECK_FALSE(is(r.one(spirit)));
  }
  SUBCASE("by a lead no snapshot tells him, and a job's look does") {
    Sets r("confirmed", {}, "lead");
    placed(r);
    r.stands(2, 2, true);
    r.bar(foe);
    r.looks(12);
    CHECK(r.one(first) == nullptr);
    const auto alone = std::make_unique<ErBackend::WorldAlone>();
    BodiesSeen seen;
    for (int i = 0; i < 4; ++i) r.backend->bodies_look(r.gt, *alone, seen);
    const auto end = seen.ones.begin() + static_cast<std::ptrdiff_t>(seen.n);
    const auto it = std::find_if(seen.ones.begin(), end, [&](const BodySeen& o) { return o.handle == first; });
    REQUIRE(it != end);
    CHECK(it->how == BodySeen::kCalled);
    CHECK(it->team == 2);
  }
}

TEST_CASE("bodies: a job's look asks for each by its handle, through a lead as well, and the near list checks it") {
  using W = ErBackend::WorldAlone;
  Sets r("lead");
  const std::uint64_t foe = kPlace | 0x1000'0018u, friendly = kPlace | 0x1000'0002u;
  const std::uint64_t slots = r.record(kBlocks, 0, 0x0A00'0000u, 0x40), summon = r.slots_of(0x71);
  const std::uint64_t ash = 0xFFFF'FFFFull << 32 | 0x1710'0014u;
  r.rename(0, foe);
  r.rename(1, kField | 0x1730'0040u);
  r.rename(2, ash);
  r.rename(3, friendly);
  r.w->mem.put<std::int32_t>(r.w->npcs[3] + 0x1C, 19);
  r.w->mem.put<std::uint64_t>(slots + 0x18 * 0x10, r.w->npcs[0]);
  r.w->mem.put<std::uint64_t>(slots + 0x2 * 0x10, r.w->npcs[3]);
  r.w->mem.put<std::uint64_t>(summon + 0x14 * 0x10, r.w->npcs[2]);
  r.pairs({{kField | 0x1730'0040u, r.w->npcs[1]}});
  r.bar(foe);
  auto alone = std::make_unique<W>();
  alone->near_one_n = 2;
  for (std::size_t i = 0; i < 2; ++i) {
    alone->near_ones[i].handle = r.w->mem.get<std::uint64_t>(r.w->npcs[i] + 8);
    alone->near_ones[i].at = r.w->npcs[i];
  }
  BodiesSeen seen;
  const auto row = [&](std::uint8_t how) {
    const auto end = seen.ones.begin() + static_cast<std::ptrdiff_t>(seen.n);
    const auto it = std::find_if(seen.ones.begin(), end, [&](const BodySeen& o) { return o.how == how; });
    return it != end ? *it : BodySeen{};
  };
  for (int i = 0; i < 9; ++i) r.backend->bodies_look(r.gt, *alone, seen);
  CHECK(seen.n == 3);
  CHECK(row(BodySeen::kBar).state == BodySeen::kFound);
  CHECK(row(BodySeen::kBar).near_too);
  CHECK(row(BodySeen::kBar).handle == foe);
  CHECK(row(BodySeen::kBar).health == 1);
  CHECK(row(BodySeen::kBar).team == 12);
  CHECK(row(BodySeen::kSummoned).handle == ash);
  CHECK(row(BodySeen::kSummoned).dead);
  CHECK(row(BodySeen::kSummoned).health == 0);
  CHECK(row(BodySeen::kCalled).handle == friendly);
  CHECK(row(BodySeen::kCalled).type == 19);
  CHECK_FALSE(row(BodySeen::kCalled).near_too);
  CHECK(seen.of_near[0] == std::array<std::uint32_t, 5>{0, 0, 0, 1, 0});
  CHECK(seen.of_near[1] == std::array<std::uint32_t, 5>{0, 0, 0, 1, 0});
  // The set gives another body than the list does: told as another, and nothing of it.
  alone->near_ones[0].at = r.w->npcs[1];
  r.w->mem.put<std::uint32_t>(r.manager + kPairsLen, 0);
  r.backend->bodies_look(r.gt, *alone, seen);
  CHECK(row(BodySeen::kBar).state == BodySeen::kAnother);
  CHECK(row(BodySeen::kBar).kind == 0);
  CHECK(seen.of_near[0] == std::array<std::uint32_t, 5>{0, 0, 0, 0, 1});
  CHECK(seen.of_near[1] == std::array<std::uint32_t, 5>{0, 0, 1, 0, 0});
  CHECK(r.world_faults() == 0);

  // The tally: a row a state, by the way each was asked for; a handle is one character by whichever way.
  lodestar::LayoutWatch plain({LayoutAsk{roles::Fld::HudState, 0}});
  CHECK_FALSE(plain.wants_bodies());
  plain.bodies(1'000, seen, 0, 5);
  CHECK(plain.found().bodies_looks == 0);
  lodestar::LayoutWatch watch({LayoutAsk{roles::Fld::HudState, 0}}, {}, true);
  REQUIRE(watch.wants_bodies());
  BodiesSeen a;
  a.n = 2;
  a.ones[0] = {foe, BodySeen::kBar, BodySeen::kFound, true, 21'300, 7, 0, 6, false, 1};
  a.ones[1] = {foe, BodySeen::kTalk, BodySeen::kFound, true, 21'300, 7, 0, 6, false, 1};
  a.of_near[1][BodySeen::kFound] = 8;
  watch.bodies(1'000'000, a, 0, 40);
  watch.bodies(1'100'000, a, 0, 60);
  a.n = 1;
  a.ones[0].near_too = false;
  a.ones[0].dead = true;
  a.ones[0].health = 0;
  a.ones[0].switched_on = true;
  watch.bodies(1'200'000, a, 2, 50);
  constexpr std::uint32_t kNone = 0xFFFF'FFFF;
  CHECK(watch.found().bodies == std::vector<std::uint32_t>{1, 1, 3, 1, 21'300, 7, 0, 6, 0, 1, kNone, 2, 0,   100,  //
                                                           1, 2, 3, 1, 21'300, 7, 0, 6, 0, 1, kNone, 2, 0,   100,  //
                                                           1, 1, 3, 0, 21'300, 7, 0, 6, 1, 0, 1,     1, 200, 200});
  CHECK(watch.found().bodies_near == std::vector<std::uint32_t>{0, 0, 0, 0, 0, 0, 0, 0, 24, 0});
  CHECK(watch.found().bodies_looks == 3);
  CHECK(watch.found().bodies_sets == std::vector<std::uint32_t>{0});  // one character, of the place's own set
  CHECK(watch.found().bodies_odd == 2);
  CHECK(watch.found().bodies_most_us == 60);
}

TEST_CASE("bodies: a job finds the called in any block of the open field, and the bar's holder once it has gone") {
  Sets r;
  const std::uint64_t foe = kField | 0x1730'0040u, helper = (kField - (0x100ull << 32)) | 0x1730'0009u;
  const std::uint64_t here = kField | 0x1730'0050u;
  r.rename(1, foe);
  r.rename(2, helper);
  r.rename(3, here);
  for (const std::size_t i : {2u, 3u}) r.w->mem.put<std::int32_t>(r.w->npcs[i] + 0x1C, 19);
  std::vector<std::array<std::uint64_t, 2>> all{{foe, r.w->npcs[1]}, {helper, r.w->npcs[2]}, {here, r.w->npcs[3]}};
  for (std::uint32_t i = 0; i < 400; ++i) {
    all.push_back({(kField + ((i % 5 * 0x100ull) << 32)) | (0x1730'0000u + 0x100 + i), r.w->npcs[0]});
  }
  r.pairs(all);
  r.bar(foe);
  const auto alone = std::make_unique<ErBackend::WorldAlone>();
  BodiesSeen seen;
  const auto how = [&](std::uint64_t handle) {
    const auto end = seen.ones.begin() + static_cast<std::ptrdiff_t>(seen.n);
    const auto it = std::find_if(seen.ones.begin(), end, [&](const BodySeen& o) { return o.handle == handle; });
    return it == end || it->state != BodySeen::kFound ? 0 : int{it->how};
  };
  int looks = 0;
  while (looks < 60 && (how(helper) == 0 || how(here) == 0)) {
    r.backend->bodies_look(r.gt, *alone, seen);
    ++looks;
  }
  CHECK(looks < 25);  // both passes, 32 pairs a look
  CHECK(how(foe) == BodySeen::kBar);
  CHECK(how(here) == BodySeen::kCalled);
  CHECK(how(helper) == BodySeen::kCalledElsewhere);
  // The bar goes: its holder is asked for on, and so are the two.
  r.bar(0);
  r.backend->bodies_look(r.gt, *alone, seen);
  CHECK(how(foe) == BodySeen::kBar);
  CHECK(how(here) == BodySeen::kCalled);
  CHECK(how(helper) == BodySeen::kCalledElsewhere);
  // A snapshot keeps to the block of the fight.
  r.bar(foe);
  r.leave_out(2);
  for (int i = 0; i < 200; ++i) (void)r.look();
  CHECK(r.one(here) != nullptr);
  CHECK(r.one(helper) == nullptr);
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: a job finds those of the rows it names, and of an invader's type, in whatever set they stand") {
  constexpr std::uint32_t kRow = 543'430'010;
  Sets r;
  const auto row = [&](std::size_t npc, std::uint32_t of) { r.w->mem.put<std::uint32_t>(r.w->npcs[npc] + 0x10, of); };
  const std::uint64_t first = kField | 0x1730'0040u, invader = (kField - (0x100ull << 32)) | 0x1730'0000u;
  const std::uint64_t typed = kField | 0x1730'0200u, small = 0xFFFF'FFFFull << 32 | 0x1720'0003u;
  r.rename(0, first);
  r.rename(1, invader);
  r.rename(2, typed);
  r.rename(3, small);
  r.stands(1, 27, true, 9);
  r.stands(2, 27, true, 9);
  r.stands(3, 2, true);
  row(1, kRow);
  row(3, kRow);
  std::vector<std::array<std::uint64_t, 2>> all{{first, r.w->npcs[0]}, {invader, r.w->npcs[1]}, {typed, r.w->npcs[2]}};
  for (std::uint32_t i = 0; i < 400; ++i) {
    all.push_back({(kField + ((i % 5 * 0x100ull) << 32)) | (0x1730'0000u + 0x300 + i), r.w->npcs[0]});
  }
  r.pairs(all);
  r.w->mem.put<std::uint64_t>(r.slots_of(0x72) + 0x30, r.w->npcs[3]);
  // The near list has the first alone.
  const auto alone = std::make_unique<ErBackend::WorldAlone>();
  alone->near_one_n = 1;
  alone->near_ones[0].handle = first;
  alone->near_ones[0].at = r.w->npcs[0];
  alone->pos = std::array<float, 3>{0.0f, 0.0f, 0.0f};
  BodiesSeen seen;
  const auto of = [&](std::uint64_t handle) -> const BodySeen* {
    const auto end = seen.ones.begin() + static_cast<std::ptrdiff_t>(seen.n);
    const auto it = std::find_if(seen.ones.begin(), end, [&](const BodySeen& o) { return o.handle == handle; });
    return it == end ? nullptr : &*it;
  };
  const auto looks = [&](int n) {
    for (int i = 0; i < n; ++i) r.backend->bodies_look(r.gt, *alone, seen);
  };
  // A job that names no row: nobody is gone after.
  looks(40);
  CHECK(of(invader) == nullptr);
  CHECK(of(small) == nullptr);
  const std::array<std::uint32_t, 1> rows{kRow};
  r.backend->seek_bodies(rows);
  looks(1);
  REQUIRE(of(small) != nullptr);  // the small sets are looked through in every look
  looks(40);
  for (const std::uint64_t handle : {invader, typed, small}) {
    REQUIRE(of(handle) != nullptr);
    CHECK(of(handle)->how == BodySeen::kSought);
    CHECK(of(handle)->state == BodySeen::kFound);
    CHECK_FALSE(of(handle)->near_too);
    CHECK(of(handle)->distance >= 0.0f);
  }
  CHECK(of(invader)->kind == kRow);
  CHECK(of(invader)->type == 9);
  CHECK(of(invader)->team == 27);
  CHECK(of(invader)->at == r.w->npcs[1]);
  CHECK(of(typed)->type == 9);
  CHECK(of(small)->kind == kRow);
  CHECK(of(small)->at == r.w->npcs[3]);
  CHECK(std::count_if(seen.ones.begin(), seen.ones.begin() + static_cast<std::ptrdiff_t>(seen.n),
                      [&](const BodySeen& o) { return o.handle == small; }) == 1);
  CHECK(of(first) == nullptr);
  // Whom the player's lock names is asked for too, near or not.
  alone->lock_on = first;
  looks(1);
  REQUIRE(of(first) != nullptr);
  CHECK(of(first)->how == BodySeen::kLocked);
  CHECK(of(first)->near_too);
  CHECK(of(first)->state == BodySeen::kFound);
  alone->lock_on = 0;
  // Once met they are asked for by the handle: one whose type goes is told on, and one who has gone as nobody.
  r.stands(1, 6, true, 5);
  looks(1);
  CHECK(of(invader)->type == 5);
  all.erase(all.begin() + 1);
  r.pairs(all);
  looks(1);
  CHECK(of(invader)->state == BodySeen::kEmpty);
  CHECK(of(invader)->at == 0);
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: whoever invades is told from their coming to their going home, by one handle and once") {
  constexpr std::int32_t kBefore = 5, kInvades = 21, kHome = 9;
  const std::uint64_t near = kField | 0x1730'0040u, invader = (kField + (0x100ull << 32)) | 0x1730'0000u;
  Sets r("confirmed", {}, "confirmed", "invaders = [20, 21]\n");
  for (std::size_t i = 0; i < 3; ++i) r.rename(i, near + i);
  r.rename(3, invader);
  r.stands(3, 27, false, kBefore);
  std::vector<std::array<std::uint64_t, 2>> all{{invader, r.w->npcs[3]}};
  for (std::size_t i = 0; i < 3; ++i) all.push_back({near + i, r.w->npcs[i]});
  // A hundred more bodies in five blocks, all of them that of the first: none carries its pair's handle.
  for (std::uint32_t i = 0; i < 100; ++i) {
    all.push_back({(kField + ((i % 5 * 0x100ull) << 32)) | (0x1730'0000u + 0x300 + i), r.w->npcs[0]});
  }
  r.pairs(all);
  const std::uint64_t whole = r.w->near + 0x10 * r.w->npcs.size(), without = whole - 0x10;
  const auto list = [&](std::uint64_t end) { r.w->mem.put<std::uint64_t>(r.manager + 0x10028, end); };
  const auto times = [&] {
    return std::ranges::count_if(r.out->chars, [&](const auto& c) { return c.handle.raw == invader; });
  };
  // Before: loaded and switched off, and nobody's business wherever they stand.
  list(without);
  r.wait(kNearKeptMs + 100);
  r.looks(30);
  CHECK(r.look().chars.size() == 3);
  CHECK(r.backend->odd_slots() == 0);
  // They come: of an invader's type and switched on, and never on the near list.
  r.stands(3, 16, true, kInvades);
  r.looks(12);
  REQUIRE(r.one(invader) != nullptr);
  for (int i = 0; i < 20; ++i) {
    (void)r.look();
    REQUIRE(times() == 1);
    CHECK(r.one(invader)->followed);
    CHECK(r.one(invader)->kind == kInvades);
    CHECK(r.one(invader)->team == 16);
    CHECK_FALSE(r.one(invader)->dead);
    CHECK(r.out->chars.size() == 4);
  }
  // On the near list all the same: told once, as one of those near; and off it again without a gap.
  list(whole);
  (void)r.look();
  CHECK(times() == 1);
  CHECK_FALSE(r.one(invader)->followed);
  list(without);
  (void)r.look();
  CHECK(times() == 1);
  CHECK(r.one(invader)->followed);
  // They fall: dead, and told still, for the near list hasn't them yet.
  const std::uint64_t vitals = r.w->mem.get<std::uint64_t>(r.w->mem.get<std::uint64_t>(r.w->npcs[3] + 0x30));
  const auto health = r.w->mem.get<std::int32_t>(vitals);
  const auto marks = r.w->mem.get<std::uint8_t>(r.w->npcs[3] + 0x21);
  r.w->mem.put<std::int32_t>(vitals, 0);
  r.w->mem.put<std::uint8_t>(r.w->npcs[3] + 0x21, static_cast<std::uint8_t>(marks | 0x20));
  r.looks(10);
  REQUIRE(times() == 1);
  CHECK(r.one(invader)->dead);
  r.w->mem.put<std::int32_t>(vitals, health);
  r.w->mem.put<std::uint8_t>(r.w->npcs[3] + 0x21, marks);
  // Switched off in the midst of it they are not there, and neither is one whose type is anybody's.
  r.stands(3, 16, false, kInvades);
  (void)r.look();
  CHECK(times() == 0);
  r.stands(3, 16, true, kInvades);
  r.looks(12);
  CHECK(times() == 1);
  r.stands(3, 27, true, kBefore);
  (void)r.look();
  CHECK(times() == 0);
  r.stands(3, 16, true, kInvades);
  r.looks(12);
  CHECK(times() == 1);
  r.wait(kNearKeptMs + 100);
  (void)r.look();
  // Sent home: of another type, and told for the moment until the near list has them, the handle as it was.
  r.stands(3, 27, true, kHome);
  (void)r.look();
  REQUIRE(times() == 1);
  CHECK(r.one(invader)->kind == kHome);
  (void)r.look();
  CHECK(times() == 1);
  list(whole);
  (void)r.look();
  CHECK(times() == 1);
  CHECK_FALSE(r.one(invader)->followed);
  // And once they are at home nobody asks for them any more.
  r.wait(kNearKeptMs + 100);
  r.looks(3);
  list(without);
  (void)r.look();  // (one the near list had a moment ago)
  r.wait(kNearKeptMs + 100);
  r.looks(30);
  CHECK(times() == 0);
  CHECK(r.out->chars.size() == 3);
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: several who invade are told at once, none by a type the table doesn't name, and none by a lead") {
  const std::uint64_t near = kField | 0x1730'0040u;
  const auto who = [](std::size_t i) { return (kField + ((i * 0x100ull) << 32)) | 0x1730'0000u; };
  const auto play = [&](Sets& r, std::int32_t type, bool on) {
    std::vector<std::array<std::uint64_t, 2>> all{{near, r.w->npcs[0]}};
    r.rename(0, near);
    for (std::size_t i = 1; i < 4; ++i) {
      r.rename(i, who(i));
      r.stands(i, 16, on, type);
      all.push_back({who(i), r.w->npcs[i]});
    }
    r.pairs(all);
    r.leave_out(3);
    r.looks(20);
    return r.look().chars.size();
  };
  const char* const two = "invaders = [20, 21]\n";
  Sets told("confirmed", {}, "confirmed", two);
  CHECK(play(told, 20, true) == 4);
  Sets off("confirmed", {}, "confirmed", two);
  CHECK(play(off, 20, false) == 1);
  Sets other("confirmed", {}, "confirmed", two);
  CHECK(play(other, 18, true) == 1);
  Sets none("confirmed", {}, "confirmed");
  CHECK(play(none, 20, true) == 1);
  Sets lead("confirmed", {}, "lead", two);  // whether they are switched on is a lead: nobody is looked for
  CHECK(play(lead, 20, true) == 1);
  Sets unplaced("confirmed", {}, nullptr, two);
  CHECK(play(unplaced, 20, true) == 1);
}

TEST_CASE("bodies: of a crowd that invades four are told, by few copies and no slow snapshot") {
  Sets r("confirmed", {}, "confirmed", "invaders = [20, 21]\n", 7);
  const std::uint64_t near = kField | 0x1730'0040u;
  const auto who = [](std::size_t i) { return (kField + ((i * 0x100ull) << 32)) | 0x1730'0000u; };
  std::vector<std::array<std::uint64_t, 2>> all{{near, r.w->npcs[0]}};
  r.rename(0, near);
  for (std::size_t i = 1; i < 7; ++i) {
    r.rename(i, who(i));
    r.stands(i, 16, false);
    all.push_back({who(i), r.w->npcs[i]});
  }
  for (std::uint32_t i = 0; i < 400; ++i) {
    all.push_back({(kField + ((i % 9 * 0x100ull) << 32)) | (0x1730'0100u + i), r.w->npcs[0]});
  }
  r.pairs(all);
  const auto copies = [&] {
    (void)r.look();
    return r.backend->reader().copies();
  };
  // What a reading takes with no body of the open field to look at, and the most with four hundred.
  r.w->mem.put<std::uint32_t>(r.manager + kPairsLen, 0);
  r.leave_out(6);
  const std::uint32_t before = copies();
  r.pairs(all);
  std::uint32_t most = 0;
  for (int i = 0; i < 60; ++i) most = std::max(most, copies());
  CHECK(r.out->chars.size() == 1);
  CHECK(most > before + 16);
  // Where the last look ended, or the halving as well, the pairs, and the bodies; their number is read either way.
  CHECK(most <= before + 1 + 9 + 1 + 16);
  // In a reading that has taken long already nobody is looked for.
  for (std::size_t i = 1; i < 7; ++i) r.stands(i, 16, true, i % 2 == 0 ? 20 : 21);
  r.w->sys->clock_step_us = 400;
  r.looks(60);
  CHECK(r.out->chars.size() == 1);
  r.w->sys->clock_step_us = 0;
  // One of them on the near list: no more than one.
  r.w->mem.put<std::uint64_t>(r.manager + 0x10028, r.w->near + 0x10 * 2);
  r.looks(60);
  CHECK(r.out->chars.size() == 5);
  // One goes home, and another is told in their place.
  const auto followed = std::ranges::find_if(r.out->chars, [](const auto& c) { return c.followed; });
  REQUIRE(followed != r.out->chars.end());
  const std::uint64_t gone = followed->handle.raw;
  for (std::size_t i = 1; i < 7; ++i) {
    if (who(i) == gone) r.stands(i, 27, true, 9);
  }
  r.wait(kNearKeptMs + 100);
  r.looks(60);
  CHECK(r.out->chars.size() == 5);
  CHECK(r.one(gone) == nullptr);
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: somebody who invades a place with slots of its own is told too, with nobody near and after a move") {
  for (int more = 0; more < 8; ++more) {  // wherever the look's two passes of four stand as the place changes
    CAPTURE(more);
    Sets r("confirmed", {}, "confirmed", "invaders = [20, 21]\n");
    const std::uint64_t first = kPlace | 0x1000'0003u, invader = kPlace | 0x1000'0030u;
    const std::uint64_t other = 0x0B00'0000ull << 32 | 0x1000'0005u, there = 0x0B00'0000ull << 32 | 0x1000'0021u;
    const std::uint64_t slots = r.record(kBlocks, 0, 0x0A00'0000u, 0x40);
    const auto put = [&](std::uint64_t of, std::uint32_t slot, std::uint64_t at) {
      r.w->mem.put<std::uint64_t>(of + slot * 0x10, at);
    };
    r.rename(0, first);
    r.rename(3, invader);
    put(slots, 0x3, r.w->npcs[0]);
    put(slots, 0x30, r.w->npcs[3]);
    r.stands(3, 16, true, 20);
    r.leave_out(3);
    r.looks(8);
    CHECK(r.one(invader) != nullptr);
    r.looks(more);
    // Another place has the set's number by now: the look begins anew there, and tells who invades it.
    const std::uint64_t anew = r.record(kBlocks, 0, 0x0B00'0000u, 0x40);
    r.rename(0, other);
    r.rename(3, there);
    put(anew, 0x5, r.w->npcs[0]);
    put(anew, 0x21, r.w->npcs[3]);
    r.looks(12);
    CHECK(r.one(invader) == nullptr);
    CHECK(r.one(there) != nullptr);
    CHECK(r.world_faults() == 0);
  }
}

TEST_CASE("bodies: with nobody near, somebody who invades the open field is found all the same") {
  Sets r("confirmed", {}, "confirmed", "invaders = [20, 21]\n");
  const std::uint64_t invader = kField | 0x1730'0000u;
  r.rename(3, invader);
  r.stands(3, 16, true, 20);
  r.pairs({{invader, r.w->npcs[3]}});
  r.leave_out(4);
  r.looks(6);
  CHECK(r.out->chars.size() == 1);
  CHECK(r.one(invader) != nullptr);
}

TEST_CASE("bodies: in the open field the search and the followed take few copies, and it waits in a slow snapshot") {
  Sets r;
  const std::uint64_t foe = kField | 0x1730'0018u;
  const auto called = [](std::size_t npc) { return kField | (0x1730'0020u + static_cast<std::uint32_t>(npc)); };
  r.rename(0, foe);
  std::vector<std::array<std::uint64_t, 2>> all{{foe, r.w->npcs[0]}};
  for (std::size_t i = 1; i < 4; ++i) {
    r.rename(i, called(i));
    r.w->mem.put<std::int32_t>(r.w->npcs[i] + 0x1C, 19);
    all.push_back({called(i), r.w->npcs[i]});
  }
  // Four hundred of other blocks, on both sides: nine halvings to find anyone.
  for (std::uint32_t i = 0; i < 400; ++i) {
    const std::uint64_t block = kField + ((std::uint64_t{i % 5} * 0x100) << 32) - (0x200ull << 32);
    if (block != kField) all.push_back({block | (0x1730'0100u + i), r.w->npcs[0]});
  }
  r.pairs(all);
  r.leave_out(3);
  const auto copies = [&] {
    (void)r.look();
    return r.backend->reader().copies();
  };
  const std::uint32_t before = copies();
  r.bar(foe);
  // A reading that has taken long already is not made longer: the search waits.
  r.w->sys->clock_step_us = 400;
  for (int i = 0; i < 10; ++i) (void)copies();
  CHECK(r.out->chars.size() == 1);
  r.w->sys->clock_step_us = 0;
  // The search alone: the number of pairs, the halving at first, the pairs, and the body of each.
  CHECK(copies() <= before + 1 + 9 + 1 + 8);
  (void)copies();
  CHECK(r.out->chars.size() == 4);
  for (int i = 0; i < 10; ++i) (void)copies();
  // Two passes later only the following is left: ten copies each, not eighteen.
  const std::uint32_t after = copies();
  CHECK(r.out->chars.size() == 4);
  CHECK(after - before <= 3 * 10 + 1);
  // One leaves and all behind it move up: found again at its new place, in the same snapshot.
  all.erase(all.begin() + 1);
  r.pairs(all);
  (void)copies();
  CHECK(r.one(called(1)) == nullptr);
  CHECK(r.one(called(2)) != nullptr);
  CHECK(r.one(called(3)) != nullptr);
  CHECK(r.world_faults() == 0);
}

TEST_CASE("bodies: a snapshot follows nobody by a lead, and nobody once too little of its budget is left") {
  const std::uint64_t foe = kField | 0x1730'0040u;
  const auto lost = [&](Sets& r) {
    r.rename(3, foe);
    r.bar(foe);
    r.pairs({{foe, r.w->npcs[3]}});
    r.leave_out(1);
  };
  Sets lead("lead");
  lost(lead);
  CHECK(lead.look().chars.size() == 3);
  // The same reading with a budget that just holds it: the followed are given up, never the reading.
  Sets whole;
  lost(whole);
  CHECK(whole.look().chars.size() == 4);
  const std::uint32_t needs = whole.backend->reader().copies();
  int given_up = 0, told = 0;
  for (std::uint32_t copies = needs + 200; copies + 40 > needs; copies -= 8) {
    BackendOptions o;
    o.budget.copies = copies;
    Sets tight("confirmed", o);
    lost(tight);
    const int before = tight.stood;
    const std::size_t n = tight.look().chars.size();
    if (tight.stood == before) break;  // too little for the reading itself
    (n == 4 ? told : given_up) += 1;
  }
  CHECK(told > 0);
  CHECK(given_up > 0);
}
