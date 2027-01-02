#pragma once
// One piece of a thing of the player's own, sold on the game's page from EldenNet's own screen (O286's note of
// 2027-01-01; docs/quarry/2027-01-01-a-sale-in-one-go.md): what came of it, and where the things stand on that page.
//
// - **The list proves it, and not the runes alone.** They rise for other reasons as well, when something dies near by of
//   a wound or by a summoned spirit. So it is sold when the list of what the player carries (own_goods.hpp) has one piece
//   fewer of it, and everything else as it was. The runes only have to be up by the sum or more.
// - **Things are told by kind and number**, and counted over the whole list: whether a thing keeps its own number in the
//   list when a piece of it goes, nobody has seen. What there are two entries of is not sold for the player anyway.
// - **More of something is no matter.** Less of anything but the one piece is: then the wrong thing went, and nothing
//   is sold for the player any more until the game is started again.
// - **A list that was begun before the choice says nothing**, for it may be from before. And less of something else, or
//   too few runes, has to be said twice or to the end: the two are read one after the other.
// - **On the page each sort begins a row of its own** (round 74), and the places left empty at a row's end are places for
//   the light all the same.
//
// Pure: nothing here reads the game or presses a key. goods_deal.hpp goes by it.
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "en/shell/own_goods.hpp"

namespace en::shell {

inline constexpr std::uint64_t kSaleMs = 2'000;       // from the last choice, for the list to have changed
inline constexpr std::uint64_t kSaleSettledMs = 500;  // after it, for a list that is as before to mean anything

// For the log, and the line that our screen shows.
enum class SaleEnd : std::uint8_t {
  Sold,     // one piece fewer, and the runes up by the sum or more, or not to be read
  Short,    // one piece fewer, and the runes up by less
  Wrong,    // less of something else, or more than one piece of it gone
  Nothing,  // all as it was
  Untold,   // no list could be read since: nobody can say
};
[[nodiscard]] std::string_view to_string(SaleEnd e) noexcept;

class SaleProof {
 public:
  // Before the choice, and as late as can be: what the player carries, which of it is to be sold, for how much, and the
  // runes they have.
  // False, and nothing begun: it isn't there, stands there twice, there aren't two pieces of it, or it has no sum.
  bool begin(std::span<const Carried> before, const proto::WareThing& ware, std::uint32_t sum, std::uint32_t runes);
  // The last choice was given: the time runs from here.
  void chosen(std::uint64_t now_ms);

  // What is known by now: whenever a list was read, with the time at which its reading began, and as time goes by.
  // Nothing, as long as it can't be told.
  [[nodiscard]] std::optional<SaleEnd> list(std::span<const Carried> now, std::uint64_t begun_ms,
                                            std::optional<std::uint32_t> runes, std::uint64_t now_ms);
  [[nodiscard]] std::optional<SaleEnd> tick(std::optional<std::uint32_t> runes, std::uint64_t now_ms);

  void stop() noexcept { chosen_ms_.reset(), ware_.reset(); }
  [[nodiscard]] bool busy() const noexcept { return ware_.has_value(); }
  [[nodiscard]] bool spoiled() const noexcept { return spoiled_; }  // nothing more is sold in this run of the game

 private:
  struct Many {
    proto::WareThing ware;
    std::uint64_t many = 0;
  };
  enum class Says : std::uint8_t { Nothing, AsBefore, OneFewer, Wrong };
  [[nodiscard]] static std::vector<Many> counted(std::span<const Carried> all);
  [[nodiscard]] Says against_before(std::span<const Carried> now) const;
  std::optional<SaleEnd> ended(SaleEnd e);

  std::vector<Many> before_;  // in the order of their wares
  std::optional<proto::WareThing> ware_;
  std::uint32_t sum_ = 0, runes_ = 0;
  std::optional<std::uint64_t> chosen_ms_;
  Says says_ = Says::Nothing;  // the newest list begun since
  bool spoiled_ = false;
};

// Where things stand on a page with `across` in a row, row by row from 0, each sort beginning a row of its own. The
// numbers are by place, 0 where nothing stands. After the last thing no empty place is told: whether the light goes there
// nobody has seen.
struct PagePlaces {
  std::vector<std::uint32_t> of;       // for each thing, in the page's order
  std::vector<std::uint32_t> numbers;  // for each place
};
// `numbers` and `sorts` are the things' own, in the page's order. Nothing, if they aren't as many.
[[nodiscard]] PagePlaces page_places(std::span<const std::uint32_t> numbers, std::span<const std::uint32_t> sorts,
                                     std::uint32_t across);

}  // namespace en::shell
