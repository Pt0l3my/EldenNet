#include <doctest.h>

#include <algorithm>
#include <optional>

#include "en/dk/placement.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

Placement good(const Bytes& bytes, const PlacementLimits& limits = {}) {
  auto p = read_placement(bytes, limits);
  if (!p) FAIL(describe(p.error()));
  return std::move(*p);
}
std::optional<FaultKind> refused(const Bytes& bytes, const PlacementLimits& limits = {}) {
  const auto p = read_placement(bytes, limits);
  return p ? std::nullopt : std::optional(p.error().kind);
}

invented::PlacementSpec some(invented::Rng& rng, std::size_t models, std::size_t parts) {
  invented::PlacementSpec s;
  for (std::size_t i = 0; i < models; ++i) {
    s.models.push_back({static_cast<std::uint32_t>(rng() % 6), "x" + std::to_string(100'000 + i)});
  }
  const auto one = [&] { return static_cast<float>(static_cast<std::int64_t>(rng() % 20'001) - 10'000) / 16.0f; };
  for (std::size_t i = 0; i < parts; ++i) {
    s.parts.push_back({static_cast<std::uint32_t>(rng() % 14), static_cast<std::int32_t>(rng() % (models + 1)) - 1,
                       {one(), one(), one()}, {one(), one(), one()}, {1, one(), 1}, static_cast<std::uint32_t>(rng()),
                       rng() % 4 != 0, std::nullopt});
    if (rng() % 3 != 0) {
      Placement::Character c{static_cast<std::int32_t>(rng()), static_cast<std::int32_t>(rng()), rng() % 8 == 0};
      c.cramped = !s.parts.back().block || rng() % 4 == 0;
      if (!c.cramped) std::ranges::generate(c.groups, [&] { return static_cast<std::uint32_t>(rng()); });
      s.parts.back().character = c;
    }
  }
  return s;
}

}  // namespace

TEST_CASE("placement: the models and every part, whatever lists stand around them") {
  invented::Rng rng(310);
  for (int round = 0; round < 40; ++round) {
    invented::PlacementSpec s = some(rng, rng() % 6, rng() % 30);
    s.parts_first = round % 2 == 1;
    s.others = static_cast<std::uint32_t>(rng() % 4);
    s.version = 73 + static_cast<std::uint32_t>(round / 2 % 2);
    const Placement p = good(invented::placement(s));
    CHECK(p.version == s.version);
    REQUIRE(p.models.size() == s.models.size());
    for (std::size_t i = 0; i < s.models.size(); ++i) {
      CHECK(p.models[i].type == s.models[i].type);
      CHECK(p.models[i].name == s.models[i].name);
    }
    REQUIRE(p.parts.size() == s.parts.size());
    for (std::size_t i = 0; i < s.parts.size(); ++i) {
      const Placement::Part& have = p.parts[i];
      const invented::PlacedPart& want = s.parts[i];
      CHECK(have.type == want.type);
      CHECK(have.model == want.model);
      CHECK(have.position == want.position);
      CHECK(have.turn == want.turn);
      CHECK(have.scale == want.scale);
      CHECK(have.entity == (want.block ? want.entity : 0));
      CHECK(have.character == (want.type == 2 || want.type == 10 ? want.character : std::nullopt));
    }
  }
}

TEST_CASE("placement: a file that is none, is cut short, goes in a circle or asks for too much") {
  invented::Rng rng(311);
  invented::PlacementSpec s = some(rng, 3, 5);
  s.parts[4].type = 10;
  s.parts[4].character = {21'000'000, 100'001'000, false};
  const Bytes whole = invented::placement(s);
  CHECK(looks_like_placement(whole));
  // The last record ends the file with a character's block of 24 bytes; the reader takes twenty of them.
  for (std::size_t n = 0; n < whole.size() - 4; ++n) {
    CHECK(refused(Bytes(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(n))) == FaultKind::Malformed);
  }
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n) {
    Bytes b = whole;
    invented::set(b, at, v, n);
    return refused(b);
  };
  constexpr std::size_t kList = 0x10, kPlaces = kList + 0x10, kNext = kPlaces + 3 * 8;
  CHECK(with(0, 'N', 1) == FaultKind::Malformed);
  CHECK(with(4, 2, 4) == FaultKind::Unsupported);
  CHECK(with(0x0c, 1, 1) == FaultKind::Unsupported);
  CHECK(with(kList, 74, 4) == std::nullopt);
  CHECK(with(kList, 75, 4) == FaultKind::Unsupported);  // its characters' models are no character's
  // A caller may ask for a version nobody checked, and learns which one it is either way.
  Bytes later = whole;
  invented::set(later, kList, 75, 4);
  CHECK(placement_version(later) == 75);
  const Placement tried = good(later, {.any_version = true});
  CHECK(tried.version == 75);
  CHECK(tried.parts.size() == s.parts.size());
  CHECK(tried.parts[4].character == s.parts[4].character);
  CHECK(placement_version(whole) == 73);
  CHECK(placement_version(Bytes(whole.begin(), whole.begin() + 0x12)) == 0);
  later[0] = std::byte{'N'};
  CHECK(placement_version(later) == 0);
  CHECK(with(kList + 4, 0, 4) == FaultKind::Malformed);
  CHECK(with(kList + 4, 0xffffffff, 4) == FaultKind::Malformed);
  CHECK(with(kList + 8, 0, 8) == FaultKind::Malformed);                  // the models' list has another name: none is there
  CHECK(with(kPlaces, whole.size() - 8, 8) == FaultKind::Malformed);     // a record that reaches past the end
  CHECK(with(kPlaces, 0xffffffffffffff00, 8) == FaultKind::Malformed);
  CHECK(with(kNext, 0, 8) == FaultKind::Malformed);                      // the parts are never reached
  CHECK(with(kNext, kList, 8) == FaultKind::Malformed);                  // back to itself
  CHECK(with(kNext, 0xfffffffffffffff8, 8) == FaultKind::Malformed);
  CHECK(refused(whole, {.max_models = 2}) == FaultKind::TooLarge);
  CHECK(refused(whole, {.max_parts = 4}) == FaultKind::TooLarge);
  CHECK(good(whole, {.max_name = 2}).models[0].name.size() == 2);

  // In a version nobody checked, any fault may be the version's.
  s.version = 72;
  const Bytes older = invented::placement(s);
  CHECK(refused(Bytes(older.begin(), older.end() - 5)) == FaultKind::Unsupported);
  CHECK(refused(Bytes(older.begin(), older.end() - 5), {.any_version = true}) == FaultKind::Malformed);
  s.version = 73;

  // A part that names a model there is none of.
  s.parts[1].model = 3;
  CHECK(refused(invented::placement(s)) == FaultKind::Malformed);
  s.parts[1].model = -2;
  CHECK(refused(invented::placement(s)) == FaultKind::Malformed);
}

TEST_CASE("placement: a version nobody checked is read when the file bears the form out by itself") {
  invented::PlacementSpec s;
  s.models = {{0, "m000001"}, {2, "c1230"}, {0, "m000002"}, {2, "c0000"}};
  s.parts = {{0, 0}, {2, 1}, {0, 2}, {10, 3}, {2, 1}, {0, 0}};
  s.parts[1].character = {12'300'000, 100'001'000, false};
  for (const std::uint32_t version : {51u, 72u, 73u, 74u, 75u}) {
    CAPTURE(version);
    const bool known = version == 73 || version == 74;
    s.version = version;
    const Placement p = good(invented::placement(s));
    CHECK(p.version == version);
    CHECK(p.borne_out());
    CHECK(p.characters == 2);
    CHECK(p.parts[1].character == s.parts[1].character);
    // Each of the three signs alone is enough to refuse it. In a known version they are only counted.
    const auto told = [&](const invented::PlacementSpec& other) {
      const Bytes bytes = invented::placement(other);
      CHECK(refused(bytes) == (known ? std::nullopt : std::optional(FaultKind::Unsupported)));
      const Placement any = good(bytes, {.any_version = true});
      CHECK_FALSE(any.borne_out());
      CHECK(any.parts.size() == s.parts.size());
      return any;
    };
    auto other = s;
    other.model_off = 1;
    CHECK(told(other).models_amiss == 1);
    other = s, other.part_off = 0xffffffff;
    CHECK(told(other).parts_amiss == 1);
    other = s, other.parts[1].model = 2, other.parts[4].model = -1;
    CHECK(told(other).strange == 2);
    other = s, other.models[1].name = "c12";  // of its three characters two stand with this model
    CHECK(told(other).strange == 2);
  }
  // One list of another version among known ones counts as such a file.
  s.version = 73, s.part_off = 1;
  Bytes mixed = invented::placement(s);
  CHECK_FALSE(refused(mixed));
  const std::size_t next = 0x10 + 0x10 + 4 * 8;  // the first list's last place names the second list's
  std::size_t second = 0;
  for (std::size_t i = 0; i < 8; ++i) second |= std::to_integer<std::size_t>(mixed[next + i]) << 8 * i;
  invented::set(mixed, second, 66, 4);
  CHECK(refused(mixed) == FaultKind::Unsupported);
}
