// The game's own page of goods held against ours (page_check.hpp), on invented goods.
#include <doctest.h>

#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "en/shell/page_check.hpp"

using namespace en;
using namespace en::shell;

namespace {

using Side = PageCheck::Side;
using Note = PageCheck::Note;
using proto::ItemKind;
using proto::OwnThing;

struct Played {
  PageCheck check;
  proto::Ui ui;
  std::vector<OwnThing> ours;
  bool known = true;
  Side side = Side::Sell;
  std::uint64_t now = 1'000;

  Played() {
    ui.talk_window_number = 4;
    ui.shop_page.emplace();
    ui.shop_page->cells = ui.shop_page->listed = 20;
    ui.shop_page->tab = 3;
  }
  void look(const proto::Ui* at, std::uint64_t after = 100) {
    now += after;
    check.look(at, side, {known, ours}, now);
  }
  // The light on a cell, and what stands there; none of it: empty.
  void on(std::uint16_t at, ItemKind kind = ItemKind::Goods, std::uint32_t number = 0, std::uint32_t one = 0,
          std::uint32_t many = 1) {
    proto::Ui::Page& p = *ui.shop_page;
    p.lit = at;
    p.told = true;
    p.kind = kind;
    p.number = number;
    p.one = one;
    p.many = number != 0 ? many : 0;
    look(&ui);
  }
  std::optional<Note> closed() {
    look(nullptr);
    CHECK_FALSE(check.up());
    return check.note();
  }
};

OwnThing thing(ItemKind kind, std::uint32_t number, std::uint32_t one, std::uint32_t many = 1) {
  return {{kind, number}, one, many, false};
}

}  // namespace

TEST_CASE("page check: on the page where the player sells a cell is ours by its kind, its number and its handle") {
  Played p;
  p.ours = {thing(ItemKind::Weapon, 820, 11), thing(ItemKind::Goods, 820, 12, 3), thing(ItemKind::Armour, 900, 13),
            thing(ItemKind::Armour, 900, 14)};
  p.on(0, ItemKind::Goods, 820, 12, 3);
  p.on(0, ItemKind::Goods, 820, 12, 3);  // the light rests
  p.on(5, ItemKind::Weapon, 820, 11);
  p.on(6);                               // an empty one
  p.on(10, ItemKind::Armour, 900, 14);
  p.on(11, ItemKind::Armour, 900, 15);   // as the other two, and neither
  p.on(12, ItemKind::Talisman, 820, 12);
  CHECK(p.check.up());
  CHECK(p.check.note() == std::nullopt);
  CHECK(p.closed() == Note{Side::Sell, 7, 0, 20, 4, 0, 0, 0, 0, 6, 3, 0, 1, 2, 0, 1, 0, 600});
  CHECK(p.check.note() == std::nullopt);
  CHECK(p.closed() == std::nullopt);
}

TEST_CASE("page check: on a merchant's page a good is ours by its kind and number, and in order by its place") {
  Played p;
  p.side = Side::Buy;
  p.ui.shop_page->tab = 0;
  p.ours = {thing(ItemKind::Goods, 100, 0), thing(ItemKind::Goods, 200, 0), thing(ItemKind::Weapon, 300, 0)};
  p.on(0, ItemKind::Goods, 100, 77, 99);  // a handle there says nothing
  p.on(1, ItemKind::Weapon, 300);
  p.on(2, ItemKind::Goods, 200);
  p.on(3, ItemKind::Goods, 300);
  p.ui.shop_page->tab = 5;  // a kind alone: its places are others
  p.on(0, ItemKind::Goods, 100);
  CHECK(p.closed() == Note{Side::Buy, 5, 0, 20, 3, 0, 0, 0, 0, 5, 4, 1, 0, 1, 0, 2, 0, 400});
}

TEST_CASE("page check: what we have may come after the page, and a cell that wasn't ours becomes so") {
  Played p;
  p.known = false;
  p.on(0, ItemKind::Goods, 500, 21);
  p.on(1, ItemKind::Goods, 600, 22);
  SUBCASE("never") { CHECK(p.closed() == Note{Side::Sell, 2, 0, 20, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 1, 0, 100}); }
  SUBCASE("first the one, and with the next list the other") {
    p.known = true;
    p.ours = {thing(ItemKind::Goods, 500, 21)};
    p.on(1, ItemKind::Goods, 600, 22);
    p.ours.push_back(thing(ItemKind::Goods, 600, 22));
    p.on(1, ItemKind::Goods, 600, 22);
    p.ours.clear();  // sold since: it was ours when it was lit
    p.on(1, ItemKind::Goods, 600, 22);
    CHECK(p.closed() == Note{Side::Sell, 5, 0, 20, 0, 0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 1, 0, 400});
  }
}

TEST_CASE("page check: a page keeps the side it was first known to have") {
  Played p;
  p.side = Side::Unknown;
  p.on(0, ItemKind::Goods, 500, 21);
  p.side = Side::Buy;
  p.on(1, ItemKind::Goods, 501, 22);
  p.side = Side::Sell;  // what led to the page reads otherwise for the last looks, while it goes
  p.on(2, ItemKind::Goods, 502, 23);
  p.side = Side::Unknown;
  const auto n = p.closed();
  REQUIRE(n.has_value());
  CHECK(n->side == Side::Buy);
  p.on(0, ItemKind::Goods, 500, 21);  // and the next page has its own
  CHECK(p.closed().value_or(Note{}).side == Side::Unknown);
}

TEST_CASE("page check: a page has gone when another window is up, when none was for a while, or the world is left") {
  Played p;
  p.ours = {thing(ItemKind::Goods, 500, 21)};
  p.on(0, ItemKind::Goods, 500, 21);
  const proto::Ui with = p.ui;
  proto::Ui without = p.ui;
  without.shop_page.reset();
  SUBCASE("a look that misses it is none") {
    p.look(&without, kPageGoneMs - 1);
    CHECK(p.check.up());
    p.look(&with, 10);
    p.look(&without, kPageGoneMs - 1);
    CHECK(p.check.up());
    CHECK(p.check.note() == std::nullopt);
    p.look(&without, 1);
    CHECK_FALSE(p.check.up());
    CHECK(p.check.note() == Note{Side::Sell, 2, 0, 20, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, kPageGoneMs + 9});
  }
  SUBCASE("another window") {
    without.talk_window_number = 5;
    p.look(&without);
    CHECK_FALSE(p.check.up());
    CHECK(p.check.note() == Note{Side::Sell, 1, 0, 20, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0});
  }
  SUBCASE("another page at once") {
    p.ui.talk_window_number = 5;
    p.ui.shop_page->tab = 0;
    p.side = Side::Buy;
    p.on(0, ItemKind::Goods, 500);
    CHECK(p.check.up());
    CHECK(p.check.note() == Note{Side::Sell, 1, 0, 20, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0});
    CHECK(p.closed() == Note{Side::Buy, 1, 0, 20, 1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 0});
  }
}

TEST_CASE("page check: kinds, boxes and looks that can't say are counted") {
  Played p;
  p.ours = {thing(ItemKind::Goods, 500, 21)};
  p.on(0, ItemKind::Goods, 500, 21);
  p.ui.shop_page->box = true;
  p.on(0, ItemKind::Goods, 500, 21);
  p.on(0, ItemKind::Goods, 500, 21);
  p.ui.shop_page->box = false;
  p.on(0, ItemKind::Goods, 500, 21, 2);  // how many there are makes no other cell
  p.ui.shop_page->box = true;
  p.on(0, ItemKind::Goods, 500, 21);
  p.ui.shop_page->box = false;
  p.ui.shop_page->tab = 4;  // the same place on another kind's page
  p.on(0, ItemKind::Goods, 500, 21);
  p.ui.shop_page->tab = proto::Ui::kNoTab;
  p.ui.shop_page->told = false;
  p.look(&p.ui);
  p.ui.shop_page->cells = 0;  // and a page with nothing on it says all there is
  p.look(&p.ui);
  CHECK(p.closed() == Note{Side::Sell, 8, 1, 20, 1, 0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 2, 2, 700});
}

TEST_CASE("page check: a page's count is ours by the tab where the player sells, and by all goods where they buy") {
  Played p;
  p.ours = {thing(ItemKind::Goods, 500, 21), thing(ItemKind::Goods, 501, 22), thing(ItemKind::Weapon, 502, 23)};
  PageCheck::Ours ours{true, p.ours};
  proto::Ui::Page& page = *p.ui.shop_page;
  const auto look = [&](std::uint8_t tab, std::uint16_t filled, bool counted = true) {
    page.tab = tab;
    page.filled = filled;
    page.counted = counted;
    p.now += 100;
    p.check.look(&p.ui, p.side, ours, p.now);
  };
  const auto counts = [&] {
    const auto n = p.closed();
    REQUIRE(n.has_value());
    CHECK(n->orders == 0);
    return std::pair(n->counted, n->count_ours);
  };
  using Counts = std::pair<std::uint32_t, std::uint32_t>;
  SUBCASE("where they sell") {
    look(0, 2);
    CHECK(counts() == Counts{0, 0});  // what stands in which tab isn't known
    const std::vector<PageCheck::Row> rows{{0, {ItemKind::Goods, 500}, 21},
                                           {8, {ItemKind::Weapon, 502}, 23},
                                           {0, {ItemKind::Goods, 501}, 22}};
    ours.rows = rows;
    look(0, 0, false);
    CHECK(counts() == Counts{0, 0});
    look(0, 2);
    look(0, 2);
    look(8, 2);
    look(9, 0);
    look(proto::Ui::kNoTab, 0);
    look(18, 0);
    CHECK(counts() == Counts{3, 2});
    look(8, 2);
    look(8, 1);  // by the newest look
    look(0, 2);
    look(0, 3);
    CHECK(counts() == Counts{2, 1});
    ours.known = false;
    look(0, 2);
    CHECK(counts() == Counts{0, 0});
  }
  SUBCASE("where they buy") {
    p.side = Side::Buy;
    look(0, 3);
    CHECK(counts() == Counts{1, 1});
    look(0, 2);
    CHECK(counts() == Counts{1, 0});
    look(proto::Ui::kNoTab, 3);
    CHECK(counts() == Counts{1, 1});
  }
}

TEST_CASE("page check: a page's whole list is ours where it has just our things in our order, whatever is empty") {
  Played p;
  p.ours = {thing(ItemKind::Goods, 500, 21), thing(ItemKind::Goods, 501, 22), thing(ItemKind::Weapon, 500, 23)};
  const std::vector<PageCheck::Row> rows{{0, {ItemKind::Goods, 501}, 22},
                                         {8, {ItemKind::Weapon, 500}, 23},
                                         {0, {ItemKind::Goods, 500}, 21}};
  PageCheck::Ours ours{true, p.ours, rows};
  const auto look = [&](std::uint8_t tab, std::vector<proto::PageThing> there) {
    p.ui.shop_page->tab = tab;
    p.ui.page_things.clear();
    for (const proto::PageThing& t : there) REQUIRE(p.ui.page_things.try_push_back(t));
    p.now += 100;
    p.check.look(&p.ui, p.side, ours, p.now);
  };
  const auto orders = [&] {
    const auto n = p.closed();
    REQUIRE(n.has_value());
    CHECK(n->counted == 0);
    return std::pair(n->orders, n->orders_ours);
  };
  using Orders = std::pair<std::uint32_t, std::uint32_t>;
  const proto::PageThing a{proto::page_thing(ItemKind::Goods, 500), 21}, b{proto::page_thing(ItemKind::Goods, 501), 22},
      c{proto::page_thing(ItemKind::Weapon, 500), 23}, none{};
  SUBCASE("where they sell") {
    look(0, {});
    CHECK(orders() == Orders{0, 0});  // not told
    look(0, {b, none, none, a, none});
    CHECK(orders() == Orders{1, 1});
    look(0, {b, a});
    look(8, {c});
    look(9, {none, none});
    look(3, {c});
    CHECK(orders() == Orders{4, 3});
    for (const std::vector<proto::PageThing>& other :
         {std::vector{a, b}, {b}, {b, a, c}, {b, {a.thing, 99}}, {{b.thing + 1, 22}, a}, {none, none}}) {
      look(0, {b, a});
      look(0, other);  // by the newest look
      CHECK(orders() == Orders{1, 0});
    }
    look(proto::Ui::kNoTab, {b, a});
    CHECK(orders() == Orders{0, 0});
    ours.rows.reset();
    look(0, {b, a});
    CHECK(orders() == Orders{0, 0});
  }
  SUBCASE("where they buy, whatever stands for a handle there") {
    p.side = Side::Buy;
    look(0, {{a.thing, 7}, none, {b.thing, 0}, {c.thing, 0xFFFF'FFFFu}});
    CHECK(orders() == Orders{1, 1});
    look(0, {b, a, c});
    CHECK(orders() == Orders{1, 0});
    look(proto::Ui::kNoTab, {a, b, c});
    CHECK(orders() == Orders{1, 1});
  }
  SUBCASE("where they buy, a kind by itself, each one behind all goods") {
    p.side = Side::Buy;
    const auto kinds = [&] {
      const auto n = p.closed();
      REQUIRE(n.has_value());
      CHECK(n->counted == 0);
      CHECK(n->in_order == 0);
      CHECK(std::tuple(n->lacks, n->extra, n->turned) == std::tuple(0u, 0u, 0u));
      return std::tuple(n->orders, n->orders_ours, n->kinds, n->kinds_ours);
    };
    p.ui.shop_page->counted = true;
    p.ui.shop_page->filled = 2;  // and its count is no count of all
    look(1, {b, a, none, none, none});
    look(9, {c, none, none, none, none});
    look(4, {none, none, none, none, none});
    CHECK(kinds() == std::tuple(0u, 0u, 3u, 3u));
    look(0, {a, b, c});
    p.ui.shop_page->counted = false;
    look(1, {a, b});
    look(8, {c});
    look(18, {none});
    look(19, {none});  // there are 18
    const auto n = p.closed();
    REQUIRE(n.has_value());
    CHECK(std::tuple(n->orders, n->orders_ours, n->kinds, n->kinds_ours) == std::tuple(1u, 1u, 3u, 1u));
    CHECK(std::pair(n->counted, n->count_ours) == std::pair(1u, 0u));
    ours.known = false;
    look(0, {a, b, c});
    CHECK(orders() == Orders{0, 0});
  }
}

TEST_CASE("page check: of one page no more cells are kept than it has room for") {
  Played p;
  for (std::uint32_t i = 0; i < kPageCells + 50; ++i) {
    p.on(static_cast<std::uint16_t>(i), ItemKind::Goods, 1'000 + i, i);
  }
  const auto n = p.closed();
  REQUIRE(n.has_value());
  CHECK(n->lit == kPageCells);
  CHECK(n->strange == kPageCells);
  CHECK(n->looks == kPageCells + 50);
}

TEST_CASE("page check: where a page isn't ours the line says what is between the two, by the newest look at each tab") {
  Played p;
  p.side = Side::Buy;
  for (std::uint32_t i = 0; i < 6; ++i) p.ours.push_back(thing(ItemKind::Goods, 500 + i, 0));
  const auto look = [&](std::vector<std::uint32_t> there) {
    p.ui.shop_page->tab = 0;
    p.ui.page_things.clear();
    for (const std::uint32_t n : there) {
      REQUIRE(p.ui.page_things.try_push_back({n == 0 ? 0 : proto::page_thing(ItemKind::Goods, n), 7}));
    }
    p.look(&p.ui);
  };
  using Apart = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t>;
  const auto apart = [&] {
    const Note n = p.closed().value_or(Note{});
    CHECK(n.orders == 1);
    CHECK((n.orders_ours == 1) == (Apart{n.lacks, n.extra, n.turned} == Apart{0, 0, 0}));
    CHECK(n.other == (n.orders_ours == 1 ? 0u : 1u));
    return Apart{n.lacks, n.extra, n.turned};
  };
  look({500, 501, 502, 503, 504, 505});
  CHECK(apart() == Apart{0, 0, 0});
  look({500, 501, 9, 502, 503, 504, 505});  // one that we leave out
  CHECK(apart() == Apart{1, 0, 0});
  look({500, 501, 0, 0, 503, 504, 505});
  CHECK(apart() == Apart{0, 1, 0});
  look({503, 504, 505, 500, 501, 502});  // two sorts the other way about
  CHECK(apart() == Apart{0, 0, 1});
  look({505, 504, 503, 502, 501, 500});
  CHECK(apart() == Apart{0, 0, 5});
  look({500, 500, 501, 502, 503, 504, 505});  // one twice, which we have once
  CHECK(apart() == Apart{1, 0, 0});
  look({7, 8, 9});
  look({500, 501, 502, 503, 504, 505});
  CHECK(apart() == Apart{0, 0, 0});
}
