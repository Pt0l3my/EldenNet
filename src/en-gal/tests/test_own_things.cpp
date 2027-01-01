// What the player carries (O285's note of 2027-01-01; ErBackend::read_own, own_things.cpp), on an invented list: the whole
// of it in its order, each with its own number, how many and whether it is worn; a list that isn't what its head says; one
// that the game changes meanwhile; and that a reading keeps its bounds.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "fake_world.hpp"
#include "rig_gal.hpp"

using namespace en;
using namespace en::gal;
using namespace en::gal::test;
using proto::Group;
using proto::GroupState;
using proto::ItemKind;
using proto::OwnMiss;
using proto::OwnThing;
using proto::WaresAsk;
using proto::WaresTold;
using Got = WaresTold::Got;
using What = WaresTold::What;

namespace {

constexpr std::uint32_t kPlaces = 2'688;

struct Entry {
  std::uint32_t place = 0, one = 0, thing = 0, many = 1;
};

// The bits that say the kind, and the number under them.
constexpr std::uint32_t word(std::uint32_t kind, std::uint32_t number) { return kind << 28 | number; }

struct Bag {
  explicit Bag(bool gear = true) : r(options(gear)) {
    r.start();
    r.w.world();
    r.run(1.0, 60);
  }
  static WorldOptions options(bool gear) {
    WorldOptions o;
    o.wares = true;
    o.own = true;
    o.gear = gear;
    return o;
  }
  // A list of its own place in memory, its head written; `used`: as many as are there, unless told.
  std::uint64_t fill(const std::vector<Entry>& all, std::uint32_t places = kPlaces, std::optional<std::uint32_t> used = {}) {
    list = r.w.mem.alloc(std::size_t{places} * 24);
    for (const Entry& e : all) put(e);
    head(list, places, used.value_or(static_cast<std::uint32_t>(all.size())));
    return list;
  }
  void put(const Entry& e) {
    const std::uint64_t at = list + std::uint64_t{e.place} * 24;
    r.w.mem.put<std::uint32_t>(at, e.one);
    r.w.mem.put<std::uint32_t>(at + 4, e.thing);
    r.w.mem.put<std::uint32_t>(at + 8, e.many);
  }
  void head(std::uint64_t at, std::uint32_t places, std::uint32_t used) {
    r.w.mem.put<std::uint64_t>(r.w.sheet + FakeWorld::kOwnList, at);
    r.w.mem.put<std::uint32_t>(r.w.sheet + FakeWorld::kOwnLen, places);
    r.w.mem.put<std::uint32_t>(r.w.sheet + FakeWorld::kOwnUsed, used);
  }
  void ask(std::uint32_t ref = 7) {
    WaresAsk a;
    a.ref = ref;
    a.kind = WaresAsk::Kind::Own;
    r.io.wares_count = 0;
    r.io.wares_ask = a;
    end = {};
    got.clear();
  }
  // Runs, and takes what was told by then. Whether the end was among it.
  bool run(double seconds = 2.0) {
    AllocWatch::news = 0;
    AllocWatch::deletes = 0;
    r.run(seconds, 60, true);
    CHECK(AllocWatch::news.load() == 0);  // the game's thread neither takes memory nor gives it back (R6)
    CHECK(AllocWatch::deletes.load() == 0);
    got.clear();
    for (std::size_t i = 0; i < r.io.wares_count; ++i) {
      const WaresTold& t = r.io.wares[i];
      if (t.what == What::End) {
        end = t;
        CHECK(i + 1 == r.io.wares_count);
        continue;
      }
      REQUIRE(t.what == What::Own);
      CHECK(t.row == got.size());
      CHECK(t.text.empty());
      for (std::size_t k = 0; k < proto::own_count(t); ++k) {
        const auto one = proto::own_thing(t, k);
        REQUIRE(one.has_value());
        got.push_back(*one);
      }
    }
    return end.has_value();
  }
  // Asked for and run to the end: why nothing was told, if so.
  OwnMiss miss() {
    ask();
    REQUIRE(run());
    CHECK(end->ref == 7);
    CHECK(end->row == got.size());
    CHECK((end->got == Got::Read) == (end->number == 0));
    if (end->got != Got::Read) CHECK(got.empty());
    return static_cast<OwnMiss>(end->number);
  }
  bool all_ok() {
    for (const Group g : {Group::Text, Group::Params, Group::Flags, Group::Player, Group::World}) {
      if (r.task.status().groups[static_cast<std::size_t>(g)].load() != GroupState::Ok) return false;
      if (r.task.backend().book().breaker_total(g) != 0) return false;
    }
    return true;
  }
  Running r;
  std::uint64_t list = 0;
  std::vector<OwnThing> got;
  std::optional<WaresTold> end;
};

}  // namespace

TEST_CASE("what the player carries: each in the list's order, with its own number, how many, and worn or not") {
  Bag b;
  b.fill({{0, 0x8080'0001, word(0, 1000000)},      // in the right hand
          {1, 0x8080'0002, word(0, 1001000)},      // in the left, and another alike that isn't
          {2, 0x9080'0003, word(1, 1002000)},      // worn
          {3, 0x8080'0004, word(0, 110000)},       // what a bare hand is, no thing of theirs
          {4, 0x9080'0005, word(1, 10000)},        // and a bare head
          {7, 0xB000'0006, word(4, 310), 12},      // gaps before it
          {500, 0xA000'0007, word(2, 5000)},
          {501, 0xC080'0008, word(8, 90)},
          {502, 0xC080'0009, word(5, 90)},         // a kind that nobody knows
          {503, 0xB000'000A, word(4, 311), 0},     // none of it
          {2000, 0x8080'000B, word(0, 1001000)},
          {2001, 0x8080'000C, word(2, 1003000)},   // another kind with a worn piece's number
          {2687, 0x8080'000D, word(0, 1000007)}});  // the right hand's made stronger, and the last place
  CHECK(b.miss() == OwnMiss::None);
  const std::vector<OwnThing> want = {
      {{ItemKind::Weapon, 1000000}, 0x8080'0001, 1, true},
      {{ItemKind::Weapon, 1001000}, 0x8080'0002, 1, {}},  // which of the two is in the hand isn't known
      {{ItemKind::Armour, 1002000}, 0x9080'0003, 1, true},
      {{ItemKind::Goods, 310}, 0xB000'0006, 12, false},
      {{ItemKind::Talisman, 5000}, 0xA000'0007, 1, false},
      {{ItemKind::Ash, 90}, 0xC080'0008, 1, false},
      {{ItemKind::Weapon, 1001000}, 0x8080'000B, 1, {}},
      {{ItemKind::Talisman, 1003000}, 0x8080'000C, 1, false},
      {{ItemKind::Weapon, 1000007}, 0x8080'000D, 1, false},
  };
  CHECK(b.got == want);
  // Nobody has anything: read, and nothing there.
  b.fill({});
  CHECK(b.miss() == OwnMiss::None);
  CHECK(b.got.empty());
  CHECK(b.all_ok());
}

TEST_CASE("the fullest list is told whole within three seconds, and no reading of the world is lost by it") {
  Bag b;
  std::vector<Entry> all;
  for (std::uint32_t i = 0; i < kPlaces; ++i) all.push_back({i, 0xB000'0000 + i, word(4, 300 + i), 1 + i % 99});
  b.fill(all);
  const std::uint64_t dropped = b.r.io.dropped;
  const std::uint64_t published = b.r.io.published;
  b.ask();
  // As ever no more than four answers at a reading of the world: with 58 things each, twelve readings.
  bool done = false;
  double took = 0;
  while (!done && took < 6.0) {
    done = b.run(0.1);
    took += 0.1;
  }
  REQUIRE(done);
  MESSAGE("seconds for a full list: ", took);
  CHECK(took < 3.0);
  REQUIRE(b.got.size() == kPlaces);
  for (std::uint32_t i = 0; i < kPlaces; ++i) {
    if (b.got[i] != OwnThing{{ItemKind::Goods, 300 + i}, 0xB000'0000 + i, 1 + i % 99, false}) {
      FAIL_CHECK("the thing at ", i, " is another");
      break;
    }
  }
  CHECK(b.r.io.dropped == dropped);
  CHECK(b.r.io.published > published);
  CHECK(b.all_ok());
}

TEST_CASE("a list that isn't what its head says is told as none, with the reason") {
  Bag b;
  const std::vector<Entry> two = {{0, 1, word(4, 300)}, {9, 2, word(4, 310)}};
  SUBCASE("more counted than there are") {
    b.fill(two, kPlaces, 3);
    CHECK(b.miss() == OwnMiss::Uncounted);
  }
  SUBCASE("fewer") {
    b.fill(two, kPlaces, 1);
    CHECK(b.miss() == OwnMiss::Uncounted);
  }
  SUBCASE("more in use than places") {
    b.fill(two, 20, 21);
    CHECK(b.miss() == OwnMiss::Odd);
  }
  SUBCASE("no places") {
    b.fill(two);
    b.head(b.list, 0, 0);
    CHECK(b.miss() == OwnMiss::Odd);
  }
  SUBCASE("more places than the game could have") {
    b.fill(two);
    b.head(b.list, WaresLayout::kOwnMost + 1, 2);
    CHECK(b.miss() == OwnMiss::Odd);
  }
  SUBCASE("an address that is none") {
    b.fill(two);
    for (const std::uint64_t at : {std::uint64_t{0}, std::uint64_t{0x100}, b.list + 4, kAddressEnd - 8, ~std::uint64_t{7}}) {
      b.head(at, kPlaces, 2);
      CHECK(b.miss() == OwnMiss::Odd);
    }
  }
  SUBCASE("an address with nothing behind it") {
    b.fill(two);
    b.head(0x10'0000, kPlaces, 2);
    CHECK(b.miss() == OwnMiss::Unread);
  }
  CHECK(b.all_ok());  // and it costs the list alone
  b.fill(two);
  CHECK(b.miss() == OwnMiss::None);  // the next ask looks anew
  CHECK(b.got.size() == 2);
}

TEST_CASE("a list that the game changes while it is read is read again") {
  Bag b;
  std::vector<Entry> all;
  for (std::uint32_t i = 0; i < 400; ++i) all.push_back({i, i + 1, word(4, 300 + i)});
  b.fill(all);
  // Entry by entry and head by head, at every moment of a reading: what is told is one of the lists that there were.
  for (std::uint32_t round = 0; round < 12; ++round) {
    b.ask();
    for (std::uint32_t i = 0; i < round; ++i) b.r.w.sys->tick(16'667);
    b.put({400 + round, 401 + round, word(4, 700 + round)});
    b.r.w.sys->tick(16'667);
    b.r.w.mem.put<std::uint32_t>(b.r.w.sheet + FakeWorld::kOwnUsed, 401 + round);
    REQUIRE(b.run());
    REQUIRE(b.end->got == Got::Read);
    CHECK((b.got.size() == 400 + round || b.got.size() == 401 + round));
    for (std::size_t i = 0; i < b.got.size(); ++i) {
      if (b.got[i].one != i + 1) FAIL_CHECK("another stands at ", i);
    }
  }
  CHECK(b.all_ok());
}

TEST_CASE("where nothing says what is worn, it isn't known of what can be") {
  Bag b(false);
  b.fill({{0, 1, word(0, 1000000)}, {1, 2, word(1, 1002000)}, {2, 3, word(2, 5000)}, {3, 4, word(4, 310)}, {4, 5, word(8, 90)}});
  CHECK(b.miss() == OwnMiss::None);
  REQUIRE(b.got.size() == 5);
  for (std::size_t i = 0; i < 3; ++i) CHECK_FALSE(b.got[i].worn.has_value());
  CHECK(b.got[3].worn == false);
  CHECK(b.got[4].worn == false);
}

TEST_CASE("without a place in the layout nothing is read, and a shop's goods are as ever") {
  WorldOptions o;
  o.wares = true;
  Running r(o);
  r.start();
  r.w.world();
  r.run(1.0, 60);
  WaresAsk a;
  a.kind = WaresAsk::Kind::Own;
  r.io.wares_ask = a;
  r.run(1.0, 60);
  REQUIRE(r.io.wares_count == 1);
  CHECK(r.io.wares[0].what == What::End);
  CHECK(r.io.wares[0].got == Got::Unread);
  CHECK(r.io.wares[0].number == static_cast<std::uint32_t>(OwnMiss::NoLayout));
  CHECK(proto::to_string(OwnMiss::NoLayout) == "no_layout");
}

TEST_CASE("an answer's bytes: as many as there is room for, and each as it was put") {
  WaresTold t;
  std::uint32_t n = 0;
  const auto made = [](std::uint32_t i) {
    return OwnThing{{static_cast<ItemKind>(i % proto::kItemKinds), 0x0FFF'FFFF - i}, 0xFFFF'FFFF - i, proto::kOwnMany - i,
                    i % 3 == 0 ? std::nullopt : std::optional(i % 3 == 1)};
  };
  while (proto::put_own(t, made(n))) ++n;
  CHECK(n == proto::kOwnTold);
  CHECK(n == 58);
  REQUIRE(proto::own_count(t) == n);
  for (std::uint32_t i = 0; i < n; ++i) CHECK(proto::own_thing(t, i) == made(i));
  // A kind that there is none of is nothing.
  const std::uint32_t none = 5u << 28;
  std::memcpy(t.raw.data(), &none, sizeof none);
  CHECK_FALSE(proto::own_thing(t, 0).has_value());
  t.bytes = 0xFFFF'FFFF;
  CHECK(proto::own_count(t) == n);
  t.bytes = 0;
  CHECK(proto::put_own(t, {{ItemKind::Goods, 3}, 1, 0xFFFF'FFFF, false}));
  CHECK(proto::own_thing(t, 0)->many == proto::kOwnMany);
  CHECK(proto::own_thing(t, 0)->worn == false);
}
