// The place the player stands at (place_rows.hpp), on invented rows.
#include <doctest.h>

#include <algorithm>
#include <limits>
#include <vector>

#include "en/gal/place_rows.hpp"

using namespace en::gal;

namespace {

struct Flags final : PlaceFlags {
  std::vector<std::uint32_t> lit, asked;
  std::vector<std::uint32_t> unread;
  std::optional<bool> set(std::uint32_t flag) override {
    asked.push_back(flag);
    if (std::find(unread.begin(), unread.end(), flag) != unread.end()) return std::nullopt;
    return std::find(lit.begin(), lit.end(), flag) != lit.end();
  }
};

constexpr std::uint32_t kOpen = 0x3C2A2400, kCave = 0x1F050000;  // a square of the open country; a map of its own

PlaceRow row(std::uint32_t map, float x, float z, std::int32_t name, std::uint32_t flag, float y = 0) {
  return {static_cast<std::uint8_t>(map >> 24), static_cast<std::uint8_t>(map >> 16), static_cast<std::uint8_t>(map >> 8),
          {x, y, z}, name, flag};
}

}  // namespace

TEST_CASE("place rows: how far a row lies, on its own map and across a border") {
  CHECK(place_distance(row(kOpen, 3, 4, 1, 1), kOpen, {0, 0, 0}) == std::optional(5.0F));
  // The number's last byte is not looked at.
  CHECK(place_distance(row(kOpen, 3, 4, 1, 1), kOpen | 2, {0, 0, 0}) == std::optional(5.0F));
  // One square east, and one north: 256 metres on, measured from its own middle.
  CHECK(place_distance(row(0x3C2B2400, -120, 0, 1, 1), kOpen, {120, 0, 0}) == std::optional(16.0F));
  CHECK(place_distance(row(0x3C2A2500, 0, -120, 1, 1), kOpen, {0, 0, 120}) == std::optional(16.0F));
  CHECK(place_distance(row(0x3C292400, 120, 0, 1, 1), kOpen, {-120, 0, 0}) == std::optional(16.0F));
  // Three squares off, another area, and another map of the closed kind: not on one map.
  CHECK_FALSE(place_distance(row(0x3C2D2400, 0, 0, 1, 1), kOpen, {0, 0, 0}));
  CHECK_FALSE(place_distance(row(0x3D2A2400, 0, 0, 1, 1), kOpen, {0, 0, 0}));
  CHECK_FALSE(place_distance(row(0x1F060000, 0, 0, 1, 1), kCave, {0, 0, 0}));
  CHECK(place_distance(row(kCave, 0, 0, 1, 1, 7), kCave, {0, 0, 0}) == std::optional(7.0F));
  CHECK_FALSE(place_distance(row(kOpen, std::numeric_limits<float>::quiet_NaN(), 0, 1, 1), kOpen, {0, 0, 0}));
}

TEST_CASE("place rows: the nearest found point, else the nearest lit grace, else none") {
  Flags flags;
  const std::vector<PlaceRow> points{row(kOpen, 50, 0, 501, 71), row(kOpen, 20, 0, 502, 72), row(kOpen, 0, 99, 503, 73)};
  const std::vector<PlaceRow> graces{row(kOpen, 5, 0, 601, 81), row(kOpen, 10, 0, 602, 82)};
  const auto at = [&](const std::array<float, 3>& pos = {0, 0, 0}) { return nearest_place(points, graces, kOpen, pos, flags); };

  SUBCASE("nothing found yet: nothing is told") {
    CHECK_FALSE(at());
    CHECK(flags.asked == std::vector<std::uint32_t>{72, 71, 73, 81, 82});  // the nearest first
  }
  SUBCASE("the nearest point is not found: the next one that is") {
    flags.lit = {71, 73, 81};
    const auto got = at();
    REQUIRE(got);
    CHECK(got->kind == PlaceKind::Point);
    CHECK(got->name == 501);
    CHECK(got->metres == 50.0F);
  }
  SUBCASE("no point found: the nearest lit grace") {
    flags.lit = {82};
    const auto got = at();
    REQUIRE(got);
    CHECK(got->kind == PlaceKind::Grace);
    CHECK(got->name == 602);
    CHECK(got->metres == 10.0F);
  }
  SUBCASE("a flag that cannot be read is no found place") {
    flags.lit = {72, 81};
    flags.unread = {72};
    const auto got = at();
    REQUIRE(got);
    CHECK(got->name == 601);
  }
  SUBCASE("out of reach") {
    flags.lit = {71, 72, 73, 81, 82};
    CHECK_FALSE(at({-150, 0, 0}));
    const auto got = nearest_place(points, graces, kOpen, {-150, 0, 0}, flags, 200.0F);
    REQUIRE(got);
    CHECK(got->name == 502);
  }
}

TEST_CASE("place rows: the nearest lit grace and the way to it, for whoever is there with no body (O242)") {
  Flags flags;
  const std::vector graces{row(kOpen, 4, 0, 501, 11), row(kOpen, 0, 30, 502, 12), row(0x3C2B2400, -120, 0, 503, 13)};
  CHECK_FALSE(nearest_lit(graces, kOpen, {0, 0, 0}, flags));  // none is lit
  flags.lit = {12};
  const auto got = nearest_lit(graces, kOpen, {0, 0, 0}, flags);
  REQUIRE(got);
  CHECK(got->name == 502);
  CHECK(place_way(*got, kOpen, {1, 0, 10}) == std::optional(std::array<float, 3>{-1, 0, 20}));
  CHECK_FALSE(nearest_lit(graces, kOpen, {0, 0, -11}, flags));  // past its reach
  // Over a border: the way is measured across it.
  flags.lit = {13};
  const auto far = nearest_lit(graces, kOpen, {120, 0, 0}, flags);
  REQUIRE(far);
  CHECK(place_way(*far, kOpen, {120, 0, 0}) == std::optional(std::array<float, 3>{16, 0, 0}));
  CHECK_FALSE(place_way(*far, kCave, {0, 0, 0}));  // another map: no way at all
}

TEST_CASE("place rows: a row with no name or no flag is never told, and few flags are asked") {
  Flags flags;
  flags.lit = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  CHECK_FALSE(nearest_place(std::vector{row(kCave, 0, 0, 0, 1), row(kCave, 0, 0, -1, 2), row(kCave, 0, 0, 9, 0)}, {}, kCave,
                            {0, 0, 0}, flags));
  CHECK(flags.asked.empty());
  std::vector<PlaceRow> many;
  for (int k = 0; k < 40; ++k) many.push_back(row(kCave, static_cast<float>(40 - k), 0, 100 + k, 1000 + static_cast<std::uint32_t>(k)));
  CHECK_FALSE(nearest_place(many, {}, kCave, {0, 0, 0}, flags));
  CHECK(flags.asked == std::vector<std::uint32_t>{1039, 1038, 1037, 1036, 1035, 1034});
}

TEST_CASE("place rows: the area's name is the nearest grace's on the same map, however far, and no flag is asked for it") {
  const auto grace = [](std::uint32_t map, float x, std::int32_t area) {
    PlaceRow r = row(map, x, 0, 9, 9);
    r.area_name = area;
    return r;
  };
  const std::vector<PlaceRow> graces{grace(kOpen, 90, 701), grace(kOpen, 20, 0), grace(0x3C2F2400, 0, 702), grace(kCave, 3, 703),
                                     grace(0x3D2A2400, 1, 704)};
  auto got = nearest_area(graces, kOpen, {0, 0, 0});
  REQUIRE(got);
  CHECK(got->name == 701);  // the nearer one names no area
  CHECK(got->metres == 90.0F);
  // Five squares east, and nearer to it than to any other: no two squares' bound here.
  got = nearest_area(graces, 0x3C302400, {-100, 0, 0});
  REQUIRE(got);
  CHECK(got->name == 702);
  CHECK(got->metres == 156.0F);
  got = nearest_area(graces, kCave, {0, 0, 0});
  REQUIRE(got);
  CHECK(got->name == 703);
  CHECK_FALSE(nearest_area(graces, 0x1F060000, {0, 0, 0}));
  CHECK_FALSE(nearest_area({}, kOpen, {0, 0, 0}));
}
