// Whether a merchant's goods can be put in the game's own order (O285; wares_order.hpp), in tables made up here.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <optional>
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
  std::uint8_t mark = 0;
};
using Table = std::function<Thing(std::uint32_t)>;  // of the row's place, from 0

// Rows of 24 bytes: the row's own number at 0, `order` at 4, its double at 8, a price at 12, `mark` at 16, and at 20 what
// it sells for.
struct Game {
  std::function<std::int32_t(std::uint32_t)> sells;
  bool told_sells = true;  // else its bytes alone have it
  std::vector<ItemKind> valued;
  std::vector<WaresOrder::Worth> worths;
  std::array<Table, proto::kItemKinds> tables;
  std::function<std::uint32_t(std::uint32_t)> told_order;  // else the table's
  std::function<std::uint32_t(std::uint32_t)> price;       // else one that has nothing to do with the sorts
  std::uint32_t rows = kOrderRows;
  std::vector<WaresAsk> asks;
  std::vector<Note> notes;
  std::vector<ItemKind> held;
  std::vector<WaresOrder::Apart> aparts;
  std::optional<WaresOrder::Across> across;

  void run(WaresOrder& o) {
    for (int i = 0; i < 40; ++i) {
      const bool through = o.step();
      for (const Note& n : o.notes()) notes.push_back(n);
      for (const ItemKind k : o.held()) held.push_back(k);
      for (const auto& a : o.aparts()) aparts.push_back(a);
      for (const ItemKind k : o.valued()) valued.push_back(k);
      for (const auto& w : o.worths()) worths.push_back(w);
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
    // As the game's thread does: kOrderRows of the table's, from the place asked for on (en-gal's read_ware_rows).
    const std::uint32_t n = rows > a.first ? rows - a.first : 0, step = std::max(1u, n / std::max(1u, a.number));
    for (std::uint32_t i = a.first; table && i < rows; i += step) {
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
      put(12, price ? price(i) : 50 + i * 37 % 64);
      put(16, x.mark);
      if (sells) put(20, static_cast<std::uint32_t>(sells(i)));
      if (sells && told_sells) t.sell = sells(i);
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

TEST_CASE("wares order: where the sorts are wrong, a byte that fits a place is told with it, and nothing is put in order") {
  Game g;
  // The ashes as seen in play: the layout's place has no number, and the sort is the same for all. The true sort stands at
  // 16, and the number at 12 puts it together.
  const auto ash = [](std::uint32_t i) { Thing t{0, 3}; t.mark = static_cast<std::uint8_t>(1 + i % 8); return t; };
  g.tables[4] = ash;
  g.price = [](std::uint32_t i) { return 100 * (8 - i % 8) + i / 8; };
  WaresOrder o(only(ItemKind::Ash), true);
  g.run(o);
  REQUIRE(g.notes.size() == 2);
  CHECK(g.notes[0].own);
  CHECK(g.notes[0].held == 0);
  CHECK(g.notes[0].by == 0);
  CHECK(g.notes[1] == Note{.thing = ItemKind::Ash, .place = 12, .rows = 64, .held = 64, .numbers = 64, .sorts = 8,
                           .runs = 8, .chance = 57, .back = 7, .by = 16, .holds = true});
  CHECK(g.held.empty());

  // A build for players looks for none; and where no byte fits, as with a price, none is told.
  Game plain;
  plain.tables[4] = ash;
  plain.price = g.price;
  WaresOrder p(only(ItemKind::Ash), false);
  plain.run(p);
  CHECK(plain.notes.size() == 1);
  Game none;
  none.tables[4] = ash;
  WaresOrder q(only(ItemKind::Ash), true);
  none.run(q);
  CHECK(none.notes.size() == 1);
}

TEST_CASE("wares order: the byte by which things stand apart is found once they are in order, and a build for players looks for none") {
  Game g;
  std::mt19937 rng(20270101);
  const auto told = [&] {  // of the byte at 16
    const auto a = std::ranges::find(g.aparts, 16u, &WaresOrder::Apart::place);
    return a != g.aparts.end() ? std::optional(*a) : std::nullopt;
  };
  Table& table = g.tables[static_cast<std::size_t>(ItemKind::Goods)];
  // Sixteen of them, two to each sort: 64 things, four to each.
  const auto marked = [](std::uint32_t i) {
    Thing x = sorted(i);
    x.mark = static_cast<std::uint8_t>(200 - i % 8 * 7 - (i / 8 >= 4 ? 1 : 0));
    return x;
  };
  SUBCASE("the layout's number has them in order") {
    table = marked;
    WaresOrder o(only(ItemKind::Goods), true);
    g.run(o);
    REQUIRE_FALSE(g.aparts.empty());
    CHECK(g.aparts[0] == WaresOrder::Apart{ItemKind::Goods, 4, 16, 64, 16, 16, 61});
    CHECK(g.aparts.size() <= kApartTold);
    CHECK(std::ranges::none_of(g.aparts, [](const auto& a) { return a.place >= 4 && a.place < 8; }));  // the number itself
  }
  SUBCASE("another place's number has") {
    table = marked;
    WaresOrder o(only(ItemKind::Goods, 12), true);
    g.told_order = [](std::uint32_t i) { return 50 + i * 37 % 64; };
    g.run(o);
    CHECK(g.held.empty());
    REQUIRE(told());
    CHECK(told()->by == 4);
    CHECK(told()->runs == 16);
  }
  SUBCASE("a few stand elsewhere") {
    table = [&](std::uint32_t i) {
      Thing x = marked(i);
      if (i % 32 == 5) x.mark = 255;
      return x;
    };
    WaresOrder o(only(ItemKind::Goods), true);
    g.run(o);
    REQUIRE(told());
    CHECK(told()->sorts == 17);
    CHECK(told()->runs <= 21);
  }
  SUBCASE("a flag says too little, and a byte by chance nothing") {
    bool flag = false;
    table = [&](std::uint32_t i) {
      Thing x = sorted(i);
      x.mark = static_cast<std::uint8_t>(flag ? i % 8 / 3 : rng() % 12);
      return x;
    };
    for (int n = 0; n < 500; ++n) {
      flag = n == 0;
      g.aparts.clear();
      g.notes.clear();
      WaresOrder o(only(ItemKind::Goods), true);
      g.run(o);
      REQUIRE_FALSE(told());
    }
  }
  SUBCASE("for a player nothing else is looked at") {
    table = marked;
    WaresOrder o(only(ItemKind::Goods), false);
    g.run(o);
    CHECK(g.held == std::vector{ItemKind::Goods});
    CHECK(g.aparts.empty());
  }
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

TEST_CASE("wares order: a place that can hold what things sell for, told for a kind with no number to sort by too") {
  Game g;
  g.tables[4] = [](std::uint32_t i) { return Thing{0, i % 8}; };
  g.sells = [](std::uint32_t i) { return std::array{100, 500, -1, 100, 0, 1000, 25, 100}[i % 8]; };
  WaresOrder o({}, false, only(ItemKind::Ash, 20));
  g.run(o);
  REQUIRE(g.asks.size() == 1);
  CHECK(g.asks[0].thing == ItemKind::Ash);
  CHECK(g.valued == std::vector{ItemKind::Ash});
  CHECK(g.worths == std::vector<WaresOrder::Worth>{{.thing = ItemKind::Ash, .place = 20, .own = true, .rows = 64, .none = 8,
                                                    .zero = 8, .some = 48, .odd = 0, .sums = 4, .round = 40, .holds = true}});
  CHECK(g.notes.empty());
  CHECK(g.held.empty());
  CHECK_FALSE(g.across);
}

TEST_CASE("wares order: what can't be what things sell for, and the place that can, where it is looked for") {
  Game g;
  g.tables[0] = sorted;
  std::uint32_t found = 0;
  SUBCASE("a number that names each thing") {
    g.sells = [](std::uint32_t i) { return static_cast<std::int32_t>(1000 + 10 * i); };
  }
  SUBCASE("one that is no sum at all, a fraction's bits say") {
    g.sells = [](std::uint32_t i) { return i == 40 ? 0x3F80'0000 : 100 * static_cast<std::int32_t>(1 + i % 3); };
  }
  SUBCASE("below the mark for none") {
    g.sells = [](std::uint32_t i) { return i == 40 ? -2 : 100 * static_cast<std::int32_t>(1 + i % 3); };
  }
  SUBCASE("hardly any has one, and the others have nothing and not the mark for none") {
    g.sells = [](std::uint32_t i) { return i % 8 == 0 ? 100 * static_cast<std::int32_t>(1 + i % 3) : 0; };
  }
  SUBCASE("none is round") {
    g.sells = [](std::uint32_t i) { return 101 + static_cast<std::int32_t>(i % 3); };
  }
  SUBCASE("it is one and the same") {
    g.sells = [](std::uint32_t) { return 100; };
  }
  SUBCASE("too few rows") {
    g.sells = [](std::uint32_t i) { return 100 * static_cast<std::int32_t>(1 + i % 3); };
    g.rows = kOrderLeast - 1;
  }
  SUBCASE("it isn't read, but stands elsewhere in the row") {
    // The layout's place has nothing; the bytes at 20 have the sums.
    g.sells = [](std::uint32_t i) { return 100 * static_cast<std::int32_t>(1 + i % 3); };
    g.told_sells = false;
    found = 1;
  }
  WaresOrder o(only(ItemKind::Goods), true, only(ItemKind::Goods, found == 0 ? 20 : 16));
  g.run(o);
  REQUIRE(g.worths.size() == 1 + found);
  CHECK(g.worths[0].own);
  if (found == 0) {
    CHECK_FALSE(g.worths[0].holds);
    CHECK(g.valued.empty());
  } else {
    CHECK_FALSE(g.worths[1].own);
    CHECK(g.worths[1].holds);
    CHECK(g.worths[1].place == 20);
    CHECK(g.worths[1].sums == 3);
  }
  // It has nothing to do with the order.
  CHECK(g.held == (g.rows < kOrderLeast ? std::vector<ItemKind>{} : std::vector{ItemKind::Goods}));
}

// As LIKELY the goods are: spells, notes and spirits are rows of their table too, and one in seven has a sum at all.
TEST_CASE("wares order: where few things of a kind are ever sold, more rows are asked for") {
  Game g;
  g.rows = 2300;
  g.tables[static_cast<std::size_t>(ItemKind::Goods)] = [](std::uint32_t i) {
    return Thing{100 * (i % 8) + i / 8 + 1, i % 8};
  };
  bool holds = true;
  std::size_t asks = 0;
  SUBCASE("one in seven") {
    g.sells = [](std::uint32_t i) { return i * 7919 % 7 == 0 ? std::array{10, 50, 100, 200, 100}[i * 31 % 5] : -1; };
  }
  SUBCASE("with many different sums, two in three of them met once") {
    g.sells = [](std::uint32_t i) { return i % 7 == 0 ? 10 * static_cast<std::int32_t>(1 + i / 7 * 37 % 60) : -1; };
  }
  SUBCASE("one in fifty: not enough in all that are looked at") {
    g.sells = [](std::uint32_t i) { return i % 50 == 3 ? 100 * static_cast<std::int32_t>(1 + i % 3) : -1; };
    holds = false;
    asks = kWorthAsks;
  }
  SUBCASE("none at all") {
    g.sells = [](std::uint32_t) { return -1; };
    holds = false;
    asks = kWorthAsks;
  }
  SUBCASE("nothing but 0: no more is asked") {
    g.sells = [](std::uint32_t) { return 0; };
    holds = false;
    asks = 1;
  }
  SUBCASE("a number that names each of them") {
    g.sells = [](std::uint32_t i) { return i % 7 == 0 ? static_cast<std::int32_t>(1000 + 10 * i) : -1; };
    holds = false;
  }
  SUBCASE("a small table gives all it has, and is asked once more") {
    g.rows = 60;
    g.sells = [](std::uint32_t i) { return i % 7 == 0 ? 100 * static_cast<std::int32_t>(1 + i % 2) : -1; };
    holds = false;
    asks = 2;
  }
  WaresOrder o(only(ItemKind::Goods), false, only(ItemKind::Goods, 20));
  g.run(o);
  REQUIRE(g.worths.size() == 1);
  CHECK(g.worths[0].holds == holds);
  CHECK(g.valued.size() == (holds ? 1 : 0));
  CHECK(g.asks.size() <= kWorthAsks);
  if (asks != 0) CHECK(g.asks.size() == asks);
  if (holds) CHECK(g.worths[0].some >= kOrderLeast);
  for (std::size_t i = 0; i < g.asks.size(); ++i) CHECK(g.asks[i].first == i);
  CHECK(g.notes.size() == 1);  // the order is found by the first rows alone, and told once
}

// As the talismans were in play: nearly each a sort of its own, and the few that belong together side by side.
TEST_CASE("wares order: where nearly every thing is a sort of its own, those of one sort side by side say it") {
  Game g;
  std::uint32_t pairs = 6;
  bool apart = false, held = true;
  SUBCASE("six that are two of a kind") {}
  SUBCASE("too few of them to tell") {
    pairs = 3;
    held = false;
  }
  SUBCASE("one pair stands apart") {
    apart = true;
    held = false;
  }
  g.rows = 79;
  // The table has the two of a sort one after the other; by the number the sorts go the other way round.
  g.tables[3] = [&](std::uint32_t i) {
    const std::uint32_t sort = i < 2 * pairs ? i / 2 : i - pairs;
    return Thing{apart && i == 1 ? 5 : 10 * (100 - sort) + i % 2, sort};
  };
  WaresOrder o(only(ItemKind::Talisman), false);
  g.run(o);
  REQUIRE(g.notes.size() == 1);
  CHECK(g.notes[0].sorts == 79 - pairs);
  CHECK(g.notes[0].runs == 79 - pairs + (apart ? 1 : 0));
  CHECK(g.notes[0].chance == 79);
  CHECK(g.notes[0].holds == held);
  CHECK(g.held.size() == (held ? 1 : 0));
}

TEST_CASE("wares order: numbers by chance are never taken for an order") {
  std::mt19937 engine(20270101);
  const auto rng = [&] { return static_cast<std::uint32_t>(engine()); };
  std::uint32_t taken = 0, kept = 0;
  for (int round = 0; round < 2'000; ++round) {
    const bool many = round % 4 == 3;  // sorts, so that only a few things belong together
    const std::uint32_t sorts = many ? 40 + rng() % 200 : 2 + rng() % 20;
    std::vector<Thing> things;
    for (std::uint32_t i = 0; i < kOrderRows; ++i) things.push_back({1 + rng() % 100'000, rng() % sorts});
    Game g;
    g.tables[0] = [&](std::uint32_t i) { return things[i]; };
    WaresOrder by_chance(only(ItemKind::Goods), false);
    g.run(by_chance);
    taken += static_cast<std::uint32_t>(g.held.size());
    if (many) continue;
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
  MESSAGE("taken by their sort: " << kept << " of 1500");
  CHECK(kept > 1'425);
}
