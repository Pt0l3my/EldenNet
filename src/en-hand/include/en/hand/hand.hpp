// What eldennet-hand.dll gives eldennet.dll (O267; proposal 0018 §9; Engine's K1302): the one file of EldenNet's that may
// ever change a number in the running game for a player, and no more of it than its switches ask for. Today that is the
// lines of a talk taken over: a row of the game's list of lines held unseen and unheard, by the rules of en-ledger
// (kTalkRules: a line's four numbers alone, its text at none and its voice at one of the game's own silent sounds).
//
// eldennet.dll holds none of the code that writes, in no build. It loads this file for a switch that is on, and asks a
// row at a time. The file keeps what stood there and puts it back by itself: at the caller's word, when the game or
// anybody else put something there, and a second after the caller was last heard.
#pragma once

#include <array>
#include <cstdint>

#include "en/ledger/ledger.hpp"

namespace en::hand {

inline constexpr std::uint32_t kAbi = 1;

// For a log: counts, and never which rows or numbers.
struct Told {
  std::uint32_t held = 0;                                // rows, now
  std::uint32_t rows = 0;                                // so far
  std::array<std::uint32_t, ledger::kEnds> ended{};      // the rows' places, by how they ended (ledger::End)
};

// By the file's one export, EldenNetHand_Open(kAbi): nothing for another number, or where the trials' own writer is in
// the game already (one writer at a time). Every call is short and may be made from any thread.
struct Api {
  std::uint32_t abi = kAbi;
  std::uint32_t size = sizeof(Api);
  std::uint32_t (*give)(std::uint32_t longest, std::uint32_t shorter) noexcept = nullptr;  // once; 1 when taken
  std::int32_t (*hold)(const ledger::RowPlace* row, std::uint32_t sound) noexcept = nullptr;  // its number, or a No
  std::int32_t (*exchange)(std::int32_t id, std::uint32_t sound) noexcept = nullptr;          // 0, or a No
  void (*let_go)(std::int32_t id) noexcept = nullptr;
  void (*let_go_all)() noexcept = nullptr;
  std::uint32_t (*stands)(std::int32_t id) noexcept = nullptr;
  void (*heard)() noexcept = nullptr;
  void (*stop)() noexcept = nullptr;  // everything goes back, for good
  std::uint32_t (*stopped)() noexcept = nullptr;
  std::uint32_t (*told)(Told* out) noexcept = nullptr;
};

}  // namespace en::hand
