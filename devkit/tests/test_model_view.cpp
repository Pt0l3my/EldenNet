#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "en/dk/model_view.hpp"
#include "invented.hpp"

// Shapes made up here, whose pictures are known.
using namespace en::dk;

namespace {

Model::Mesh mesh(std::vector<Point> corners, std::vector<std::uint32_t> triangles) {
  Model::Mesh m;
  m.corners = std::move(corners), m.triangles = std::move(triangles);
  return m;
}
Model of(std::vector<Model::Mesh> meshes) {
  Model m;
  m.meshes = std::move(meshes);
  return m;
}
// A square across the z axis, from -half to half each way.
Model::Mesh square(float half, float z) {
  return mesh({{-half, -half, z}, {half, -half, z}, {half, half, z}, {-half, half, z}}, {0, 1, 2, 0, 2, 3});
}
// Four triangles around a point.
Model::Mesh speck(Point p, float r) {
  return mesh({{p.x - r, p.y - r, p.z - r}, {p.x + r, p.y + r, p.z - r}, {p.x + r, p.y - r, p.z + r}, {p.x - r, p.y + r, p.z + r}},
              {0, 1, 2, 0, 2, 3, 0, 3, 1, 1, 3, 2});
}

PictureTile drawn(const ModelPicture& p, std::uint32_t across, std::uint32_t column, std::uint32_t row, std::uint32_t side) {
  auto t = p.tile(across, column, row, side);
  if (!t) FAIL(describe(t.error()));
  REQUIRE(t->pixels.size() == std::size_t{side} * side * 4);
  std::uint32_t seen = 0, coloured = 0;
  for (std::size_t i = 0; i < t->pixels.size(); i += 4) {
    seen += t->pixels[i + 3] != 0;
    coloured += t->pixels[i] != t->pixels[i + 1] || t->pixels[i] != t->pixels[i + 2];
  }
  CHECK(seen == t->seen);
  CHECK(coloured == 0);
  return std::move(*t);
}
struct Pixel {
  int grey, alpha;
  friend bool operator==(const Pixel&, const Pixel&) = default;
};
Pixel at(const PictureTile& t, std::uint32_t side, std::uint32_t x, std::uint32_t y) {
  const std::size_t i = (std::size_t{y} * side + x) * 4;
  return {t.pixels[i], t.pixels[i + 3]};
}
std::optional<FaultKind> refused(const ModelPicture& p, std::uint32_t across, std::uint32_t column, std::uint32_t row,
                                 std::uint32_t side) {
  const auto t = p.tile(across, column, row, side);
  return t ? std::nullopt : std::optional(t.error().kind);
}

}  // namespace

TEST_CASE("a model's picture: a square that faces the eye, pixel for pixel") {
  const Model m = of({square(1, 0)});
  const PictureTile t = drawn({m, std::nullopt, {}}, 1, 0, 0, 64);
  // Its box is as long as the picture from corner to corner, so a side takes 64 / sqrt(2) pixels: from 9.37 to 54.63.
  for (std::uint32_t y = 0; y < 64; ++y) {
    for (std::uint32_t x = 0; x < 64; ++x) {
      const auto part = [](std::uint32_t v) { return v < 9 || v > 54 ? 0 : v == 9 || v == 54 ? 1 : 2; };  // points of two
      const int points = part(x) * part(y);
      CAPTURE(x); CAPTURE(y);
      const Pixel p = at(t, 64, x, y);
      CHECK(std::abs(p.alpha - points * 255 / 4) <= 1);
      if (points > 0) CHECK(p.grey == 230);
    }
  }
  CHECK(t.seen == 46 * 46);
}

TEST_CASE("a model's picture: the steeper a triangle falls away from the eye, the darker it is") {
  const Model m = of({square(1, 0)});
  for (std::uint32_t turn = 0; turn < kEyeTurns; ++turn) {
    CAPTURE(turn);
    const PictureTile t = drawn({m, std::nullopt, {turn, 0}}, 1, 0, 0, 64);
    const double facing = std::abs(std::cos(turn * std::numbers::pi / 12));
    if (turn % 12 == 6) {
      CHECK(t.seen == 0);  // from its edge
      continue;
    }
    CHECK(std::abs(at(t, 64, 32, 32).grey - (45 + 185 * facing)) <= 1);  // from behind as from before
  }
}

TEST_CASE("a model's picture: every place of the model lies where the eye has to see it") {
  invented::Rng rng(1'900);
  const auto one = [&] { return static_cast<float>(static_cast<int>(rng() % 1'601) - 800) / 1'000.0f; };
  for (std::uint32_t turn = 0; turn < kEyeTurns; ++turn) {
    for (std::int32_t tilt = -kEyeTilts; tilt <= kEyeTilts; ++tilt) {
      const double a = turn * std::numbers::pi / 12, b = tilt * std::numbers::pi / 12;
      const double eye[] = {std::sin(a) * std::cos(b), std::sin(b), std::cos(a) * std::cos(b)};
      // In the game's axes "up" times "ahead" is "right", and it looks against the way to the eye.
      const double right[] = {-std::cos(a), 0, std::sin(a)};
      const double up[] = {-(eye[1] * right[2] - eye[2] * right[1]), -(eye[2] * right[0] - eye[0] * right[2]),
                           -(eye[0] * right[1] - eye[1] * right[0])};
      // Moved, and three times as large: it is the box that makes the picture.
      const Point p{one(), one(), one()};
      const auto moved = [](double x, double y, double z) {
        return Point{static_cast<float>(3 * x + 100), static_cast<float>(3 * y - 7), static_cast<float>(3 * z + 0.5)};
      };
      const Model m = of({speck(moved(1, 1, 1), 0.001f), speck(moved(-1, -1, -1), 0.001f), speck(moved(p.x, p.y, p.z), 0.12f)});
      const double x = (p.x * right[0] + p.y * right[1] + p.z * right[2]) / std::sqrt(3),
                   y = (p.x * up[0] + p.y * up[1] + p.z * up[2]) / std::sqrt(3);
      const PictureTile t = drawn({m, std::nullopt, {turn, tilt}}, 1, 0, 0, 128);
      double sum_x = 0, sum_y = 0, weight = 0;
      for (std::uint32_t v = 0; v < 128; ++v) {
        for (std::uint32_t u = 0; u < 128; ++u) {
          const int alpha = at(t, 128, u, v).alpha;
          sum_x += alpha * (u + 0.5), sum_y += alpha * (v + 0.5), weight += alpha;
        }
      }
      CAPTURE(turn); CAPTURE(tilt);
      REQUIRE(weight > 0);  // the two far specks are too small to be seen, but for a point now and then
      CHECK(sum_x / weight == doctest::Approx(64 + 64 * x).epsilon(0.03));
      CHECK(sum_y / weight == doctest::Approx(64 - 64 * y).epsilon(0.03));
    }
  }
}

TEST_CASE("a model's picture: what is nearer to the eye hides what is behind it") {
  // Two squares, and between them one that leans by 60 degrees.
  Model m = of({square(1, -4), square(1, 4)});
  m.meshes.push_back(mesh({{-1, -0.5f, -0.8660254f}, {1, -0.5f, -0.8660254f}, {1, 0.5f, 0.8660254f}, {-1, 0.5f, 0.8660254f}}, {0, 1, 2, 0, 2, 3}));
  const auto grey = [&](ModelEye eye) { return at(drawn({m, std::nullopt, eye}, 1, 0, 0, 64), 64, 32, 32).grey; };
  CHECK(grey({0, 0}) == 230);
  CHECK(grey({12, 0}) == 230);
  std::swap(m.meshes[0], m.meshes[2]);
  CHECK(grey({0, 0}) == 230);  // whichever stands first
  m.meshes[1] = square(1, -5);
  CHECK(std::abs(grey({0, 0}) - (45 + 185 / 2)) <= 1);  // the leaning one, now that nothing is before it
  CHECK(grey({12, 0}) == 230);
}

TEST_CASE("a model's picture: tiles are the pieces of one picture, whatever their size") {
  invented::Rng rng(1'901);
  const auto one = [&] { return static_cast<float>(static_cast<int>(rng() % 20'001) - 10'000) / 700.0f; };
  Model m = of({{}, {}});
  for (Model::Mesh& piece : m.meshes) {
    for (std::uint32_t i = 0; i < 90; ++i) {
      const Point p{one(), one(), one()};
      for (int c = 0; c < 3; ++c) piece.corners.push_back({p.x + one() / 4, p.y + one() / 4, p.z + one() / 4});
      piece.triangles.insert(piece.triangles.end(), {3 * i, 3 * i + 1, 3 * i + 2});
    }
  }
  const ModelPicture p(m, std::nullopt, {7, -2});
  const PictureTile whole = drawn(p, 1, 0, 0, 128);
  std::uint32_t seen = 0, wrong = 0;
  for (std::uint32_t row = 0; row < 4; ++row) {
    for (std::uint32_t column = 0; column < 4; ++column) {
      const PictureTile t = drawn(p, 4, column, row, 32);
      seen += t.seen;
      for (std::uint32_t y = 0; y < 32; ++y) {
        for (std::uint32_t x = 0; x < 32; ++x) {
          wrong += !(at(t, 32, x, y) == at(whole, 128, 32 * column + x, 32 * row + y));
        }
      }
    }
  }
  CHECK(wrong == 0);
  CHECK(seen == whole.seen);
  CHECK(seen > 1'000);
}

TEST_CASE("a model's picture: one piece alone, and what isn't there") {
  Model m = of({square(1, 0), square(0.01f, 3), {}});
  m.meshes[1].corners.push_back({500, 500, 500});  // that no triangle has
  m.meshes[2].corners = {{9, 9, 9}};
  CHECK(shape_box(m, std::nullopt) == Box{{-1, -1, 0}, {1, 1, 3}});
  CHECK(shape_box(m, 1) == Box{{-0.01f, -0.01f, 3}, {0.01f, 0.01f, 3}});
  CHECK_FALSE(shape_box(m, 2).has_value());
  CHECK_FALSE(shape_box(m, 3).has_value());
  CHECK_FALSE(shape_box({}, std::nullopt).has_value());
  CHECK(drawn({m, 1, {}}, 1, 0, 0, 64).seen == 46 * 46);  // as large as the large one
  for (const auto& [piece, eye] : {std::pair<std::size_t, ModelEye>{2, {}}, {3, {}}, {0, {kEyeTurns, 0}}, {0, {0, kEyeTilts + 1}},
                                   {0, {0, -kEyeTilts - 1}}, {0, {0, std::numeric_limits<std::int32_t>::max()}},
                                   {0, {0, std::numeric_limits<std::int32_t>::min()}}}) {
    CAPTURE(piece); CAPTURE(eye.turn); CAPTURE(eye.tilt);
    CHECK(drawn({m, piece, eye}, 1, 0, 0, 16).seen == 0);
  }
  // All in one place, or on one line: nothing to see, and no harm.
  CHECK(drawn({of({mesh({{1, 2, 3}, {1, 2, 3}, {1, 2, 3}}, {0, 1, 2})}), std::nullopt, {}}, 1, 0, 0, 16).seen == 0);
  CHECK(drawn({of({mesh({{0, 0, 0}, {1, 1, 0}, {2, 2, 0}}, {0, 1, 2})}), std::nullopt, {}}, 1, 0, 0, 16).seen == 0);
}

TEST_CASE("a model's picture: as large and as small as a number can be") {
  for (const float half : {std::numeric_limits<float>::max(), 1e30f, 1e-30f}) {
    CAPTURE(half);
    const Model m = of({square(half, half)});
    CHECK(drawn({m, std::nullopt, {}}, 1, 0, 0, 64).seen == 46 * 46);
  }
}

TEST_CASE("a model's picture: tiles that aren't in it, and a shape that takes too much work") {
  const Model m = of({square(1, 0)});
  const ModelPicture p(m, std::nullopt, {});
  CHECK(refused(p, 0, 0, 0, 16) == FaultKind::Malformed);
  CHECK(refused(p, 4, 4, 0, 16) == FaultKind::Malformed);
  CHECK(refused(p, 4, 0, 4, 16) == FaultKind::Malformed);
  CHECK(refused(p, 4, 0, 0, 0) == FaultKind::Malformed);
  CHECK(refused(p, 1u << 20, 0, 0, 2) == FaultKind::Malformed);
  CHECK(refused(p, 1u << 31, 0, 0, 1u << 31) == FaultKind::Malformed);
  CHECK(refused(p, 1u << 19, 0, 0, 2) == std::nullopt);
  Model layers = of({square(1, 0)});
  auto& t = layers.meshes[0].triangles;
  for (int i = 0; i < 11; ++i) t.insert(t.end(), t.begin(), t.begin() + static_cast<std::ptrdiff_t>(t.size()));
  CHECK(refused({layers, std::nullopt, {}}, 1, 0, 0, 256) == FaultKind::TooLarge);
  CHECK(refused({layers, std::nullopt, {}}, 1, 0, 0, 64) == std::nullopt);
}
