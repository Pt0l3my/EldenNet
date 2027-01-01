#pragma once
// What the wares' reader asks of the game's thread, and what it is told (O285; proposal 0024 §6): the goods between two
// rows of the game's table of shops as they are at this moment, what things are that stand in no shop, and a thing's
// words. Read-only, a few at a time, within the tick's own bounds. Nothing of it buys or sells anything.
//
// The names and the words are the game's. They pass in memory alone, on a channel of their own: never in a snapshot,
// which is recorded, never in a log, and never in a file of ours.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "en/proto/fixed.hpp"
#include "en/proto/snapshot.hpp"

namespace en::proto {

inline constexpr std::size_t kWareText = 1800;   // bytes of a name or of one text, at most: a longer one is told as not read
inline constexpr std::size_t kWareUnits = 900;   // and UTF-16 units in the game
inline constexpr std::size_t kWaresMost = 200;   // goods of one shop told: as many as GraceUI's list has rows
inline constexpr std::size_t kWareSoldBits = 8;  // flags read from the one that counts what is sold

inline constexpr std::size_t kWareRow = 704;     // bytes of a thing's own row, at most
inline constexpr std::size_t kWareThings = 32;   // asked for by kind and number at once

// Where a good stands in a shop's window, in the window's order (LIKELY that of what the player carries): by its kind, and
// finer where the layout can tell (gal's WaresLayout). The names are EldenNet's.
enum class WareTab : std::uint8_t {
  Tools,
  Spirits,     // the ashes that call one
  Crafting,    // to make something of
  Upgrading,   // to make arms stronger
  Keys,        // what is kept: books, vessels, tools for good
  Sorceries,
  Incantations,
  WarAshes,    // the ashes for arms
  Melee,
  Ranged,      // bows, and what magic is cast with
  Ammunition,
  Shields,     // and torches
  Head,
  Body,
  Hands,
  Legs,
  Talismans,
  Notes,       // what is read
};
inline constexpr std::array<std::string_view, 18> kWareTabs{
    "tools", "spirits", "crafting", "upgrading", "keys", "sorceries", "incantations", "war_ashes", "melee",
    "ranged", "ammunition", "shields", "head", "body", "hands", "legs", "talismans", "notes"};  // in the layout and the log
[[nodiscard]] constexpr std::string_view to_string(WareTab t) noexcept { return kWareTabs[static_cast<std::size_t>(t)]; }

// A thing by its kind and its own number: a weapon's with its level, as the player carries it.
struct WareThing {
  ItemKind kind = ItemKind::Goods;
  std::uint32_t number = 0;

  friend constexpr bool operator==(const WareThing&, const WareThing&) = default;
};

struct WaresAsk {
  // Rows: the bytes of a kind's own rows, for a probe build that finds out what stands where (eldennet's wares_census).
  // Things: what `how_many` of `some` are, wherever they are: no shop has to have them.
  enum class Kind : std::uint8_t { Goods, Words, Rows, Things };
  std::uint32_t ref = 0;
  Kind kind = Kind::Goods;
  std::uint32_t first = 0, last = 0;  // of Goods: the shop's rows, both in it; of Rows: their places in the table
  ItemKind thing = ItemKind::Goods;   // of Words and of Rows: what it is; and its number; of Rows how many of them, spread
  std::uint32_t number = 0;
  std::array<WareThing, kWareThings> some{};
  std::uint32_t how_many = 0;  // more than there is room for: as many as there is

  friend constexpr bool operator==(const WaresAsk&, const WaresAsk&) = default;
};

// The answer: to Goods one for each row that the table has, in its order, and then End; to Words the short text, the
// long one, and then End. A text that the game doesn't have isn't told. To Rows one for each place, and End. To Things a
// Good for each of them in the ask's order, and End: `row` is its place in the ask, from 0, and nothing of a shop's is told.
struct WaresTold {
  enum class What : std::uint8_t { Good, Short, Long, Raw, End } what = What::End;
  enum class Got : std::uint8_t { Read, Unread, More };  // of End: all of it; not readable; more rows than kWaresMost
  std::uint32_t ref = 0;
  Got got = Got::Read;

  // Of Good. What a build's table doesn't place, or what can't be read, is not told.
  std::uint32_t row = 0;                   // (of Raw too)
  std::optional<ItemKind> thing;           // none: a kind that EldenNet doesn't know
  std::optional<WareTab> tab;              // (of Raw too)
  std::uint32_t number = 0;                // the thing's own
  std::optional<std::int32_t> price;
  std::optional<std::uint8_t> coin;        // what it is paid with; 0: runes
  std::optional<std::int32_t> amount;      // how many there are when nothing is sold; below 0: it never runs out
  std::optional<std::uint16_t> set;        // how many come at once
  std::optional<bool> offered;             // whether it is for sale at this moment: its flag is set, or it asks for none
  std::optional<std::uint8_t> sold;        // the flags from the one that counts, the first in the highest bit
  std::optional<std::uint32_t> icon;       // its picture's number
  // What a merchant gives for one, in runes, as its own row has it (of Raw too); below 0 LIKELY: nobody takes it. A weapon
  // made stronger has it only below 0: whether it is worth more than a plain one, no table read here tells.
  std::optional<std::int32_t> sell;
  std::uint32_t offer_flag = 0, stock_flag = 0;  // the numbers of the two flags; 0: it has none
  // Of Good and of Raw: what sort of thing it is, by the game's own number; and its place among things that are put in
  // order, the lower the earlier, as its row has it. Whether that is one, eldennet's WaresOrder finds out in play.
  std::optional<std::uint32_t> group, order;

  std::uint32_t bytes = 0;                 // of Raw, and what they are
  std::array<std::byte, kWareRow> raw{};

  FixedString<kWareText> text;             // of Good the name; of Short and Long the words

  friend constexpr bool operator==(const WaresTold&, const WaresTold&) = default;
};

}  // namespace en::proto
