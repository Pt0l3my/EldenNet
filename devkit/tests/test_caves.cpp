#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "en/dk/caves.hpp"
#include "invented_game.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Game;

namespace {

constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInfinite = std::numeric_limits<float>::infinity();

// Surfaces of rectangles, each from (x0, z0) to (x1, z1), as high at x0 and at x1 as it says.
struct Shape {
  Model m{0, {}, {{}}};
  bool mirrored = false;  // every triangle the other way round
  Shape& add(float x0, float z0, float x1, float z1, float h0, float h1, bool floor = true) {
    Model::Mesh& mesh = m.meshes[0];
    const auto n = static_cast<std::uint32_t>(mesh.corners.size());
    for (const Point& p : {Point{x0, h0, z0}, Point{x1, h1, z0}, Point{x1, h1, z1}, Point{x0, h0, z1}}) {
      mesh.corners.push_back(p);
    }
    const bool one = floor != mirrored;
    for (const std::uint32_t i : {0u, one ? 1u : 2u, one ? 2u : 1u, 0u, one ? 2u : 3u, one ? 3u : 2u}) {
      mesh.triangles.push_back(n + i);
    }
    return *this;
  }
};

CaveLayers::Found found(const Model& m, const std::vector<Point>& seeds, const Stand& stand = {}) {
  CaveLayers layers;
  REQUIRE(layers.add(m, stand));
  return layers.find(seeds);
}
// The floor's height in the cell that holds the point.
float at(const CaveFloor& f, double x, double z) {
  return f.at(static_cast<std::int64_t>(std::floor(x / 2)), static_cast<std::int64_t>(std::floor(z / 2)));
}

}  // namespace

TEST_CASE("caves: the floor someone stands on, not the rock's top, whichever way a floor's corners go round") {
  for (const bool mirrored : {false, true}) {
    CAPTURE(mirrored);
    Shape s;
    s.mirrored = mirrored;
    s.add(-20, -20, 20, 20, 1, 1);           // a hall
    s.add(-20, -20, 20, 20, 12, 12, false);  // its ceiling
    s.add(-20, -20, 20, 20, 30, 30);         // the rock's top, where nobody is
    const CaveLayers::Found f = found(s.m, {{3, 1.5f, 3}, {5, 1, 5}, {9, 12, 9}, {900, 0, 0}, {kNan, 0, 0}, {0, 6, 0}});
    CHECK(f.standing == 2);
    CHECK(f.other_way == 1);  // one hangs from the ceiling
    CHECK(f.on_top == 2);
    CHECK(f.against_the_clock != mirrored);
    CHECK(f.layers == 2 * 20 * 20);
    CHECK(f.reached == 20 * 20);
    REQUIRE(f.floor.cells.size() == 20 * 20);
    CHECK(f.floor.cells.front().row == -10);
    CHECK(f.floor.cells.front().column == -10);
    CHECK(f.floor.cells.back().row == 9);
    CHECK(f.floor.cells.back().column == 9);
    CHECK(std::all_of(f.floor.cells.begin(), f.floor.cells.end(), [](const auto& c) { return c.height == 1; }));
    CHECK(at(f.floor, 21, 0) == CaveFloor::kNone);
    CHECK(at(f.floor, 0, -21) == CaveFloor::kNone);
  }
}

TEST_CASE("caves: a ramp leads up, a step may be 2.9 m high, and what is steeper than 50 degrees is no floor") {
  Shape s;
  s.add(0, 0, 20, 10, 0, 0);
  s.add(20, 0, 60, 10, 0, 40);     // 45 degrees
  s.add(60, 0, 80, 10, 40, 40);    // the upper floor the ramp leads to
  s.add(0, 20, 60, 30, 40, 40);    // on the same height, and apart from it
  s.add(-20, 0, 0, 10, 2.8f, 2.8f);  // a step up, and one more that is too high
  s.add(-40, 0, -20, 10, 6, 6);
  s.add(80, 0, 90, 10, 40, 54);    // 54 degrees
  s.add(90, 0, 99, 10, 54, 54);
  const CaveLayers::Found f = found(s.m, {{5, 0, 5}});
  CHECK(f.standing == 1);
  CHECK(at(f.floor, 5, 5) == 0);
  CHECK(at(f.floor, 41, 5) == doctest::Approx(21));
  CHECK(at(f.floor, 71, 5) == 40);
  CHECK(at(f.floor, 31, 25) == CaveFloor::kNone);
  CHECK(at(f.floor, -11, 5) == doctest::Approx(2.8f));
  CHECK(at(f.floor, -31, 5) == CaveFloor::kNone);
  CHECK(at(f.floor, 85, 5) == CaveFloor::kNone);
  CHECK(at(f.floor, 95, 5) == CaveFloor::kNone);
  // Where the way leads over itself, the upper floor shows.
  s.add(50, 10, 62, 20, 40, 40).add(0, 10, 50, 20, 40, 40).add(0, 0, 20, 10, 40, 40);
  const CaveLayers::Found over = found(s.m, {{5, 0, 5}, {31, 11, 5}});
  CHECK(f.on_top == 1);
  CHECK(over.standing == 2);
  CHECK(over.on_top == 1);
  CHECK(at(over.floor, 5, 5) == 40);
  CHECK(at(over.floor, 31, 25) == 40);
}

TEST_CASE("caves: as a plain search over the cells finds it, on floors of any shape") {
  invented::Rng rng(920);
  for (int round = 0; round < 30; ++round) {
    CAPTURE(round);
    // Cells of 2 m with a few level floors each, set down one by one.
    std::map<std::pair<int, int>, std::vector<float>> cells;
    Shape s;
    for (int row = -8; row < 8; ++row) {
      for (int column = -8; column < 8; ++column) {
        for (std::uint64_t n = rng() % 4; n > 0; --n) {
          const float h = static_cast<float>(rng() % 60) / 4;
          auto& here = cells[{column, row}];
          if (std::find(here.begin(), here.end(), h) != here.end()) continue;
          here.push_back(h);
          const float x = static_cast<float>(column) * 2, z = static_cast<float>(row) * 2;
          s.add(x + 0.25f, z + 0.25f, x + 1.75f, z + 1.75f, h, h);
        }
      }
    }
    std::vector<Point> seeds;
    std::set<std::pair<std::pair<int, int>, float>> open, seen;
    for (int i = 0; i < 3; ++i) {
      const auto one = std::next(cells.begin(), static_cast<std::ptrdiff_t>(rng() % cells.size()));
      if (one->second.empty()) continue;
      const float h = one->second[rng() % one->second.size()];
      seeds.push_back({static_cast<float>(one->first.first) * 2 + 1, h, static_cast<float>(one->first.second) * 2 + 1});
      open.insert({one->first, h});
    }
    while (!open.empty()) {
      const auto one = *open.begin();
      open.erase(open.begin());
      if (!seen.insert(one).second) continue;
      for (const auto& [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
        const std::pair<int, int> next{one.first.first + dx, one.first.second + dz};
        const auto there = cells.find(next);
        if (there == cells.end()) continue;
        for (const float h : there->second) {
          if (std::abs(h - one.second) <= 2.9f) open.insert({next, h});
        }
      }
    }
    const CaveLayers::Found f = found(s.m, seeds);
    CHECK(f.standing == seeds.size());
    CHECK(f.reached == seen.size());
    int differ = 0;
    for (int row = -9; row < 9; ++row) {
      for (int column = -9; column < 9; ++column) {
        float top = CaveFloor::kNone;
        for (const auto& [cell, h] : seen) {
          if (cell == std::pair{column, row} && (top == CaveFloor::kNone || h > top)) top = h;
        }
        differ += f.floor.at(column, row) == top ? 0 : 1;
      }
    }
    CHECK(differ == 0);
  }
}

TEST_CASE("caves: nobody there, numbers without sense, and more than is taken") {
  Shape s;
  s.add(-20, -20, 20, 20, 1, 1);
  for (const std::vector<Point>& seeds : {std::vector<Point>{}, {{0, 9, 0}}, {{kInfinite, 0, 0}}, {{1e9f, 1, 0}}}) {
    const CaveLayers::Found f = found(s.m, seeds);
    CHECK(f.standing == 0);
    CHECK(f.reached == 0);
    CHECK(f.floor.cells.empty());
    CHECK(f.floor.at(0, 0) == CaveFloor::kNone);
    CHECK(f.floor.at(1ll << 40, -(1ll << 40)) == CaveFloor::kNone);
  }
  CaveLayers none;
  CHECK(none.find(std::vector<Point>{{0, 0, 0}}).layers == 0);

  for (const Stand& stand : {Stand{static_cast<double>(kNan), 0, 0}, {0, static_cast<double>(kNan), 0}, {1e30, 0, 0},
                             {0, 1e30, 0}, {0, 0, 0, {kInfinite, 1, 1}}, {0, 0, 0, {0, 1, 1}}, {0, 0, -9'000}}) {
    CHECK(found(s.m, {{0, 1, 0}}, stand).layers == 0);
  }
  // At the border of what is taken, 8 km from the origin.
  const CaveLayers::Found far = found(s.m, {{8'191, 1, 8'191}}, {8'190, 0, 8'190});
  CHECK(far.reached == 11 * 11);
  const CaveLayers::Found low = found(s.m, {{-8'191, 1, -8'191}}, {-8'190, 0, -8'190});
  CHECK(low.reached == 11 * 11);

  CaveLayers few(100);
  CHECK_FALSE(few.add(s.m, {}));
  CHECK_FALSE(few.add(s.m, {}));
  CHECK(few.find(std::vector<Point>{{-19, 1, -19}}).layers == 100);
}

TEST_CASE("caves: a floor is put on its sheet where the caller says the map lies") {
  Shape s;
  s.add(0, 0, 40, 40, 5, 5).add(40, 0, 80, 40, 7, 7);
  const CaveLayers::Found f = found(s.m, {{3, 5, 3}});
  SheetHeights sheet(*sheet_place(1));
  // The map's origin on the sample 100 across and 200 down.
  put_cave(sheet, f.floor, 7'040 + 400, -20, 16'512 - 800);
  CHECK(sheet.at(100, 200) == -150);
  CHECK(sheet.at(105, 195) == -150);
  CHECK(sheet.at(109, 191) == -150);
  CHECK(sheet.at(110, 195) == -130);  // on the step the higher one
  CHECK(sheet.at(120, 190) == -130);
  CHECK(sheet.at(99, 200) == kNoGround);
  CHECK(sheet.at(100, 201) == kNoGround);
  CHECK(sheet.at(121, 195) == kNoGround);
  CHECK(sheet.at(110, 189) == kNoGround);
  CHECK(sheet.ground() == 21 * 11);
  // Off the sheet, and one without a floor.
  put_cave(sheet, f.floor, 0, 0, 0);
  put_cave(sheet, CaveFloor{}, 7'040 + 400, 0, 16'512 - 800);
  put_cave(sheet, f.floor, static_cast<double>(kNan), 0, 0);
  CHECK(sheet.ground() == 21 * 11);
}

namespace {

constexpr MapId kCave{12, 3, 0, 0};

invented::ModelSpec spec(const Shape& s) {
  invented::ModelSpec out;
  out.meshes.push_back({.corners = s.m.meshes[0].corners, .sets = {{.numbers = s.m.meshes[0].triangles}}});
  return out;
}

Game cave_game() {
  Game g;
  invented::PlacementSpec s;
  s.models = {{0, "m000100"}, {0, "m900000"}, {0, "m000200"}, {0, "m000300"}, {0, "m000400"}, {1, "c0000"}};
  s.parts = {{.type = 0, .model = 0, .position = {100, 0, 0}, .scale = {1, 1, 1}},
             {.type = 0, .model = 1, .scale = {1, 1, 1}},                      // seen from afar
             {.type = 0, .model = 2, .scale = {1, 1, 1}},                      // a backdrop
             {.type = 0, .model = 3, .turn = {0, 42, 0}, .scale = {1, 1, 1}},  // turned, and nobody is on it
             {.type = 0, .model = 3, .turn = {1, 0, 0}, .scale = {1, 1, 1}},   // tilted
             {.type = 0, .model = 4, .scale = {1, 1, 1}},                      // not there
             {.type = 2, .model = 5, .position = {105, 1, 5}, .scale = {1, 1, 1}},
             {.type = 4, .model = 5, .position = {110, 1, 5}, .scale = {1, 1, 1}},
             {.type = 10, .model = 5, .position = {110, 40, 5}, .scale = {1, 1, 1}},
             {.type = 1, .model = 5, .position = {110, 1, 5}, .scale = {1, 1, 1}}};
  g.put(placement_path(kCave), invented::placement(s));
  g.put_piece(kCave, "m000100", spec(Shape{}.add(0, 0, 20, 20, 1, 1).add(0, 0, 20, 20, 30, 30).add(60, 0, 80, 20, 3, 3)));
  g.put_piece(kCave, "m900000", spec(Shape{}.add(0, 0, 400, 400, 2, 2)));
  g.put_piece(kCave, "m000200", spec(Shape{}.add(-550, -520, 550, 520, 2, 2)));
  g.put_piece(kCave, "m000300", spec(Shape{}.add(0, 0, 400, 400, 200, 200)));
  return g;
}

}  // namespace

TEST_CASE("caves: a map read whole, its characters and the caller's places for seeds") {
  Game g = cave_game();
  const GameFiles files = g.open();
  const auto cave = read_cave(files, kCave, {});
  REQUIRE(cave);
  CHECK(cave->seeds == 3);
  CHECK(cave->found.standing == 2);
  CHECK(cave->found.layers == 300);
  CHECK(cave->found.reached == 100);
  CHECK(at(cave->found.floor, 105, 5) == 1);
  CHECK(at(cave->found.floor, 165, 5) == CaveFloor::kNone);
  CHECK(cave->backdrops == 1);
  CHECK(cave->widest == 400);  // turned as it is, it was read
  CHECK(cave->narrowest_backdrop == 1'100);
  CHECK(cave->coarse == 1);
  CHECK(cave->pieces.pieces == 3);
  CHECK(cave->pieces.pieces_refused == 1);
  CHECK(cave->pieces.placed == 3);
  CHECK(cave->pieces.left_out == 2);
  CHECK(cave->turned == 1);
  CHECK(cave->tilted == 1);
  CHECK_FALSE(cave->found.turns_known());
  CHECK_FALSE(cave->cut_short);

  const std::vector<Point> places{{165, 3, 5}};
  const auto more = read_cave(files, kCave, places);
  REQUIRE(more);
  CHECK(more->seeds == 4);
  CHECK(at(more->found.floor, 165, 5) == 3);
  CHECK(at(more->found.floor, 150, 5) == CaveFloor::kNone);

  CHECK(read_cave(files, {12, 4, 0, 0}, {}).error().kind == FaultKind::NotFound);
  const StopToken stop([](const void*) noexcept { return true; }, nullptr);
  CHECK(read_cave(files, kCave, {}, stop).error().kind == FaultKind::Stopped);
  Game other = cave_game();
  CHECK(read_cave(other.open(false), kCave, {}).error().kind == FaultKind::NoOodle);
}

TEST_CASE("caves: which way a turn goes is what the characters stand on") {
  // A hall 40 m to the east and 10 m to the north, a step that climbs from it at its far end, and rock over it.
  Shape hall;
  hall.add(0, 0, 40, 10, 1, 1).add(40, 0, 60, 10, 3, 3).add(0, 0, 60, 10, 20, 20);
  // By hand: a quarter with the clock takes a place x east and z north to z east and -x north, one against it to -z east
  // and x north. The seeds stand in the hall as the one and as the other has it.
  const std::vector<Point> with{{5, 1, -5}, {7, 1, -21}, {5, 3, -50}}, against{{-5, 1, 5}, {-7, 1, 21}, {-5, 3, 50}};
  for (const bool clock : {true, false}) {
    for (const double turn : {90.0, -270.0, 450.0}) {
      CAPTURE(clock);
      CAPTURE(turn);
      CaveLayers layers;
      REQUIRE(layers.add(hall.m, {100, 10, 200}, turn));
      std::vector<Point> seeds = clock ? with : against;
      for (Point& p : seeds) p = {p.x + 100, p.y + 10, p.z + 200};
      const CaveLayers::Found f = layers.find(seeds);
      CHECK(f.turned_with == (clock ? 3 : 0));
      CHECK(f.turned_against == (clock ? 0 : 3));
      CHECK(f.turns_known());
      CHECK(f.against_the_clock);
      CHECK(f.standing == 3);
      CHECK(f.floor.cells.size() == 150);
      const double side = clock ? 1 : -1;
      CHECK(at(f.floor, 100 + side * 5, 200 - side * 39) == 11);
      CHECK(at(f.floor, 100 + side * 5, 200 - side * 41) == 13);
      CHECK(at(f.floor, 100 + side * 5, 200 - side * 61) == CaveFloor::kNone);
      CHECK(at(f.floor, 100 - side * 5, 200 - side * 5) == CaveFloor::kNone);
      CHECK(at(f.floor, 100 + side * 11, 200 - side * 5) == CaveFloor::kNone);
    }
  }
  // Any angle, scaled first: a place a along the hall and b across it.
  {
    CaveLayers layers;
    REQUIRE(layers.add(hall.m, {0, 0, 0, {2, 1, 1}}, 30));
    const double sine = 0.5, cosine = std::sqrt(0.75);
    const auto place = [&](double a, double b) { return std::pair{a * cosine + b * sine, b * cosine - a * sine}; };
    const auto [x, z] = place(50, 5);
    const CaveLayers::Found f = layers.find(std::vector<Point>{{static_cast<float>(x), 1, static_cast<float>(z)}});
    CHECK(f.turned_with == 1);
    CHECK(f.turned_against == 0);
    for (const auto& [a, b, height] : {std::tuple{4.0, 5.0, 1.0f}, {76.0, 5.0, 1.0f}, {84.0, 5.0, 3.0f},
                                       {116.0, 5.0, 3.0f}, {126.0, 5.0, CaveFloor::kNone}, {50.0, 14.0, CaveFloor::kNone},
                                       {50.0, -4.0, CaveFloor::kNone}}) {
      CAPTURE(a);
      const auto [east, north] = place(a, b);
      CHECK(at(f.floor, east, north) == height);
    }
  }
  // As many on the one as on the other, or nobody on either: the turned models are left out, and what isn't turned stays.
  Shape room;
  room.add(-20, -20, 20, 20, 0, 0);
  for (const bool one_on_each : {true, false}) {
    CaveLayers layers;
    REQUIRE(layers.add(hall.m, {100, 0, 0}, 90));
    REQUIRE(layers.add(room.m, {}));
    std::vector<Point> seeds{{5, 0, 5}};
    if (one_on_each) seeds.insert(seeds.end(), {{105, 1, -5}, {95, 1, 5}});
    const CaveLayers::Found f = layers.find(seeds);
    CHECK(f.turned_with == (one_on_each ? 1 : 0));
    CHECK(f.turned_against == f.turned_with);
    CHECK_FALSE(f.turns_known());
    CHECK(f.standing == 1);
    CHECK(f.floor.cells.size() == 400);
  }
  // Room for one way of the turn and not for the other.
  CaveLayers few(500);
  CHECK_FALSE(few.add(hall.m, {}, 90));
  CHECK(few.find(with).layers <= 500);
  CaveLayers odd;
  CHECK(odd.add(hall.m, {}, static_cast<double>(kNan)));
  CHECK(odd.find(with).layers == 0);
}

TEST_CASE("caves: a map's turned pieces are put as its characters say") {
  Game g;
  invented::PlacementSpec s;
  s.models = {{0, "m000100"}, {0, "m000200"}, {1, "c0000"}};
  s.parts = {{.type = 0, .model = 0, .scale = {1, 1, 1}},
             {.type = 0, .model = 1, .position = {20, 2, 0}, .turn = {0, 90, 0}, .scale = {1, 1, 1}},
             {.type = 0, .model = 1, .position = {60, 2, 0}, .turn = {0, 0.04f, 0}, .scale = {1, 1, 1}},  // as good as none
             {.type = 0, .model = 1, .position = {90, 2, 0}, .turn = {180, 90, 180}, .scale = {1, 1, 1}},
             {.type = 0, .model = 1, .position = {90, 2, 0}, .turn = {0, kNan, 0}, .scale = {1, 1, 1}},
             {.type = 2, .model = 2, .position = {5, 0, 5}, .scale = {1, 1, 1}},
             {.type = 2, .model = 2, .position = {25, 2, -15}, .scale = {1, 1, 1}}};
  g.put(placement_path(kCave), invented::placement(s));
  g.put_piece(kCave, "m000100", spec(Shape{}.add(0, -20, 20, 20, 0, 0)));
  g.put_piece(kCave, "m000200", spec(Shape{}.add(0, 0, 30, 10, 0, 0)));
  const auto cave = read_cave(g.open(), kCave, {});
  REQUIRE(cave);
  CHECK(cave->turned == 1);
  CHECK(cave->tilted == 1);
  CHECK(cave->pieces.placed == 5);
  CHECK(cave->pieces.left_out == 2);
  CHECK(cave->found.turned_with == 1);
  CHECK(cave->found.turned_against == 0);
  CHECK(cave->found.standing == 2);
  CHECK(at(cave->found.floor, 25, -25) == 2);
  CHECK(at(cave->found.floor, 31, -25) == CaveFloor::kNone);
  CHECK(at(cave->found.floor, 15, 25) == CaveFloor::kNone);
  CHECK(at(cave->found.floor, 65, 5) == CaveFloor::kNone);  // it is there, and nobody gets to it
}

TEST_CASE("caves: maps put on a sheet show where they are the highest") {
  Game g = cave_game();
  const GameFiles files = g.open();
  // The cave's floor is 20 m square, 100 m east of its origin and 1 m up.
  const std::vector<MapPut> puts{{kCave, 7'040 + 400 - 100, 50, 16'512 - 800},
                                 {{12, 4, 0, 0}, 7'040, 0, 16'000},  // there is none
                                 {kCave, 7'040 + 408 - 100, 60, 16'512 - 800}};
  Land under = *bare_land(1);
  const auto maps = put_maps(files, under, puts);
  REQUIRE(maps);
  REQUIRE(maps->size() == 3);
  CHECK((*maps)[0].cells == 100);
  CHECK((*maps)[0].cave.found.standing == 2);
  CHECK((*maps)[0].cave.found.floor.cells.empty());
  CHECK_FALSE((*maps)[0].fault);
  REQUIRE((*maps)[1].fault);
  CHECK((*maps)[1].fault->kind == FaultKind::NotFound);
  CHECK((*maps)[1].cells == 0);
  CHECK((*maps)[2].cells == 100);
  CHECK(under.heights.at(100, 200) == 510);
  CHECK(under.heights.at(101, 197) == 510);
  CHECK(under.heights.at(103, 197) == 610);  // the later one is higher
  CHECK(under.heights.at(107, 195) == 610);
  CHECK(under.heights.at(108, 195) == kNoGround);
  const GroundTally ground = count_ground(under);
  CHECK(ground.maps == under.heights.ground());
  CHECK(ground.maps == 8 * 6);
  CHECK(ground.squares + ground.afar == 0);

  // On land that is higher in part.
  Land land = *bare_land(0);
  for (std::uint32_t row = 190; row <= 210; ++row) {
    for (std::uint32_t column = 90; column < 103; ++column) {
      land.heights.raise(column, row, column < 101 ? 80 : -8);
      land.of[row * SheetHeights::kSide + column] = GroundOf::Squares;
    }
  }
  REQUIRE(put_maps(files, land, std::span(puts).first(1)));
  CHECK(land.heights.at(100, 197) == 800);
  CHECK(land.heights.at(101, 197) == 510);
  CHECK(land.heights.at(101, 190) == -80);
  CHECK(land.heights.at(104, 197) == 510);
  const GroundTally both = count_ground(land);
  CHECK(both.maps == 5 * 6);
  CHECK(both.squares == 13 * 21 - 2 * 6);

  const StopToken stop([](const void*) noexcept { return true; }, nullptr);
  CHECK_FALSE(put_maps(files, land, puts, stop));
  CHECK(land.heights.at(104, 197) == 510);
  CHECK_FALSE(bare_land(2));
}
