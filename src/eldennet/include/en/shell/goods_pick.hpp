#pragma once
// One good bought for the Tarnished from EldenNet's own screen (O286's note of 2027-01-01; docs/ops/spikes/
// 2026-12-28-a-key-for-the-player.md, §11): the light goes to it on the game's page of goods, it is chosen, and the
// runes tell whether it was bought. Pure, as LinePick is, whose ways it shares: looked at before each tap and after it,
// shown to work before the first choice, and ended by whatever isn't as it was.
//
// - **Chosen only as what the game itself says is lit.** The lit thing's own number must be the wanted one. Its place
//   only leads the light there: a page that tells no number is never chosen on, and a number that stands there twice
//   is never bought by. A page with another count of things than ours, or that tells none, isn't
//   pressed on at all.
// - **Shown before the first purchase.** In each run of the game the light first goes to a good and back with nothing
//   chosen (`only_show`), and the game's number must be ours at every step of it (`trusted`). Until then nothing is
//   bought; and one number that isn't ours, then or later, ends it for that run.
// - **One piece.** A box that asks how many must say 1. Another number, or another window, is left to the player.
// - **Nothing is pressed twice.** One choice on the page, one in the box, one key back, and that one only while the
//   page is seen to stand, for elsewhere the same key does something else. After the choice the runes are looked at:
//   fallen by the price, it is bought; by another sum, something else was, and nothing is bought for the player any
//   more until the next start (`spoiled`).
// - **A sale goes the same way** (`GoodWanted::sells`), and a few things are otherwise, for no trader gives a thing back:
//   what proves it is the list of what the player carries, and not the runes (sale.hpp); empty places stand on that
//   page, where the game has to say that nothing does; nothing begins there while anything of it is unknown to us; and
//   it has to be shown there by itself that the light goes right.
// - **Where empty places stand the light goes along the rows alone**, one place after another to the right, and from a
//   row's end to the next: so it was seen to go (round 75). Down from a place with nothing below it leads to the top of
//   the page, and nobody has seen what it does above an empty one.
// - **One look decides nothing.** The page is read while the light moves, so a place may come with the number before
//   it. What is chosen has been seen so twice, by two looks, and so has whatever ends it for not fitting. And after
//   a step the number must have changed as well as the place, however late it comes: until then the light is still on
//   its way.
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "en/proto/wares_read.hpp"
#include "en/shell/line_pick.hpp"
#include "en/shell/sale.hpp"

namespace en::shell {

inline constexpr std::uint64_t kGoodsMs = 10'000;    // from the first step to the choice on the page
inline constexpr std::uint64_t kGoodsPaidMs = 2'000; // after a choice, for a box to come or the runes to fall
inline constexpr std::uint64_t kGoodsProofMs = 4'000;  // for the word on a sale, which has its own time (kSaleMs)
inline constexpr std::uint64_t kGoodsLeaveMs = 1'500;  // for the page to close
inline constexpr std::uint64_t kGoodsTwiceMs = 60;     // between the two looks that say the same
inline constexpr std::uint32_t kGoodsTaps = 36;      // GraceUI takes forty in ten seconds
inline constexpr std::uint32_t kGoodsMost = 400;     // no page holds more

// The last two change the kind of things that the page shows, one on and one back (goods_deal.hpp).
enum class PageTap : std::uint8_t { None, Up, Down, Left, Right, Choose, Back, NextKind, PreviousKind };

// What stands in front at one look.
struct PageSeen {
  enum class Kind : std::uint8_t {
    Other,     // none of these, or nothing
    Goods,     // the page of goods, where the trader's are bought
    Own,       // and the one where the player's own are sold
    Pieces,    // the box that asks how many
    Question,  // a yes or no
  };
  Kind kind = Kind::Other;
  std::uint32_t id = 0;                 // the page's, the same for as long as it stands, and that of the box over it
  std::uint32_t across = 0;             // how many stand in one row of it
  std::optional<std::uint32_t> count;   // how many things it has
  std::optional<std::uint32_t> place;   // the lit one's, from 0, row by row; with a box up, the one that it is for
  std::optional<std::uint32_t> number;  // the lit one's own number; 0 where the game says that nothing stands there
  std::optional<std::uint32_t> pieces;  // what the box says
  std::uint64_t at = 0;                 // when it was looked at

  friend bool operator==(const PageSeen&, const PageSeen&) = default;
};

// As our own screen has it. Each number is the good's own on the whole page: its row in the shops' table, or the
// thing's together with its kind, for a weapon and a tool may have the same.
struct GoodWanted {
  std::vector<std::uint32_t> numbers;  // of all that we show, in the game's order, each one's own; to sell: of each
                                       // place, 0 for an empty one (page_places)
  std::uint32_t place = 0;             // the wanted one's among them
  std::vector<std::uint32_t> left_out;  // what we don't show, for something of it isn't known: the page may have it
  std::uint32_t price = 0;             // in runes; to sell: what one piece of it brings
  bool only_show = false;              // the first round's: to it and back again, and nothing is chosen
  std::optional<proto::WareThing> sells = {};  // one piece of this is to be sold, and not bought
};

// For the log, and the line that our screen shows.
enum class GoodsEnd : std::uint8_t {
  Bought,   // the runes have fallen by its price
  Sold,     // one piece of it is gone, and nothing else
  Shown,    // the light was on it and is back where it stood (`only_show`)
  Gone,     // the page went before the choice
  Changed,  // it isn't the page that was there, or the runes aren't what they were
  Lost,     // the light didn't go where it was sent
  Far,      // it stands further along than we go
  Unsure,   // the page isn't as ours, or doesn't tell what is lit: nothing was chosen
  Differs,  // the game's number isn't ours at a place where it should be
  Player,   // the player pressed something
  Refused,  // GraceUI takes no taps of ours
  Late,     // out of time
  Asks,     // a yes or no came, or a box with another number than 1: the player's
  Nothing,  // chosen, and the runes haven't moved
  Untold,   // chosen, and the runes can't be read: nobody can say whether it was bought
  Wrong,    // the runes have fallen by another sum; or something else was sold
  Short,    // sold, for fewer runes than it should bring
};
[[nodiscard]] std::string_view to_string(GoodsEnd e) noexcept;

// The next single step of the light from one place to another, and where it leads. Never over an end, and never to a
// place that a last row may not have: up before across, and across before down. `along`: to the right and to the left
// alone, from each row's end to the next row.
struct PageStep {
  PageTap tap = PageTap::None;
  std::uint32_t to = 0;
};
[[nodiscard]] PageStep page_step(std::uint32_t from, std::uint32_t to, std::uint32_t across,
                                 bool along = false) noexcept;

class GoodsPick {
 public:
  // False, and nothing begun: one is under way, one went wrong, the runes don't reach, its number isn't its own alone,
  // or it is to be bought before the light was shown to go right.
  bool begin(const GoodWanted& wanted, std::uint32_t runes, std::uint64_t now);

  struct In {
    std::uint64_t now = 0;
    PageSeen seen;                     // the newest look
    std::optional<std::uint32_t> runes;  // the player's, of the same look
    bool ours = false;                 // no key of the player's reaches the game
    Tapped tapped = Tapped::Nothing;
    std::optional<SaleEnd> sale = {};  // what the list of the player's things says of a sale, once it says it
  };
  struct Out {
    PageTap tap = PageTap::None;
    std::optional<GoodsEnd> end;
  };
  Out step(const In& in);
  void stop() noexcept { want_.reset(); }

  [[nodiscard]] bool busy() const noexcept { return want_.has_value(); }
  // Bought or sold already, and on its way out.
  [[nodiscard]] bool paid() const noexcept { return stage_ == Stage::Leave; }
  // Each page has its own: what was shown on the one proves nothing on the other. What went wrong shuts both.
  [[nodiscard]] bool spoiled(bool sells = false) const noexcept { return spoiled_[sells ? 1 : 0]; }
  [[nodiscard]] bool trusted(bool sells = false) const noexcept {  // something may be bought, or sold
    return trusted_[sells ? 1 : 0] && !spoiled(sells);
  }
  [[nodiscard]] std::uint32_t taps() const noexcept { return taps_; }

 private:
  enum class Stage : std::uint8_t {
    Go,     // to the good
    Chose,  // chosen on the page
    Count,  // accepted in the box
    Leave,  // bought, or sold
  };
  Out ended(GoodsEnd e);
  Out asked(PageTap tap);
  void taken(std::uint64_t now);
  Out go(const In& in);
  Out after(const In& in);
  Out sold(const In& in);
  Out accept(const In& in);
  Out leave(const In& in);
  [[nodiscard]] PageSeen::Kind page() const noexcept;
  [[nodiscard]] std::uint32_t places() const;
  [[nodiscard]] bool ours(std::uint32_t place, std::uint32_t number) const;
  bool twice(const In& in);
  [[nodiscard]] bool stands_once(std::uint32_t number) const;

  std::optional<GoodWanted> want_;
  Stage stage_ = Stage::Go;
  bool along_ = false;  // empty places stand there
  std::uint32_t runes_ = 0;
  std::uint64_t since_ = 0, over_at_ = 0;
  std::optional<std::uint32_t> page_;   // the page's id at the first look
  std::optional<std::uint32_t> count_;  // and how many things it had
  PageTap asked_ = PageTap::None;
  std::uint32_t place_ = 0, past_ = 0;  // where the light goes; and how many places beyond our own
  std::optional<std::uint32_t> from_;   // where it stood at first
  bool shown_ = false;                  // it was on the good, and goes back
  std::uint32_t to_ = 0;
  std::optional<In> last_;  // the first look that said what the newest says
  std::optional<std::uint32_t> left_;  // the number of the place that the light was sent away from
  bool counted_ = false, moved_ = false, went_ = false, hands_off_ = false, back_ = false;
  std::uint32_t taps_ = 0;
  std::array<bool, 2> spoiled_{}, trusted_{};  // to buy, to sell
};

}  // namespace en::shell
