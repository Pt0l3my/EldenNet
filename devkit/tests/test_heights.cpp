#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "en/dk/heights.hpp"
#include "en/dk/land.hpp"
#include "invented_game.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Game;

namespace {

constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInfinite = std::numeric_limits<float>::infinity();

// The sheet of these tests has its north-western corner here.
constexpr SheetPlace kPlace{60, 1'000, 20'000};
constexpr double x_of(std::uint32_t column) { return 1'000 + 4.0 * column; }
constexpr double z_of(std::uint32_t row) { return 20'000 - 4.0 * row; }

Model model(std::vector<Point> corners, std::vector<std::uint32_t> triangles) {
  Model m;
  m.meshes.push_back({std::move(corners), std::move(triangles), 0, std::nullopt});
  return m;
}
// A level square, `side` metres across, round its middle.
Model flat(float side, float height) {
  const float h = side / 2;
  return model({{-h, height, -h}, {h, height, -h}, {h, height, h}, {-h, height, h}}, {0, 1, 2, 2, 3, 0});
}
std::int16_t tenths(double metres) { return static_cast<std::int16_t>(std::lround(metres * 10)); }

}  // namespace

TEST_CASE("heights: every sample over a piece has the topmost surface, and the others have none") {
  SheetHeights h(kPlace);
  CHECK(h.ground() == 0);
  // From 10 to 20 samples across and from 30 to 40 down, the edges among them.
  CHECK(h.raise(flat(40, 5), {x_of(15), 7, z_of(35)}));
  CHECK(h.ground() == 11 * 11);
  CHECK(h.at(10, 30) == 120);
  CHECK(h.at(20, 40) == 120);
  CHECK(h.at(9, 35) == kNoGround);
  CHECK(h.at(15, 41) == kNoGround);
  // One above it and one below it, whichever comes first.
  CHECK(h.raise(flat(8, 0), {x_of(15), 30, z_of(35)}));
  CHECK(h.raise(flat(40, -80), {x_of(15), 0, z_of(35)}));
  CHECK(h.at(15, 35) == 300);
  CHECK(h.at(14, 34) == 300);
  CHECK(h.at(13, 35) == 120);
  CHECK(h.ground() == 11 * 11);
  // Scaled, from its own middle.
  CHECK(h.raise(flat(4, 1), {x_of(100), 0, z_of(100), {2, 3, 4}}));
  CHECK(h.at(101, 102) == 30);
  CHECK(h.at(102, 100) == kNoGround);
  CHECK(h.at(100, 103) == kNoGround);
  // Past the sheet there is nothing, and what reaches in from there counts.
  CHECK(h.raise(flat(40, 0), {x_of(0), 1, z_of(0)}));
  CHECK(h.at(5, 5) == 10);
  CHECK(h.at(6, 0) == kNoGround);
  CHECK(h.at(SheetHeights::kSide, 0) == kNoGround);
  CHECK(h.at(0, SheetHeights::kSide) == kNoGround);
}

TEST_CASE("heights: on a slope each sample is the slope's own height, at every level and along every edge") {
  // A hill side over the four tiles that meet at the corner of the tiles 2 and 3, in triangles of many shapes.
  invented::Rng rng(910);
  const auto height = [](double x, double z) { return 0.25 * (x - 1'000) - 0.125 * (z - 20'000) - 300; };
  const double low_x = x_of(100), high_x = x_of(290), low_z = z_of(290), high_z = z_of(100);
  std::vector<Point> corners;
  std::vector<std::uint32_t> triangles;
  constexpr std::uint32_t kCells = 57;
  for (std::uint32_t row = 0; row <= kCells; ++row) {
    for (std::uint32_t column = 0; column <= kCells; ++column) {
      const auto off = [&](std::uint32_t at) {
        return at == 0 || at == kCells ? 0.0 : (static_cast<double>(rng() % 1'001) / 1'000 - 0.5) * 0.8;
      };
      const double x = (column + off(column)) / kCells * (high_x - low_x);
      const double z = (row + off(row)) / kCells * (high_z - low_z);
      corners.push_back({static_cast<float>(x), static_cast<float>(height(low_x + x, low_z + z)), static_cast<float>(z)});
      if (row == kCells || column == kCells) continue;
      const std::uint32_t a = row * (kCells + 1) + column, b = a + 1, c = a + kCells + 1, d = c + 1;
      for (const std::uint32_t n : {a, b, d, d, c, a}) triangles.push_back(n);
    }
  }
  SheetHeights h(kPlace);
  REQUIRE(h.raise(model(corners, triangles), {low_x, 0, low_z}));
  CHECK(h.ground() == 191 * 191);
  int far_off = 0;
  for (std::uint32_t row = 100; row <= 290; ++row) {
    for (std::uint32_t column = 100; column <= 290; ++column) {
      far_off += std::abs(h.at(column, row) - tenths(height(x_of(column), z_of(row)))) > 1 ? 1 : 0;
    }
  }
  CHECK(far_off == 0);

  for (std::uint32_t level = 0; level < kHeightLevels; ++level) {
    CAPTURE(level);
    const std::uint32_t at = 192 >> level >> 6, step = 1u << level;  // the tile whose first corner is the sample 192
    const auto tile = h.tile(level, at, at);
    REQUIRE(tile);
    for (std::uint32_t y = 0; y < kHeightSamples; ++y) {
      for (std::uint32_t x = 0; x < kHeightSamples; ++x) {
        const std::uint32_t column = (at * 64 + x) * step, row = (at * 64 + y) * step;
        if (column < 104 || column > 286 || row < 104 || row > 286) continue;
        const int own = (*tile)[y * kHeightSamples + x], right = tenths(height(x_of(column), z_of(row)));
        CHECK(std::abs(own - right) <= 1);
      }
    }
    // Its neighbours' edges are its own.
    const auto next = h.tile(level, at + 1, at), under = h.tile(level, at, at + 1);
    REQUIRE(next);
    REQUIRE(under);
    for (std::uint32_t i = 0; i < kHeightSamples; ++i) {
      CHECK((*tile)[i * kHeightSamples + 64] == (*next)[i * kHeightSamples]);
      CHECK((*tile)[64 * kHeightSamples + i] == (*under)[i]);
    }
  }
}

namespace {

// The height of a triangle at a point, worked out the plain way: none past 5 cm from it, by its sides or by its box.
std::optional<double> height_at(const Point (&t)[3], double x, double z) {
  const auto cross = [](const Point& a, const Point& b, double px, double pz) {
    return (static_cast<double>(b.x) - static_cast<double>(a.x)) * (pz - static_cast<double>(a.z)) -
           (static_cast<double>(b.z) - static_cast<double>(a.z)) * (px - static_cast<double>(a.x));
  };
  const double area = cross(t[0], t[1], static_cast<double>(t[2].x), static_cast<double>(t[2].z));
  if (std::abs(area) < 1e-5) return std::nullopt;
  double sum = 0;
  for (int i = 0; i < 3; ++i) {
    const Point &a = t[(i + 1) % 3], &b = t[(i + 2) % 3];  // the side across from the corner i
    const double share = cross(a, b, x, z) / area;
    const double away = -share * std::abs(area) / std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.z - a.z));
    if (away > 0.05) return std::nullopt;
    sum += share * static_cast<double>(t[i].y);
  }
  const auto [x0, x1] = std::minmax({t[0].x, t[1].x, t[2].x});
  const auto [z0, z1] = std::minmax({t[0].z, t[1].z, t[2].z});
  if (x < static_cast<double>(x0) - 0.05 || x > static_cast<double>(x1) + 0.05) return std::nullopt;
  if (z < static_cast<double>(z0) - 0.05 || z > static_cast<double>(z1) + 0.05) return std::nullopt;
  const auto [low, high] = std::minmax({t[0].y, t[1].y, t[2].y});
  return std::clamp(sum, static_cast<double>(low), static_cast<double>(high));
}

}  // namespace

TEST_CASE("heights: the same answer as the plain way, over triangles of any shape") {
  invented::Rng rng(911);
  for (int round = 0; round < 40; ++round) {
    const auto one = [&](float span) { return static_cast<float>(static_cast<int>(rng() % 2'001) - 1'000) * span / 1'000; };
    std::vector<Point> corners;
    std::vector<std::uint32_t> triangles;
    for (int i = 0; i < 60; ++i) {
      corners.push_back({one(200), one(50), one(200)});
      triangles.push_back(static_cast<std::uint32_t>(rng() % 60));
    }
    SheetHeights h(kPlace);
    REQUIRE(h.raise(model(corners, triangles), {x_of(60), 0, z_of(60)}));
    int differ = 0, covered = 0;
    for (std::uint32_t row = 0; row <= 120; ++row) {
      for (std::uint32_t column = 0; column <= 120; ++column) {
        std::optional<double> top;
        for (std::size_t i = 0; i + 2 < triangles.size(); i += 3) {
          const Point t[3] = {corners[triangles[i]], corners[triangles[i + 1]], corners[triangles[i + 2]]};
          const auto own = height_at(t, column * 4.0 - 240, 240 - row * 4.0);
          if (own && (!top || *own > *top)) top = own;
        }
        covered += top ? 1 : 0;
        // A height halfway between two decimetres may go either way.
        const int own = h.at(column, row), right = top ? tenths(*top) : kNoGround;
        differ += std::abs(own - right) > 1 || (own == kNoGround) != (right == kNoGround) ? 1 : 0;
      }
    }
    CHECK(covered > 1'000);
    CHECK(differ == 0);
  }
}

TEST_CASE("heights: a crack of a few centimetres between two pieces doesn't show, a real gap does") {
  for (const float gap : {0.04f, 0.3f}) {
    CAPTURE(gap);
    SheetHeights h(kPlace);
    CHECK(h.raise(flat(40, 0), {x_of(10) - 20 - static_cast<double>(gap), 0, z_of(10)}));
    CHECK(h.raise(flat(40, 0), {x_of(10) + 20 + static_cast<double>(gap), 0, z_of(10)}));
    CHECK(h.at(9, 10) == 0);
    CHECK(h.at(11, 10) == 0);
    CHECK((h.at(10, 10) == 0) == (gap < 0.05f));
  }
}

TEST_CASE("heights: the coarser levels take the mean of the ground there is") {
  SheetHeights h(kPlace);
  h.raise(10, 10, 4);
  h.raise(11, 10, 8);
  h.raise(200, 200, 1);
  h.raise(200, 200, kNoGround);
  h.raise(5'000, 1, 1);
  h.raise(1, 1, static_cast<double>(kNan));
  h.raise(1, 1, static_cast<double>(kInfinite));
  CHECK(h.ground() == 3);
  CHECK(h.at(200, 200) == 10);
  const auto of = [&](std::uint32_t level, std::uint32_t x, std::uint32_t y) {
    const auto tile = h.tile(level, 0, 0);
    REQUIRE(tile);
    return (*tile)[y * kHeightSamples + x];
  };
  CHECK(of(0, 11, 10) == 80);
  CHECK(of(1, 5, 5) == tenths((4 * 4 + 8 * 2) / 6.0));  // the sample itself weighs 4, the one beside it 2
  CHECK(of(1, 6, 5) == 80);
  CHECK(of(1, 7, 5) == kNoGround);
  CHECK(of(2, 3, 2) == tenths((4 * 2 + 8 * 3) / 5.0));
  CHECK(of(1, 5, 7) == kNoGround);

  CHECK(SheetHeights::tiles(0) == 41);
  CHECK(SheetHeights::tiles(1) == 21);
  CHECK(SheetHeights::tiles(2) == 11);
  CHECK(SheetHeights::tiles(3) == 0);
  for (std::uint32_t level = 0; level <= kHeightLevels; ++level) {
    const std::uint32_t n = SheetHeights::tiles(level);
    CHECK(h.tile(level, n, 0) == std::nullopt);
    CHECK(h.tile(level, 0, n) == std::nullopt);
    if (n == 0) continue;
    const auto last = h.tile(level, n - 1, n - 1);  // it reaches past the sheet, where there is no ground
    REQUIRE(last);
    CHECK(std::all_of(last->begin(), last->end(), [](std::int16_t v) { return v == kNoGround; }));
  }
}

TEST_CASE("heights: numbers without sense do no harm, and too much work is refused") {
  SheetHeights h(kPlace);
  const auto one = [&](const Point& a, const Point& b, const Point& c, const Stand& stand = {1'100, 0, 19'900}) {
    return h.raise(model({a, b, c}, {0, 1, 2}), stand);
  };
  CHECK(one({kNan, 0, 0}, {10, 0, 0}, {0, 0, 10}));
  CHECK(one({0, kNan, 0}, {10, 0, 0}, {0, 0, 10}));
  CHECK(one({0, 0, 0}, {kInfinite, 0, 0}, {0, 0, 10}));
  CHECK(one({0, 0, 0}, {10, 0, 0}, {0, 0, 10}, {static_cast<double>(kNan), 0, 0}));
  CHECK(one({0, 0, 0}, {10, 0, 0}, {0, 0, 10}, {1'100, 0, 19'900, {kInfinite, 1, 1}}));
  CHECK(one({1, 1, 1}, {2, 2, 2}, {3, 3, 3}));  // a line, and a point
  CHECK(one({1, 1, 1}, {1, 1, 1}, {1, 1, 1}));
  CHECK(one({1, 1, 1}, {1, 9, 1}, {1, 5, 3}));  // upright
  CHECK(h.ground() == 0);
  CHECK(one({0, 1e30f, 0}, {40, 1e30f, 0}, {0, 1e30f, 40}));
  CHECK(h.at(26, 24) == 32'767);
  CHECK(one({-40, -1e30f, -40}, {-1, -1e30f, -40}, {-40, -1e30f, -1}));
  CHECK(h.at(16, 34) == -32'766);  // the lowest height there is, and not the word for none

  // Triangles as large as the sheet: as many as there is work for, and no more.
  const float w = 3e30f;
  Model all = model({{-w, 1, -w}, {w, 1, -w}, {0, 1, w}}, {});
  for (int i = 0; i < 1'000; ++i) {
    for (const std::uint32_t n : {0u, 1u, 2u}) all.meshes[0].triangles.push_back(n);
  }
  SheetHeights wide(kPlace, 20'000'000);
  CHECK_FALSE(wide.raise(all, {}));
  CHECK(wide.ground() == std::size_t{SheetHeights::kSide} * SheetHeights::kSide);
  CHECK_FALSE(wide.raise(all, {}));
}

namespace {

// Level ground from one sample to another, both of them in it.
void level(SheetHeights& h, std::uint32_t left, std::uint32_t top, std::uint32_t right, std::uint32_t bottom,
           double metres) {
  for (std::uint32_t row = top; row <= bottom; ++row) {
    for (std::uint32_t column = left; column <= right; ++column) h.raise(column, row, metres);
  }
}

}  // namespace

TEST_CASE("heights: a slab of sea that nobody sees goes, and ground stays") {
  const SheetPlace place = *sheet_place(0);
  const auto dropped = [&](const auto& make) {
    SheetHeights h(place);
    make(h);
    const std::size_t before = h.ground();
    const SheetHeights::Slabs slabs = h.drop_slabs();
    CHECK(before - h.ground() == slabs.samples);
    return slabs;
  };
  // A tile alone; in the sheet's corner too.
  CHECK(dropped([](SheetHeights& h) { level(h, 128, 128, 192, 192, -80); }).samples == 65 * 65);
  CHECK(dropped([](SheetHeights& h) { level(h, 0, 0, 64, 64, -80); }).pieces == 1);
  CHECK(dropped([](SheetHeights& h) { level(h, 2'560, 2'560, 2'624, 2'624, -80); }).pieces == 1);
  // Far below what stands round it, on all sides: a pit.
  CHECK(dropped([](SheetHeights& h) {
          level(h, 100, 100, 220, 127, 300), level(h, 100, 193, 220, 220, 300);
          level(h, 100, 128, 127, 192, 300), level(h, 193, 128, 220, 192, 300);
          level(h, 128, 128, 192, 192, -80);
        }).samples == 65 * 65);
  // A shore on one side of four, and on three.
  const auto shore = [](SheetHeights& h) {
    level(h, 128, 128, 192, 192, -80);
    for (std::uint32_t i = 0; i < 30; ++i) level(h, 127 - i, 128, 127 - i, 192, -78 + 2.0 * i);
  };
  CHECK(dropped(shore).samples == 65 * 65);
  CHECK(dropped([&](SheetHeights& h) {
          shore(h);
          for (std::uint32_t i = 0; i < 30; ++i) {
            level(h, 193 + i, 128, 193 + i, 192, -78 + 2.0 * i);
            level(h, 128, 193 + i, 192, 193 + i, -78 + 2.0 * i);
          }
        }).pieces == 0);
  // A lake between cliffs, of any shape but the tiles'.
  CHECK(dropped([](SheetHeights& h) {
          level(h, 140, 140, 210, 210, -80);
          level(h, 130, 130, 139, 220, -40), level(h, 211, 130, 220, 220, -40);
          level(h, 140, 130, 210, 139, -40), level(h, 140, 211, 210, 220, -40);
        }).pieces == 0);
  // Two of them side by side, a metre apart in height: each is judged as it lies, not by what became of the other.
  CHECK(dropped([](SheetHeights& h) {
          level(h, 128, 128, 192, 192, -80);
          level(h, 193, 128, 256, 192, -79);
        }).pieces == 2);
  // Less than half a tile goes when it touches nothing, and stays beside any ground.
  CHECK(dropped([](SheetHeights& h) { level(h, 128, 128, 172, 172, 5); }).samples == 45 * 45);
  CHECK(dropped([](SheetHeights& h) { level(h, 128, 128, 172, 172, 5), level(h, 173, 150, 174, 150, 9); }).pieces == 0);
  // A sea of eight tiles stays however steep its shore is, and goes when it has none.
  const auto sea = [](SheetHeights& h) { level(h, 128, 128, 383, 255, -80); };
  CHECK(dropped(sea).samples == 256 * 128);
  CHECK(dropped([&](SheetHeights& h) { sea(h), level(h, 200, 100, 210, 127, 300); }).pieces == 0);
  // Nothing at all, and ground that rises.
  CHECK(dropped([](SheetHeights&) {}).pieces == 0);
  CHECK(dropped([](SheetHeights& h) {
          for (std::uint32_t i = 0; i < 200; ++i) level(h, 100 + i, 100, 100 + i, 300, 0.4 * i);
        }).pieces == 0);
}

namespace {

// A square of land in one mesh, as a file holds it.
invented::ModelSpec square(float side, float height) {
  const float h = side / 2;
  invented::ModelSpec s;
  s.meshes.push_back({.corners = {{-h, height, -h}, {h, height, -h}, {h, height, h}, {-h, height, h}},
                      .sets = {{.numbers = {0, 1, 2, 0, 2, 3}}}});
  return s;
}

// The sample nearest to a world position on the base map's sheet.
std::int16_t at_world(const SheetHeights& h, double x, double z) {
  return h.at(static_cast<std::uint32_t>(std::lround((x - 7'040) / 4)),
              static_cast<std::uint32_t>(std::lround((16'512 - z) / 4)));
}

constexpr MapId kSquare{60, 10, 9, 2}, kBeside{60, 11, 9, 2}, kBroken{60, 12, 9, 2}, kBehind{60, 0, 0, 99};

Game land_game() {
  Game g;
  invented::PlacementSpec s;
  // Tile 42 by 36 is a square's third column and its first row; its middle lies half a tile east of the square's own.
  s.models = {{0, "m24423600"}, {0, "m24423601"}, {0, "m24423602"}, {0, "m24423603"}, {0, "m24423604"},
              {0, "odd"},       {1, "c0000"},     {0, "m24423605"}, {0, "m24423606"}};
  s.parts = {{.type = 0, .model = 0, .position = {128, 0, -384}, .scale = {1, 1, 1}},
             {.type = 0, .model = 1, .position = {128, 10, -384}, .scale = {1, 1, 1}},
             {.type = 0, .model = 1, .position = {-128, 20, -384}, .scale = {1, 1, 1}},   // the same piece twice
             {.type = 0, .model = 2, .position = {128, 90, -384}, .turn = {0, 1, 0}, .scale = {1, 1, 1}},
             {.type = 0, .model = 3, .position = {128, 90, -384}, .scale = {1, 1, 1}},    // no such file
             {.type = 0, .model = 5, .position = {128, 90, -384}, .scale = {1, 1, 1}},
             {.type = 2, .model = 6, .position = {128, 90, -384}, .scale = {1, 1, 1}},
             {.type = 0, .model = 8, .position = {128, 90, -384}, .scale = {1, 1, 1}}};  // a speck
  g.put(placement_path(kSquare), invented::placement(s));
  g.put_piece(kSquare, "m24423600", square(256, 1));
  g.put_piece(kSquare, "m24423601", square(32, 2));
  g.put_piece(kSquare, "m24423606", square(31, 2));
  g.put_piece(kSquare, "m24423602", square(256, 3));
  // The square east of it, of the later version, whose one piece reaches back over the border.
  invented::PlacementSpec next;
  next.version = 74;
  next.models = {{0, "m04443600"}};
  next.parts = {{.type = 0, .model = 0, .position = {-384, 0, -384}, .scale = {1, 1, 1}}};
  g.put(placement_path(kBeside), invented::placement(next));
  g.put_piece(kBeside, "m04443600", square(300, 7));
  g.put(placement_path(kBroken), invented::Bytes(40));

  invented::PlacementSpec view;
  view.models = {{0, "m901009"}, {0, "m911009"}, {0, "m900000"}, {0, "m901109"}};
  view.parts = {{.type = 0, .model = 0, .position = {5, 5, 5}, .scale = {1, 1, 1}},
               {.type = 0, .model = 1, .scale = {1, 1, 1}},
               {.type = 0, .model = 2, .scale = {1, 1, 1}},
               {.type = 0, .model = 3, .scale = {1, 1, 1}}};
  g.put(placement_path(kBehind), invented::placement(view));
  g.put_piece(kBehind, "m901009", square(1'024, -1));
  g.put_piece(kBehind, "m911009", square(1'024, 200));
  g.put_piece(kBehind, "m901109", square(1'024, -2));
  return g;
}

}  // namespace

TEST_CASE("heights: a mark at the middle of a tile goes, and nothing else does") {
  using Gone = std::pair<std::uint32_t, std::size_t>;
  const auto dropped = [](const auto& make) {
    SheetHeights h(*sheet_place(0));
    make(h);
    const std::size_t before = h.ground();
    const std::uint32_t marks = h.drop_marks();
    return Gone{marks, before - h.ground()};
  };
  // The middle of tile 2 by 3 is its sample 160 by 224. 127 samples are a mark, and 128 are ground.
  const auto patch = [](std::uint32_t last) {
    return [last](SheetHeights& h) { level(h, 155, 220, 165, 230, 5), level(h, 155, 231, last, 231, 5); };
  };
  CHECK(dropped(patch(160)) == Gone{1, 127});
  CHECK(dropped(patch(161)) == Gone{0, 0});
  // Of any height and shape, its corners touching; in the sheet's first tile and its last.
  CHECK(dropped([](SheetHeights& h) {
          for (std::uint32_t i = 0; i < 20; ++i) level(h, 150 + i, 214 + i, 150 + i, 214 + i, 3.0 * i);
        }) == Gone{1, 20});
  CHECK(dropped([](SheetHeights& h) {
          level(h, 32, 32, 32, 32, 5);
          level(h, 2'592, 2'592, 2'593, 2'592, 5);
        }) == Gone{2, 3});
  // Two in one tile; one that just reaches within 16 m of the middle, and one that doesn't.
  CHECK(dropped([](SheetHeights& h) {
          level(h, 157, 224, 158, 224, 5);
          level(h, 162, 224, 163, 224, 5);
        }) == Gone{2, 4});
  CHECK(dropped([](SheetHeights& h) { level(h, 164, 228, 170, 228, 5); }) == Gone{1, 7});
  CHECK(dropped([](SheetHeights& h) { level(h, 165, 224, 170, 224, 5); }) == Gone{0, 0});
  // Joined to other ground by a corner: a road that ends at the middle.
  CHECK(dropped([](SheetHeights& h) {
          level(h, 160, 224, 161, 225, 5);
          level(h, 162, 226, 300, 230, 5);
        }) == Gone{0, 0});
  // Large ground met from many sides, and nothing at all.
  CHECK(dropped([](SheetHeights& h) { level(h, 0, 0, 2'624, 2'624, 5); }) == Gone{0, 0});
  CHECK(dropped([](SheetHeights& h) {
          level(h, 100, 210, 300, 211, 5);
          for (std::uint32_t c = 156; c <= 164; c += 2) level(h, c, 212, c, 228, 5);
        }) == Gone{0, 0});
  CHECK(dropped([](SheetHeights&) {}) == Gone{0, 0});
}

TEST_CASE("heights: a gap is filled evenly from the ground round it, over tiles and whole sheets") {
  const auto same = [](const Evened& a, std::uint64_t filled, std::uint64_t sloped) {
    CHECK(a.filled == filled);
    CHECK(a.sloped == sloped);
  };
  constexpr std::uint64_t kAll = std::uint64_t{SheetHeights::kSide} * SheetHeights::kSide;
  {
    SheetHeights h(*sheet_place(0));
    same(h.even_out(), 0, 0);  // no ground at all: none is made up
    CHECK(h.ground() == 0);
    h.raise(1'000, 700, 12.3);  // one sample: all the others are like it
    same(h.even_out(), kAll - 1, 0);
    CHECK(h.ground() == kAll);
    CHECK(h.at(0, 0) == 123);
    CHECK(h.at(2'624, 2'624) == 123);
    same(h.even_out(), 0, 0);  // and with that nothing is left to do
  }
  // A grid of any size; one that isn't what its side says is left alone.
  std::vector<std::int16_t> small(9, kNoGround);
  small[4] = -70;
  same(even_out(small, 3), 8, 0);
  CHECK(small == std::vector<std::int16_t>(9, -70));
  small[0] = kNoGround;
  for (const std::uint32_t side : {0u, 2u, 4u, 65'536u, SheetHeights::kSide}) same(even_out(small, side), 0, 0);
  CHECK(small[0] == kNoGround);
  // Two walls 610 samples apart, 10 m and 71 m high: between them the ground climbs a metre in ten samples. They stand
  // off the tiles' edges, so neither is a sea that ends there.
  SheetHeights h(*sheet_place(0));
  level(h, 980, 0, 1'000, 2'624, 10);
  level(h, 1'610, 0, 1'630, 2'624, 71);
  same(h.even_out(), kAll - std::uint64_t{42} * SheetHeights::kSide, 0);
  double worst = 0;
  for (std::uint32_t row = 0; row < SheetHeights::kSide; row += 97) {
    for (std::uint32_t c = 1'000; c <= 1'610; ++c) worst = std::max(worst, std::abs(h.at(c, row) + 900.0 - c));
  }
  MESSAGE("off by at most " << worst << " dm");
  CHECK(worst < 30);
  CHECK(h.at(990, 1'300) == 100);  // the ground there was is as it was
  CHECK(h.at(1'620, 1'300) == 710);
  CHECK(std::abs(h.at(100, 1'300) - 100) <= 2);  // and beyond it goes on level
  CHECK(std::abs(h.at(2'600, 1'300) - 710) <= 2);
  for (std::uint32_t lod = 0; lod < kHeightLevels; ++lod) {
    const auto left = h.tile(lod, 4, 3), right = h.tile(lod, 5, 3);
    REQUIRE(left);
    REQUIRE(right);
    for (std::size_t y = 0; y < kHeightSamples; ++y) {
      CHECK((*left)[y * kHeightSamples + kHeightSamples - 1] == (*right)[y * kHeightSamples]);
    }
  }
}

TEST_CASE("heights: where the sea ends as straight as a tile it slopes over, and a shore stays a shore") {
  // How far apart two samples side by side lie at most, along one row.
  const auto steepest = [](const SheetHeights& h, std::uint32_t row, std::uint32_t from, std::uint32_t to) {
    int most = 0;
    for (std::uint32_t c = from; c < to; ++c) most = std::max(most, std::abs(h.at(c + 1, row) - h.at(c, row)));
    return most;
  };
  // Two planes of sea with a step of 30 m between them, along the edge at sample 1,280.
  SheetHeights h(*sheet_place(0));
  level(h, 640, 640, 1'280, 1'920, 0);
  level(h, 1'281, 640, 1'920, 1'920, -30);
  const std::size_t ground = h.ground();
  const Evened evened = h.even_out();
  CHECK(evened.filled == std::size_t{SheetHeights::kSide} * SheetHeights::kSide - ground);
  CHECK(evened.sloped > 0);
  CHECK(evened.sloped < ground);
  MESSAGE("the step is now " << steepest(h, 1'280, 900, 1'700) << " dm at most");
  CHECK(steepest(h, 1'280, 900, 1'700) <= 8);
  CHECK(std::abs(h.at(1'280, 1'280) + 150) < 40);  // half-way at the step itself
  CHECK(h.at(1'024 - 60, 1'280) == 0);             // and more than a kilometre away from every end as it was
  CHECK(h.at(1'600, 1'280) == -300);

  // The same step off the tiles' edges is a shore, and so is one along less than half a tile.
  const auto sloped = [](const auto& make) {
    SheetHeights one(*sheet_place(0));
    level(one, 0, 0, 2'624, 2'624, 20);
    make(one);
    return one.even_out().sloped;
  };
  CHECK(sloped([](SheetHeights&) {}) == 0);
  SheetHeights lake(*sheet_place(0));
  level(lake, 300, 300, 500, 500, -5);
  level(lake, 0, 0, 2'624, 299, 20), level(lake, 0, 501, 2'624, 2'624, 20);
  level(lake, 0, 300, 299, 500, 20), level(lake, 501, 300, 2'624, 500, 20);
  const Evened shores = lake.even_out();
  CHECK(shores.filled == 0);
  CHECK(shores.sloped == 0);
  CHECK(lake.at(300, 400) == -50);
  CHECK(lake.at(299, 400) == 200);
}

TEST_CASE("land: each piece lies where its square's placement file puts it, and the far view fills what is left") {
  Game g = land_game();
  const auto land = read_land(g.open(), 0);
  REQUIRE(land);
  const SheetHeights& h = land->heights;
  constexpr double kX = 42 * 256, kZ = 36 * 256;  // the middle of tile 42 by 36, in the world
  CHECK(at_world(h, kX + 60, kZ + 60) == 10);
  CHECK(at_world(h, kX - 120, kZ - 120) == 10);
  CHECK(at_world(h, kX, kZ) == 120);        // the smaller piece on it
  CHECK(at_world(h, kX - 256, kZ) == -10);  // once more a tile to the west: alone at its middle, where it is a mark
  CHECK(at_world(h, kX - 256, kZ + 60) == -10);
  CHECK(at_world(h, kX + 2 * 256, kZ) == 70);
  CHECK(at_world(h, kX + 2 * 256 - 140, kZ) == 70);  // over the border
  CHECK(at_world(h, kX + 2 * 256, kZ + 200) == -20);
  CHECK(at_world(h, kX + 3 * 1'024, kZ) == kNoGround);

  CHECK(land->squares.maps == 2);
  CHECK(land->squares.maps_refused == 1);
  CHECK(land->squares.pieces == 5);
  CHECK(land->specks == 1);
  CHECK(land->marks == 1);
  CHECK(land->squares.pieces_refused == 2);
  CHECK(land->squares.placed == 5);
  CHECK(land->squares.left_out == 1);
  REQUIRE(land->squares.fault);
  CHECK(land->squares.fault->kind == FaultKind::NotFound);
  CHECK(land->afar.maps == 1);
  CHECK(land->afar.pieces == 2);  // neither the other kind nor a square off the sheet
  CHECK(land->afar.placed == 2);
  CHECK_FALSE(land->afar.fault);
  CHECK_FALSE(land->cut_short);
  CHECK(land->slabs.pieces == 0);  // the far view is level, and what stands in it touches it
  const GroundTally ground = count_ground(*land);
  CHECK(ground.squares + ground.afar == h.ground());
  CHECK(ground.maps == 0);
  CHECK(ground.afar > 100'000);
  CHECK(ground.squares > 4'000);
  REQUIRE(ground.tiles.size() == 41 * 41);
  std::uint64_t squares = 0, afar = 0;
  for (std::uint32_t row = 0; row < 41; ++row) {
    for (std::uint32_t column = 0; column < 41; ++column) {
      const TileGround& t = ground.tiles[row * 41 + column];
      CHECK(t.squares + t.afar + t.maps + t.none == 65 * 65);
      const auto tile = h.tile(0, column, row);
      REQUIRE(tile);
      CHECK(std::count(tile->begin(), tile->end(), kNoGround) == t.none);
      squares += t.squares;
      afar += t.afar;
    }
  }
  // The world's tile 42 by 36 is one of the sheet's own, 14 across and 28 down, to the last sample; the one west of it
  // has its edge alone, and the far view.
  CHECK(ground.tiles[28 * 41 + 14].squares == 65 * 65);
  CHECK(ground.tiles[28 * 41 + 13].squares == 65);
  CHECK(ground.tiles[28 * 41 + 13].none == 0);
  CHECK(squares >= ground.squares);  // a sample on an edge counts for both sides
  CHECK(afar >= ground.afar);
  CHECK(squares + afar < (ground.squares + ground.afar) * 11 / 10);
}

TEST_CASE("land: a sheet that is none, a game without land, one that can't be unpacked, and a wish to stop") {
  Game g = land_game();
  const GameFiles files = g.open();
  CHECK(read_land(files, 1).error().kind == FaultKind::Unsupported);
  CHECK(read_land(files, 2).error().kind == FaultKind::Unsupported);
  CHECK(read_land(files, 10).error().kind == FaultKind::NotFound);
  int left = 0;
  const StopToken stop([](const void* n) noexcept { return --*static_cast<int*>(const_cast<void*>(n)) < 0; }, &left);
  int asked = 0;
  for (int after = 0; after < 1'000; ++after, ++asked) {
    left = after;
    const auto land = read_land(files, 0, stop);
    if (land) break;
    CHECK(land.error().kind == FaultKind::Stopped);
  }
  CHECK(asked > 100);  // before every square and every piece
  CHECK(asked < 400);
  Game other = land_game();
  CHECK(read_land(other.open(false), 0).error().kind == FaultKind::NoOodle);
}
