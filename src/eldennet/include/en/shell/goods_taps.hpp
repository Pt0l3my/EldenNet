#pragma once
// A good bought for the Tarnished (goods_pick.hpp) between what it looks at and what it asks: the page of goods as each
// look at the game has it, and GraceUI's taps, each answered at once and over some time later. LineTaps (line_taps.hpp)
// does the same for a line of a talk; here less is forgiven, for runes are at stake:
//
// - **The player's hand ends it, and it doesn't begin anew.** A camera turned with the mouse moves the light, so nothing
//   is chosen after it until "Buy" is pressed again.
// - **Once the good is chosen it is followed to its end**, whatever becomes of our screen: nothing more is pressed then,
//   and only the runes are looked at, so that the player is told what became of them.
//
// - **A sale is proven by the list of what the player carries** (sale.hpp). The good is chosen only once that list was read
//   anew with the page already up, and the list is asked for again from then on, as often as it comes.
//
// Pure: the DLL brings the looks and asks GraceUI. Called by nothing yet: a page of goods takes no tap of ours until the
// player has allowed it by a switch of its own (GraceUI's G58), and until the game's number of the lit good is known.
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "en/shell/goods_pick.hpp"
#include "en/shell/line_taps.hpp"
#include "en/shell/sale.hpp"

namespace en::shell {

class GoodsTaps {
 public:
  using Ask = std::function<LineTaps::Asked(PageTap)>;  // GraceUI's word at once, with the number its end comes with
  struct Look {                                         // one look at the game
    PageSeen seen;
    std::optional<std::uint32_t> runes;
  };
  struct End {
    GoodsEnd how = GoodsEnd::Gone;
    std::uint32_t taps = 0;  // moves asked for
    std::uint64_t ms = 0;    // since "Buy"
    bool chose = false;      // the good was chosen on the page: runes may have gone
  };

  // False, and nothing begun, where GoodsPick begins nothing or one is under way.
  bool want(const GoodWanted& wanted, std::uint32_t runes, std::uint64_t now);
  // A tap is over, as GraceUI told it.
  void over(const LineTaps::Over& o) { news_.push_back(o); }
  // To sell: whether the player's list is to be read once more (OwnList::again), and each that came, with the time at
  // which its reading began.
  [[nodiscard]] bool wants_list() const noexcept;
  void list(std::span<const Carried> all, std::uint64_t begun_ms);
  // Each wake, with the newest look. `stands`: our screen that it was asked on is still there, and the player at peace.
  [[nodiscard]] std::optional<End> step(const Look& look, LineTaps::Hand hand, bool stands, std::uint64_t now,
                                        const Ask& ask);
  // The feature is turned off or the world is left: nothing more is pressed, and nobody is told.
  void stop() noexcept;

  [[nodiscard]] bool busy() const noexcept { return pick_.busy(); }
  [[nodiscard]] bool chose() const noexcept { return chose_; }  // the good's own tap was taken
  [[nodiscard]] std::uint32_t moves() const noexcept { return pick_.taps(); }
  [[nodiscard]] bool spoiled(bool sells = false) const noexcept { return pick_.spoiled(sells); }
  [[nodiscard]] bool trusted(bool sells = false) const noexcept { return pick_.trusted(sells); }

 private:
  bool prove();
  void clear() noexcept;

  GoodsPick pick_;
  std::uint64_t since_ = 0;
  std::uint64_t ticket_ = 0;  // the tap under way; 0: none
  bool later_ = false;        // the last ask was put off
  bool chose_ = false;        // the good's tap was taken
  std::vector<LineTaps::Over> news_;

  // A sale's: what is sold and for how much; since when its page is up, at least as long as it is asked for, or since
  // the runes last moved on it; the newest list; and what the player had before the choice, by which the proof goes.
  std::optional<proto::WareThing> ware_;
  std::uint32_t sum_ = 0;
  std::optional<std::uint64_t> page_ms_;
  std::optional<std::uint32_t> seen_runes_;  // at the look before, on the way to the choice
  std::vector<Carried> list_, before_;
  std::uint64_t begun_ms_ = 0;
  bool fresh_ = false;  // it came since the last wake
  std::uint32_t runes_ = 0;
  SaleProof proof_;
};

}  // namespace en::shell
