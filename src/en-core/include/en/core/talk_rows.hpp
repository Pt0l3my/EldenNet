// What a person's own list holds for the Tarnished now (proposal 0024 §3; O285): the entries that the game would show
// if its talk were opened this moment, read beforehand from the talk's script on the player's own PC, each told only
// while all that the script asks on its way there is known and holds.
//
// The words are the game's: in memory alone, in the prompt and on our own surfaces, never in a log, a recording or a
// file. The entry that only takes leave is no offer: it stands on no surface and in no prompt.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr std::size_t kTalkRowsMost = 12;
// What stands for one in the store once the Tarnished has said it (the box's buttons say it for them): the game's words
// are kept in memory alone.
inline constexpr std::string_view kFromTheList = "(asked what they had to tell)";
// And for one that opens goods: nobody says a word for it (the owner, 2027-01-02). What was done, in our own words.
inline constexpr std::string_view kToTheirWares = "(turned to their wares, to buy)";
inline constexpr std::string_view kToOwnGoods = "(turned out their own pack, to sell)";
inline constexpr std::size_t kTalkRowBytes = 96;

struct TalkRow {
  enum class Leads : std::uint8_t {
    Unknown,
    Talk,   // to lines of theirs
    Shop,   // to goods
    Sell,   // to what the player has, for the one they talk with to buy
    Other,  // to another menu, or to something the game does
    Leave,  // nowhere: the talk ends
  };
  static constexpr std::size_t kLeads = static_cast<std::size_t>(Leads::Leave) + 1;  // how many there are
  std::int64_t entry = 0;  // the game's number of it, within the list
  std::string words;       // as the game shows it, on one line
  Leads leads = Leads::Unknown;

  friend bool operator==(const TalkRow&, const TalkRow&) = default;
};

struct TalkRows {
  proto::ChrHandle body;
  std::vector<TalkRow> rows;

  friend bool operator==(const TalkRows&, const TalkRows&) = default;
};

[[nodiscard]] std::string_view to_string(TalkRow::Leads l) noexcept;

// The rows as our own surfaces and the prompt have them, in the list's order: words on one line, those with none left
// out, as is an entry that takes leave, one whose words are longer than kTalkRowBytes and one said twice.
[[nodiscard]] std::vector<TalkRow> offered(std::vector<TalkRow> rows);

}  // namespace en::core
