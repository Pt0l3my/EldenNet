#pragma once
// What the wares' reader asks of the game's thread, and what it is told (O285; proposal 0024 §6): the goods between two
// rows of the game's table of shops as they are at this moment, what things are that stand in no shop, what the player
// carries, and a thing's words. Read-only, a few at a time, within the tick's own bounds. Nothing of it buys or sells anything.
//
// The names and the words are the game's. They pass in memory alone, on a channel of their own: never in a snapshot,
// which is recorded, never in a log, and never in a file of ours.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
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

// One of the player's own as it stands in their list: what it is; a number that LIKELY no other thing of theirs has, the
// same for as long as they have it; how many there are of it; and whether it is worn or in a hand. That isn't known where
// another of theirs has the same kind and number as one that is worn, for it may be either, nor where nothing says what is.
struct OwnThing {
  WareThing ware;
  std::uint32_t one = 0, many = 1;
  std::optional<bool> worn;

  friend constexpr bool operator==(const OwnThing&, const OwnThing&) = default;
};

struct WaresAsk {
  // Rows: the bytes of a kind's own rows, for a probe build that finds out what stands where (eldennet's wares_census).
  // Things: what `how_many` of `some` are, wherever they are: no shop has to have them; `raw`, for the same build: with
  // the bytes of each one's own row. Own: what the player carries.
  // Words: of `thing` and `number`, or, where `how_many` isn't 0, of each of `some`.
  enum class Kind : std::uint8_t { Goods, Words, Rows, Things, Own };
  std::uint32_t ref = 0;
  Kind kind = Kind::Goods;
  std::uint32_t first = 0, last = 0;  // of Goods: the shop's rows, both in it; of Rows: their places in the table
  ItemKind thing = ItemKind::Goods;   // of Words and of Rows: what it is; and its number; of Rows how many of them, spread
  std::uint32_t number = 0;
  std::array<WareThing, kWareThings> some{};
  std::uint32_t how_many = 0;  // more than there is room for: as many as there is
  bool raw = false;

  friend constexpr bool operator==(const WaresAsk&, const WaresAsk&) = default;
};

// The answer: to Goods one for each row that the table has, in its order, and then End; to Words the short text, the
// long one, and then End. A text that the game doesn't have isn't told; of several things `row` is the one's place in
// the ask, from 0. To Rows one for each place, and End. To Things a
// Good for each of them in the ask's order, and End: `row` is its place in the ask, from 0, and nothing of a shop's is told.
// To Own many of them at a time in the list's order (own_thing), and End: `row` is how many they were, and `number`, where
// it couldn't be read, which check it failed (OwnMiss).
struct WaresTold {
  enum class What : std::uint8_t { Good, Short, Long, Raw, Own, End } what = What::End;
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
  // What a merchant gives for one, in runes, as its own row has it (of Raw too); below 0 LIKELY: nobody takes it. Of a
  // weapon made stronger it is the plain one's: the game's own page gave such a one the sum of its plain neighbours (seen
  // once, 2027-01-02).
  std::optional<std::int32_t> sell;
  std::uint32_t offer_flag = 0, stock_flag = 0;  // the numbers of the two flags; 0: it has none
  // Of Good and of Raw: what sort of thing it is, by the game's own number; and its place among things that are put in
  // order, the lower the earlier, as its row has it. Whether that is one, eldennet's WaresOrder finds out in play.
  std::optional<std::uint32_t> group, order;

  std::uint32_t bytes = 0;                 // of Raw, of Own and of a Good asked for with them, and what they are
  std::array<std::byte, kWareRow> raw{};

  FixedString<kWareText> text;             // of Good the name; of Short and Long the words

  friend constexpr bool operator==(const WaresTold&, const WaresTold&) = default;
};

// Why the player's own things weren't told: the layout doesn't say where they are; nobody in the world, or no sheet; the
// list's head or its entries couldn't be read; the head says what none can; and as many things as it counts weren't there,
// three readings on end.
enum class OwnMiss : std::uint8_t { None, NoLayout, NoPlayer, Unread, Odd, Uncounted };
[[nodiscard]] constexpr std::string_view to_string(OwnMiss m) noexcept {
  constexpr std::array<std::string_view, 6> kNames{"none", "no_layout", "no_player", "unread", "odd", "uncounted"};
  const auto at = static_cast<std::size_t>(m);
  return at < kNames.size() ? kNames[at] : "none";
}

// The player's own in an answer's bytes, twelve for each.
inline constexpr std::size_t kOwnMost = 3'072;  // things of one list, at most
inline constexpr std::uint32_t kOwnMany = 0x3FFF'FFFF;  // more than this of one thing is told as this
inline constexpr std::size_t kOwnBytes = 12;
inline constexpr std::size_t kOwnTold = kWareRow / kOwnBytes;
// Put behind those there; false: no room for another.
inline bool put_own(WaresTold& to, const OwnThing& thing) noexcept {
  if (to.bytes + kOwnBytes > to.raw.size()) return false;
  const std::uint32_t many = thing.many < kOwnMany ? thing.many : kOwnMany;
  const std::uint32_t worn = !thing.worn ? 0u : *thing.worn ? 2u : 1u;
  const std::uint32_t words[3] = {
      static_cast<std::uint32_t>(thing.ware.kind) << 28 | (thing.ware.number & 0x0FFF'FFFFu), thing.one, many | worn << 30};
  std::memcpy(to.raw.data() + to.bytes, words, kOwnBytes);
  to.bytes += kOwnBytes;
  return true;
}
[[nodiscard]] inline std::size_t own_count(const WaresTold& of) noexcept {
  return std::min<std::size_t>(of.bytes, of.raw.size()) / kOwnBytes;
}
// `i` below own_count. Nothing where its kind is none.
[[nodiscard]] inline std::optional<OwnThing> own_thing(const WaresTold& of, std::size_t i) noexcept {
  std::uint32_t words[3]{};
  std::memcpy(words, of.raw.data() + i * kOwnBytes, kOwnBytes);
  if (words[0] >> 28 >= kItemKinds) return std::nullopt;
  const std::uint32_t worn = words[2] >> 30;
  return OwnThing{{static_cast<ItemKind>(words[0] >> 28), words[0] & 0x0FFF'FFFFu}, words[1], words[2] & kOwnMany,
                  worn == 0 ? std::nullopt : std::optional(worn != 1)};
}

}  // namespace en::proto
