// Whether a merchant's goods can be put in the game's own order (O285; wares_order.hpp), in tables made up here.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <random>
#include <vector>

#include "en/shell/wares_order.hpp"

using namespace en;
using namespace en::shell;
using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;
using proto::WareTab;
using Note = WaresOrder::Note;

namespace {

struct Thing {
  std::uint32_t order = 0, group = 0;
  WareTab tab = WareTab::Tools;
};
using Table = std::function<Thing(std::uint32_t)>;  // of the row's place, from 0

// Rows of 24 bytes: the row's own number at 0, `order` at 4, its double at 8, a price at 12, and nothing at 16.
struct Game {
  std::array<Table, proto::kItemKinds> tables;
  std::function<std::uint32_t(std::uint32_t)> told_order;  // else the table's
  std::uint32_t rows = kOrderRows;
  std::vector<WaresAsk> asks;
  std::vector<Note> notes;
  std::vector<ItemKind> held;
  std::optional<WaresOrder::Across> across;

  void run(WaresOrder& o) {
    for (int i = 0; i < 20; ++i) {
      const bool through = o.step();
      for (const Note& n : o.notes()) notes.push_back(n);
      for (const ItemKind k : o.held()) held.push_back(k);
      if (auto a = o.across()) across = std::move(a);
      if (through) return;
      const auto a = o.ask();
      REQUIRE(a);
      CHECK_FALSE(o.ask());
      asks.push_back(*a);
      answer(o, *a);
    }
    FAIL("never through");
  }
  void answer(WaresOrder& o, const WaresAsk& a) const {
    const Table& table = tables[static_cast<std::size_t>(a.thing)];
    WaresTold t;
    for (std::uint32_t i = 0; table && i < rows; ++i) {
      const Thing x = table(i);
      t = {};
      t.ref = a.ref;
      t.what = WaresTold::What::Raw;
      t.row = 100 + 10 * i;
      t.bytes = 24;
      if (x.order != 0) t.order = told_order ? told_order(i) : x.order;
      t.group = x.group;
      t.tab = x.tab;
      const auto put = [&](std::size_t at, std::uint32_t v) { std::memcpy(t.raw.data() + at, &v, sizeof v); };
      put(0, t.row);
      put(4, x.order);
      put(8, 2 * x.order);
      put(12, 50 + i * 37 % 64);
      o.told(t);
    }
    t = {};
    t.ref = a.ref + 1;  // nobody's
    o.told(t);
    t.ref = a.ref;
    o.told(t);
  }
};

WaresOrder::Places only(ItemKind k, std::uint32_t place = 4) {
  WaresOrder::Places p{};
  p[static_cast<std::size_t>(k)] = place;
  return p;
}

// Eight sorts of things, spread through the table; each sort has its own hundred to be sorted by, the last sort first.
Thing sorted(std::uint32_t i) { return {100 * (8 - i % 8) + i / 8, i % 8, i % 8 < 4 ? WareTab::Keys : WareTab::Tools}; }

}  // namespace

TEST_CASE("wares order: a number that puts each sort of things together is one to sort by") {
  Game g;
  g.tables[0] = sorted;
  WaresOrder o(only(ItemKind::Goods), false);
  g.run(o);
  REQUIRE(g.asks.size() == 1);
  CHECK(g.asks[0].kind == WaresAsk::Kind::Rows);
  CHECK(g.asks[0].thing == ItemKind::Goods);
  CHECK(g.asks[0].number == kOrderRows);
  CHECK((g.asks[0].ref & kOrderRefs) != 0);
  CHECK(g.held == std::vector{ItemKind::Goods});
  // Chance: two of 64 stand together as one of 8 sorts in 7 of 63; so 64 stretches less 64 * 7 / 64.
  CHECK(g.notes == std::vector<Note>{{.thing = ItemKind::Goods, .place = 4, .own = true, .rows = 64, .held = 64,
                                      .numbers = 64, .sorts = 8, .runs = 8, .chance = 57, .back = 7, .holds = true}});
  REQUIRE(g.across);
  CHECK(g.across->kinds == 1);
  CHECK(g.across->runs == 2);
  CHECK(g.across->tabs == std::vector{WareTab::Tools, WareTab::Keys});
  CHECK(o.step());
  CHECK_FALSE(o.ask());
}

TEST_CASE("wares order: what is no number to sort by leaves the kind as it is") {
  Game g;
  SUBCASE("a price, say: it has nothing to do with the sorts") {
    g.tables[0] = [](std::uint32_t i) { return Thing{50 + i * 37 % 64, i % 8}; };
  }
  SUBCASE("few things have one") {
    g.tables[0] = [](std::uint32_t i) { return i % 8 < 3 ? sorted(i) : Thing{0, i % 8}; };
  }
  SUBCASE("there are only some different ones") {
    g.tables[0] = [](std::uint32_t i) { return Thing{1 + i % 8, i % 8}; };
  }
  SUBCASE("all are of one sort, so nothing can be told from it") {
    g.tables[0] = [](std::uint32_t i) { return Thing{1000 - i, 3}; };
  }
  SUBCASE("too few rows") {
    g.tables[0] = sorted;
    g.rows = kOrderLeast - 1;
  }
  SUBCASE("none that can be read") {}
  WaresOrder o(only(ItemKind::Goods), true);
  g.run(o);
  CHECK(g.held.empty());
  CHECK_FALSE(g.across);
  REQUIRE_FALSE(g.notes.empty());
  CHECK(g.notes[0].own);
  CHECK_FALSE(g.notes[0].holds);
}

TEST_CASE("wares order: things that have no number, or one in common, break no stretch") {
  Game g;
  g.tables[0] = [](std::uint32_t i) { return i < 20 ? Thing{9000, i % 8} : i < 26 ? Thing{0, i % 8} : sorted(i); };
  WaresOrder o(only(ItemKind::Goods), false);
  g.run(o);
  REQUIRE(g.notes.size() == 1);
  CHECK(g.notes[0].held == 58);
  CHECK(g.notes[0].numbers == 39);
  CHECK(g.notes[0].runs <= 16);
  CHECK(g.notes[0].holds);
}

TEST_CASE("wares order: other places that could be it are told beside the layout's, where they are looked for") {
  Game g;
  g.tables[0] = sorted;
  WaresOrder o(only(ItemKind::Goods), true);
  g.run(o);
  // The double at 8 sorts as well. The row's own number at 0 keeps the table's order, and a price at 12 sorts nothing.
  REQUIRE(g.notes.size() == 2);
  CHECK(g.notes[0].own);
  CHECK(g.notes[1].place == 8);
  CHECK_FALSE(g.notes[1].own);
  CHECK(g.notes[1].holds);
  CHECK(g.held == std::vector{ItemKind::Goods});

  // And where the layout has the wrong place, they are all that is told, and nothing is put in order.
  Game wrong;
  wrong.tables[0] = sorted;
  wrong.told_order = [](std::uint32_t i) { return 50 + i * 37 % 64; };
  WaresOrder p(only(ItemKind::Goods, 12), true);
  wrong.run(p);
  REQUIRE(wrong.notes.size() == 3);
  CHECK_FALSE(wrong.notes[0].holds);
  CHECK(wrong.notes[1].place == 4);
  CHECK(wrong.notes[2].place == 8);
  CHECK(wrong.held.empty());
}

TEST_CASE("wares order: each kind by itself, and then whether one number goes across the tabs") {
  Game g;
  const auto part = [](std::uint32_t first) {
    return [first](std::uint32_t i) { return Thing{first + 100 * (i % 8) + i / 8, i % 8, i % 8 < 4 ? WareTab::Head : WareTab::Legs}; };
  };
  g.tables[static_cast<std::size_t>(ItemKind::Goods)] = sorted;
  g.tables[static_cast<std::size_t>(ItemKind::Weapon)] = [](std::uint32_t i) { return Thing{50 + i * 37 % 64, i % 8}; };
  WaresOrder::Places p{};
  p[static_cast<std::size_t>(ItemKind::Goods)] = 4;
  p[static_cast<std::size_t>(ItemKind::Weapon)] = 4;
  p[static_cast<std::size_t>(ItemKind::Armour)] = 4;
  bool apart = false;
  SUBCASE("the numbers of one kind lie behind those of the other") {
    g.tables[static_cast<std::size_t>(ItemKind::Armour)] = part(5000);
    apart = true;
  }
  SUBCASE("both kinds count from the same number on") {
    g.tables[static_cast<std::size_t>(ItemKind::Armour)] = part(100);
  }
  WaresOrder o(p, false);
  g.run(o);
  CHECK(g.asks.size() == 3);
  CHECK(g.held == std::vector{ItemKind::Goods, ItemKind::Armour});
  REQUIRE(g.across);
  CHECK(g.across->kinds == 2);
  CHECK(g.across->rows == 128);
  CHECK(g.across->chance > 90);
  if (apart) {
    CHECK(g.across->runs == 4);
    CHECK(g.across->tabs == std::vector{WareTab::Tools, WareTab::Keys, WareTab::Head, WareTab::Legs});
  } else {
    CHECK(g.across->runs > 8);
  }
}

TEST_CASE("wares order: numbers by chance are never taken for an order") {
  std::mt19937 engine(20270101);
  const auto rng = [&] { return static_cast<std::uint32_t>(engine()); };
  std::uint32_t taken = 0, kept = 0;
  for (int round = 0; round < 2'000; ++round) {
    const std::uint32_t sorts = 2 + rng() % 20;
    std::vector<Thing> things;
    for (std::uint32_t i = 0; i < kOrderRows; ++i) things.push_back({1 + rng() % 100'000, rng() % sorts});
    Game g;
    g.tables[0] = [&](std::uint32_t i) { return things[i]; };
    WaresOrder by_chance(only(ItemKind::Goods), false);
    g.run(by_chance);
    taken += static_cast<std::uint32_t>(g.held.size());
    // And the same things once their numbers go by their sort, each in two places, but for one in sixteen.
    for (Thing& x : things) {
      if (rng() % 16 != 0) x.order = 1'000'000 * (1 + (x.group + 20 * (x.order % 2)) * 7 % 41) + x.order;
    }
    Game h;
    h.tables[0] = g.tables[0];
    WaresOrder by_sort(only(ItemKind::Goods), false);
    h.run(by_sort);
    kept += static_cast<std::uint32_t>(h.held.size());
  }
  CHECK(taken == 0);
  MESSAGE("taken by their sort: " << kept << " of 2000");
  CHECK(kept > 1'900);
}
