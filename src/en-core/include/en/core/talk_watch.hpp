// The game's own talk as its record tells it, without the subtitle (O267; proposal 0018's P6; WHY§1309, WHY§1340): whom
// the Tarnished stands before and could talk to, whether a talk with them runs, and which line is said now. A line that
// EldenNet hides has no subtitle, so nothing here asks for one.
//
// - **Before a talk, and after it,** it is the person whom the game's offer to talk named last, while the Tarnished
//   stays by them: the offer goes with the key, and comes back a second or two after a talk.
// - **A talk** begins when the record names that person as the speaker with the offer just gone (the first line comes
//   0.00 to 0.08 s after it, 12 of 12 talks), or a talk's window comes up in the offer's place with no line before it,
//   and ends once nothing has told of it for two seconds: its short gaps are bridged. A list or a question holds it open
//   while its window is up, and so does the entry chosen from a list, through the shop and the words behind it, while the
//   Tarnished stays by them (rounds 63 and 64; WHY§2095); the last words after a list begin up to 1.1 s later. That
//   number may stand long after its talk, and in another's (round 71: 99, for leaving a trader's list), so it holds only
//   the talk in which it came, and with the game's own display up for kChosenMs alone. After a question inside a talk
//   there is no such number, so it alone never says that a talk is over. An offer on the screen again, with nobody
//   speaking and no window up, ends the talk at once.
// - **A line** is over once nobody has been read as speaking for kGapMs: a line was read as over for a single look in its
//   middle (round 64).
// - A line called out in passing takes no offer away, so it is no talk.
//
// Pure.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>

#include "en/core/schedule.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

class TalkWatch {
 public:
  static constexpr Mono kRestMs = 2000;         // nothing tells of the talk for so long: it is over
  static constexpr Mono kGapMs = 150;           // longer than a look and a half: a line is over
  static constexpr Mono kOfferBeforeMs = 1000;  // the offer stood within this before the talk's first line
  static constexpr Mono kChosenMs = 10'000;     // with no menu over the game, an entry chosen holds the talk so long
  static constexpr float kNearM = 8.0f;         // farther off, the Tarnished has left them

  struct Now {
    proto::ChrHandle with;    // 0: nobody
    bool talking = false;     // else the Tarnished only stands by them
    std::uint32_t line = 0;   // the one said by them now; 0: none
    std::uint32_t talks = 0;  // how many talks have ended: the next one may go another way
  };

  // `ours`: whether EldenNet speaks for the one at that handle.
  Now look(const proto::WorldSnapshot& s, Mono now, const std::function<bool(proto::ChrHandle)>& ours);
  void clear();

 private:
  Now now_;
  proto::ChrHandle offered_;  // the last one whom the offer named
  Mono offered_at_ = 0;
  Mono told_at_ = 0;  // when something last told of the talk
  Mono said_at_ = 0;  // when a line was last read as being said
  std::optional<std::uint32_t> entry_;  // the last number read for an entry chosen, before the talk or in it
  bool chosen_ = false;                 // it came in this talk, and is one
  Mono chosen_at_ = 0;                  // when, or when a menu was last over the game since
};

}  // namespace en::core
