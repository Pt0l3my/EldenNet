// What eldennet-hand.dll gives eldennet.dll (Engine's K1302 and K1404): the one file of EldenNet's that may ever change
// a number in the running game for a player, and no more of it than its switches ask for. It has a table for each kind
// of change, and each kind is held to rules of its own in en-ledger:
//
// - `lines` (O267; proposal 0018 §9): the lines of a talk taken over, a row of the game's list of lines held unseen and
//   unheard (kTalkRules: a line's four numbers alone, its text at none and its voice at one of the game's own silent
//   sounds). In no package before the owner's yes to that very package.
// - `turn` (O261): somebody who stands at peace turned to the player while the two talk.
//
// Which kinds a build of the file has is chosen as it is built (src/en-hand/CMakeLists.txt): one not chosen isn't
// compiled into it, and its table is null. Each that is there has its mark in the file, for the checks of a package.
//
// eldennet.dll holds none of the code that writes, in no build. It loads this file for a switch that is on, and asks a
// place at a time. The file keeps what stood there and puts it back by itself: at the caller's word, when the game or
// anybody else put something there, and soon after the caller was last heard.
#pragma once

#include <array>
#include <cstdint>

#include "en/ledger/ledger.hpp"
#include "en/ledger/rows_post.hpp"
#include "en/ledger/turn.hpp"

namespace en::hand {

inline constexpr std::uint32_t kAbi = 4;

// Every call of the tables may be made from any thread, and waits for nothing: it leaves an order, or takes a copy of
// what came of one. The file's own thread alone looks at the game's memory and writes, which takes milliseconds in the
// running game (en-ledger's RowsPost and TurnPost).
struct Lines {
  // For a log: counts, and never which rows or numbers.
  struct Told {
    std::uint32_t held = 0;                                // rows, now
    std::uint32_t rows = 0;                                // so far
    std::array<std::uint32_t, ledger::kEnds> ended{};      // the rows' places, by how they ended (ledger::End)
  };
  std::uint32_t size = sizeof(Lines);
  const char* mark = nullptr;
  std::uint32_t (*give)(std::uint32_t longest, std::uint32_t shorter) noexcept = nullptr;  // once; 1 when taken
  // Its number at once, or a No where no row can be taken on: how it stands with the row, `row` tells.
  std::int32_t (*hold)(const ledger::RowPlace* row, std::uint32_t sound) noexcept = nullptr;
  std::int32_t (*change)(std::int32_t id, std::uint32_t sound) noexcept = nullptr;  // another of the sounds: 0, or a No
  void (*let_go)(std::int32_t id) noexcept = nullptr;
  std::uint32_t (*row)(std::int32_t id, ledger::RowNow* out) noexcept = nullptr;  // 1 while it is asked for or held
  std::uint32_t (*told)(Told* out) noexcept = nullptr;
};

// One person at a time: en-ledger's Turner, by kPlayTurn.
struct Turn {
  std::uint32_t size = sizeof(Turn);
  const char* mark = nullptr;
  // Its number at once, or a No where one is held still; what the file's own look says against it, `refused` tells.
  std::int32_t (*open)(const ledger::TurnAsk* ask) noexcept = nullptr;
  std::int32_t (*refused)(std::int32_t id) noexcept = nullptr;          // the No it got, or 0
  void (*aim)(float to) noexcept = nullptr;                             // another way wanted
  void (*back)(std::uint32_t now) noexcept = nullptr;                   // softly, or in one write
  std::uint32_t (*open_now)() noexcept = nullptr;                       // one is held, on its way back too
  std::uint32_t (*told)(std::int32_t id, ledger::TurnTold* out) noexcept = nullptr;  // for a log: counts and times
};

// By the file's one export, EldenNetHand_Open(kAbi): nothing for another number, or where the trials' own writer is in
// the game already (one writer at a time).
struct Api {
  std::uint32_t abi = kAbi;
  std::uint32_t size = sizeof(Api);
  const Lines* lines = nullptr;  // null: this file has no such kind
  const Turn* turn = nullptr;
  // For all kinds at once: the caller is there; everything goes back, for good; whether it did.
  void (*heard)() noexcept = nullptr;
  void (*stop)() noexcept = nullptr;
  std::uint32_t (*stopped)() noexcept = nullptr;
};

}  // namespace en::hand
