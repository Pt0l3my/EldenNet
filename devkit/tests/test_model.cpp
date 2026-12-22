#include <doctest.h>

#include <limits>
#include <optional>

#include "en/dk/model.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

std::vector<Point> corners(invented::Rng& rng, std::size_t n) {
  std::vector<Point> out;
  const auto one = [&] { return static_cast<float>(static_cast<std::int64_t>(rng() % 200'001) - 100'000) / 64.0f; };
  for (std::size_t i = 0; i < n; ++i) out.push_back({one(), one(), one()});
  return out;
}

std::vector<std::uint32_t> list(invented::Rng& rng, std::size_t triangles, std::size_t of) {
  std::vector<std::uint32_t> out;
  for (std::size_t i = 0; i < triangles * 3; ++i) out.push_back(static_cast<std::uint32_t>(rng() % of));
  return out;
}

Model good(const Bytes& bytes, const ModelLimits& limits = {}) {
  auto m = read_model(bytes, limits);
  if (!m) FAIL(describe(m.error()));
  return std::move(*m);
}
std::optional<FaultKind> refused(const Bytes& bytes, const ModelLimits& limits = {}) {
  const auto m = read_model(bytes, limits);
  return m ? std::nullopt : std::optional(m.error().kind);
}

// One mesh of four corners and one list of two triangles.
invented::ModelSpec plain() {
  invented::ModelSpec s;
  s.meshes.push_back({.corners = {{0, 0, 0}, {1, 0, 0}, {0, 2, 0}, {0, 0, 3}}, .sets = {{.numbers = {0, 1, 2, 2, 1, 3}}}});
  return s;
}
constexpr std::size_t kMeshAt = 0x80, kSetAt = kMeshAt + 48, kBufferAt = kSetAt + 32, kLayoutAt = kBufferAt + 32,
                      kListsAt = kLayoutAt + 16;

}  // namespace

TEST_CASE("model: corners and triangles of every mesh, wherever the position stands in a corner") {
  invented::Rng rng(300);
  for (int round = 0; round < 60; ++round) {
    invented::ModelSpec s;
    s.dummies = static_cast<std::uint32_t>(rng() % 3);
    s.materials = static_cast<std::uint32_t>(rng() % 4);
    s.bones = static_cast<std::uint32_t>(rng() % 3);
    s.version = round % 2 == 0 ? 0x2001a : 0x20014;
    s.box = {{-1, -2, -3}, {4, 5, 6}};
    for (std::size_t m = rng() % 5; m > 0; --m) {
      invented::Mesh mesh{.corners = corners(rng, 3 + rng() % 40)};
      mesh.before = static_cast<unsigned>(rng() % 3) * 4;
      mesh.after = static_cast<unsigned>(rng() % 5) * 4;
      mesh.four = rng() % 3 == 0;
      mesh.other_first = rng() % 3 == 0;
      for (std::size_t x = rng() % 3; x > 0; --x) {
        mesh.sets.push_back({.numbers = list(rng, rng() % 20, mesh.corners.size()), .bits = rng() % 2 == 0 ? 16u : 32u});
      }
      s.meshes.push_back(mesh);
    }
    const Model m = good(invented::model(s));
    CHECK(m.version == s.version);
    CHECK(m.box == s.box);
    REQUIRE(m.meshes.size() == s.meshes.size());
    for (std::size_t i = 0; i < m.meshes.size(); ++i) {
      CHECK_FALSE(m.meshes[i].fault);
      CHECK(m.meshes[i].corners == s.meshes[i].corners);
      std::vector<std::uint32_t> all;
      for (const auto& x : s.meshes[i].sets) all.insert(all.end(), x.numbers.begin(), x.numbers.end());
      CHECK(m.meshes[i].triangles == all);
    }
  }
}

TEST_CASE("model: a strip is taken apart, every second triangle turned, and starts again where it says so") {
  invented::ModelSpec s;
  invented::Rng rng(301);
  s.meshes.push_back({.corners = corners(rng, 9)});
  const std::uint32_t stop = 0xffff;
  s.meshes[0].sets = {{.numbers = {0, 1, 2, 3, 4, stop, 5, 6, 7, stop, stop, 8, 0}, .strip = true}};
  const std::vector<std::uint32_t> want = {0, 1, 2, 2, 1, 3, 2, 3, 4, 5, 6, 7};
  CHECK(good(invented::model(s)).meshes[0].triangles == want);
  // With numbers of 32 bits both ways of saying it are met.
  s.meshes[0].sets[0].bits = 32;
  CHECK(good(invented::model(s)).meshes[0].triangles == want);
  s.meshes[0].sets[0].numbers[5] = 0xffffffff;
  CHECK(good(invented::model(s)).meshes[0].triangles == want);
  // A number said twice makes no triangle and still turns the next.
  s.meshes[0].sets = {{.numbers = {0, 1, 2, 2, 3, 4}, .strip = true}};
  CHECK(good(invented::model(s)).meshes[0].triangles == std::vector<std::uint32_t>{0, 1, 2, 3, 2, 4});
  // Too short for one.
  s.meshes[0].sets = {{.numbers = {0, 1}, .strip = true}, {.numbers = {}, .strip = true}};
  CHECK(good(invented::model(s)).meshes[0].triangles.empty());
}

TEST_CASE("model: only the finest detail, and the header's width for a set that gives none") {
  invented::ModelSpec s = plain();
  auto& sets = s.meshes[0].sets;
  for (const std::uint32_t far : {0x0100'0000u, 0x0200'0000u, 0x8000'0000u}) {
    sets.push_back({.numbers = {0, 1, 2}, .flags = far});
  }
  sets.push_back({.numbers = {3, 2, 1}, .says_bits = false});
  const Model m = good(invented::model(s));
  CHECK(m.meshes[0].coarser_sets == 3);
  CHECK(m.meshes[0].triangles == std::vector<std::uint32_t>{0, 1, 2, 2, 1, 3, 3, 2, 1});
  s.bits = 0;
  const Model none = good(invented::model(s));
  REQUIRE(none.meshes[0].fault);
  CHECK(none.meshes[0].fault->kind == FaultKind::Unsupported);
  CHECK(none.meshes[0].corners.empty());
}

TEST_CASE("model: what is wrong with one mesh leaves the others") {
  invented::ModelSpec s = plain();
  s.meshes.push_back(s.meshes[0]);
  const Bytes whole = invented::model(s);
  constexpr std::size_t kSecondSet = 0x80 + 2 * 48 + 32, kSecondBuffer = 0x80 + 2 * 48 + 2 * 32 + 32;
  const auto second = [&](std::size_t at, std::uint64_t v, unsigned n) {
    Bytes b = whole;
    invented::set(b, at, v, n);
    const Model m = good(b);
    CHECK_FALSE(m.meshes[0].fault);
    CHECK(m.meshes[0].triangles.size() == 6);
    REQUIRE(m.meshes[1].fault);
    CHECK(m.meshes[1].corners.empty());
    CHECK(m.meshes[1].triangles.empty());
    return m.meshes[1].fault->kind;
  };
  CHECK(second(kSecondSet, 0x4000'0000, 4) == FaultKind::Unsupported);   // numbers packed another way
  CHECK(second(kSecondSet + 4, 2, 1) == FaultKind::Unsupported);         // neither a list nor a strip
  CHECK(second(kSecondSet + 8, 5, 4) == FaultKind::Malformed);           // not three a triangle
  CHECK(second(kSecondSet + 12, 0x7fffffff, 4) == FaultKind::Malformed); // numbers outside the data
  CHECK(second(kSecondSet + 24, 8, 4) == FaultKind::Unsupported);
  CHECK(second(kSecondBuffer + 4, 2, 4) == FaultKind::Malformed);        // no such layout
  CHECK(second(kSecondBuffer + 8, 8, 4) == FaultKind::Malformed);        // a corner too small for a position
  CHECK(second(kSecondBuffer + 12, 0xffffffff, 4) == FaultKind::TooLarge);
  CHECK(second(kSecondBuffer + 12, 5000, 4) == FaultKind::Malformed);    // more corners than there are
  CHECK(second(kSecondBuffer + 28, 0xfffffff0, 4) == FaultKind::Malformed);

  s.meshes[1].sets[0].numbers[3] = 4;  // one past the last corner
  Model m = good(invented::model(s));
  REQUIRE(m.meshes[1].fault);
  CHECK(m.meshes[1].fault->value == 4);
  CHECK(m.meshes[1].fault->bound == 4);
  s.meshes[1].sets[0].numbers[3] = 3;
  for (const float bad : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
    s.meshes[1].corners[2].y = bad;
    m = good(invented::model(s));
    REQUIRE(m.meshes[1].fault);
    CHECK(m.meshes[1].fault->kind == FaultKind::Malformed);
  }
}

TEST_CASE("model: a corner's layout that gives no position, or gives it another way") {
  const Bytes whole = invented::model(plain());
  const std::size_t members = kListsAt + 8;  // behind the lists of one set and one buffer
  const auto fault = [&](std::size_t at, std::uint64_t v) {
    Bytes b = whole;
    invented::set(b, at, v, 4);
    const Model m = good(b);
    REQUIRE(m.meshes[0].fault);
    return m.meshes[0].fault->kind;
  };
  CHECK(fault(members + 20 + 12, 3) == FaultKind::Unsupported);  // a normal, where the position was
  CHECK(fault(members + 20 + 16, 1) == FaultKind::Unsupported);  // a second position alone
  CHECK(fault(members + 20 + 8, 0x10) == FaultKind::Unsupported);
  CHECK(fault(members + 20 + 4, 4) == FaultKind::Malformed);     // it would reach past the corner
  CHECK(fault(members + 20 + 4, 0xfffffff8) == FaultKind::Malformed);
  CHECK(fault(kLayoutAt, 1000) == FaultKind::TooLarge);
  CHECK(fault(kLayoutAt + 12, 0xffffff00) == FaultKind::Malformed);
}

TEST_CASE("model: a file that is none, is cut short, or asks for too much") {
  const Bytes whole = invented::model(plain());
  CHECK(looks_like_model(whole));
  for (std::size_t n = 0; n < whole.size(); ++n) {
    CHECK(refused(Bytes(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(n))) == FaultKind::Malformed);
  }
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n) {
    Bytes b = whole;
    invented::set(b, at, v, n);
    return refused(b);
  };
  CHECK(with(0, 'G', 1) == FaultKind::Malformed);
  CHECK(with(6, 'B', 1) == FaultKind::Unsupported);
  CHECK(with(8, 0x2000f, 4) == FaultKind::Unsupported);
  CHECK(with(8, 0x30000, 4) == FaultKind::Unsupported);
  CHECK(with(0x10, 0xffffffff, 4) == FaultKind::Malformed);
  for (const unsigned at : {0x14u, 0x18u, 0x1cu, 0x20u, 0x24u, 0x50u, 0x54u}) {
    CHECK(with(at, 0xffffffff, 4) == FaultKind::TooLarge);
    CHECK(with(at, 4000, 4) == FaultKind::Malformed);
  }
  // The limits count all meshes together.
  invented::ModelSpec s = plain();
  s.meshes.push_back(s.meshes[0]);
  const Bytes two = invented::model(s);
  CHECK(refused(two, {.max_meshes = 1}) == FaultKind::TooLarge);
  CHECK(good(two, {.max_corners = 7}).meshes[1].fault->kind == FaultKind::TooLarge);
  CHECK_FALSE(good(two, {.max_corners = 8}).meshes[1].fault);
  CHECK(good(two, {.max_numbers = 11}).meshes[1].fault->kind == FaultKind::TooLarge);
  CHECK_FALSE(good(two, {.max_numbers = 12}).meshes[1].fault);
}
