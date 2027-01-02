// From the press of "Buy" or "Sell" to the word on it (goods_deal.hpp): the page as the snapshot has it, GraceUI's taps
// with the player's own keys held back around a choice, and the list of what the player carries.
#include "en/shell/goods_deal.hpp"

#include <doctest.h>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "goods_shop.hpp"

using namespace en;
using namespace en::shell;
using namespace en::shell::test;

namespace {

constexpr std::uint32_t kHandles = 0x5000'0000;
using Side = GoodsDeal::Side;

struct Counter {
  Shop shop = shop_of(18);
  GoodsDeal deal;
  HeldBack held;
  std::uint64_t now = 10'000;
  bool stands = true;
  std::uint64_t comes = 0;          // when the page is up
  std::uint64_t led = 0;            // and when the line that leads to it was chosen
  bool lists = true, boxes = true;  // the page tells all that stands on it, and the box its number
  std::optional<Side> side;         // another page than the one that was asked for
  std::uint8_t tab = 0;
  std::optional<proto::WareTab> wants;  // the kind of things that the wanted one stands among
  std::uint32_t window = 300;
  bool stuck = false;  // the keys for the kinds do nothing
  bool knows_kinds = true;  // the keys that change the kind of things
  std::function<void(Counter&, proto::Ui&)> bends;
  std::function<std::optional<Tapped>(Counter&, PageTap)> says;

  proto::Ui ui;
  std::uint64_t looked = 0, ticket = 40, asked = 0;
  std::uint32_t held_back = 0;
  std::optional<std::uint64_t> list_begun;
  std::vector<Carried> list;
  std::vector<PageTap> kinds;

  // What the snapshot would have of the page.
  void look() {
    if (now < looked + shop.look_ms) return;
    looked = now;
    shop.look(now);
    ui = {};
    ui.talk_window_number = window;
    if (now < comes || shop.front == PageSeen::Kind::Other) return;
    if (shop.front == PageSeen::Kind::Question) {
      ui.talk_kind = proto::Ui::Window::Question;
      return;
    }
    ui.shop_page = proto::Ui::Page{};
    proto::Ui::Page& page = *ui.shop_page;
    page.cells = static_cast<std::uint16_t>(shop.goods.size());
    page.lit = static_cast<std::uint16_t>(shop.lit);
    page.across = static_cast<std::uint8_t>(shop.across);
    page.tab = tab;
    page.box = shop.front == PageSeen::Kind::Pieces;
    if (page.box && boxes) page.pieces = shop.box_says;
    if (const std::uint32_t n = shop.seen.number.value_or(0); !page.box) {
      page.told = shop.seen.number.has_value();
      page.number = n;
      page.one = shop.sells && n != 0 ? kHandles + n : 0;
      page.many = n != 0 ? 1 : 0;
    }
    if (wants && tab != static_cast<std::uint8_t>(*wants)) {  // another kind: an empty page, or other things
      page = {};
      page.cells = static_cast<std::uint16_t>(tab % 2);
      page.across = 5;
      page.tab = tab;
      if (page.cells != 0) REQUIRE(ui.page_things.try_push_back({77, 77}));
      if (bends) bends(*this, ui);
      return;
    }
    for (const std::uint32_t n : shop.goods) {
      if (!lists) break;
      const std::uint32_t one = shop.sells && n != 0 ? kHandles + n : 0;
      REQUIRE(ui.page_things.try_push_back({proto::page_thing(proto::ItemKind::Goods, n), one}));
    }
    if (bends) bends(*this, ui);
  }

  std::optional<GoodsDeal::End> wake() {
    look();
    held.look(looked);
    if (list_begun && now >= *list_begun + 150) deal.list(list, *std::exchange(list_begun, std::nullopt));
    if (!list_begun && deal.wants_list()) {
      list_begun = now;
      list = shop.carried();
    }
    if (shop.under_way != PageTap::None && now >= shop.ends) {
      const bool on = shop.under_way == PageTap::NextKind, back = shop.under_way == PageTap::PreviousKind;
      if (on || back) kinds.push_back(shop.under_way);
      if (shop.end == Tapped::Given && (on || back) && !stuck) {
        tab = static_cast<std::uint8_t>((tab + (on ? 1 : proto::kWareTabs.size() - 1)) % proto::kWareTabs.size());
        shop.lit = 0;
      }
      if (shop.end == Tapped::Given) shop.press(shop.under_way);
      shop.under_way = PageTap::None;
      deal.over({ticket, shop.end});
    }
    const Side is = side.value_or(shop.sells ? Side::Sell : Side::Buy);
    const auto end = deal.step({&ui, is, shop.runes_seen, looked, knows_kinds, now < led},
                               {true, false}, stands, now, [&](PageTap t) {
      ++asked;
      if (t == PageTap::Choose || t == PageTap::Back) {
        const Tapped free = held.now(false, true, now, [&] { return ++held_back, Tapped::Taken; });
        if (free != Tapped::Taken) return LineTaps::Asked{free, 0};
      }
      if (const auto word = says ? says(*this, t) : std::nullopt; word && *word != Tapped::Taken) {
        return LineTaps::Asked{*word, 0};
      }
      REQUIRE(shop.under_way == PageTap::None);
      shop.under_way = t;
      shop.ends = now + 60;
      return LineTaps::Asked{Tapped::Taken, ++ticket};
    });
    now += kStepMs;
    return end;
  }
  std::optional<GoodsDeal::End> run(std::uint64_t ms = 30'000) {
    for (const std::uint64_t until = now + ms; now < until;) {
      if (const auto end = wake()) return end;
    }
    return std::nullopt;
  }
  [[nodiscard]] core::BuyGood order(std::uint32_t at) const {
    const std::uint32_t n = shop.goods[at];
    return {{}, shop.sells ? kHandles + n : 7'000 + at, shop.prices[at], shop.sells};
  }
  void want(std::uint32_t at) {
    deal.want(order(at), GoodsDeal::What{{proto::ItemKind::Goods, shop.goods[at]}, wants}, now);
  }
  GoodsDeal::End done(std::uint32_t at) {
    want(at);
    const auto end = run();
    REQUIRE(end);
    CHECK(end->good == order(at));
    return *end;
  }
  Counter& shown() {
    REQUIRE(to_string(done(2).how) == "shown");
    REQUIRE(deal.trusted(shop.sells));
    REQUIRE(shop.chosen.empty());
    asked = held_back = 0;
    return *this;
  }
};

Counter counter(bool sells) {
  Counter c;
  if (sells) c.shop = sack_of({7, 3, 9});
  return c;
}

}  // namespace

TEST_CASE("a deal: the first only shows, the next buys or sells the wanted one, and out again") {
  for (const bool sells : {false, true}) {
    CAPTURE(sells);
    Counter c = counter(sells);
    c.shown();
    const std::uint32_t runes = c.shop.runes;
    const GoodsDeal::End end = c.done(11);
    CHECK(to_string(end.how) == (sells ? "sold" : "bought"));
    CHECK(told(end.how) == core::BuyEnd::Bought);
    CHECK(end.chose);
    CHECK(end.cells == c.shop.goods.size());
    CHECK(c.shop.chosen == std::vector<std::uint32_t>{c.shop.goods[11]});
    CHECK(c.shop.runes == (sells ? runes + c.shop.prices[11] : runes - c.shop.prices[11]));
    CHECK(c.shop.pressed.back() == PageTap::Back);
    CHECK(c.held_back == 3);  // the good, its one piece, and out: each once
    CHECK(end.ms < 8'000);
    CHECK_FALSE(c.deal.busy());
  }
}

TEST_CASE("a deal: it waits for the page, and for all that stands on it, and not for ever") {
  for (const bool sells : {false, true}) {
    CAPTURE(sells);
    {
      Counter c = counter(sells);
      c.comes = c.now + 2'500;
      CHECK(to_string(c.done(3).how) == "shown");
    }
    {
      Counter c = counter(sells);
      c.comes = c.now + 60'000;
      const auto end = c.done(3);
      CHECK(to_string(end.how) == "gone");
      CHECK(end.ms >= kDealPageMs);
      CHECK(c.asked == 0);
    }
    {
      Counter c = counter(sells);
      c.lists = false;
      CHECK(to_string(c.done(3).how) == "unsure");
      CHECK(c.asked == 0);
    }
    {  // up, and gone again before it told
      Counter c = counter(sells);
      c.lists = false;
      c.want(3);
      REQUIRE_FALSE(c.run(500));
      c.shop.front = PageSeen::Kind::Other;
      const auto end = c.run();
      REQUIRE(end);
      CHECK(to_string(end->how) == "gone");
      CHECK(end->ms < 1'000);
      CHECK(c.asked == 0);
    }
  }
}

TEST_CASE("a deal: on the other of the two pages nothing is pressed") {
  for (const bool sells : {false, true}) {
    for (const Side side : {Side::Unknown, sells ? Side::Buy : Side::Sell}) {
      Counter c = counter(sells);
      c.side = side;
      CHECK(to_string(c.done(3).how) == "unsure");
      CHECK(c.asked == 0);
    }
  }
}

TEST_CASE("a deal: what the page doesn't have, or has twice, or we no longer know, is the player's") {
  for (const bool sells : {false, true}) {
    CAPTURE(sells);
    Counter c = counter(sells);
    const auto ends = [&](const core::BuyGood& good, const std::optional<proto::WareThing>& ware) {
      c.deal.want(good, ware ? std::optional(GoodsDeal::What{*ware}) : std::nullopt, c.now);
      const auto end = c.run();
      REQUIRE(end);
      CHECK(to_string(end->how) == "unsure");
      CHECK(c.asked == 0);
    };
    core::BuyGood good = c.order(4);
    ends(good, std::nullopt);
    ends(good, proto::WareThing{proto::ItemKind::Goods, 99});
    ends(good, proto::WareThing{proto::ItemKind::Weapon, c.shop.goods[4]});
    ends(good, proto::WareThing{});
    if (sells) {  // another of theirs has the handle
      good.ware = c.order(5).ware;
      ends(good, proto::WareThing{proto::ItemKind::Goods, c.shop.goods[4]});
    }
    c.shop.goods[6] = c.shop.goods[4];
    ends(c.order(4), proto::WareThing{proto::ItemKind::Goods, c.shop.goods[4]});
  }
}

TEST_CASE("a deal: a list that is another one on the way ends it, and after the choice it is no matter") {
  Counter c = counter(false);
  c.shown();
  c.want(14);
  REQUIRE_FALSE(c.run(900));
  REQUIRE(c.asked > 0);
  c.bends = [](Counter&, proto::Ui& ui) { ui.page_things[9].thing += 500; };
  const auto end = c.run();
  REQUIRE(end);
  CHECK(to_string(end->how) == "changed");
  CHECK(end->taps > 0);
  CHECK(end->cells == 18);
  CHECK(c.shop.chosen.empty());

  // The last piece of it: the page has one thing fewer from then on.
  Counter last = counter(false);
  last.shown();
  last.bends = [](Counter& x, proto::Ui& ui) {
    if (x.shop.bought == 0) return;
    for (std::size_t i = 14; i + 1 < ui.page_things.size(); ++i) ui.page_things[i] = ui.page_things[i + 1];
    ui.page_things.pop_back();
    if (ui.shop_page) --ui.shop_page->cells;
  };
  CHECK(to_string(last.done(14).how) == "bought");
  CHECK(last.shop.bought == 1);
  CHECK(last.shop.front == PageSeen::Kind::Other);
}

TEST_CASE("a deal: another tab that comes on the way ends it") {
  Counter c = counter(true);
  c.shown();
  c.want(16);
  REQUIRE_FALSE(c.run(900));
  c.tab = 2;
  const auto end = c.run();
  REQUIRE(end);
  CHECK(to_string(end->how) == "changed");
  CHECK(c.shop.chosen.empty());
}

TEST_CASE("a deal: the page is taken to the kind of things that the wanted one stands among") {
  using enum proto::WareTab;
  for (const std::uint8_t from : {std::uint8_t{0}, std::uint8_t{2}, std::uint8_t{5}}) {
    for (const proto::WareTab to : {Tools, Crafting, Upgrading}) {
      CAPTURE(from);
      CAPTURE(to_string(to));
      Counter c = counter(true);
      c.wants = to;
      c.tab = static_cast<std::uint8_t>(to);
      c.shown();
      c.tab = from;
      c.says = [n = 0](Counter&, PageTap) mutable {
        return ++n % 3 == 0 ? std::optional(Tapped::Later) : std::nullopt;
      };
      const auto end = c.done(11);
      CHECK(to_string(end.how) == "sold");
      CHECK(c.shop.chosen == std::vector<std::uint32_t>{c.shop.goods[11]});
      const int away = static_cast<int>(to) - from;
      CHECK(c.kinds.size() == static_cast<std::size_t>(std::abs(away)));
      CHECK(std::ranges::count(c.kinds, away > 0 ? PageTap::NextKind : PageTap::PreviousKind) == std::abs(away));
      CHECK(end.taps == c.kinds.size() + 11);
    }
  }
}

TEST_CASE("a deal: a page that doesn't come to the kind of things is left to the player") {
  Counter c = counter(true);
  c.wants = proto::WareTab::Upgrading;
  c.stuck = true;
  const auto end = c.done(3);
  CHECK(to_string(end.how) == "lost");
  CHECK(c.kinds.size() == 1);
  CHECK(c.shop.chosen.empty());
  c.stuck = false;
  for (const auto& [word, how] : {std::pair{Tapped::Player, "player"}, std::pair{Tapped::Refused, "refused"}}) {
    c.says = [word](Counter&, PageTap) { return std::optional(word); };
    CHECK(to_string(c.done(3).how) == how);
  }
  c.says = nullptr;
  for (const auto& [end_as, how] : {std::pair{Tapped::Player, "player"}, std::pair{Tapped::Unread, "lost"}}) {
    c.shop.end = end_as;
    CHECK(to_string(c.done(3).how) == how);
  }
  // One that the page doesn't say: nothing is pressed.
  c.shop.end = Tapped::Given;
  c.kinds.clear();
  c.bends = [](Counter&, proto::Ui& ui) { ui.shop_page->tab = proto::Ui::kNoTab; };
  CHECK(to_string(c.done(3).how) == "unsure");
  CHECK(c.kinds.empty());
  // Nor where nobody knows the keys for it; a thing of the kind that is up needs none.
  c.bends = nullptr;
  c.knows_kinds = false;
  c.tab = 0;
  CHECK(to_string(c.done(3).how) == "unsure");
  CHECK(c.kinds.empty());
  c.tab = static_cast<std::uint8_t>(proto::WareTab::Upgrading);
  CHECK(to_string(c.done(3).how) == "shown");
}

TEST_CASE("a deal: many kinds away on a slow page, and it is left to the player while the core still waits") {
  Counter c = counter(true);
  const auto last = static_cast<std::uint8_t>(proto::kWareTabs.size() - 1);
  c.wants = static_cast<proto::WareTab>(last);
  c.tab = last;
  c.shown();
  c.tab = 0;
  std::uint64_t next = 0;
  c.says = [&next](Counter& at, PageTap) {
    if (at.now < next) return std::optional(Tapped::Later);
    next = at.now + 700;
    return std::optional<Tapped>();
  };
  const std::size_t before = c.shop.chosen.size();
  const auto end = c.done(3);
  CHECK(to_string(end.how) == "unsure");
  CHECK(end.ms >= kDealFindMs);
  CHECK(end.ms < kDealFindMs + 200);
  CHECK(c.kinds.size() >= 6);
  CHECK(c.shop.chosen.size() == before);
}

TEST_CASE("a deal: the line that leads to the page takes its time, and the page is waited for from then") {
  for (const bool sells : {false, true}) {
    CAPTURE(sells);
    {
      Counter c = counter(sells);
      c.shown();
      c.led = c.now + 5'500;
      c.comes = c.led + 1'500;
      CHECK(told(c.done(11).how) == core::BuyEnd::Bought);
    }
    {  // chosen, and no page came of it
      Counter c = counter(sells);
      c.led = c.now + 5'500;
      c.comes = c.now + 60'000;
      const auto end = c.done(3);
      CHECK(to_string(end.how) == "gone");
      CHECK(end.ms >= 5'500 + kDealPageMs - 50);
      CHECK(end.ms < 5'500 + kDealPageMs + 50);
    }
  }
}

TEST_CASE("a deal: nothing is chosen later than the core waits for it") {
  Counter c = counter(false);
  c.shown();
  c.led = c.now + 12'000;
  c.comes = c.led + 1'000;
  c.says = [n = 0](Counter&, PageTap) mutable { return ++n % 20 == 0 ? std::nullopt : std::optional(Tapped::Later); };
  const auto end = c.done(17);
  CHECK(to_string(end.how) == "late");
  CHECK(told(end.how) == core::BuyEnd::Unsure);
  CHECK(end.ms >= kDealMs);
  CHECK(end.ms < kDealMs + 50);
  CHECK(end.taps > 0);
  CHECK(c.asked > 0);
  CHECK(c.shop.chosen.empty());
  c.says = nullptr;
  c.led = c.comes = 0;
  CHECK(to_string(c.done(3).how) == "bought");  // and the next goes as ever
}

TEST_CASE("a deal: a second order while one is under way ends at once, and the first goes on") {
  Counter c = counter(false);
  c.shown();
  c.want(7);
  REQUIRE_FALSE(c.run(600));
  c.want(3);
  const auto second = c.wake();
  REQUIRE(second);
  CHECK(to_string(second->how) == "refused");
  CHECK(second->good == c.order(3));
  const auto first = c.run();
  REQUIRE(first);
  CHECK(to_string(first->how) == "bought");
  CHECK(first->good == c.order(7));
  CHECK(c.shop.chosen == std::vector<std::uint32_t>{c.shop.goods[7]});
}

TEST_CASE("a deal: peace that ends, and a GraceUI that takes no such tap") {
  for (const bool sells : {false, true}) {
    CAPTURE(sells);
    {  // before the page is there, and on the way
      Counter c = counter(sells);
      c.stands = false;
      CHECK(to_string(c.done(3).how) == "player");
      c.stands = true;
      c.shown();
      c.want(16);
      REQUIRE_FALSE(c.run(500));
      c.stands = false;
      const auto end = c.run();
      REQUIRE(end);
      CHECK(to_string(end->how) == "player");
      CHECK(c.shop.chosen.empty());
    }
    {
      Counter c = counter(sells);
      c.says = [](Counter&, PageTap) { return std::optional(Tapped::Refused); };
      const auto end = c.done(3);
      CHECK(to_string(end.how) == "refused");
      CHECK(told(end.how) == core::BuyEnd::Refused);
      CHECK(c.asked == 1);
      CHECK(c.shop.pressed.empty());
    }
  }
}

TEST_CASE("a deal: the box without its number, or with another than one, is the player's to answer") {
  for (const bool sells : {false, true}) {
    for (const bool tells : {false, true}) {
      CAPTURE(sells);
      CAPTURE(tells);
      Counter c = counter(sells);
      c.shown();
      c.boxes = tells;
      c.shop.box_says = 5;
      const auto end = c.done(3);
      CHECK(to_string(end.how) == "asks");
      CHECK(end.chose);
      CHECK(c.shop.chosen.size() == 1);
      CHECK(c.shop.front == PageSeen::Kind::Pieces);  // it stands there still
      CHECK(c.shop.bought + c.shop.sold == 0);
    }
  }
}

TEST_CASE("a deal: a box that the player opened by hand over another thing isn't answered") {
  for (const bool sells : {false, true}) {
    for (const bool another_page : {false, true}) {
      CAPTURE(sells);
      CAPTURE(another_page);
      Counter c = counter(sells);
      c.shown();
      c.want(3);
      while (c.shop.chosen.empty()) REQUIRE_FALSE(c.wake());
      // Ours shut, and a box over another thing before the next look; or over the one at that place of another page.
      REQUIRE(c.shop.front == PageSeen::Kind::Pieces);
      c.shop.lit = another_page ? 3 : 4;
      if (another_page) ++c.window;
      const auto end = c.run();
      REQUIRE(end);
      CHECK(to_string(end->how) == "asks");
      CHECK(c.shop.front == PageSeen::Kind::Pieces);
      CHECK(c.shop.bought + c.shop.sold == 0);
    }
  }
}

TEST_CASE("a deal: a thing sold by hand just before doesn't count as ours gone wrong") {
  Counter c = counter(true);
  c.shown();
  c.want(11);
  while (c.list.empty() || c.list_begun) REQUIRE_FALSE(c.wake());  // what they carry was read
  REQUIRE(c.shop.chosen.empty());
  --c.shop.many[2];
  c.shop.runes += c.shop.prices[2];
  const auto end = c.run();
  REQUIRE(end);
  CHECK(to_string(end->how) == "sold");
  CHECK(c.shop.chosen == std::vector<std::uint32_t>{c.shop.goods[11]});
  CHECK_FALSE(c.deal.spoiled(true));
}

TEST_CASE("a deal: after one that went wrong the page is shut until the next start") {
  Counter c = counter(true);
  c.shown();
  c.shop.slips = true;
  CHECK(told(c.done(11).how) == core::BuyEnd::Wrong);
  CHECK(c.deal.spoiled(true));
  c.shop.front = PageSeen::Kind::Own;
  c.asked = 0;
  CHECK(told(c.done(11).how) == core::BuyEnd::Differs);
  CHECK(c.asked == 0);
}

TEST_CASE("a deal: whatever comes, the wanted thing alone is chosen, and once") {
  std::mt19937 rng(20'270'102);
  const auto chance = [&](int of) { return std::uniform_int_distribution(1, of)(rng) == 1; };
  std::uint32_t done = 0;
  std::map<std::string_view, int> ends;
  for (int round = 0; round < 400; ++round) {
    Counter c = counter(chance(2));
    c.shown();
    c.shop.look_ms = 60 + 20 * std::uniform_int_distribution(0, 5)(rng);
    c.shop.torn = chance(3);
    c.shop.late = chance(3) ? 1 : 0;
    c.shop.box = !chance(4);
    c.shop.question = chance(8);
    c.comes = c.now + std::uniform_int_distribution(0, 3'000)(rng);
    const int odd = std::uniform_int_distribution(20, 400)(rng);
    c.says = [&, odd](Counter&, PageTap) -> std::optional<Tapped> {
      if (chance(4)) return Tapped::Later;
      if (chance(odd)) return chance(2) ? Tapped::Player : Tapped::Refused;
      return std::nullopt;
    };
    c.bends = [&, odd](Counter&, proto::Ui& ui) {
      if (!ui.shop_page) return;
      if (chance(odd)) ui.shop_page->told = false;
      if (chance(odd)) ui.page_things.clear();
      if (chance(odd)) ui.shop_page->lit = static_cast<std::uint16_t>(rng() % ui.shop_page->cells);
      if (chance(odd)) ui.shop_page.reset();
    };
    std::uint32_t at = 0;
    do {
      at = static_cast<std::uint32_t>(rng() % c.shop.goods.size());
    } while (c.shop.goods[at] == 0);
    c.ui = {};
    c.want(at);
    const auto end = c.run();
    REQUIRE(end);
    ++ends[to_string(end->how)];
    REQUIRE(c.shop.chosen.size() <= 1);
    if (!c.shop.chosen.empty()) REQUIRE(c.shop.chosen.front() == c.shop.goods[at]);
    REQUIRE(c.shop.bought + c.shop.sold <= 1);
    if (told(end->how) == core::BuyEnd::Bought) {
      REQUIRE(c.shop.bought + c.shop.sold == 1);
      ++done;
    }
    REQUIRE(end->how != GoodsEnd::Wrong);
  }
  for (const auto& [e, n] : ends) MESSAGE(e, " ", n);
  CHECK(done > 100);
}

TEST_CASE("a deal: every end has its word for the core") {
  for (int i = 0; i <= static_cast<int>(GoodsEnd::Short); ++i) {
    const auto e = static_cast<GoodsEnd>(i);
    CAPTURE(to_string(e));
    CHECK(to_string(e) != "?");
    CHECK((told(e) == core::BuyEnd::Bought) == (e == GoodsEnd::Bought || e == GoodsEnd::Sold));
    CHECK((told(e) == core::BuyEnd::Wrong) == (e == GoodsEnd::Wrong || e == GoodsEnd::Short));
  }
}
