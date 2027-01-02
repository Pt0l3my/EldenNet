#pragma once
// One press of "Buy" or "Sell" on EldenNet's own screen, from the core's order to the word on how it ended (O286's note
// of 2027-01-01; docs/ops/spikes/2026-12-28-a-key-for-the-player.md, §11 and §12). The way in has opened the game's own
// page by now, or is about to; this waits for it, finds the wanted thing there and lets the light go to it
// (goods_taps.hpp).
//
// - **By the page's own list, and by no order of ours.** What stands in each of its cells the page itself tells
//   (proto::Ui::page_things). The wanted thing has to stand there once: to buy, by its kind and number; to sell, by the
//   handle that the player's list has it by, as the very thing. Where that list doesn't come, or has the thing twice or
//   not at all, nothing is pressed and the open page is the player's.
// - **The right one of the two pages**, by the act that the talk's script opens with it. On the other one a press would
//   sell what was to be bought.
// - **The player's own things stand there by kinds**, one at a time. A page opened on another kind than the wanted one
//   is taken to it first, a kind at a press, each looked at before the next; or, where nobody knows the keys for it,
//   left.
// - **Two looks that say the same** before it begins, as before each choice. A list that is another one later on,
//   before the choice, ends it.
// - **The first of each page in a run of the game only shows** the light going there and back.
//
// Pure: it sees the page as the snapshot has it, and asks for one tap at a time. T6's.
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/core/purchase.hpp"
#include "en/proto/snapshot.hpp"
#include "en/shell/goods_taps.hpp"

namespace en::shell {

// For the page to come, or a kind of things on it, and to be told whole.
inline constexpr std::uint64_t kDealPageMs = 4'000;
// For all of that together, until the light is sent to the thing. Both begin once the line of their list that leads to
// the page has been chosen: the order comes as that begins, and it may take seconds (line_pick.hpp).
inline constexpr std::uint64_t kDealFindMs = 6'000;
// And from the order to the choice on the page, or nothing is chosen: with what then follows (goods_pick.hpp) the core
// has its word in time (core::Purchase waits 25 s for it), and never says that it can't tell before the last press.
inline constexpr std::uint64_t kDealMs = 15'000;
inline constexpr std::uint64_t kDealMostMs = kDealMs + kGoodsPaidMs + kGoodsProofMs + kGoodsLeaveMs;
static_assert(kDealMostMs < 25'000);

// What the core is told.
[[nodiscard]] core::BuyEnd told(GoodsEnd e) noexcept;

class GoodsDeal {
 public:
  enum class Side : std::uint8_t { Unknown, Buy, Sell };
  struct Look {
    const proto::Ui* ui = nullptr;
    Side side = Side::Unknown;           // which of the two the open entry leads to
    std::optional<std::uint32_t> runes;  // the player's
    std::uint64_t at = 0;                // when it was looked at
    bool kinds = false;                  // the keys that change the kind of things on the page are known
    bool leading = false;                // the line of their list that leads to it is still being chosen
  };
  struct End {
    core::BuyGood good;
    GoodsEnd how = GoodsEnd::Gone;
    std::uint32_t taps = 0;  // moves asked for
    std::uint32_t cells = 0;  // on the page; 0: it never told them
    std::uint64_t ms = 0;    // since the order
    bool chose = false;
  };

  // What it is, by what we showed of it, and for a sale where it stands among the kinds.
  struct What {
    proto::WareThing ware;
    std::optional<proto::WareTab> tab = {};
  };

  // `what`: nothing where our own goods are gone, and then it ends at once. One that is under way goes on, and the new
  // one ends as refused.
  void want(const core::BuyGood& good, const std::optional<What>& what, std::uint64_t now);
  void over(const LineTaps::Over& o);

  // The player's list, for a sale: whether it is to be read at all now, and once more; and each that came.
  [[nodiscard]] bool keeps_list() const noexcept { return order_ && order_->good.selling; }
  [[nodiscard]] bool wants_list() const noexcept { return taps_.wants_list(); }
  void list(std::span<const Carried> all, std::uint64_t begun_ms) { taps_.list(all, begun_ms); }

  // Each wake. `stands`: in the world, with the feature on, and at peace.
  [[nodiscard]] std::optional<End> step(const Look& look, LineTaps::Hand hand, bool stands, std::uint64_t now,
                                        const GoodsTaps::Ask& ask);

  [[nodiscard]] bool busy() const noexcept { return order_.has_value() || refused_.has_value(); }
  [[nodiscard]] bool trusted(bool sells) const noexcept { return taps_.trusted(sells); }
  [[nodiscard]] bool spoiled(bool sells) const noexcept { return taps_.spoiled(sells); }

 private:
  struct Order {
    core::BuyGood good;
    std::optional<What> what;
    std::uint64_t since = 0;
  };
  std::optional<GoodsEnd> begin(const Look& look, std::uint64_t now, const GoodsTaps::Ask& ask);
  std::optional<GoodsEnd> to_kind(const Look& look, std::uint8_t to, std::uint64_t now, const GoodsTaps::Ask& ask);
  [[nodiscard]] std::vector<std::uint32_t> ids(const proto::Ui& ui) const;
  [[nodiscard]] PageSeen seen(const Look& look) const;
  End ended(GoodsEnd how, std::uint64_t now);

  std::optional<Order> order_;
  std::optional<core::BuyGood> refused_;
  GoodsTaps taps_;
  bool came_ = false;                 // the page, at some look
  std::vector<std::uint32_t> cells_;  // what stands on it, as it began or as the look before this one said
  std::uint64_t cells_at_ = 0;
  std::uint32_t window_ = 0;
  std::uint8_t tab_ = proto::Ui::kNoTab;

  // On the way from kind to kind: the tap under way (0: none), how the last one ended and when, and where it leads.
  std::uint64_t ticket_ = 0, from_ms_ = 0, led_ms_ = 0;
  std::optional<Tapped> tapped_;
  std::optional<std::uint8_t> next_;
  std::uint64_t given_ms_ = 0;
  std::uint32_t kinds_ = 0;  // presses for it
  std::uint8_t kind_ = proto::Ui::kNoTab;  // the one that the page showed last, and since which look
  std::uint64_t kind_at_ = 0;
};

}  // namespace en::shell
