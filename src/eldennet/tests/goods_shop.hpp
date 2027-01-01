#pragma once
// A shop of our own, and the game's page of goods in it: it takes the taps and is looked at ten times a second, as the
// game's is. For the tests of a good bought for the player (goods_pick.hpp, goods_taps.hpp).
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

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

inline Shop shop_of(std::uint32_t n) {
  Shop s;
  for (std::uint32_t i = 0; i < n; ++i) {
    s.goods.push_back(100 + i);
    s.prices.push_back(20 + 10 * i);
  }
  return s;
}

inline GoodWanted want(const Shop& s, std::uint32_t at) {
  return {.numbers = s.goods, .place = at, .left_out = {}, .price = s.prices[at], .only_show = false};
}

}  // namespace en::shell::test
