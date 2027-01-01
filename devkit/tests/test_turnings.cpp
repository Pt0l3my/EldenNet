#include <doctest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/paths.hpp"
#include "en/dk/turnings.hpp"
#include "invented_game.hpp"
#include "invented_movements.hpp"

// Bodies and their movements made up here.
using namespace en::dk;
using invented::Bytes;
using invented::Moment;
using invented::WaySpec;
using Says = MovementWay::Says;

namespace {

struct Named {
  std::string name;
  Bytes bytes;
  bool packed = false;
};
Bytes binder(std::vector<Named> files) {
  invented::BinderSpec b;
  b.form = 0x76;
  std::int32_t id = 0;
  for (Named& f : files) b.files.push_back({id++, "x\\one\\hkx\\" + f.name, std::move(f.bytes), f.packed});
  return invented::binder(b);
}
// Turns so many degrees in four even steps and ends so many metres ahead.
Bytes turn(float degrees, float metres = 0, float seconds = 1.0f) {
  WaySpec w{.moments = {}, .seconds = seconds, .pictures = static_cast<std::uint32_t>(std::lround(seconds * 30)) + 1};
  for (int i = 0; i <= 4; ++i) {
    const float part = static_cast<float>(i) / 4;
    w.moments.push_back({0, 0, metres * part, degrees / 180 * part});
  }
  return invented::way_file(w);
}
Turnings find(invented::Game& game, std::uint16_t body, const std::vector<std::uint32_t>& wanted) {
  const auto got = find_turnings(game.open(), body, wanted);
  REQUIRE(got);
  return *got;
}
using Row = std::vector<std::int64_t>;
std::vector<Row> rows(const Turnings& t) {
  std::vector<Row> out;
  for (const Turning& f : t.found) {
    out.push_back({f.number, f.named, static_cast<int>(f.way.says), std::llround(f.way.turned), std::llround(f.way.moved * 100),
                   f.way.lasts});
  }
  return out;
}

}  // namespace

TEST_CASE("turnings: how far a movement turns the body, where it ends and how long it lasts") {
  const MovementWay way = read_movement_way(invented::way_file(
      WaySpec{.moments = {{1, 2, 3, 0.25f}, {1, 2, 4, 0.5f}, {3, 4, 4, 0.75f}}, .seconds = 1.5f, .pictures = 46}));
  CHECK(way.says == Says::Read);
  CHECK(way.turned == doctest::Approx(90));
  CHECK(way.moved == doctest::Approx(3));  // two along, two up, one ahead
  CHECK(way.lasts == 1'500);
  CHECK(way.agrees);

  CHECK(read_movement_way(turn(-135)).turned == doctest::Approx(-135));
  CHECK(read_movement_way(turn(540)).turned == doctest::Approx(540));
  const MovementWay one = read_movement_way(invented::way_file(WaySpec{.moments = {{5, 5, 5, 0.5f}}}));
  CHECK(one.says == Says::Read);
  CHECK(one.turned == 0);
  CHECK(one.moved == 0);
}

TEST_CASE("turnings: a turn that goes past the back is told by its way, not by its ends") {
  const auto over = [](std::vector<Moment> m) { return read_movement_way(invented::way_file(WaySpec{.moments = std::move(m)})).turned; };
  CHECK(over({{0, 0, 0, 0.8f}, {0, 0, 0, 0.95f}, {0, 0, 0, -0.9f}, {0, 0, 0, -0.7f}}) == doctest::Approx(90));
  CHECK(over({{0, 0, 0, -0.8f}, {0, 0, 0, 0.9f}, {0, 0, 0, 0.7f}}) == doctest::Approx(-90));
}

TEST_CASE("turnings: a movement without a way of the whole body stands still") {
  WaySpec w{.moments = {{0, 0, 0, 0}, {0, 0, 0, 0.5f}}};
  const Bytes data = invented::way_data(w), items = invented::way_items(w);
  const auto says = [&](const auto& spoil) {
    Bytes d = data;
    spoil(d);
    return read_movement_way(invented::way_file(d, items)).says;
  };
  CHECK(says([](Bytes&) {}) == Says::Read);
  CHECK(says([](Bytes& d) { invented::set(d, invented::kItem, 0, 8); }) == Says::Still);  // a list with nothing in it
  CHECK(says([](Bytes& d) { invented::set_float(d, invented::kWay + 32, 0); }) == Says::Still);
  CHECK(says([](Bytes& d) { invented::set_float(d, invented::kWay + 32, 1e4f); }) == Says::Still);
  CHECK(says([](Bytes& d) { invented::set_float(d, invented::kWay + 4, 0.5f); }) == Says::Still);
  CHECK(says([](Bytes& d) { invented::set_float(d, invented::kWay + 4, 0); }) == Says::Still);
  CHECK(says([](Bytes& d) { invented::set_float(d, invented::kWay, 1.0f); }) == Says::Still);  // two axes at once
  CHECK(says([](Bytes& d) {  // ahead is upright too
    invented::set_float(d, invented::kWay + 16 + 8, 0), invented::set_float(d, invented::kWay + 16 + 4, 1.0f);
  }) == Says::Still);
  CHECK(says([](Bytes& d) {  // the other way round, and with a fourth number
    invented::set_float(d, invented::kWay + 16 + 8, -1.0f), invented::set_float(d, invented::kWay + 12, 7.0f);
  }) == Says::Read);
  CHECK(read_movement_way(invented::way_file(Bytes(400), items)).says == Says::Still);
  CHECK(read_movement_way(invented::way_file({}, items)).says == Says::Still);
}

TEST_CASE("turnings: a way that doesn't hold together isn't told") {
  WaySpec w{.moments = {{0, 0, 0, 0}, {0, 0, 0, 0.5f}}};
  const Bytes data = invented::way_data(w), items = invented::way_items(w);
  const auto unclear = [&](const auto& spoil) {
    Bytes d = data, i = items;
    spoil(d, i);
    const MovementWay way = read_movement_way(invented::way_file(d, i));
    CHECK(way.turned == 0);
    CHECK(way.lasts == 0);
    return way.says == Says::Unclear;
  };
  CHECK(unclear([](Bytes& d, Bytes&) { invented::set(d, invented::kItem, 3, 8); }));  // there are three items, from 0
  CHECK(unclear([](Bytes& d, Bytes&) { invented::set(d, invented::kItem, 0xffff'ffff, 8); }));
  CHECK(unclear([](Bytes&, Bytes& i) { invented::set(i, 32, 0xffff'ffff, 4); }));
  CHECK(unclear([](Bytes&, Bytes& i) { invented::set(i, 28, 0xffff'fff0, 4); }));
  for (const float no : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1e6f}) {
    CAPTURE(no);
    CHECK(unclear([no](Bytes& d, Bytes&) { invented::set_float(d, invented::kMoments + 16, no); }));
    CHECK(unclear([no](Bytes& d, Bytes&) { invented::set_float(d, invented::kMoments + 16 + 12, no); }));
  }
  // Two ways: the same one twice is one answer, and two that differ are none.
  const auto twice = [&](std::uint32_t item) {
    Bytes d = data, i = items;
    while (d.size() % 16 != 0) d.push_back(std::byte{0});
    const auto way = d.begin() + static_cast<std::ptrdiff_t>(invented::kWay);
    const Bytes second(way, way + 56);
    const std::size_t at = d.size();
    d.insert(d.end(), second.begin(), second.end());
    invented::set(d, at + 40, item, 8);
    i.resize(48), invented::set(i, 40, invented::kMoments, 4), invented::set(i, 44, 1, 4);  // of the first moment alone
    return read_movement_way(invented::way_file(d, i)).says;
  };
  CHECK(twice(2) == Says::Read);
  CHECK(twice(3) == Says::Unclear);
}

TEST_CASE("turnings: a file that isn't laid out as is known") {
  const WaySpec w{.moments = {{0, 0, 0, 0}, {0, 0, 0, 0.5f}}};
  const Bytes data = invented::way_data(w), items = invented::way_items(w), good = invented::way_file(w);
  using invented::box, invented::joined;
  const auto other = [](const Bytes& b) { return read_movement_way(b).says == Says::Other; };
  CHECK(other({}));
  CHECK(other(Bytes(100)));
  CHECK(other(box("TAG1", Bytes(good.begin() + 8, good.end()))));
  CHECK(other(box("TAG0", box("DATA", data))));
  CHECK(other(box("TAG0", box("INDX", box("ITEM", items)))));
  CHECK(other(box("TAG0", joined({box("DATA", data), box("DATA", data), box("INDX", box("ITEM", items))}))));
  CHECK(other(box("TAG0", joined({box("DATA", data), box("INDX", joined({box("ITEM", items), Bytes(8)}))}))));  // no size
  CHECK_FALSE(other(box("TAG0", joined({box("DATA", data), box("INDX", box("ITEM", items))}))));
  CHECK_FALSE(other(joined({good, Bytes(5)})));  // more behind it
  for (std::size_t n = 0; n < good.size(); ++n) {
    CHECK(other(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(n))));
  }
}

TEST_CASE("turnings: which of a body's movements turn it on the spot") {
  invented::Game game;
  game.put(character_movements_path(77, 0),
           binder({{"a000_000100.hkx", turn(90)},
                   {"a000_000101.hkx", turn(-180, 0.5f, 2.0f)},
                   {"a000_000102.hkx", turn(90, 3)},    // walks round a corner
                   {"a000_000103.hkx", turn(10)},
                   {"a000_000104.hkx", turn(45, 0.99f)},
                   {"a000_000105.hkx", turn(-20.1f)},
                   {"a000_000106.hkx", Bytes(300)},
                   {"a000_000107.hkx", turn(-90, 1.01f)},
                   {"a000_000108.hkx", turn(135)},
                   {"skeleton.hkx", turn(90)}}));
  game.put(character_movements_path(77, 1), binder({{"a000_000100.hkx", turn(45)},     // a second file of one that was read
                                                    {"a000_000106.hkx", turn(-60)},   // and of one that wasn't
                                                    {"a012_000100.hkx", turn(170)}}));
  game.put(character_movements_path(77, 2), Bytes(64));
  Bytes later = binder({});
  invented::set(later, 0x10, 0x48, 4);  // a header of another size: a fault of another kind, and the second
  game.put(character_movements_path(77, 3), later);
  const Turnings got = find(game, 77, {103, 999, 100});
  CHECK(rows(got) == std::vector<Row>{{103, 1, 2, 10, 0, 1'000},
                                      {999, 1, 0, 0, 0, 0},
                                      {100, 1, 2, 90, 0, 1'000},
                                      {101, 0, 2, -180, 50, 2'000},
                                      {104, 0, 2, 45, 99, 1'000},
                                      {105, 0, 2, -20, 0, 1'000},
                                      {106, 0, 2, -60, 0, 1'000},
                                      {108, 0, 2, 135, 0, 1'000},
                                      {12'000'100, 0, 2, 170, 0, 1'000}});
  CHECK(got.binders == 4);
  CHECK(got.unread == 2);
  REQUIRE(got.why);
  CHECK(got.why->kind == FaultKind::Malformed);
  CHECK(got.files == 10);
  CHECK(got.again == 2);
  CHECK(got.read == 10);
  CHECK(got.agree == 10);
  CHECK(got.other + got.still + got.unclear == 0);
  CHECK(got.turned == 9);
  CHECK(got.steps[0] == std::array<std::uint32_t, 4>{1, 1, 1, 1});
  CHECK(got.steps[1] == std::array<std::uint32_t, 4>{2, 0, 0, 1});
}

TEST_CASE("turnings: what a body's files don't say is counted") {
  WaySpec empty{.moments = {{0, 0, 0, 0}}};
  empty.item = 0;
  WaySpec odd{.moments = {{0, 0, 0, 0}}};
  odd.item = 9;
  WaySpec apart{.moments = {{0, 0, 0, 0}, {0, 0, 0, 0.5f}}, .seconds = 3.0f};  // three seconds, and one by its curves
  WaySpec bare = apart;
  bare.pictures = 0;
  invented::Game game;
  game.put(character_movements_path(5, 0), binder({{"a000_000001.hkx", Bytes(300)},
                                                   {"a000_000002.hkx", invented::way_file(empty)},
                                                   {"a000_000003.hkx", invented::way_file(odd)},
                                                   {"a000_000004.hkx", invented::way_file(apart)},
                                                   {"a000_000005.hkx", invented::way_file(bare)},
                                                   {"a000_000006.hkx", turn(90), true}}));  // packed for itself
  const Turnings got = find(game, 5, {1, 2, 3});
  CHECK(rows(got) == std::vector<Row>{{1, 1, 4, 0, 0, 0},
                                      {2, 1, 1, 0, 0, 0},
                                      {3, 1, 3, 0, 0, 0},
                                      {4, 0, 2, 90, 0, 3'000},
                                      {5, 0, 2, 90, 0, 3'000}});
  CHECK(got.files == 6);
  CHECK(got.other == 2);
  CHECK(got.still == 1);
  CHECK(got.unclear == 1);
  CHECK(got.read == 2);
  CHECK(got.agree == 0);

  const auto none = find_turnings(game.open(), 6, {});
  REQUIRE_FALSE(none);
  CHECK(none.error().kind == FaultKind::NotFound);
}
