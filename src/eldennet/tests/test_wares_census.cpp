// Where the number of a thing's picture stands (O285; wares_census.hpp), found in rows made up here.
#include <doctest.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "en/shell/wares_census.hpp"

using namespace en;
using namespace en::shell;
using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

struct Table {
  WaresCensus census;
  std::vector<WaresAsk> asks;
  std::vector<WaresCensus::PicturedAsk> pictured;
  std::vector<WaresCensus::Note> notes;
  bool answers = true;

  explicit Table(const WaresCensus::Places& places) : census(places) {}

  // Rows of 32 bytes: the row's own number at 0, a picture's (5000 on, all but one of ten there) at 8, one of three
  // sorts at 12, a price at 16, and a 32-bit picture of another kind (7000 on) at 20.
  static WaresTold row(std::uint32_t ref, std::uint32_t i) {
    WaresTold t;
    t.ref = ref;
    t.what = WaresTold::What::Raw;
    t.row = 100 + i;
    t.bytes = 32;
    const auto put = [&](std::size_t at, auto v) { std::memcpy(t.raw.data() + at, &v, sizeof v); };
    put(0, 100 + i);
    put(8, static_cast<std::uint16_t>(5000 + i));
    put(12, static_cast<std::uint16_t>(1 + i % 3));
    put(16, 10 * (i + 1));
    put(20, 7000 + i);
    return t;
  }
  bool run() {
    for (int i = 0; i < 200; ++i) {
      const bool through = census.step();
      for (const auto& n : census.notes()) notes.push_back(n);
      if (through) return true;
      if (const auto a = census.ask()) {
        asks.push_back(*a);
        for (std::uint32_t r = 0; answers && r < a->number; ++r) census.told(row(a->ref, r));
        WaresTold end;
        end.ref = a->ref;
        census.told(end);
      }
      if (const auto p = census.pictured()) {
        pictured.push_back(*p);
        census.found(p->ref + 1, 99);  // nobody's
        const auto there = std::ranges::count_if(p->numbers, [](std::uint32_t n) { return n >= 5000 && n < 7000 && n % 10 != 0; });
        census.found(p->ref, static_cast<std::uint32_t>(there));
      }
    }
    return false;
  }
};

}  // namespace

TEST_CASE("wares census: the place where nearly all numbers have a picture comes first, and the layout's own is told too") {
  WaresCensus::Places places{};
  places[static_cast<std::size_t>(ItemKind::Goods)] = 0x10;  // a wrong lead: the price
  Table t(places);
  REQUIRE(t.run());
  REQUIRE(t.asks.size() == 1);
  CHECK(t.asks[0].kind == WaresAsk::Kind::Rows);
  CHECK(t.asks[0].thing == ItemKind::Goods);
  CHECK(t.asks[0].number == kCensusRows);
  // Asked about: the numbers that differ, 0, 8, 16 and 20; not the sort, nor what is empty.
  CHECK(t.pictured.size() == 4);
  for (const auto& p : t.pictured) CHECK(std::ranges::adjacent_find(p.numbers, std::greater_equal<>()) == p.numbers.end());
  REQUIRE_FALSE(t.notes.empty());
  CHECK(t.notes[0].place == 8);
  CHECK(t.notes[0].rows == kCensusRows);
  CHECK(t.notes[0].held == kCensusRows);
  CHECK(t.notes[0].numbers == kCensusRows);
  CHECK(t.notes[0].pictured == kCensusRows - 7);
  CHECK(t.notes[0].looked == 4);
  CHECK_FALSE(t.notes[0].own);
  const auto own = std::ranges::find(t.notes, true, &WaresCensus::Note::own);
  REQUIRE(own != t.notes.end());
  CHECK(own->place == 0x10);
  CHECK(own->pictured == 0);
  CHECK(t.notes.size() <= kCensusTold + 1);
}

TEST_CASE("wares census: a table that can't be read is told as such, and the next kind has its turn") {
  WaresCensus::Places places{};
  places[static_cast<std::size_t>(ItemKind::Weapon)] = 2;
  places[static_cast<std::size_t>(ItemKind::Ash)] = 4;
  Table t(places);
  t.answers = false;
  REQUIRE(t.run());
  CHECK(t.asks.size() == 2);
  CHECK(t.pictured.empty());
  REQUIRE(t.notes.size() == 2);
  CHECK(t.notes[0].thing == ItemKind::Weapon);
  CHECK(t.notes[0].rows == 0);
  CHECK(t.notes[1].thing == ItemKind::Ash);
  CHECK(t.census.step());
}

TEST_CASE("wares census: a reader that is let go in between is asked again, and given up on after a few times") {
  WaresCensus::Places places{};
  places[static_cast<std::size_t>(ItemKind::Goods)] = 8;
  WaresCensus census(places);
  CHECK_FALSE(census.step());
  const auto ask = census.ask();
  REQUIRE(ask);
  CHECK((ask->ref & kCensusRefs) != 0);
  for (std::uint32_t r = 0; r < 40; ++r) census.told(Table::row(ask->ref, r));
  WaresTold end;
  end.ref = ask->ref;
  census.told(end);
  std::size_t asked = 0;
  while (!census.step() && asked < 100) {
    const auto p = census.pictured();
    REQUIRE(p);
    census.found(p->ref, std::nullopt);
    ++asked;
  }
  CHECK(asked == 4 * kCensusTries);
  const auto notes = census.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].place == 8);
  CHECK(notes[0].rows == 40);
  CHECK(notes[0].pictured == 0);
}
