#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <ostream>
#include <random>

#include "en/dk/model_view.hpp"
#include "en/dk/pixels.hpp"
#include "invented_map.hpp"

// Pictures and shapes made up here, and what is drawn of them.
using namespace en::dk;
using invented::Bytes;

namespace {

struct Rgb {
  int red, green, blue;
  friend bool operator==(const Rgb&, const Rgb&) = default;
};
constexpr std::uint16_t kRed = 0xF800, kGreen = 0x07E0, kBlue = 0x001F, kSand = 0xC5D0;
constexpr std::uint16_t kClear = 0xFFFF;  // here for a block with nothing in it

Rgb rgb(std::uint16_t c) { return {((c >> 11) * 510 + 31) / 62, ((c >> 5 & 63) * 510 + 63) / 126, ((c & 31) * 510 + 31) / 62}; }

// A picture of BC1 blocks, each of one colour, `across` to a row; behind them its smaller copies' blocks.
Bytes picture(std::uint32_t side, std::vector<std::uint16_t> blocks, std::uint32_t levels = 1) {
  invented::DdsSpec d{.width = side, .height = side, .levels = levels, .dxgi = 71};
  for (const std::uint16_t c : blocks) {
    for (const int b : {c & 255, c >> 8, c == kClear ? 255 : 0, c == kClear ? 255 : 0}) d.pixels.push_back(std::byte(b));
    d.pixels.insert(d.pixels.end(), 4, std::byte(c == kClear ? 255 : 0));
  }
  return invented::dds(d);
}

Rgb near(const Skin::Colour& c) {
  const auto n = [](float v) { return static_cast<int>(std::lround(v)); };
  return {n(c.colour[0]), n(c.colour[1]), n(c.colour[2])};
}
struct Got {
  Rgb colour;
  int alpha;
  friend bool operator==(const Got&, const Got&) = default;
  friend std::ostream& operator<<(std::ostream& s, const Got& g) {
    return s << g.colour.red << ' ' << g.colour.green << ' ' << g.colour.blue << ' ' << g.alpha;
  }
};
Got at(Skin& skin, std::uint32_t level, float across, float down) {
  std::uint64_t work = 1 << 20;
  Skin::Colour c;
  REQUIRE(skin.at(level, {across, down}, work, c));
  return {near(c), static_cast<int>(std::lround(c.alpha))};
}

// A square across the z axis, from -half to half each way, with a picture `times` across and down it.
Model::Mesh square(float half, float z, float times = 1) {
  Model::Mesh m;
  m.corners = {{-half, -half, z}, {half, -half, z}, {half, half, z}, {-half, half, z}};
  m.triangles = {0, 1, 2, 0, 2, 3};
  m.spots = {{0, times}, {times, times}, {times, 0}, {0, 0}};
  return m;
}
Model of(std::vector<Model::Mesh> meshes) {
  Model m;
  m.meshes = std::move(meshes);
  return m;
}
using Which = std::vector<std::optional<std::uint32_t>>;

constexpr std::uint32_t kSide = 64;
// Of a square from -1 to 1 whose box fills the picture from corner to corner: the pixel at a place on it, seen from +z,
// where x grows to the left.
Got pixel(const PictureTile& t, double x, double y) {
  const auto place = [](double v) { return static_cast<std::size_t>((v / std::numbers::sqrt2 + 1) * kSide / 2); };
  const std::uint8_t* const p = t.pixels.data() + (place(-y) * kSide + place(-x)) * 4;
  return {{p[0], p[1], p[2]}, p[3]};
}
PictureTile drawn(const Model& m, ModelLook look, ModelEye eye = {}) {
  auto t = ModelPicture(m, std::nullopt, eye, look).tile(1, 0, 0, kSide);
  if (!t) FAIL(describe(t.error()));
  return std::move(*t);
}
constexpr Rgb kClay{230, 230, 230};  // clay that faces the eye

}  // namespace

TEST_CASE("a skin: the colour between the pixels around a spot, and past the edges") {
  const Bytes file = picture(8, {kRed, kGreen, kBlue, kClear});
  const auto image = read_dds(file);
  REQUIRE(image);
  Skin skin(*image);
  CHECK(skin.levels() == 1);
  CHECK(skin.width() == 8);
  CHECK(skin.height() == 8);
  const Got red{{255, 0, 0}, 255}, mixed{{128, 128, 0}, 255};
  for (const auto& [across, down] : {std::pair{0.25f, 0.25f}, {1.25f, 0.25f}, {-0.75f, 7.25f}, {0.25f, -3.75f}}) {
    CAPTURE(across); CAPTURE(down);
    CHECK(at(skin, 0, across, down) == red);
  }
  CHECK(at(skin, 0, 0.75f, 0.25f) == Got{{0, 255, 0}, 255});
  CHECK(at(skin, 0, 0.5f, 0.25f) == mixed);
  CHECK(at(skin, 0, 0, 0.25f) == mixed);  // past the edge the picture begins again
  CHECK(at(skin, 0, 1, 0.25f) == mixed);
  CHECK(at(skin, 0, -5, 0.25f) == mixed);
  CHECK(at(skin, 0, 0.25f, 0.5f) == Got{{128, 0, 128}, 255});
  // What is clear takes nothing from the colour beside it.
  CHECK(at(skin, 0, 0.5f, 0.75f) == Got{{0, 0, 255}, 128});
  CHECK(at(skin, 0, 0.75f, 0.75f).alpha == 0);
  // No number at all is as good as the beginning.
  for (const float odd : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1e30f, -1e-30f}) {
    CHECK(at(skin, 0, odd, 0.25f) == mixed);
  }
}

TEST_CASE("a skin: its smaller copies, and what unpacking costs") {
  std::vector<std::uint16_t> blocks(32 * 32, kRed);
  blocks.insert(blocks.end(), 16 * 16, kGreen);  // 64 a side
  blocks.insert(blocks.end(), 8 * 8, kBlue);
  const Bytes file = picture(128, blocks, 3);
  const auto image = read_dds(file);
  REQUIRE(image);
  Skin skin(*image);
  REQUIRE(skin.levels() == 3);
  CHECK(at(skin, 0, 0.3f, 0.3f).colour == rgb(kRed));
  CHECK(at(skin, 1, 0.3f, 0.3f).colour == rgb(kGreen));
  CHECK(at(skin, 2, 0.3f, 0.3f).colour == rgb(kBlue));
  CHECK(at(skin, 9, 0.3f, 0.3f).colour == rgb(kBlue));
  CHECK(skin.bytes() == (64 * 64 + 64 * 64 + 32 * 32) * 4);
  skin.let_go();
  CHECK(skin.bytes() == 0);
  std::uint64_t work = 64 * 64 * 3 - 1;
  Skin::Colour c;
  CHECK(skin.at(0, {0.25f, 0.25f}, work, c));
  CHECK(work == 64 * 64 * 2 - 1);
  CHECK(skin.at(0, {0.3f, 0.2f}, work, c));  // the same patch
  CHECK(work == 64 * 64 * 2 - 1);
  CHECK_FALSE(skin.at(0, {0.5f, 0.5f}, work, c));  // the three others
  CHECK(work == 0);
  CHECK(skin.at(0, {0.25f, 0.25f}, work, c));  // that one is still there

  const Bytes other = invented::dds({.width = 8, .height = 8, .dxgi = 80, .pixels = Bytes(32)});
  const auto grey = read_dds(other);
  REQUIRE(grey);
  Skin none(*grey);
  CHECK(none.levels() == 0);
  CHECK(none.width() == 0);
  work = 1000;
  CHECK_FALSE(none.at(0, {}, work, c));
}

TEST_CASE("a skin: each pixel's middle has the picture's own colour") {
  std::mt19937 random(11);
  invented::DdsSpec d{.width = 148, .height = 76, .dxgi = 71};  // no whole number of patches
  d.pixels.resize(37 * 19 * 8);
  for (std::byte& b : d.pixels) b = std::byte(random() & 255);
  const Bytes file = invented::dds(d);
  const auto image = read_dds(file);
  REQUIRE(image);
  const auto pixels = to_rgba(*image);
  REQUIRE(pixels);
  Skin skin(*image);
  int wrong = 0;
  for (std::uint32_t y = 0; y < 76; ++y) {
    for (std::uint32_t x = 0; x < 148; ++x) {
      std::uint64_t work = 1 << 20;
      Skin::Colour c;
      REQUIRE(skin.at(0, {(static_cast<float>(x) + 0.5f) / 148, (static_cast<float>(y) + 0.5f) / 76}, work, c));
      const std::uint8_t* const p = pixels->data() + (std::size_t{y} * 148 + x) * 4;
      wrong += std::abs(c.alpha - p[3]) > 0.1f;
      for (std::size_t i = 0; i < 3 && p[3] != 0; ++i) wrong += std::abs(c.colour[i] - p[i]) > 0.1f;
    }
  }
  CHECK(wrong == 0);
}

TEST_CASE("a model's colours: from pictures at hand") {
  std::vector<Bytes> pictures{picture(8, {kRed, kRed, kRed, kRed}), Bytes(99)};
  const Which which{0, std::nullopt, 1, 7, 0};
  const ModelColours c(std::move(pictures), which);
  using enum ColourEnd;
  const std::vector<ColourEnd> want{Found, NoColour, BrokenImage, NoColour, Found};
  CHECK(std::ranges::equal(c.ends(), want));
  CHECK(c.of(0) != nullptr);
  CHECK(c.of(0) == c.of(4));
  for (const std::size_t none : {1, 2, 3, 5}) CHECK(c.of(none) == nullptr);
  CHECK(ModelColours().of(0) == nullptr);
}

TEST_CASE("a coloured model: the picture lies where the corners say, and begins again") {
  const ModelColours four({picture(8, {kRed, kGreen, kBlue, kSand})}, Which{0});
  const Model once = of({square(1, 0)}), twice = of({square(1, 0, 2)});
  const PictureTile a = drawn(once, {nullptr, &four}), b = drawn(twice, {nullptr, &four});
  const auto want = [](double x, double y) {  // of the four, from the top left
    return x < 0 ? (y > 0 ? kRed : kBlue) : (y > 0 ? kGreen : kSand);
  };
  for (const double x : {-0.75, -0.25, 0.25, 0.75}) {
    for (const double y : {-0.75, -0.25, 0.25, 0.75}) {
      CAPTURE(x); CAPTURE(y);
      if (std::abs(x) > 0.5 && std::abs(y) > 0.5) CHECK(pixel(a, x, y) == Got{rgb(want(x, y)), 255});
      const auto half = [](double v) { return (v > 0 ? v - 0.5 : v + 0.5); };  // a square's own middle
      CHECK(pixel(b, x, y) == Got{rgb(want(half(x), half(y))), 255});
    }
  }
  CHECK(pixel(a, 1.2, 0).alpha == 0);
  // From behind it is the same picture, seen from its other side.
  const PictureTile back = drawn(once, {nullptr, &four}, {kEyeTurns / 2, 0});
  CHECK(pixel(back, 0.75, 0.75) == Got{rgb(kRed), 255});
  CHECK(pixel(back, -0.75, -0.75) == Got{rgb(kSand), 255});
}

TEST_CASE("a coloured model: darker where it leans away, and clay where it has no colours") {
  Model m = of({square(1, 0), square(0.5f, 0.1f)});
  const ModelColours sand({picture(8, {kSand, kSand, kSand, kSand})}, Which{0, std::nullopt});
  PictureTile t = drawn(m, {nullptr, &sand});
  CHECK(t.pixels == drawn(m, {nullptr, &sand}).pixels);
  CHECK(pixel(t, 0, 0) == Got{kClay, 255});
  CHECK(pixel(t, 0.8, 0) == Got{rgb(kSand), 255});
  m.meshes[1].spots.clear();  // a piece without spots needs none when it has no picture
  CHECK(t.pixels == drawn(m, {nullptr, &sand}).pixels);
  // Turned by a third of a right angle.
  const Model alone = of({square(1, 0)});
  const ModelColours one({picture(8, {kSand, kSand, kSand, kSand})}, Which{0});
  static_assert(kEyeTurns == 24);
  const Got got = pixel(drawn(alone, {nullptr, &one}, {2, 0}), 0, 0);
  const double light = 0.4 + 0.6 * std::cos(std::numbers::pi / 6);
  const Rgb full = rgb(kSand);
  CHECK(std::abs(got.colour.red - full.red * light) <= 1);
  CHECK(std::abs(got.colour.green - full.green * light) <= 1);
  CHECK(std::abs(got.colour.blue - full.blue * light) <= 1);
}

TEST_CASE("a coloured model: what the picture leaves clear isn't there") {
  const Which both{0, std::nullopt};
  const Model m = of({square(1, 0.1f), square(0.9f, 0)});
  const ModelColours half({picture(8, {kRed, kClear, kClear, kRed})}, both);
  const PictureTile t = drawn(m, {nullptr, &half});
  CHECK(pixel(t, -0.5, 0.5) == Got{rgb(kRed), 255});
  CHECK(pixel(t, 0.5, 0.5) == Got{kClay, 255});  // the one behind it
  CHECK(pixel(t, 0.96, 0.5).alpha == 0);
  CHECK(pixel(t, 0.5, -0.5) == Got{rgb(kRed), 255});
  // One that would be clear everywhere is drawn whole.
  const ModelColours clear({picture(8, {kClear, kClear, kClear, kClear})}, both);
  const PictureTile whole = drawn(m, {nullptr, &clear});
  CHECK(pixel(whole, 0.5, 0.5) == Got{{0, 0, 0}, 255});
  CHECK(pixel(whole, 0.96, 0.5).alpha == 255);
}

TEST_CASE("a coloured model: the copy of the picture that is as fine as what is drawn") {
  std::vector<std::uint16_t> blocks;
  for (const auto& [side, colour] : {std::pair{64, kRed}, {32, kGreen}, {16, kBlue}, {8, kSand}}) {  // 256 pixels a side
    blocks.insert(blocks.end(), std::size_t(side) * std::size_t(side), colour);
  }
  const ModelColours c({picture(256, blocks, 4)}, Which{0});
  const Model m = of({square(1, 0)});
  const ModelPicture p(m, std::nullopt, {}, {nullptr, &c});
  // The square is 90.5 points across at first: 2.8 of the picture's to one, then 1.4, 0.7.
  for (const auto& [across, want] : {std::pair{1u, kGreen}, {2u, kRed}, {4u, kRed}}) {
    CAPTURE(across);
    const auto t = p.tile(across, across / 2, across / 2, kSide);
    REQUIRE(t);
    const std::uint8_t* const q = t->pixels.data() + (std::size_t{kSide} * 20 + 20) * 4;
    CHECK(Rgb{q[0], q[1], q[2]} == rgb(want));
  }
  const auto small = p.tile(1, 0, 0, 16);  // 11 to one
  REQUIRE(small);
  const std::uint8_t* const q = small->pixels.data() + (16 * 8 + 8) * 4;
  CHECK(Rgb{q[0], q[1], q[2]} == rgb(kSand));
}

TEST_CASE("a coloured model: a tile unpacks only so much") {
  // Triangles that lie at another place each of a picture with 67 million pixels.
  constexpr std::uint32_t kLarge = 8192;
  invented::DdsSpec d{.width = kLarge, .height = kLarge, .dxgi = 71};
  d.pixels.resize(std::size_t{kLarge} * kLarge / 2);
  const ModelColours c({invented::dds(d)}, Which{0});
  REQUIRE(c.of(0) != nullptr);
  std::mt19937 random(5);
  const auto many = [&](std::uint32_t cells) {
    Model::Mesh m;
    for (std::uint32_t i = 0; i < cells * cells; ++i) {
      const float x = static_cast<float>(i % cells), y = static_cast<float>(i / cells);
      const Spot spot{static_cast<float>(random() % 128) / 128 + 0.004f, static_cast<float>(random() % 128) / 128 + 0.004f};
      for (const Point p : {Point{x, y, 0}, {x + 1, y, 0}, {x, y + 1, 0}}) {
        m.triangles.push_back(static_cast<std::uint32_t>(m.corners.size()));
        m.corners.push_back(p), m.spots.push_back(spot);
      }
    }
    return of({m});
  };
  const Model few = many(20), most = many(120);
  CHECK(ModelPicture(few, std::nullopt, {}, {nullptr, &c}).tile(1, 0, 0, 256));
  const auto t = ModelPicture(most, std::nullopt, {}, {nullptr, &c}).tile(1, 0, 0, 256);
  REQUIRE_FALSE(t);
  CHECK(t.error().kind == FaultKind::TooLarge);
  // What one tile leaves unpacked goes when the next begins, once it is too much.
  CHECK(c.of(0)->bytes() > ModelColours::kMostUnpacked);
  CHECK(ModelPicture(few, std::nullopt, {}, {nullptr, &c}).tile(1, 0, 0, 256));
  CHECK(c.of(0)->bytes() < ModelColours::kMostUnpacked);
}

TEST_CASE("a model's normals: what was round looks round, and an edge stays one") {
  constexpr std::uint32_t kAround = 24, kDown = 12;
  Model::Mesh ball;
  for (std::uint32_t d = 0; d <= kDown; ++d) {
    for (std::uint32_t a = 0; a < kAround; ++a) {
      const double lat = std::numbers::pi * d / kDown, turn = 2 * std::numbers::pi * a / kAround;
      ball.corners.push_back({static_cast<float>(std::sin(lat) * std::cos(turn)), static_cast<float>(std::cos(lat)),
                              static_cast<float>(std::sin(lat) * std::sin(turn))});
    }
  }
  for (std::uint32_t d = 0; d < kDown; ++d) {
    for (std::uint32_t a = 0; a < kAround; ++a) {
      const std::uint32_t p = d * kAround + a, q = d * kAround + (a + 1) % kAround;
      for (const std::uint32_t n : {p, q, p + kAround, q, q + kAround, p + kAround}) ball.triangles.push_back(n);
    }
  }
  const Model round = of({ball});
  const ModelNormals normals = model_normals(round);
  REQUIRE(normals.size() == 1);
  REQUIRE(normals[0].size() == ball.triangles.size());
  double worst = 1;
  for (std::size_t i = 0; i < ball.triangles.size(); ++i) {
    const Point &n = normals[0][i], &p = ball.corners[ball.triangles[i]];  // of a ball the corner itself is the normal
    const auto t = i / 3 * 3;
    const auto same = [&](std::size_t x, std::size_t y) { return ball.corners[ball.triangles[t + x]] == ball.corners[ball.triangles[t + y]]; };
    if (same(0, 1) || same(1, 2) || same(0, 2)) continue;  // no triangle at all: those at the ends
    worst = std::min(worst, std::abs(double{n.x} * p.x + double{n.y} * p.y + double{n.z} * p.z));
  }
  CHECK(worst > std::cos(std::numbers::pi / 20));

  // A box of six sides that share their corners: each side stays flat, and its picture is what it was without normals.
  Model::Mesh box;
  for (int i = 0; i < 8; ++i) {
    box.corners.push_back({(i & 1) != 0 ? 1.0f : -1.0f, (i & 2) != 0 ? 0.6f : -0.6f, (i & 4) != 0 ? 0.3f : -0.3f});
  }
  box.triangles = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
  const Model edges = of({box});
  const ModelNormals flat = model_normals(edges);
  const PictureTile a = drawn(edges, {}, {3, 2}), b = drawn(edges, {&flat, nullptr}, {3, 2});
  int apart = 0;
  for (std::size_t i = 0; i < a.pixels.size(); ++i) apart = std::max(apart, std::abs(a.pixels[i] - b.pixels[i]));
  CHECK(apart <= 1);

  // The ball in one piece: along its middle no step from pixel to pixel is larger than a real ball's, but for the rim.
  const PictureTile smooth = drawn(round, {&normals, nullptr}), faceted = drawn(round, {});
  const auto largest = [](const PictureTile& t) {
    int most = 0;
    for (std::size_t x = 24; x < 40; ++x) {
      const std::size_t i = (kSide / 2 * std::size_t{kSide} + x) * 4;
      most = std::max(most, std::abs(t.pixels[i] - t.pixels[i - 4]));
    }
    return most;
  };
  CHECK(largest(smooth) <= 6);
  CHECK(largest(faceted) > 6);
}

TEST_CASE("a model's normals: corners where too many meet, and shapes with nothing in them") {
  Model::Mesh fan;  // 100 triangles around one corner, each leaning a little more than the last
  fan.corners.push_back({0, 0, 0});
  for (int i = 0; i <= 100; ++i) {
    const double a = i * std::numbers::pi / 50;
    fan.corners.push_back({static_cast<float>(std::cos(a)), static_cast<float>(std::sin(a)), 0.2f});
  }
  for (std::uint32_t i = 1; i <= 100; ++i) fan.triangles.insert(fan.triangles.end(), {0, i, i + 1});
  Model::Mesh none;
  Model::Mesh line;  // no triangle, but three corners in a row, and three at one place
  line.corners = {{0, 0, 0}, {1, 1, 1}, {2, 2, 2}};
  line.triangles = {0, 1, 2, 1, 1, 1};
  const ModelNormals n = model_normals(of({fan, none, line}));
  REQUIRE(n.size() == 3);
  CHECK(n[1].empty());
  REQUIRE(n[2].size() == 6);
  for (const Point& p : n[2]) CHECK(p == Point{0, 0, 0});
  REQUIRE(n[0].size() == 300);
  // At the middle each keeps its own: the way of a triangle leans outwards by 11 degrees.
  CHECK(std::abs(n[0][0].z) < 0.99f);
  CHECK(std::abs(n[0][0].x) > 0.15f);
  for (const Point& p : n[0]) CHECK(std::abs(std::hypot(p.x, p.y, p.z) - 1) < 1e-5);
}
