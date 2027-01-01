// A good bought for the player on the game's own page (O286; goods_pick.hpp), against a shop of our own that takes its
// taps and is looked at ten times a second, as the game's is.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <numeric>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "en/shell/goods_pick.hpp"

using namespace en;
using namespace en::shell;

namespace {

constexpr std::uint64_t kStepMs = 16;

// The game's page of goods, and GraceUI's taps on it.
struct Shop {
  std::uint32_t across = 5;
  std::vector<std::uint32_t> goods;   // each one's own number, in the game's order
  std::vector<std::uint32_t> prices;
  std::uint32_t runes = 5'000;
  std::uint32_t lit = 0;
  bool box = true, question = false;  // what comes after a good is chosen
  bool box_stays = false, closes = false, page_stays = false;
  std::uint32_t box_says = 1;
  bool numbers = true;                // the page tells the lit one's own
  bool pieces_told = true, runes_told = true;
  bool torn = false;                  // the next look after a step has the new place with the number before it
  std::uint32_t was_lit = 0;
  std::uint32_t late = 0;             // as many looks after a step have the number before it
  std::uint32_t late_left = 0, late_from = 0, late_lit = 0;
  bool counts = true;                 // the page tells how many it has
  bool box_looked = false;            // and the box's first look says 1, whatever it holds
  PageSeen::Kind front = PageSeen::Kind::Goods;
  std::uint32_t id = 7;

  std::uint64_t look_ms = 100, looked = 0;
  PageSeen seen;
  std::optional<std::uint32_t> runes_seen;

  PageTap under_way = PageTap::None;
  std::uint64_t ends = 0;
  Tapped end = Tapped::Given;

  std::vector<PageTap> pressed;
  std::vector<std::uint32_t> chosen;  // the goods' numbers, whenever one is chosen on the page
  std::uint32_t bought = 0;

  void pay() {
    runes -= std::min(runes, prices[lit]);
    ++bought;
    front = closes ? PageSeen::Kind::Other : PageSeen::Kind::Goods;
  }
  void press(PageTap t) {
    pressed.push_back(t);
    const auto n = static_cast<std::uint32_t>(goods.size());
    if (front == PageSeen::Kind::Other) return;
    if (front == PageSeen::Kind::Pieces) {
      if (t != PageTap::Choose || box_stays) return;
      if (question) front = PageSeen::Kind::Question;
      else pay();
      return;
    }
    if (front == PageSeen::Kind::Question) return;
    switch (t) {
      case PageTap::Choose:
        chosen.push_back(goods[lit]);
        if (box) front = PageSeen::Kind::Pieces;
        else if (question) front = PageSeen::Kind::Question;
        else pay();
        break;
      case PageTap::Back: front = page_stays ? front : PageSeen::Kind::Other; break;
      case PageTap::Left: lit = lit % across > 0 ? lit - 1 : lit; break;
      case PageTap::Right: lit = lit % across + 1 < across && lit + 1 < n ? lit + 1 : lit; break;
      case PageTap::Up: lit = lit >= across ? lit - across : lit; break;
      case PageTap::Down: lit = lit + across < n ? lit + across : lit; break;
      case PageTap::None: break;
    }
  }
  void look(std::uint64_t now) {
    if (now < looked + look_ms) return;
    looked = now;
    seen = {};
    seen.kind = front;
    seen.at = now;
    runes_seen = runes_told ? std::optional(runes) : std::nullopt;
    if (front == PageSeen::Kind::Goods) {
      seen.id = id;
      seen.across = across;
      if (counts) seen.count = static_cast<std::uint32_t>(goods.size());
      seen.place = lit;
      if (lit != late_lit) late_left = late, late_from = late_lit, late_lit = lit;
      if (numbers) seen.number = goods[late_left > 0 ? late_from : torn ? was_lit : lit];
      if (late_left > 0) --late_left;
      was_lit = lit;
    } else if (front == PageSeen::Kind::Pieces) {
      if (pieces_told) seen.pieces = torn && !std::exchange(box_looked, true) ? 1 : box_says;
    }
  }
};

Shop shop_of(std::uint32_t n) {
  Shop s;
  for (std::uint32_t i = 0; i < n; ++i) {
    s.goods.push_back(100 + i);
    s.prices.push_back(20 + 10 * i);
  }
  return s;
}

GoodWanted want(const Shop& s, std::uint32_t at) {
  return {.numbers = s.goods, .place = at, .left_out = {}, .price = s.prices[at], .only_show = false};
}

struct Table {
  Shop shop;
  GoodsPick pick;
  std::uint64_t now = 10'000;
  bool ours = true;
  std::function<void(Table&)> each;  // before every step
  std::optional<Tapped> news;        // said to the next step in the place of GraceUI's own

  std::optional<GoodsEnd> run(std::uint64_t ms = 20'000) {
    Tapped told = Tapped::Nothing;
    for (const std::uint64_t until = now + ms; now < until; now += kStepMs) {
      if (each) each(*this);
      shop.look(now);
      if (shop.under_way != PageTap::None && now >= shop.ends) {
        if (shop.end == Tapped::Given) shop.press(shop.under_way);
        shop.under_way = PageTap::None;
        told = shop.end;
      }
      if (news) told = *news, news.reset();
      const GoodsPick::Out out = pick.step({.now = now, .seen = shop.seen, .runes = shop.runes_seen, .ours = ours,
                                            .tapped = told});
      told = Tapped::Nothing;
      if (out.end) return out.end;
      if (out.tap != PageTap::None) {
        REQUIRE(shop.under_way == PageTap::None);  // one at a time
        shop.under_way = out.tap;
        shop.ends = now + 60;
        told = Tapped::Taken;
      }
    }
    return std::nullopt;
  }
};

// The light has gone right once in this run of the game, as each purchase asks.
GoodsPick trusted() {
  Table t{.shop = shop_of(18), .pick = {}, .each = {}, .news = {}};
  GoodWanted w = want(t.shop, 2);
  w.only_show = true;
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  REQUIRE(t.run() == GoodsEnd::Shown);
  REQUIRE(t.pick.trusted());
  return t.pick;
}

long count_of(const std::vector<PageTap>& v, PageTap t) { return std::ranges::count(v, t); }

}  // namespace

TEST_CASE("goods: a step of the light never goes over an end, nor where the last row has nothing") {
  for (std::uint32_t across = 1; across <= 6; ++across) {
    for (std::uint32_t n = 1; n <= 23; ++n) {
      for (std::uint32_t from = 0; from < n; ++from) {
        for (std::uint32_t to = 0; to < n; ++to) {
          std::uint32_t at = from, steps = 0;
          while (at != to) {
            const PageStep s = page_step(at, to, across);
            REQUIRE(s.tap != PageTap::None);
            REQUIRE(s.to < n);
            const bool flat = s.tap == PageTap::Left || s.tap == PageTap::Right;
            REQUIRE((s.to / across == at / across) == flat);
            at = s.to;
            REQUIRE(++steps <= n / across + across);
          }
          CHECK(page_step(at, to, across).tap == PageTap::None);
        }
      }
    }
  }
  CHECK(page_step(1, 2, 0).tap == PageTap::None);
}

TEST_CASE("goods: bought once, one piece, and out again") {
  for (const bool box : {true, false}) {
    for (const std::uint32_t at : {0u, 4u, 12u, 17u}) {
      CAPTURE(box);
      CAPTURE(at);
      Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
      t.shop.box = box;
      REQUIRE(t.pick.begin(want(t.shop, at), t.shop.runes, t.now));
      CHECK(t.run() == GoodsEnd::Bought);
      CHECK(t.shop.chosen == std::vector<std::uint32_t>{100 + at});
      CHECK(t.shop.bought == 1);
      CHECK(t.shop.runes == 5'000 - t.shop.prices[at]);
      CHECK(count_of(t.shop.pressed, PageTap::Choose) == (box ? 2 : 1));
      CHECK(count_of(t.shop.pressed, PageTap::Back) == 1);
      CHECK(t.shop.front == PageSeen::Kind::Other);
      CHECK(t.pick.trusted());
      CHECK_FALSE(t.pick.busy());
      CHECK_FALSE(t.pick.paid());
    }
  }
}

TEST_CASE("goods: where we left some out its own number leads on to it, and nothing is pressed by a place alone") {
  Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
  GoodWanted w = want(t.shop, 11);
  w.numbers.erase(w.numbers.begin() + 3);  // two before it aren't on our screen
  w.numbers.erase(w.numbers.begin() + 6);
  w.place = 9;
  w.left_out = {103, 107};
  REQUIRE(w.numbers[w.place] == 111);
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{111});

  t.shop = shop_of(18);
  t.shop.numbers = false;
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Unsure);
  CHECK(t.shop.pressed.empty());

  t.shop = shop_of(18);
  w.left_out = {103};  // one more is missing than we know of: what we have isn't the game's page
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Unsure);
  CHECK(t.shop.pressed.empty());

  t.shop = shop_of(18);
  w.left_out = {103, 107, 555};  // and one that the page hasn't either
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{111});
}

TEST_CASE("goods: a page with fewer things than ours isn't pressed on") {
  Table t{.shop = shop_of(3), .pick = trusted(), .each = {}, .news = {}};
  const Shop ours = shop_of(6);
  REQUIRE(t.pick.begin(want(ours, 1), t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Unsure);
  CHECK(t.shop.pressed.empty());
  CHECK(t.pick.trusted());
}

TEST_CASE("goods: a number that stands twice is never bought by, and doesn't hinder the others") {
  Table t{.shop = shop_of(4), .pick = trusted(), .each = {}, .news = {}};
  t.shop.goods = {100, 200, 100, 300};
  for (const std::uint32_t at : {0u, 2u}) CHECK_FALSE(t.pick.begin(want(t.shop, at), t.shop.runes, t.now));
  GoodWanted w = want(t.shop, 1);
  w.left_out = {200};
  CHECK_FALSE(t.pick.begin(w, t.shop.runes, t.now));
  REQUIRE(t.pick.begin(want(t.shop, 3), t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{300});
}

TEST_CASE("goods: a look taken while the light moves ends nothing, and nothing is chosen on it") {
  Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
  t.shop.torn = true;
  REQUIRE(t.pick.begin(want(t.shop, 13), t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{113});
  CHECK(t.pick.trusted());

  // One that we left out stands before it: the place after the good's own fits its number too, so one look would do for
  // the good behind it.
  t.shop = shop_of(6);
  t.shop.torn = true;
  GoodWanted w = want(t.shop, 2);
  w.numbers.erase(w.numbers.begin() + 4);
  w.left_out = {104};
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{102});

  t.shop = shop_of(6);  // the same at the very first look, after a move of the player's own
  t.shop.torn = true;
  t.shop.was_lit = 2;
  t.shop.lit = 3;
  t.shop.looked = t.now;  // the first look comes after the beginning
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{102});
}

TEST_CASE("goods: after a step the number must have changed as well, however late it comes") {
  for (const std::uint32_t late : {1u, 3u, 9u}) {  // a look each 100 ms
    for (const bool gap : {false, true}) {         // with a good left out, the false pair would fit
      CAPTURE(late);
      CAPTURE(gap);
      Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
      t.shop.late = late;
      GoodWanted w = want(t.shop, 3);
      if (gap) {
        w.left_out = {w.numbers[1]};
        w.numbers.erase(w.numbers.begin() + 1);
        w.place = 2;
      }
      REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
      CHECK(t.run() == GoodsEnd::Bought);
      CHECK(t.shop.chosen == std::vector<std::uint32_t>{103});
      CHECK_FALSE(t.pick.spoiled());
    }
  }
  // One that never comes ends it with nothing chosen, and shuts nothing.
  Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
  t.shop.late = 1'000;
  REQUIRE(t.pick.begin(want(t.shop, 3), t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Lost);
  CHECK(t.shop.chosen.empty());
  CHECK_FALSE(t.pick.spoiled());
  // Two of the same side by side, neither of them wanted: there the number needn't change.
  Table twins{.shop = shop_of(6), .pick = trusted(), .each = {}, .news = {}};
  twins.shop.goods[2] = twins.shop.goods[1];
  REQUIRE(twins.pick.begin(want(twins.shop, 4), twins.shop.runes, twins.now));
  CHECK(twins.run() == GoodsEnd::Bought);
  CHECK(twins.shop.chosen == std::vector<std::uint32_t>{104});
}

TEST_CASE("goods: a page that doesn't say how many it has isn't pressed on") {
  Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
  t.shop.counts = false;
  REQUIRE(t.pick.begin(want(t.shop, 3), t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Unsure);
  CHECK(t.shop.pressed.empty());
  CHECK_FALSE(t.pick.spoiled());
}

TEST_CASE("goods: nothing is bought before the light was shown to go right, nor after one number that isn't ours") {
  Table t{.shop = shop_of(18), .pick = {}, .each = {}, .news = {}};
  GoodWanted w = want(t.shop, 7);
  CHECK_FALSE(t.pick.trusted());
  CHECK_FALSE(t.pick.begin(w, t.shop.runes, t.now));
  w.only_show = true;
  w.price = 9'999;  // it may be shown where it couldn't be paid
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  REQUIRE(t.run() == GoodsEnd::Shown);
  REQUIRE(t.pick.trusted());
  w = want(t.shop, 7);
  std::swap(t.shop.goods[1], t.shop.goods[2]);  // on the way there, not at the good itself
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Differs);
  CHECK(t.shop.chosen.empty());
  CHECK_FALSE(t.pick.trusted());
  CHECK_FALSE(t.pick.begin(w, t.shop.runes, t.now));
}

TEST_CASE("goods: a page with one thing shows nothing, so nothing is bought by it") {
  Table t{.shop = shop_of(1), .pick = {}, .each = {}, .news = {}};
  GoodWanted w = want(t.shop, 0);
  w.only_show = true;
  REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
  CHECK(t.run() == GoodsEnd::Shown);
  CHECK_FALSE(t.pick.trusted());
}

TEST_CASE("goods: the first round goes to the good and back, and chooses nothing") {
  for (const std::uint32_t at : {0u, 2u, 11u, 17u}) {
    for (const std::uint32_t from : {0u, 2u, 7u, 16u}) {
      CAPTURE(at);
      CAPTURE(from);
      Table t{.shop = shop_of(18), .pick = {}, .each = {}, .news = {}};
      t.shop.lit = from;
      bool on_it = false;
      t.each = [&](Table& x) { on_it = on_it || x.shop.lit == at; };
      GoodWanted w = want(t.shop, at);
      w.only_show = true;
      REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
      CHECK(t.run() == GoodsEnd::Shown);
      CHECK(on_it);
      CHECK(t.shop.lit == from);
      CHECK(t.shop.chosen.empty());
      CHECK(count_of(t.shop.pressed, PageTap::Choose) == 0);
      CHECK(count_of(t.shop.pressed, PageTap::Back) == 0);
      CHECK(t.pick.trusted());
    }
  }
}

TEST_CASE("goods: what is left to the player, and what ends it") {
  Table t{.shop = shop_of(18), .pick = trusted(), .each = {}, .news = {}};
  const GoodWanted w = want(t.shop, 6);
  SUBCASE("a yes or no") {
    t.shop.question = true;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Asks);
    CHECK(t.shop.bought == 0);
  }
  SUBCASE("a box that says another number") {
    t.shop.box_says = 3;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Asks);
    CHECK(count_of(t.shop.pressed, PageTap::Choose) == 1);
  }
  SUBCASE("a box whose number comes a little later") {
    t.shop.pieces_told = false;
    std::uint64_t since = 0;
    t.each = [&](Table& x) {
      if (x.shop.front == PageSeen::Kind::Pieces && since == 0) since = x.now;
      x.shop.pieces_told = since != 0 && x.now > since + 700;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Bought);
  }
  SUBCASE("a box whose number never comes") {
    t.shop.pieces_told = false;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Asks);
    CHECK(count_of(t.shop.pressed, PageTap::Choose) == 1);
  }
  SUBCASE("the runes can't be read after the choice: nobody says that nothing was bought") {
    t.each = [](Table& x) { x.shop.runes_told = x.shop.bought == 0; };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Untold);
    CHECK(t.shop.bought == 1);
  }
  SUBCASE("nor when they rise meanwhile") {
    bool once = false;
    t.each = [&](Table& x) {
      if (x.shop.bought == 1 && !std::exchange(once, true)) x.shop.runes += 500;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Untold);
  }
  SUBCASE("the player buys another number of pieces under our box: that is no fault of the page") {
    bool once = false;
    t.each = [&](Table& x) {
      if (x.shop.front != PageSeen::Kind::Pieces || std::exchange(once, true)) return;
      x.news = Tapped::Player;
      x.shop.runes -= 3 * x.shop.prices[6];
      x.shop.front = PageSeen::Kind::Goods;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Player);
    CHECK_FALSE(t.pick.spoiled());
  }
  SUBCASE("a box that says 1 at the first look alone") {
    t.shop.box_says = 3;
    t.shop.torn = true;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Asks);
    CHECK(count_of(t.shop.pressed, PageTap::Choose) == 1);
  }
  SUBCASE("a box that stays after the key isn't answered again") {
    t.shop.box_stays = true;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Nothing);
    CHECK(count_of(t.shop.pressed, PageTap::Choose) == 2);
  }
  SUBCASE("the page closes by itself once it is bought: no key back, for it would do something else there") {
    t.shop.closes = true;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Bought);
    CHECK(count_of(t.shop.pressed, PageTap::Back) == 0);
  }
  SUBCASE("the page stays after the key back: bought all the same, and the key isn't pressed again") {
    t.shop.page_stays = true;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Bought);
    CHECK(count_of(t.shop.pressed, PageTap::Back) == 1);
  }
  SUBCASE("the runes fall by another sum: nothing is bought for the player any more") {
    t.shop.prices[6] = 85;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Wrong);
    CHECK(t.pick.spoiled());
    CHECK_FALSE(t.pick.begin(w, t.shop.runes, t.now));
  }
  SUBCASE("the runes change before the choice") {
    t.each = [](Table& x) {
      if (!x.shop.pressed.empty()) x.shop.runes = 4'990;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Changed);
    CHECK(t.shop.chosen.empty());
  }
  SUBCASE("the player presses something on the way") {
    t.each = [](Table& x) {
      if (x.shop.pressed.size() == 1) x.news = Tapped::Player;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Player);
    CHECK(t.shop.chosen.empty());
  }
  SUBCASE("the player presses something under the box: it is theirs") {
    t.each = [](Table& x) {
      if (x.shop.front == PageSeen::Kind::Pieces) x.news = Tapped::Player;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Player);
    CHECK(count_of(t.shop.pressed, PageTap::Choose) == 1);
  }
  SUBCASE("a tap that the game never reads is the last one") {
    t.shop.end = Tapped::Unread;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Lost);
    CHECK(t.pick.taps() == 1);
    CHECK(t.shop.pressed.empty());
  }
  SUBCASE("nor is it made again where it was the choice") {
    t.each = [](Table& x) { x.shop.end = x.shop.under_way == PageTap::Choose ? Tapped::Unread : Tapped::Given; };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Nothing);
    CHECK(t.shop.bought == 0);
  }
  SUBCASE("the player's keys still reach the game: nothing is pressed") {
    t.ours = false;
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Late);
    CHECK(t.shop.pressed.empty());
  }
  SUBCASE("the page closes") {
    t.each = [](Table& x) {
      if (x.shop.pressed.size() == 1) x.shop.front = PageSeen::Kind::Other;
    };
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK(t.run() == GoodsEnd::Gone);
  }
  SUBCASE("it isn't begun at all") {
    GoodWanted x = w;
    x.price = 5'001;
    CHECK_FALSE(t.pick.begin(x, t.shop.runes, t.now));
    x = w;
    x.price = 0;
    CHECK_FALSE(t.pick.begin(x, t.shop.runes, t.now));
    x = w;
    x.place = 18;
    CHECK_FALSE(t.pick.begin(x, t.shop.runes, t.now));
    REQUIRE(t.pick.begin(w, t.shop.runes, t.now));
    CHECK_FALSE(t.pick.begin(w, t.shop.runes, t.now));
    t.pick.stop();
    CHECK_FALSE(t.pick.busy());
  }
}

// Whatever happens, in any order: the key that chooses falls on the wanted good alone, and no more often than once on
// the page and once in the box.
TEST_CASE("goods: made-up courses never choose another good, and never press twice") {
  std::mt19937 rng(20270101);
  const auto roll = [&](std::uint32_t n) { return std::uniform_int_distribution<std::uint32_t>(0, n - 1)(rng); };
  std::array<std::uint32_t, 14> ends{};
  const GoodsPick fresh = trusted();
  for (int course = 0; course < 20'000; ++course) {
    CAPTURE(course);
    Table t{.shop = shop_of(1 + roll(40)), .pick = fresh, .each = {}, .news = {}};
    Shop& s = t.shop;
    s.across = 1 + roll(6);
    s.box = roll(2) == 0;
    s.question = roll(8) == 0;
    s.box_says = roll(10) == 0 ? 2 : 1;
    s.numbers = roll(10) != 0;
    s.look_ms = 80 + roll(160);
    s.torn = roll(4) == 0;
    s.lit = roll(3) == 0 ? roll(static_cast<std::uint32_t>(s.goods.size())) : 0;
    const std::uint32_t at = roll(static_cast<std::uint32_t>(s.goods.size()));
    GoodWanted w = want(s, at);
    w.only_show = roll(6) == 0;
    if (roll(5) == 0) {  // some aren't on our screen, and we say so; now and then one too few
      for (std::uint32_t k = roll(3); k-- > 0 && w.numbers.size() > 1;) {
        const std::uint32_t gone = roll(static_cast<std::uint32_t>(w.numbers.size()));
        if (gone == w.place) continue;
        w.left_out.push_back(w.numbers[gone]);
        w.numbers.erase(w.numbers.begin() + gone);
        if (gone < w.place) --w.place;
      }
      if (!w.left_out.empty() && roll(6) == 0) w.left_out.pop_back();
    }
    if (roll(12) == 0 && w.numbers.size() > 1) {  // or our order isn't the game's
      std::swap(w.numbers[roll(static_cast<std::uint32_t>(w.numbers.size()))], w.numbers[0]);
      w.place = static_cast<std::uint32_t>(std::ranges::find(w.numbers, s.goods[at]) - w.numbers.begin());
    }
    const std::uint32_t trouble = roll(400) < 200 ? 0 : 1 + roll(150);
    t.each = [&, trouble](Table& x) {
      if (trouble == 0 || roll(trouble) != 0) return;
      switch (roll(9)) {
        case 0: x.news = Tapped::Player; break;
        case 1: x.shop.end = Tapped::Unread; break;
        case 2: x.shop.end = Tapped::Given; break;
        case 3: x.ours = !x.ours; break;
        case 4: x.shop.lit = roll(static_cast<std::uint32_t>(x.shop.goods.size())); break;  // by the mouse
        case 5: x.shop.front = PageSeen::Kind::Other; break;
        case 6: x.shop.look_ms = 80 + roll(500); break;
        case 7: x.shop.runes += roll(50); break;
        case 8: x.shop.runes_told = !x.shop.runes_told; break;
      }
    };
    // By the mouse the light can go elsewhere between the look and the key: only a holder of the player's keys keeps
    // that out. So a strange choice counts only where nobody else moved the light.
    bool moved = false;
    const auto inner = t.each;
    t.each = [&](Table& x) {
      const std::uint32_t was = x.shop.lit;
      inner(x);
      moved = moved || x.shop.lit != was;
    };
    if (!t.pick.begin(w, s.runes, t.now)) continue;
    const std::optional<GoodsEnd> end = t.run();
    REQUIRE(end);
    ++ends[static_cast<std::size_t>(*end)];
    CHECK_FALSE(t.pick.busy());
    REQUIRE(s.chosen.size() <= 1);
    REQUIRE(count_of(s.pressed, PageTap::Choose) <= 2);
    REQUIRE(count_of(s.pressed, PageTap::Back) <= 1);
    REQUIRE(s.pressed.size() <= kGoodsTaps + 3);
    if (!s.chosen.empty() && !moved) REQUIRE(s.chosen[0] == s.goods[at]);
    if (w.only_show) REQUIRE(s.chosen.empty());
    if (*end == GoodsEnd::Bought) REQUIRE(s.bought == 1);
    if (*end == GoodsEnd::Nothing) REQUIRE(s.bought == 0);
  }
  for (const GoodsEnd e :
       {GoodsEnd::Bought, GoodsEnd::Shown, GoodsEnd::Gone, GoodsEnd::Changed, GoodsEnd::Lost, GoodsEnd::Unsure,
        GoodsEnd::Differs, GoodsEnd::Player, GoodsEnd::Late, GoodsEnd::Asks, GoodsEnd::Nothing,
        GoodsEnd::Untold}) {
    CAPTURE(to_string(e));
    CHECK(ends[static_cast<std::size_t>(e)] > 10);  // each of them is met, the rarest some fifteen times
  }
  CHECK(ends[static_cast<std::size_t>(GoodsEnd::Bought)] > 5'000);
}
