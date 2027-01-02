// The purchase between the looks at the game and GraceUI's taps (goods_taps.hpp): each tap has its ticket, one may be put
// off, refused or lost, and the player's hand comes in between whenever it likes.
#include "en/shell/goods_taps.hpp"

#include <doctest.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <random>
#include <vector>

#include "goods_shop.hpp"

using namespace en::shell;
using namespace en::shell::test;

namespace {

// The shop, GraceUI before it, and the wakes of our own thread.
struct Till {
  Shop shop = shop_of(18);
  GoodsTaps taps;
  std::uint64_t now = 10'000;
  LineTaps::Hand hand{true, false};
  bool stands = true;
  std::uint64_t ticket = 40;
  std::vector<LineTaps::Over> stray;  // ends of taps that nobody waits for
  std::vector<PageTap> asked;
  std::function<void(Till&)> each;  // before every wake
  std::function<std::optional<Tapped>(Till&, PageTap)> says;  // GraceUI's word where it isn't "taken"
  // The list of what the player carries: read when it is asked for, and here a little later.
  bool lists = true;
  std::uint64_t list_ms = 150;
  std::optional<std::uint64_t> list_begun;
  std::vector<Carried> list;
  std::uint32_t lists_read = 0;

  std::optional<GoodsTaps::End> wake() {
    if (each) each(*this);
    shop.look(now);
    for (const LineTaps::Over& o : std::exchange(stray, {})) taps.over(o);
    if (list_begun && now >= *list_begun + list_ms) {
      taps.list(list, *std::exchange(list_begun, std::nullopt));
      ++lists_read;
    }
    if (lists && !list_begun && taps.wants_list()) {
      list_begun = now;
      list = shop.carried();
    }
    if (shop.under_way != PageTap::None && now >= shop.ends) {
      if (shop.end == Tapped::Given) shop.press(shop.under_way);
      shop.under_way = PageTap::None;
      taps.over({ticket, shop.end});
    }
    const auto end = taps.step({shop.seen, shop.runes_seen}, hand, stands, now, [this](PageTap t) {
      asked.push_back(t);
      const auto word = says ? says(*this, t) : std::nullopt;
      if (word && *word != Tapped::Taken) return LineTaps::Asked{*word, 0};
      REQUIRE(shop.under_way == PageTap::None);  // one at a time
      shop.under_way = t;
      shop.ends = now + 60;
      return LineTaps::Asked{Tapped::Taken, ++ticket};
    });
    now += kStepMs;
    return end;
  }
  std::optional<GoodsTaps::End> run(std::uint64_t ms = 20'000) {
    for (const std::uint64_t until = now + ms; now < until;) {
      if (const auto end = wake()) return end;
    }
    return std::nullopt;
  }
  // The light has gone right once, as each purchase and each sale asks; the shop is as it was before.
  Till& shown() {
    GoodWanted w = want(shop, 2);
    const std::uint32_t runes = shop.runes;
    w.only_show = true;
    REQUIRE(taps.want(w, shop.runes, now));
    const auto end = run();
    REQUIRE(end);
    REQUIRE(end->how == GoodsEnd::Shown);
    CHECK_FALSE(end->chose);
    REQUIRE(taps.trusted(shop.sells));
    REQUIRE(shop.chosen.empty());
    REQUIRE(shop.runes == runes);
    shop.pressed.clear();
    asked.clear();
    return *this;
  }
};

}  // namespace

TEST_CASE("goods, tapped: to the good, one piece, and out; told with its moves and its time") {
  for (const std::uint32_t at : {0u, 7u, 17u}) {
    CAPTURE(at);
    Till t;
    t.shown();
    const std::uint64_t from = t.now;
    REQUIRE(t.taps.want(want(t.shop, at), t.shop.runes, t.now));
    CHECK_FALSE(t.taps.want(want(t.shop, at), t.shop.runes, t.now));  // one at a time
    const auto end = t.run();
    REQUIRE(end);
    CHECK(end->how == GoodsEnd::Bought);
    CHECK(end->chose);
    CHECK(end->ms <= t.now - from);
    CHECK(end->taps + 3 == t.shop.pressed.size());  // the good, its one piece, and back
    CHECK(t.shop.chosen == std::vector<std::uint32_t>{t.shop.goods[at]});
    CHECK(t.shop.bought == 1);
    CHECK_FALSE(t.taps.busy());
    CHECK_FALSE(t.taps.step({}, t.hand, true, t.now, [](PageTap) { return LineTaps::Asked{}; }));
  }
}

TEST_CASE("goods, tapped: one put off is asked for again, and none twice at once") {
  Till t;
  t.shown();
  int put_off = 0;
  t.says = [&](Till&, PageTap) { return ++put_off % 4 != 0 ? std::optional(Tapped::Later) : std::nullopt; };
  REQUIRE(t.taps.want(want(t.shop, 7), t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Bought);
  CHECK(t.shop.chosen == std::vector<std::uint32_t>{t.shop.goods[7]});
  CHECK(t.asked.size() > t.shop.pressed.size());
}

TEST_CASE("goods, tapped: an end that belongs to another tap is nobody's") {
  Till t;
  t.shown();
  t.each = [](Till& x) {
    x.stray = {{0, Tapped::Player}, {x.ticket - 1, Tapped::Player}, {x.ticket + 9, Tapped::Refused}};
  };
  REQUIRE(t.taps.want(want(t.shop, 7), t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Bought);
}

TEST_CASE("goods, tapped: what GraceUI doesn't take ends it before the choice") {
  for (const Tapped word : {Tapped::Refused, Tapped::Player}) {
    Till t;
    t.shown();
    t.says = [&](Till&, PageTap) { return std::optional(word); };
    REQUIRE(t.taps.want(want(t.shop, 7), t.shop.runes, t.now));
    const auto end = t.run();
    REQUIRE(end);
    CHECK(end->how == (word == Tapped::Refused ? GoodsEnd::Refused : GoodsEnd::Player));
    CHECK_FALSE(end->chose);
    CHECK(t.shop.pressed.empty());
    CHECK(t.taps.trusted());  // nothing was wrong with the page: "Buy" may be pressed again
  }
}

// At each wake of a purchase in turn: our screen goes, or the mouse turns the camera for a moment.
TEST_CASE("goods, tapped: a hand between ends it before the choice, and after it nothing more is pressed") {
  for (const bool turns : {false, true}) {
    for (std::uint32_t when = 0; when < 400; ++when) {
      CAPTURE(turns);
      CAPTURE(when);
      Till t;
      t.shown();
      REQUIRE(t.taps.want(want(t.shop, 7), t.shop.runes, t.now));
      std::optional<GoodsTaps::End> end;
      for (std::uint32_t i = 0; i < when && !end; ++i) end = t.wake();
      if (end) {
        CHECK(end->how == GoodsEnd::Bought);
        break;
      }
      const std::size_t chosen = t.shop.chosen.size(), pressed = t.shop.pressed.size();
      const bool on_its_way = t.shop.under_way != PageTap::None;
      const std::size_t asks = t.asked.size();
      (turns ? t.hand.turns : t.stands) = turns;
      end = t.wake();
      t.hand.turns = false;
      if (!end) end = t.run(5'000);
      REQUIRE(end);
      CHECK(t.asked.size() == asks);                                         // not one more asked for
      CHECK(t.shop.pressed.size() <= pressed + (on_its_way ? 1u : 0u));      // but the one under way may arrive
      CHECK(t.shop.bought <= 1);
      if (!end->chose) CHECK(end->how == GoodsEnd::Player);
      if (chosen > 0) CHECK(end->chose);
      if (end->how == GoodsEnd::Bought) CHECK(t.shop.bought == 1);
      if (t.shop.bought == 1) CHECK((end->how == GoodsEnd::Bought || end->how == GoodsEnd::Player));
    }
  }
}

TEST_CASE("goods, tapped: the world is left") {
  Till t;
  t.shown();
  REQUIRE(t.taps.want(want(t.shop, 7), t.shop.runes, t.now));
  for (int i = 0; i < 20; ++i) CHECK_FALSE(t.wake());
  t.taps.stop();
  CHECK_FALSE(t.taps.busy());
  const std::size_t asks = t.asked.size();
  CHECK_FALSE(t.run(3'000));
  CHECK(t.asked.size() == asks);
  CHECK(t.shop.chosen.empty());
}

// Shops of any size, a light that the player has moved, and a GraceUI in any mood: never a wrong good, never two.
TEST_CASE("goods, tapped: whatever comes, what is bought is the wanted one, once") {
  std::mt19937 dice(20270101);
  const auto one_in = [&](std::uint32_t n) { return dice() % n == 0; };
  std::uint32_t bought = 0;
  for (int round = 0; round < 1'500; ++round) {
    CAPTURE(round);
    Till t;
    t.shown();
    const std::uint32_t n = 2 + dice() % 30, at = dice() % n;
    t.shop = shop_of(n);
    t.shop.lit = dice() % n;
    t.shop.late_lit = t.shop.was_lit = t.shop.lit;
    t.shop.torn = one_in(3);
    t.shop.box = !one_in(4);
    t.shop.box_says = one_in(10) ? 2 : 1;
    t.shop.question = one_in(12);
    const std::uint32_t mood = dice() % 4;
    t.says = [&, mood](Till&, PageTap) -> std::optional<Tapped> {
      if (mood == 0) return std::nullopt;
      if (one_in(3)) return Tapped::Later;
      if (mood == 2 && one_in(25)) return Tapped::Refused;
      return std::nullopt;
    };
    t.each = [&, mood](Till& x) {
      x.shop.end = mood == 3 && one_in(60) ? Tapped::Unread : Tapped::Given;
      x.hand.turns = mood == 1 && one_in(300);
      if (mood == 1 && one_in(500)) x.stands = false;
    };
    REQUIRE(t.taps.want(want(t.shop, at), t.shop.runes, t.now));
    const auto end = t.run(40'000);
    REQUIRE(end);
    REQUIRE(t.shop.bought <= 1);
    REQUIRE(t.shop.chosen.size() <= 1);
    for (const std::uint32_t g : t.shop.chosen) REQUIRE(g == t.shop.goods[at]);
    if (end->how == GoodsEnd::Bought) {
      REQUIRE(t.shop.bought == 1);
      ++bought;
    }
    if (t.shop.bought == 1) REQUIRE(end->chose);
    REQUIRE_FALSE(t.taps.spoiled());
  }
  CHECK(bought > 700);
}

namespace {

// Seven tools, three things to throw, and two materials: five in a row, so the places 7 to 9 and 13 and 14 are empty.
Till sack() {
  Till t;
  t.shop = sack_of({7, 3, 2});
  REQUIRE(t.shop.goods.size() == 17);
  REQUIRE(t.shop.goods[7] == 0);
  return t;
}

std::uint32_t pieces(const Shop& s) {
  std::uint32_t n = 0;
  for (const std::uint32_t m : s.many) n += m;
  return n;
}

}  // namespace

TEST_CASE("a sale, tapped: one piece of the wanted thing, past the empty places, and the list has the word") {
  for (const std::uint32_t at : {0u, 6u, 10u, 12u, 16u}) {
    for (const bool box : {true, false}) {
      for (const bool things : {true, false}) {
        CAPTURE(at);
        CAPTURE(box);
        CAPTURE(things);
        Till t = sack();
        t.shop.counts_things = things;
        t.shown();
        t.shop.box = box;
        const std::uint32_t had = t.shop.many[at], all = pieces(t.shop), runes = t.shop.runes;
        REQUIRE(t.taps.want(want(t.shop, at), t.shop.runes, t.now));
        const auto end = t.run();
        REQUIRE(end);
        CHECK(end->how == GoodsEnd::Sold);
        CHECK(end->chose);
        CHECK(t.shop.chosen == std::vector<std::uint32_t>{t.shop.goods[at]});
        CHECK(t.shop.many[at] == had - 1);
        CHECK(pieces(t.shop) == all - 1);
        CHECK(t.shop.runes == runes + t.shop.prices[at]);
        CHECK(t.shop.pressed.back() == PageTap::Back);
        CHECK(t.lists_read >= 2);  // one with the page up, and one since the choice
        CHECK_FALSE(t.taps.wants_list());
      }
    }
  }
}

TEST_CASE("a sale, tapped: what is never begun") {
  Till t = sack();
  GoodWanted w = want(t.shop, 2);
  CHECK_FALSE(t.taps.want(w, t.shop.runes, t.now));  // the light wasn't shown to go right on this page
  t.shown();
  SUBCASE("nothing stands there") { w.place = 8; }
  SUBCASE("something of the page isn't known to us") { w.left_out = {999}; }
  SUBCASE("it brings nothing") { w.price = 0; }
  SUBCASE("its number stands there twice") { w.numbers[3] = w.numbers[2]; }
  CHECK_FALSE(t.taps.want(w, t.shop.runes, t.now));
  CHECK_FALSE(t.taps.wants_list());
}

TEST_CASE("a sale, tapped: on the wrong one of the two pages nothing is pressed") {
  for (const bool sells : {true, false}) {
    CAPTURE(sells);
    Till t = sells ? sack() : Till{};
    t.shown();
    const GoodWanted w = want(t.shop, 2);
    t.shop = sells ? shop_of(18) : sack_of({7, 3, 2});
    REQUIRE(t.taps.want(w, t.shop.runes, t.now));
    const auto end = t.run();
    REQUIRE(end);
    CHECK(end->how == GoodsEnd::Unsure);
    CHECK(t.shop.pressed.empty());
  }
}

TEST_CASE("a sale, tapped: with no runes at all, and with some that come from elsewhere on the way") {
  Till t = sack();
  t.shop.runes = 0;
  t.shown();
  t.each = [](Till& x) { x.shop.runes += x.shop.pressed.size() == 2 && x.shop.under_way == PageTap::None ? 3 : 0; };
  REQUIRE(t.taps.want(want(t.shop, 12), t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Sold);
  CHECK(t.shop.runes > t.shop.prices[12]);
  CHECK(t.shop.sold == 1);
}

TEST_CASE("a sale, tapped: its time runs from the press that sells, and the list isn't read past the proof") {
  Till t = sack();
  t.shown();
  t.list_ms = 400;
  std::uint64_t since = 0;
  t.says = [&](Till& x, PageTap tap) -> std::optional<Tapped> {
    if (tap == PageTap::Back) CHECK_FALSE(x.taps.wants_list());
    if (x.shop.chosen.empty() || tap == PageTap::Back) return std::nullopt;
    if (since == 0) since = x.now;
    return x.now < since + 1'500 ? std::optional{Tapped::Later} : std::nullopt;  // the OK has to wait
  };
  REQUIRE(t.taps.want(want(t.shop, 1), t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Sold);
  CHECK(t.shop.sold == 1);
}

TEST_CASE("a sale, tapped: a page in another order is found out on the way, and shuts that page alone") {
  Till t;
  t.shown();
  t.shop = sack_of({7, 3, 2});
  CHECK_FALSE(t.taps.trusted(true));  // shown on the page for buying, which says nothing of this one
  t.shown();
  const GoodWanted w = want(t.shop, 11);
  std::swap(t.shop.goods[1], t.shop.goods[7]);  // an empty place where we have a thing
  std::swap(t.shop.goods[5], t.shop.goods[8]);
  REQUIRE(t.taps.want(w, t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Differs);
  CHECK(t.shop.chosen.empty());
  CHECK(t.taps.spoiled(true));
  CHECK_FALSE(t.taps.spoiled(false));
  CHECK(t.taps.trusted(false));
  GoodWanted again = want(sack_of({7, 3, 2}), 1);
  CHECK_FALSE(t.taps.want(again, t.shop.runes, t.now));
  again.only_show = true;
  CHECK_FALSE(t.taps.want(again, t.shop.runes, t.now));
  CHECK(t.taps.want(want(shop_of(18), 1), t.shop.runes, t.now));
}

TEST_CASE("a sale, tapped: without the player's list, read with the page up, nothing is chosen") {
  Till t = sack();
  t.shown();
  t.lists = false;
  REQUIRE(t.taps.want(want(t.shop, 1), t.shop.runes, t.now));
  SUBCASE("none comes") {}
  SUBCASE("one comes from before") { t.taps.list(t.shop.carried(), t.now - 1); }
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Late);
  CHECK(t.shop.chosen.empty());
}

TEST_CASE("a sale, tapped: the last piece stays") {
  Till t = sack();
  t.shown();
  t.shop.many[1] = 1;
  REQUIRE(t.taps.want(want(t.shop, 1), t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(end->how == GoodsEnd::Changed);
  CHECK_FALSE(end->chose);
  CHECK(t.shop.chosen.empty());
  CHECK_FALSE(t.taps.spoiled(true));
}

TEST_CASE("a sale, tapped: what else can come of it") {
  Till t = sack();
  t.shown();
  GoodsEnd how = GoodsEnd::Sold;
  bool shut = false;
  SUBCASE("the wrong thing went") { t.shop.slips = true, how = GoodsEnd::Wrong, shut = true; }
  SUBCASE("it brought less") { t.shop.prices[1] -= 5, how = GoodsEnd::Short, shut = true; }
  SUBCASE("nothing was sold, though runes came from elsewhere") {
    t.shop.deaf = true;
    t.each = [](Till& x) { x.shop.runes += x.shop.chosen.empty() ? 0 : 50; };
    how = GoodsEnd::Nothing;
  }
  SUBCASE("sold, and runes came from elsewhere as well") {
    t.each = [](Till& x) { x.shop.runes += x.shop.sold; };
  }
  SUBCASE("the box says more than one") { t.shop.box_says = 3, how = GoodsEnd::Asks; }
  SUBCASE("the box doesn't say how many") { t.shop.pieces_told = false, how = GoodsEnd::Asks; }
  SUBCASE("the player has a hand in it, and nothing was sold") {
    t.shop.box_stays = true;
    t.each = [](Till& x) { x.hand.turns = !x.shop.chosen.empty(); };
    how = GoodsEnd::Player;
  }
  SUBCASE("the player has a hand in it, and it was sold all the same") {
    t.shop.box = false;
    t.each = [](Till& x) { x.hand.turns = !x.shop.chosen.empty(); };
  }
  SUBCASE("one list lacks something else, and the next has it") {
    bool once = false;
    t.each = [once](Till& x) mutable {
      if (x.list_begun && !x.shop.chosen.empty() && !once) once = true, x.list.pop_back();
    };
  }
  SUBCASE("a question comes") { t.shop.question = true, how = GoodsEnd::Asks; }
  SUBCASE("the box stays") { t.shop.box_stays = true, how = GoodsEnd::Nothing; }
  SUBCASE("the list can't be read any more") {
    t.each = [](Till& x) { x.lists = x.shop.chosen.empty(); };
    how = GoodsEnd::Untold;
  }
  GoodWanted w = want(t.shop, 1);
  if (how == GoodsEnd::Short) w.price += 5;
  REQUIRE(t.taps.want(w, t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(to_string(end->how) == to_string(how));
  CHECK(end->chose);
  CHECK(t.shop.chosen.size() == 1);
  CHECK(t.shop.sold <= 1);
  CHECK(t.taps.spoiled(true) == shut);
  CHECK(t.taps.spoiled(false) == shut);
}

TEST_CASE("a sale, tapped: from an empty place the number comes late as well, and that is no other order") {
  // Three of one sort, two empty places, then six of another: across to an empty place, and down to the thing.
  for (const std::uint32_t late : {0u, 1u, 3u, 9u}) {  // a look each 100 ms
    for (const std::uint32_t at : {7u, 8u, 9u, 10u}) {
      CAPTURE(late);
      CAPTURE(at);
      Till t;
      t.shop = sack_of({3, 6});
      REQUIRE(t.shop.goods.size() == 11);
      t.shown();
      t.shop.late = late;
      REQUIRE(t.taps.want(want(t.shop, at), t.shop.runes, t.now));
      const auto end = t.run();
      REQUIRE(end);
      CHECK(to_string(end->how) == "sold");
      CHECK(t.shop.chosen == std::vector<std::uint32_t>{t.shop.goods[at]});
      CHECK_FALSE(t.taps.spoiled(true));
    }
  }
}

TEST_CASE("a sale, tapped: the wrong thing went, and the player's hand came after the choice") {
  Till t = sack();
  t.shown();
  t.shop.box = false;
  t.shop.slips = true;
  t.each = [](Till& x) { x.hand.turns = !x.shop.chosen.empty(); };
  REQUIRE(t.taps.want(want(t.shop, 1), t.shop.runes, t.now));
  const auto end = t.run();
  REQUIRE(end);
  CHECK(to_string(end->how) == "wrong");
  CHECK(t.taps.spoiled(true));
}

// As with a purchase: pages of any shape, and a player, a game and a GraceUI in any mood.
TEST_CASE("a sale, tapped: whatever comes, one piece of the wanted thing at most") {
  std::mt19937 dice(20270102);
  const auto one_in = [&](std::uint32_t n) { return dice() % n == 0; };
  std::uint32_t sold = 0;
  for (int round = 0; round < 1'500; ++round) {
    CAPTURE(round);
    Till t = sack();
    t.shown();
    std::vector<std::uint32_t> sorts(1 + dice() % 5);
    for (std::uint32_t& n : sorts) n = 1 + dice() % 8;
    t.shop = sack_of(sorts);
    const auto n = static_cast<std::uint32_t>(t.shop.goods.size());
    std::uint32_t at = dice() % n;
    while (t.shop.goods[at] == 0) at = dice() % n;
    t.shop.lit = dice() % n;  // on an empty place too
    t.shop.late_lit = t.shop.was_lit = t.shop.lit;
    t.shop.torn = one_in(3);
    t.shop.late = one_in(2) ? dice() % 4 : 0;
    t.shop.box = !one_in(4);
    t.shop.box_says = one_in(10) ? 2 : 1;
    t.shop.counts_things = one_in(2);
    t.list_ms = 20 + dice() % 400;
    const std::uint32_t mood = dice() % 4;
    t.says = [&, mood](Till&, PageTap) -> std::optional<Tapped> {
      if (mood == 0) return std::nullopt;
      if (one_in(3)) return Tapped::Later;
      if (mood == 2 && one_in(25)) return Tapped::Refused;
      return std::nullopt;
    };
    t.each = [&, mood](Till& x) {
      x.shop.end = mood == 3 && one_in(60) ? Tapped::Unread : Tapped::Given;
      x.hand.turns = mood == 1 && one_in(300);
      if (mood == 1 && one_in(500)) x.stands = false;
      if (!x.shop.chosen.empty() && one_in(40)) x.shop.runes += 11;
    };
    const std::uint32_t had = t.shop.many[at], all = pieces(t.shop);
    REQUIRE(t.taps.want(want(t.shop, at), t.shop.runes, t.now));
    const auto end = t.run(40'000);
    REQUIRE(end);
    REQUIRE(t.shop.sold <= 1);
    REQUIRE(t.shop.many[at] + t.shop.sold == had);
    REQUIRE(pieces(t.shop) + t.shop.sold == all);
    REQUIRE(t.shop.chosen.size() <= 1);
    if (end->how == GoodsEnd::Sold) {
      REQUIRE(t.shop.sold == 1);
      ++sold;
    }
    if (t.shop.sold == 1) REQUIRE(end->chose);
    REQUIRE_FALSE(t.taps.spoiled(true));
  }
  CHECK(sold > 600);
}
