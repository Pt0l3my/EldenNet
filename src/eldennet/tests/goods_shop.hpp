#pragma once
// A shop of our own, and the game's page of goods in it: it takes the taps and is looked at ten times a second, as the
// game's is. For the tests of a good bought for the player (goods_pick.hpp, goods_taps.hpp).
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "en/proto/wares_read.hpp"
#include "en/shell/goods_pick.hpp"

namespace en::shell::test {

inline constexpr std::uint64_t kStepMs = 16;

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

  // The page for selling: a good's number 0 is an empty place, and `many` of each are the player's own.
  bool sells = false, slips = false;  // and another thing goes than the one that is lit
  bool counts_things = true;          // the page's count leaves the empty places out
  bool deaf = false;                  // OK does nothing
  std::vector<std::uint32_t> many;
  std::uint32_t sold = 0;

  void pay() {
    front = closes ? PageSeen::Kind::Other : page();
    if (!sells) {
      runes -= std::min(runes, prices[lit]);
      ++bought;
      return;
    }
    if (deaf) return;
    std::uint32_t goes = lit;
    if (slips) goes = lit == 0 ? 1 : 0;
    runes += prices[goes];
    --many[goes];
    ++sold;
  }
  [[nodiscard]] PageSeen::Kind page() const { return sells ? PageSeen::Kind::Own : PageSeen::Kind::Goods; }
  // What they carry, in an order that has nothing to do with the page's.
  [[nodiscard]] std::vector<proto::OwnThing> carried() const {
    std::vector<proto::OwnThing> out;
    for (std::size_t i = goods.size(); i-- > 0;) {
      if (i < many.size() && many[i] != 0) {
        out.push_back({.ware = {proto::ItemKind::Goods, goods[i]},
                       .one = static_cast<std::uint32_t>(i), .many = many[i], .worn = false});
      }
    }
    return out;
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
        if (goods[lit] == 0) break;
        if (box) front = PageSeen::Kind::Pieces;
        else if (question) front = PageSeen::Kind::Question;
        else pay();
        break;
      case PageTap::Back: front = page_stays ? front : PageSeen::Kind::Other; break;
      // As the game's goes (round 75): right over a row's end to the next, down and up round the page. Left at a row's
      // beginning nobody has seen: here it goes round the row.
      case PageTap::Left: lit = lit % across > 0 ? lit - 1 : std::min(lit + across, n) - 1; break;
      case PageTap::Right: lit = lit + 1 < n ? lit + 1 : lit; break;
      case PageTap::Up: lit = lit >= across ? lit - across : lit + (n - 1 - lit) / across * across; break;
      case PageTap::Down: lit = lit + across < n ? lit + across : lit % across; break;
      case PageTap::NextKind:
      case PageTap::PreviousKind:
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
    if (front == page()) {
      seen.id = id;
      seen.across = across;
      if (counts) seen.count = static_cast<std::uint32_t>(goods.size());
      if (counts && sells && counts_things) *seen.count -= static_cast<std::uint32_t>(std::ranges::count(goods, 0u));
      seen.place = lit;
      if (lit != late_lit) late_left = late, late_from = late_lit, late_lit = lit;
      if (numbers) seen.number = goods[late_left > 0 ? late_from : torn ? was_lit : lit];
      if (late_left > 0) --late_left;
      was_lit = lit;
    } else if (front == PageSeen::Kind::Pieces) {
      seen.id = id;
      seen.place = lit;
      if (pieces_told) seen.pieces = torn && !std::exchange(box_looked, true) ? 1 : box_says;
    }
  }
};

inline Shop shop_of(std::uint32_t n) {
  Shop s;
  for (std::uint32_t i = 0; i < n; ++i) {
    s.goods.push_back(100 + i);
    s.prices.push_back(20 + 10 * i);
  }
  return s;
}

// Things of the player's, each sort beginning a row: `sorts` says how many there are of each.
inline Shop sack_of(const std::vector<std::uint32_t>& sorts) {
  Shop s;
  s.sells = true;
  s.front = PageSeen::Kind::Own;
  std::uint32_t number = 100;
  for (const std::uint32_t n : sorts) {
    while (s.goods.size() % s.across != 0) s.goods.push_back(0), s.prices.push_back(0), s.many.push_back(0);
    for (std::uint32_t i = 0; i < n; ++i) {
      s.goods.push_back(number);
      s.prices.push_back(20 + number % 7 * 10);
      s.many.push_back(2 + number % 5);
      ++number;
    }
  }
  return s;
}

inline GoodWanted want(const Shop& s, std::uint32_t at) {
  GoodWanted w{.numbers = s.goods, .place = at, .left_out = {}, .price = s.prices[at], .only_show = false};
  if (s.sells) w.sells = proto::WareThing{proto::ItemKind::Goods, s.goods[at]};
  return w;
}

}  // namespace en::shell::test
