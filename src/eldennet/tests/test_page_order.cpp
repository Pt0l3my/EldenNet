// What a page of goods is in order by (page_order.hpp), on invented tables.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <tuple>
#include <utility>
#include <vector>

#include "en/shell/page_order.hpp"

using namespace en;
using namespace en::shell;

namespace {

using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;

constexpr std::size_t kBytes = 64, kSortAt = 9, kOrderAt = 40;

struct Thing {
  std::uint32_t number = 0, order = 0;
  std::uint8_t sort = 0;
  std::optional<proto::WareTab> shelf;
  std::array<std::byte, kBytes> row{};
};

void put(Thing& t, std::size_t at, std::uint32_t v) {
  for (std::size_t i = 0; i < 4; ++i) t.row[at + i] = static_cast<std::byte>(v >> 8 * i);
}

// `n` things of `sorts` sorts, whose numbers say nothing about either; all else in their rows is by chance.
std::vector<Thing> table(std::uint32_t seed, std::size_t n, std::uint32_t sorts) {
  std::mt19937 of(seed);
  std::vector<Thing> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    Thing& t = out[i];
    for (std::byte& b : t.row) b = static_cast<std::byte>(of() & 0xFF);
    t.number = 1'000 + 10 * static_cast<std::uint32_t>(i);
    t.sort = static_cast<std::uint8_t>(of() % sorts);
    t.order = 100'000u * (t.sort * 7u % sorts) + of() % 900 * 100 + static_cast<std::uint32_t>(i);
    t.row[kSortAt] = static_cast<std::byte>(t.sort);
    put(t, kOrderAt, t.order);
  }
  return out;
}

struct Play {
  PageOrder find;
  proto::Ui ui;
  std::map<std::uint32_t, Thing> has;
  ItemKind kind = ItemKind::Ash;
  std::uint32_t asks = 0;
  bool own_order = false;  // the layout knows the two places

  explicit Play(const std::vector<Thing>& all) {
    for (const Thing& t : all) has.emplace(t.number, t);
    ui.shop_page.emplace().across = 5;
  }
  // The page with these, each sort in rows of its own where `lines`.
  void page(std::uint8_t tab, std::vector<Thing> all, bool sells, bool lines = true) {
    ui.shop_page->tab = tab;
    ui.page_things.clear();
    for (std::size_t i = 0; i < all.size(); ++i) {
      if (lines && i != 0 && all[i].sort != all[i - 1].sort) {
        while (ui.page_things.size() % 5 != 0) REQUIRE(ui.page_things.try_push_back({}));
      }
      REQUIRE(ui.page_things.try_push_back({proto::page_thing(kind, all[i].number), static_cast<std::uint32_t>(i) + 1}));
    }
    find.look(&ui, sells);
    CHECK_FALSE(find.ask().has_value());  // not while it is up
  }
  void answer(const WaresAsk& a) {
    ++asks;
    CHECK(a.kind == WaresAsk::Kind::Things);
    CHECK(a.raw);
    REQUIRE(a.how_many >= 1);
    REQUIRE(a.how_many <= a.some.size());
    for (std::uint32_t i = 0; i < a.how_many; ++i) {
      WaresTold t;
      t.what = WaresTold::What::Good;
      t.ref = a.ref;
      t.row = i;
      t.number = a.some[i].number;
      const auto it = has.find(t.number);
      t.got = it == has.end() ? WaresTold::Got::Unread : WaresTold::Got::Read;
      if (it != has.end()) {
        t.bytes = kBytes;
        t.tab = it->second.shelf;
        std::ranges::copy(it->second.row, t.raw.begin());
        if (own_order) t.order = it->second.order, t.group = it->second.sort;
      }
      find.told(t);
    }
    WaresTold end;
    end.ref = a.ref;
    find.told(end);
  }
  // The page goes, and all that is asked is answered.
  void close() {
    find.look(nullptr, false);
    for (int i = 0; i < 200; ++i) {
      if (const auto a = find.ask()) answer(*a);
    }
  }
};

void by(std::vector<Thing>& all, const auto& key) { std::ranges::sort(all, {}, key); }

}  // namespace

TEST_CASE("page order: the number that a page goes by is found, and the byte that its lines are drawn by") {
  int told = 0;
  for (std::uint32_t seed = 1; seed <= 40; ++seed) {
    CAPTURE(seed);
    auto all = table(seed, 70, 6);
    Play p(all);
    p.own_order = seed % 2 == 0;
    by(all, [](const Thing& t) { return t.order; });
    p.page(7, all, true);
    p.close();
    CHECK(p.asks == 3);
    const auto notes = p.find.notes();
    REQUIRE(notes.size() == 1);
    const PageOrder::Note& n = notes[0];
    CHECK(n.of == PageOrder::Of{true, 7, ItemKind::Ash});
    CHECK(n.things == 70);
    CHECK(n.lines <= 5);  // fewer where a sort ends with its row
    CHECK(n.pairs >= 50);
    CHECK(n.by_order == (p.own_order ? PageOrder::Run{n.pairs, 0} : PageOrder::Run{0, 0}));
    CHECK(n.by_number.falls > n.pairs / 4);
    CHECK(n.by_number.rises + n.by_number.falls == n.pairs);
    CHECK(n.group_off == (p.own_order ? 0 : n.lines));
    const auto sorted = p.find.sorted();
    REQUIRE_FALSE(sorted.empty());
    CHECK(sorted[0] == PageOrder::Sorted{n.of, kOrderAt, 4, {n.pairs, 0}, false});
    for (const auto& s : sorted) CHECK(s.place / 4 == kOrderAt / 4);  // or the half that says as much
    const auto lined = p.find.lined();
    CHECK(std::ranges::any_of(lined, [](const auto& l) { return l.place == kSortAt && l.off == 0; }) ==
          (n.lines >= kLinedLeast));
    told += n.lines >= kLinedLeast ? 1 : 0;
    for (const auto& l : lined) CHECK((l.place == kSortAt || l.place / 4 == kOrderAt / 4));
  }
  CHECK(told > 30);
}

TEST_CASE("page order: the highest first, a page in no order that its rows know, and one by the things' own numbers") {
  auto all = table(3, 60, 5);
  Play p(all);
  SUBCASE("the highest first") {
    by(all, [](const Thing& t) { return std::pair(t.sort, ~t.order); });
    p.page(7, all, true);
    p.close();
    const auto sorted = p.find.sorted();
    REQUIRE_FALSE(sorted.empty());
    CHECK(sorted[0].down);
    CHECK(sorted[0].place == kOrderAt);
    CHECK(sorted[0].run.falls == 0);
  }
  SUBCASE("none") {
    std::mt19937 of(9);
    for (std::size_t i = all.size(); i > 1; --i) std::swap(all[i - 1], all[of() % i]);
    p.page(7, all, true, false);
    p.close();
    CHECK(p.find.notes().size() == 1);
    CHECK(p.find.sorted().empty());
    CHECK(p.find.lined().empty());
  }
  SUBCASE("by their own numbers") {
    by(all, [](const Thing& t) { return std::pair(t.sort, t.number); });
    p.page(7, all, true);
    p.close();
    const auto notes = p.find.notes();
    REQUIRE(notes.size() == 1);
    CHECK(notes[0].by_number == PageOrder::Run{notes[0].pairs, 0});
    CHECK(p.find.sorted().empty());
  }
}

TEST_CASE("page order: on a merchant's page each pair of one kind counts, and no line is told") {
  auto all = table(5, 30, 4);
  Play p(all);
  by(all, [](const Thing& t) { return t.order; });
  p.page(0, all, false, false);
  proto::Ui& ui = p.ui;
  REQUIRE(ui.page_things.try_push_back({proto::page_thing(ItemKind::Weapon, 1), 0}));  // which can't be read
  REQUIRE(ui.page_things.try_push_back({proto::page_thing(ItemKind::Ash, all[0].number), 0}));
  p.find.look(&ui, false);
  p.close();
  const auto notes = p.find.notes();
  REQUIRE(notes.size() == 1);
  CHECK(std::tuple(notes[0].things, notes[0].pairs, notes[0].lines) == std::tuple(31u, 29u, 0u));
  const auto sorted = p.find.sorted();
  REQUIRE_FALSE(sorted.empty());
  CHECK(sorted[0] == PageOrder::Sorted{{false, 0, ItemKind::Ash}, kOrderAt, 4, {29, 0}, false});
  CHECK(p.find.lined().empty());
}

TEST_CASE("page order: a merchant's page opens with all kinds, and the order begins anew with each shelf") {
  auto all = table(8, 32, 4);
  for (std::size_t i = 0; i < all.size(); ++i) all[i].shelf = static_cast<proto::WareTab>(i % 4);
  Play p(all);
  by(all, [](const Thing& t) { return std::pair(t.shelf, t.order); });
  p.page(0, all, false, false);
  p.find.look(&p.ui, false);
  p.close();
  const auto notes = p.find.notes();
  REQUIRE(notes.size() == 1);
  CHECK(std::tuple(notes[0].things, notes[0].pairs, notes[0].lines) == std::tuple(32u, 28u, 0u));
  const auto sorted = p.find.sorted();
  REQUIRE_FALSE(sorted.empty());
  CHECK(sorted[0] == PageOrder::Sorted{{false, 0, ItemKind::Ash}, kOrderAt, 4, {28, 0}, false});
}

TEST_CASE("page order: each page's kind once a session, one that shows too little the next time, by its newest look") {
  auto all = table(8, 40, 3);
  Play p(all);
  by(all, [](const Thing& t) { return t.order; });
  p.page(7, {all[0]}, true);
  p.close();
  CHECK(p.asks == 1);
  CHECK(p.find.notes().empty());
  p.page(7, {all[1], all[0]}, true);
  p.page(7, all, true);
  p.page(8, {all[3], all[4]}, true);
  p.close();
  CHECK(p.asks == 4);
  auto notes = p.find.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].of.tab == 8);
  CHECK(notes[0].pairs == 1);
  CHECK(notes[1].of.tab == 7);
  CHECK(notes[1].things == 40);
  CHECK_FALSE(p.find.sorted().empty());
  p.page(7, all, true);
  p.close();
  CHECK(p.asks == 4);
  p.page(7, all, false, false);  // the merchant's is another
  p.close();
  CHECK(p.asks == 6);
}

TEST_CASE("page order: a page that comes while one is asked about is looked at, and its question's answers still count") {
  auto all = table(4, 40, 3);
  Play p(all);
  by(all, [](const Thing& t) { return t.order; });
  p.page(7, all, true);
  p.find.look(nullptr, true);
  const auto first = p.find.ask();
  REQUIRE(first.has_value());
  CHECK_FALSE(p.find.ask().has_value());  // one at a time
  p.page(8, {all.begin(), all.begin() + 20}, true);
  p.page(7, {all[1], all[0]}, true);  // that one is being asked about
  p.answer(*first);
  CHECK_FALSE(p.find.ask().has_value());
  p.answer(*first);  // once more, which nobody waits for
  p.close();
  const auto notes = p.find.notes();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0].things == 40);
  CHECK(notes[1].things == 20);
}

TEST_CASE("page order: a row that can't be read parts its neighbours, and answers that fit nothing do no harm") {
  auto all = table(6, 40, 1);
  Play p(all);
  by(all, [](const Thing& t) { return t.order; });
  p.has.erase(all[10].number);
  p.page(7, all, true);
  p.find.look(nullptr, true);
  const auto a = p.find.ask();
  REQUIRE(a.has_value());
  WaresTold t;
  t.what = WaresTold::What::Good;
  t.ref = a->ref;
  t.row = 32;
  t.bytes = ~0u;
  p.find.told(t);
  t.row = 0;
  t.ref = a->ref + 1;
  p.find.told(t);
  p.answer(*a);
  p.close();
  const auto notes = p.find.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].things == 39);
  CHECK(notes[0].pairs == 31);  // of 32 in eight rows, and the one that is missing begins a row
}
