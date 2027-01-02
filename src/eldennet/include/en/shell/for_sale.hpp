// What may be bought or sold in one go from our own screen, as the core looks at it first (en-core's purchase.hpp):
// each good's row and its sum in runes.
//
// - **Of the shop that is open** all that is for sale still, with 0 where it is paid with something else. What is sold
//   out stays on the screen, as it does on the game's own page, and can't be bought.
// - **Of the player's own** only what one piece can go of without harm, for no trader gives a thing back (by_hand;
//   docs/quarry/2027-01-01-a-sale-in-one-go.md): a tool with a sum that they have two or more of. All the rest they
//   sell in the shop themselves. Materials could go as well, but the game's page shows one tab at a time and opens with
//   the tools, and there is no press of ours that changes it yet.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "en/core/purchase.hpp"
#include "en/shell/own_goods.hpp"
#include "en/shell/wares.hpp"

namespace en::shell {

[[nodiscard]] inline std::vector<core::WareNow> for_sale(const Wares& w) {
  std::vector<core::WareNow> out;
  if (!w.is_open() || w.is_own()) return out;
  out.reserve(w.goods().size());
  for (const Wares::Good& g : w.goods()) {
    if (g.sold_out()) continue;
    out.push_back({g.row, g.runes ? static_cast<std::uint32_t>(std::max(g.price, 0)) : 0u});
  }
  return out;
}

// One piece of this, of the player's own, by our press.
[[nodiscard]] inline bool sold_here(const Wares::Good& g) {
  return g.tab == proto::WareTab::Tools && g.many >= 2 && by_hand(g) == ByHand::None;
}

[[nodiscard]] inline std::vector<core::WareNow> own_for_sale(const Wares& w) {
  std::vector<core::WareNow> out;
  if (!w.is_open() || !w.is_own()) return out;
  for (const Wares::Good& g : w.goods()) {
    if (sold_here(g)) out.push_back({g.row, static_cast<std::uint32_t>(g.price)});
  }
  return out;
}

}  // namespace en::shell
