// One good bought or sold from our own screen in one go (O286's note of 2027-01-01; docs/ops/spikes/
// 2026-12-28-a-key-for-the-player.md, §11 and §12): "Buy" on the goods beside somebody, or "Sell" on the player's own,
// each with a lock of its own. The way into the game's own page is
// way_in.hpp's; once that page is being opened, the shell is asked for the rest, once (Outputs::buy), and tells how it
// ended (CoreInput::BuyOver). What is pressed, and when, is the shell's. Here stand what is looked at before any key,
// the words for every end, and the lock.
//
// - Before any key: it is for sale still, it is paid in runes, and the Tarnished has as many. What isn't paid in runes
//   is left to their own hand, on the page that opens. Of their own things the shell tells those alone that may go by
//   our hand; what is not among them is theirs to sell there.
// - One piece for each press of "Buy", and one purchase at a time.
// - Nothing is ever called bought that may not be, nor the other way about: where it can't be told, the words say that.
// - After a sum that isn't the price, or a number of the game's that isn't ours, "Buy" leads into the shop and no
//   further until the game is started again (`shut`).
//
// Pure. A good's row and its price are numbers; its name isn't known here.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/conversation.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

// A good of the open shop that is for sale now, or a thing of the player's own that may be sold for them.
struct WareNow {
  std::uint32_t ware = 0;   // its row's number, as the grid has it
  std::uint32_t price = 0;  // in runes; 0: it is paid with something else, or its price isn't known

  friend bool operator==(const WareNow&, const WareNow&) = default;
};

// To the shell, once.
struct BuyGood {
  proto::ChrHandle body;
  std::uint32_t ware = 0;
  std::uint32_t price = 0;
  bool selling = false;     // the player's own, one piece of it, on the page for that
  std::uint32_t order = 0;  // counts up, so that an answer that comes late is never taken for another order's

  friend bool operator==(const BuyGood&, const BuyGood&) = default;
};

enum class BuyEnd : std::uint8_t {
  Bought,   // the runes have fallen by its price; or sold: the player has one piece fewer of it, and its sum more
  Shown,    // the first of a start: the light went to it and back, and nothing was chosen
  Gone,     // the page closed before the choice
  Slow,     // their talk took too long, and the shell was never asked
  Unsure,   // the right thing wasn't surely lit: nothing was chosen
  Differs,  // the game's number for what is lit isn't ours: nothing was chosen
  Player,   // the player pressed something
  Refused,  // GraceUI takes no such press of ours
  Asks,     // the game asks something that is the player's to answer
  Nothing,  // chosen, and the runes haven't moved, or they have as many of it as before
  Untold,   // chosen, and it can't be told
  Wrong,    // the runes have fallen by another sum, or something else of theirs is gone
};
[[nodiscard]] std::string_view to_string(BuyEnd e) noexcept;

struct BuyNote {  // for the log, in fixed words
  enum class What : std::uint8_t {
    Short,   // the runes don't reach
    Left,    // it isn't for sale any more
    ByHand,  // not paid in runes, or not sold for the player: the page is theirs
    Asked,   // the shell is asked, in `ms` from the press
    Over,    // as `end` says, in `ms`
  };
  What what = What::Asked;
  std::uint64_t ms = 0;
  std::optional<BuyEnd> end = {};
  bool selling = false;

  friend bool operator==(const BuyNote&, const BuyNote&) = default;
};
[[nodiscard]] std::string_view to_string(BuyNote::What what) noexcept;

class Purchase {
 public:
  // From the press until the page is being opened. GraceUI takes presses on goods for thirty seconds after the player's
  // own, and what is pressed there takes some of them: begun later it would stop halfway, with the game's box open.
  static constexpr Mono kMostMs = 20'000;
  // For the shell's answer, from when it is asked: its own bounds are 17.5 s together (goods_pick.hpp). Whatever the
  // way in took, somebody's greeting for one, is no part of it, or a purchase that is being proved would be given up.
  static constexpr Mono kAnswerMs = 25'000;

  explicit Purchase(bool selling = false) noexcept : selling_(selling) {}

  // What the open shop has, whenever it changes.
  void wares(std::vector<WareNow> now) { wares_ = std::move(now); }

  // "Buy" or "Sell". True: the way into the shop may begin, with or without a purchase after it.
  [[nodiscard]] bool want(proto::ChrHandle body, std::uint32_t ware, std::uint32_t runes, Mono now);
  // How the way in ended: the entry is being chosen in their list, or nothing came of it.
  void led(bool chosen) noexcept;
  void over(const BuyGood& good, BuyEnd end, Mono now);

  struct Out {
    std::optional<BuyGood> buy;  // once
    std::optional<std::string> notice;
    std::vector<BuyNote> notes;
  };
  [[nodiscard]] Out step(Mono now);
  void clear() noexcept { at_.reset(); }  // another world: the shell has stopped by itself
  // The way in is gone, with new content for one. What the shell has in hand already goes on, and its end is told.
  void lose_way() noexcept {
    if (at_ && !at_->asked) at_.reset();
  }

  [[nodiscard]] bool busy() const noexcept { return at_.has_value(); }
  [[nodiscard]] bool shut() const noexcept { return shut_; }

 private:
  struct At {
    BuyGood good;
    Mono since = 0;
    bool in = false;     // the shop's page is being opened
    std::optional<Mono> asked = {};  // when the shell was
  };
  void note(BuyNote::What what, Mono since, Mono now, std::optional<BuyEnd> end = {});
  void ended(BuyEnd end, Mono now);

  bool selling_ = false;
  std::uint32_t orders_ = 0;
  std::vector<WareNow> wares_;
  std::optional<At> at_;
  bool shut_ = false;
  std::optional<std::string> notice_;
  std::vector<BuyNote> notes_;
};

}  // namespace en::core
