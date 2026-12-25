#pragma once
// What the talk's reader asks of the game's thread, and what it is told (O267; proposal 0017 §3): which event flags
// stand, and the words of the game's own lines and answers by their numbers. Read-only, a few at a time, within the
// tick's own bounds.
//
// The words are the game's. They pass in memory alone, on a channel of their own: never in a snapshot, which is
// recorded, never in a log, and never in a file of ours.
#include <cstddef>
#include <cstdint>

#include "en/proto/fixed.hpp"

namespace en::proto {

inline constexpr std::size_t kTalkIds = 32;        // in one ask
inline constexpr std::size_t kTalkText = 1200;     // bytes of one line, at most: a longer one is told as not read
inline constexpr std::size_t kTalkUnits = 600;     // and UTF-16 units in the game

struct TalkAsk {
  enum class Kind : std::uint8_t { Flags, Lines, Answers };  // event flags; rows of the talk sheet; texts of the menus'
  std::uint32_t ref = 0;
  Kind kind = Kind::Flags;
  FixedVector<std::uint32_t, kTalkIds> ids;

  friend constexpr bool operator==(const TalkAsk&, const TalkAsk&) = default;
};

// The answer: to the flags all together, to the lines and the answers one by one, in the order asked.
struct TalkTold {
  enum class Got : std::uint8_t { Read, None, Unread };  // None: the game has no such one. Unread: it can't be read
  std::uint32_t ref = 0;
  TalkAsk::Kind kind = TalkAsk::Kind::Flags;
  Got got = Got::Unread;
  std::uint32_t set = 0;  // the flags: bit i for ids[i]
  std::uint32_t id = 0;   // else which one, and its words
  FixedString<kTalkText> text;
  // For the log, in counts alone: the table that had the words, or that couldn't be read, and how many UTF-16 units
  // stand there. 0: none. `number` is the words' own number there, for a job's report beside a survey's (a line's row
  // is another): it goes into no log of the game's.
  std::uint32_t table = 0;
  std::uint32_t number = 0;
  std::uint16_t units = 0;

  friend constexpr bool operator==(const TalkTold&, const TalkTold&) = default;
};

}  // namespace en::proto
