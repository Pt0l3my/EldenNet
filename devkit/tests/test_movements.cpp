#include <doctest.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/movements.hpp"
#include "en/dk/paths.hpp"
#include "invented_game.hpp"
#include "invented_movements.hpp"

// Bodies, tables and movements made up here.
using namespace en::dk;
using invented::Bytes;
using Said = Movement::Entry;

namespace {

struct Named {
  std::string name;
  Bytes bytes;
  std::int32_t id = 0;
};

Bytes binder(std::vector<Named> files) {
  invented::BinderSpec b;
  b.form = 0x76;  // with numbers
  for (Named& f : files) b.files.push_back({f.id, f.name, std::move(f.bytes), false});
  return invented::binder(b);
}
Named moves(const std::string& name, std::uint32_t number, std::uint32_t pictures) {
  return {"x\\one\\hkx\\" + name + ".hkx", invented::movement(pictures), static_cast<std::int32_t>(1'000'000'000 + number)};
}
Named table(const std::string& name, const std::vector<invented::TableEntry>& entries) {
  return {"x\\one\\tae\\" + name + ".tae", invented::movement_table(entries), 5'000'000};
}
Movements find(invented::Game& game, std::uint16_t body, const std::vector<std::uint32_t>& wanted) {
  const auto got = find_movements(game.open(), body, wanted);
  REQUIRE(got);
  REQUIRE(got->found.size() == wanted.size());
  return *got;
}

}  // namespace

TEST_CASE("movements: where a body's lie, by its number") {
  CHECK(character_movements_path(0, 0) == "/chr/c0000.anibnd.dcx");
  CHECK(character_movements_path(2160, 1) == "/chr/c2160_div00.anibnd.dcx");
  CHECK(character_movements_path(2160, 100) == "/chr/c2160_div99.anibnd.dcx");
  CHECK(character_movements_path(0, 101) == "/chr/c0000_a00_hi.anibnd.dcx");
  CHECK(character_movements_path(0, 103) == "/chr/c0000_a00_lo.anibnd.dcx");
  CHECK(character_movements_path(0, 104) == "/chr/c0000_a000_hi.anibnd.dcx");
  CHECK(character_movements_path(0, 107) == "/chr/c0000_a0x.anibnd.dcx");
  CHECK(character_movements_path(0, 110) == "/chr/c0000_a3x.anibnd.dcx");
  CHECK(character_movements_path(0, 126) == "/chr/c0000_a9xx.anibnd.dcx");
  std::vector<std::string> all;
  for (std::uint8_t p = 0; p < kMovementPlaces; ++p) all.push_back(character_movements_path(7, p));
  std::sort(all.begin(), all.end());
  CHECK(std::adjacent_find(all.begin(), all.end()) == all.end());
}

TEST_CASE("movements: a file's number and a table's set, by their names") {
  CHECK(movement_number("x\\a\\b\\a000_005010.hkx") == 5'010u);
  CHECK(movement_number("A320_005010.HKX") == 320'005'010u);
  CHECK(movement_number("x/a12_3456.hkx") == 12'003'456u);
  for (const char* no : {"", "a", "a320", "a320_", "a320_005010", "a320_005010.hkxs", "a3_005010.hkx", "a3200_005010.hkx",
                         "a320_0050100.hkx", "a320_501.hkx", "b320_005010.hkx", "a320_005010.tae", "skeleton.hkx"}) {
    CAPTURE(no);
    CHECK_FALSE(movement_number(no));
  }
  CHECK(movement_table_set("x\\t\\a320.tae") == 320u);
  CHECK(movement_table_set("a00.TAE") == 0u);
  CHECK(movement_table_set("c2160.tae") == 0u);
  for (const char* no : {"", "a.tae", "a1.tae", "a1234.tae", "c216.tae", "a320.hkx", "a320.tae.x"}) {
    CAPTURE(no);
    CHECK_FALSE(movement_table_set(no));
  }
}

TEST_CASE("movements: which of those asked for a body has, and how long they last") {
  invented::Game game;
  game.put(character_movements_path(2'160, 0),
           binder({table("a00", {{5'010}, {5'011}, {5'012, 0, true, 5'010}, {5'013, 1, false, 5'011}, {9'000}}),
                   moves("a000_005010", 5'010, 31), moves("a000_009000", 9'000, 301), {"skeleton.hkx", Bytes(40), 1}}));
  game.put(character_movements_path(2'160, 3), binder({moves("a000_005011", 5'011, 61), moves("a000_009001", 4, 10)}));

  const Movements got = find(game, 2'160, {5'010, 5'011, 5'012, 5'013, 5'014});
  CHECK(got.found == std::vector<Movement>{{5'010, true, Said::Own, 1'000, false},
                                           {5'011, true, Said::Own, 2'000, false},
                                           {5'012, false, Said::Takes, 1'000, true},
                                           {5'013, false, Said::Another, 2'000, true},
                                           {5'014, false, Said::None, std::nullopt, false}});
  CHECK(got.binders == 2);
  CHECK(got.split == 1);
  CHECK(got.by_set == 0);
  CHECK(got.unread == 0);
  CHECK(got.files == 4);
  CHECK(got.agree == 3);  // one has another number in the binder
  CHECK(got.tables == 1);
  CHECK(got.tables_amiss == 0);
  CHECK(got.entries == 5);
  CHECK(got.looked == 4);
  CHECK(got.silent == 0);
}

TEST_CASE("movements: the sets of a body that is split by them") {
  invented::Game game;
  // The other's file stands in a binder that comes before the table that names it.
  game.put(character_movements_path(0, 101), binder({moves("a000_005010", 5'010, 46)}));
  game.put(character_movements_path(0, 103), binder({moves("a000_005010", 5'010, 91)}));
  game.put(character_movements_path(0, 110),
           binder({table("a320", {{5'010, 0, true, 5'010}, {5'011}}), table("a321", {{321'005'010, 0, true, 5'999}}),
                   moves("a320_005011", 320'005'011, 1)}));
  const Movements got = find(game, 0, {5'010, 320'005'010, 320'005'011, 321'005'010, 5'011});
  CHECK(got.found == std::vector<Movement>{{5'010, true, Said::None, 1'500, false},  // the first that is found
                                           {320'005'010, false, Said::Takes, 1'500, true},
                                           {320'005'011, true, Said::Own, 1, false},
                                           {321'005'010, false, Said::Takes, std::nullopt, false},
                                           {5'011, false, Said::None, std::nullopt, false}});
  CHECK(got.binders == 3);
  CHECK(got.by_set == 3);
  CHECK(got.split == 0);
}

TEST_CASE("movements: what can't be read is counted") {
  invented::Game game;
  Bytes odd = invented::movement_table({{5'010}});
  invented::set(odd, 0xc0 + 16 + 48 + 8, 5, 8);  // the entry's own place is wrong
  Bytes silent(200);
  game.put(character_movements_path(5, 0),
           binder({{"a000.tae", odd, 0}, {"b.tae", invented::movement_table({{5'011}}), 0},
                   {"a001.tae", Bytes{std::byte{'T'}, std::byte{'A'}, std::byte{'E'}, std::byte{' '}}, 0},
                   {"a000_005011.hkx", silent, 0}}));
  game.put(character_movements_path(5, 1), Bytes(64));
  Bytes other = binder({{"a000.tae", invented::movement_table({{5'012}}), 0}});
  invented::set(other, 0x10, 0x48, 4);  // a header of another size: a fault of another kind, and the second
  game.put(character_movements_path(5, 2), other);
  const Movements got = find(game, 5, {5'010, 5'011});
  CHECK(got.found == std::vector<Movement>{{5'010, false, Said::Unclear, std::nullopt, false},
                                           {5'011, true, Said::None, std::nullopt, false}});
  CHECK(got.binders == 3);
  CHECK(got.unread == 2);
  REQUIRE(got.why);
  CHECK(got.why->kind == FaultKind::Malformed);
  CHECK(got.tables == 3);
  CHECK(got.tables_amiss == 2);
  CHECK(got.looked == 1);
  CHECK(got.silent == 1);

  const auto none = find_movements(game.open(), 6, std::vector<std::uint32_t>{5'010});
  REQUIRE_FALSE(none);
  CHECK(none.error().kind == FaultKind::NotFound);
}

TEST_CASE("movements: a table that says what can't be") {
  const std::vector<std::uint32_t> wanted{5'010};
  const auto why = [&](const Bytes& b) {
    const auto got = read_movement_table(b, 0, wanted);
    return got ? std::optional<FaultKind>() : std::optional(got.error().kind);
  };
  const Bytes good = invented::movement_table({{5'009}, {5'010}, {5'011}});
  const auto read = read_movement_table(good, 0, wanted);
  REQUIRE(read);
  CHECK(read->version == 0x1000d);
  CHECK(read->entries == 3);
  REQUIRE(read->found.size() == 1);
  CHECK(read->found[0].number == 5'010);
  // The table's own set goes before a number that has none.
  CHECK(read_movement_table(good, 12, std::vector<std::uint32_t>{12'005'010})->found.size() == 1);
  CHECK(read_movement_table(good, 12, wanted)->found.empty());

  Bytes b = good;
  b[7] = std::byte{0};
  CHECK(why(b) == FaultKind::Unsupported);
  b = good, invented::set(b, 32, good.size() - 8, 8);
  CHECK(why(b) == FaultKind::Malformed);
  b = good, invented::set(b, 0x54, 0x7fffffff, 4);
  CHECK(why(b) == FaultKind::Malformed);
  b = good, invented::set(b, 0xc0 + 16, 5'009, 8);  // twice the same
  CHECK(why(b) == FaultKind::Malformed);
  b = good, invented::set(b, 0xc0 + 32, 1'000'000'000, 8);
  CHECK(why(b) == FaultKind::Malformed);
  CHECK(why(Bytes(good.begin(), good.begin() + 39)) == FaultKind::Malformed);
  CHECK(why({}) == FaultKind::Malformed);
  for (std::size_t n = 0; n < good.size(); ++n) {
    static_cast<void>(read_movement_table(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(n)), 0, wanted));
  }
}

TEST_CASE("movements: how long one lasts stands wherever its numbers bear one another out") {
  CHECK(movement_length(invented::movement(31)) == 1'000u);
  CHECK(movement_length(invented::movement(31, 0)) == 1'000u);
  CHECK(movement_length(invented::movement(1'000, 128)) == 33'300u);
  CHECK(movement_length(invented::movement(257)) == 8'533u);
  CHECK_FALSE(movement_length({}));
  CHECK_FALSE(movement_length(Bytes(27)));
  CHECK_FALSE(movement_length(Bytes(4'000)));
  for (const std::size_t wrong : {4u, 8u, 16u, 20u, 24u}) {
    CAPTURE(wrong);
    Bytes b = invented::movement(31);
    invented::set(b, 64 + wrong, 0x7f000000u, 4);
    CHECK_FALSE(movement_length(b));
  }
  Bytes slow = invented::movement(31);  // a block that lasts twice as long as its pictures stand, and its counterpart
  invented::set(slow, 64 + 16, std::bit_cast<std::uint32_t>(17.0f), 4);
  invented::set(slow, 64 + 20, std::bit_cast<std::uint32_t>(1.0f / 17.0f), 4);
  CHECK_FALSE(movement_length(slow));
  // Twice the same is one answer; two answers are none.
  Bytes twice = invented::movement(31);
  const Bytes same = invented::movement(31), other = invented::movement(61);
  Bytes two = twice;
  twice.insert(twice.end(), same.begin(), same.end()), two.insert(two.end(), other.begin(), other.end());
  CHECK(movement_length(twice) == 1'000u);
  CHECK_FALSE(movement_length(two));
}
