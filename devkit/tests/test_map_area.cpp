#include <doctest.h>

#include <cstdint>
#include <vector>

#include "en/dk/map_area.hpp"

using namespace en::dk;

namespace {

using Pixels = std::vector<std::uint8_t>;

Pixels all_of(std::uint32_t side, std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha) {
  Pixels out;
  for (std::uint32_t i = 0; i < side * side; ++i) out.insert(out.end(), {red, green, blue, alpha});
  return out;
}

// How many pixels of a tile are map, and that the others are nothing and the map's opaque and in its colour.
std::size_t kept(TileName tile, std::uint32_t side = 256) {
  Pixels pixels = all_of(side, 90, 80, 70, 240);
  const auto map = keep_map(tile, side, side, pixels);
  REQUIRE(map);
  std::size_t seen = 0;
  for (std::size_t i = 0; i < pixels.size(); i += 4) {
    const std::vector<std::uint8_t> one(pixels.begin() + static_cast<std::ptrdiff_t>(i),
                                        pixels.begin() + static_cast<std::ptrdiff_t>(i) + 4);
    const bool there = one == std::vector<std::uint8_t>{90, 80, 70, 255};
    REQUIRE((there || one == std::vector<std::uint8_t>(4, 0)));
    seen += there ? 1 : 0;
  }
  CHECK(seen == *map);
  return seen;
}

}  // namespace

TEST_CASE("map area: the straight sheets end at their edges, at every level") {
  // The base map at level 0: its frame is 41 rows high, counted from below; it ends 9,641 across and 9,114 down.
  CHECK(kept({0, 0, 0, 40, 1}) == 256 * 256);
  CHECK(kept({0, 0, 36, 40, 1}) == 256 * 256);
  CHECK(kept({0, 0, 37, 40, 1}) == (9641 - 37 * 256) * 256);
  CHECK(kept({0, 0, 38, 40, 1}) == 0);
  CHECK(kept({0, 0, 0, 5, 1}) == (9114 - 35 * 256) * 256);
  CHECK(kept({0, 0, 37, 5, 1}) == (9641 - 37 * 256) * (9114 - 35 * 256));
  CHECK(kept({0, 0, 0, 4, 1}) == 0);
  CHECK(kept({0, 0, 0, 0, 1}) == 0);  // the strip in the corner
  // Level 1: 7,217 pixels across and 6,822 down. Level 2: 1,916 and 1,811.
  CHECK(kept({0, 1, 28, 30, 1}) == (7217 - 28 * 256) * 256);
  CHECK(kept({0, 1, 0, 4, 1}) == (6822 - 26 * 256) * 256);
  CHECK(kept({0, 1, 0, 0, 1}) == 0);
  CHECK(kept({0, 2, 7, 8, 1}) == (1916 - 7 * 256) * 256);
  CHECK(kept({0, 2, 0, 1, 1}) == (1811 - 7 * 256) * 256);
  // The expansion's has ground on all four sides: 3,037 to 7,909 across and 1,870 to 7,799 down.
  CHECK(kept({10, 0, 11, 33, 1}) == (12 * 256 - 3037) * (8 * 256 - 1870));
  CHECK(kept({10, 0, 30, 10, 1}) == (7909 - 30 * 256) * (7799 - 30 * 256));
  CHECK(kept({10, 0, 20, 20, 1}) == 256 * 256);
  CHECK(kept({10, 0, 10, 20, 1}) == 0);
  CHECK(kept({10, 0, 20, 34, 1}) == 0);
  // A tile of another size covers the same ground.
  CHECK(kept({0, 0, 37, 40, 1}, 64) == (169 + 2) / 4 * 64);
  CHECK(kept({0, 0, 36, 40, 1}, 1) == 1);
  CHECK(map_area(0)->right == 9641);
  CHECK(!map_area(1));
  CHECK(!map_area(11));
}

TEST_CASE("map area: the shade round the maps underground goes, and a dark drawing stays") {
  constexpr std::uint32_t side = 128;
  Pixels pixels = all_of(side, 30, 28, 24, 255);
  const auto set = [&](std::uint32_t x, std::uint32_t y, std::initializer_list<std::uint8_t> to) {
    std::copy(to.begin(), to.end(), pixels.begin() + (y * side + x) * 4);
  };
  const auto at = [&](std::uint32_t x, std::uint32_t y) {
    const auto from = pixels.begin() + (y * side + x) * 4;
    return std::vector<std::uint8_t>(from, from + 4);
  };
  for (std::uint32_t y = 0; y < side; ++y) {
    for (std::uint32_t x = 0; x < 40; ++x) set(x, y, {0, 0, 0, 184});  // the shade
    set(40, y, {16, 15, 12, 200});                                    // its edge with the drawing
  }
  set(39, 5, {8, 8, 8, 229});
  set(60, 60, {0, 0, 0, 255});                                                            // drawn black
  set(70, 70, {27, 25, 24, 188});                                                         // drawn, and thin
  for (std::uint32_t x = 80; x < 84; ++x) set(x, 80, {0, 0, 0, 190});                     // a flaw of four pixels
  for (std::uint32_t x = 90; x < 95; ++x) set(x, 90, {0, 0, 0, 190});                     // five: a hole
  set(20, 0, {9, 0, 0, 184});                                                             // not black enough
  const auto map = keep_map({1, 1, 5, 5, 63}, side, side, pixels);
  REQUIRE(map);
  CHECK(*map == (side - 40) * side - 5 + 1);
  const std::vector<std::uint8_t> nothing(4, 0);
  CHECK(at(0, 0) == nothing);
  CHECK(at(39, 5) == nothing);
  CHECK(at(39, 127) == nothing);
  CHECK(at(40, 7) == std::vector<std::uint8_t>{16, 15, 12, 255});
  CHECK(at(60, 60) == std::vector<std::uint8_t>{0, 0, 0, 255});
  CHECK(at(70, 70) == std::vector<std::uint8_t>{27, 25, 24, 255});
  CHECK(at(83, 80) == std::vector<std::uint8_t>{0, 0, 0, 255});
  CHECK(at(94, 90) == nothing);
  CHECK(at(20, 0) == std::vector<std::uint8_t>{9, 0, 0, 255});

  Pixels whole = all_of(side, 0, 0, 0, 184);
  CHECK(*keep_map({1, 0, 5, 5, 63}, side, side, whole) == 0);
  CHECK(whole == Pixels(whole.size(), 0));
}

TEST_CASE("map area: what it doesn't know it leaves alone") {
  const Pixels before = all_of(4, 1, 2, 3, 4);
  Pixels pixels = before;
  for (const TileName& tile : {TileName{11, 0, 0, 0, 0}, TileName{2, 0, 0, 0, 0}, TileName{0, 3, 0, 0, 0},
                               TileName{1, 3, 0, 0, 0}, TileName{0, 0, 0, 41, 0}, TileName{0, 1, 0, 31, 0},
                               TileName{10, 2, 0, 9, 0}}) {
    CHECK(keep_map(tile, 4, 4, pixels).error().kind == FaultKind::Unsupported);
  }
  CHECK(keep_map({0, 0, 0, 40, 0}, 4, 5, pixels).error().kind == FaultKind::Malformed);
  CHECK(keep_map({0, 0, 0, 40, 0}, 4, 4, std::span(pixels).first(63)).error().kind == FaultKind::Malformed);
  CHECK(pixels == before);
  CHECK(*keep_map({0, 0, 0, 40, 0}, 0, 0, {}) == 0);
  CHECK(*keep_map({1, 0, 0, 40, 0}, 0, 0, {}) == 0);
}
