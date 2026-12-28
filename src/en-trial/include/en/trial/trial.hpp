// The trials that change something in the running game (O268, the owner's yes of 2026-12-25; docs/ops/spikes/
// 2026-12-25-first-writes.md §6). This is the only code of EldenNet's that writes into the game's memory, and it is
// built into a file of its own, eldennet-trial.dll, which only the package of the trials carries: eldennet.dll holds
// none of it, in no build.
//
// What it may do is en-ledger's (en/ledger/ledger.hpp), under the trials' rules: five places and no other, everything put
// back at the caller's word, when a place's time is over, when the caller has not been heard for two seconds, and at the
// tester's key, after which it takes no order. And, since the owner's "Try turning people" of 2026-12-27 (first-writes
// §9), one standing person turned to a way and back again (en/ledger/turn.hpp), under the same ways out; and since their
// "Allow compass test" of 2026-12-28 (§10) the compass put away for ten seconds by its switch (en/ledger/switch.hpp).
#pragma once

#include <cstddef>
#include <cstdint>

#include "en/ledger/ledger.hpp"
#include "en/ledger/switch.hpp"
#include "en/ledger/turn.hpp"

namespace en::trial {

inline constexpr std::uint32_t kAbi = 4;

using ledger::Ask;
using ledger::End;
using ledger::Guard;
using ledger::Heading;
using ledger::kMostSound;
using ledger::Memory;
using ledger::Mutes;
using ledger::No;
using ledger::Place;
using ledger::RowPlace;
using ledger::size_of;
using ledger::SwitchAsk;
using ledger::SwitchEnd;
using ledger::SwitchTold;
using ledger::Told;
using ledger::TurnAsk;
using ledger::TurnEnd;
using ledger::TurnTold;

// What may be put into a row's number, whoever asks: none; and into a voice's, a number of the soundless kind too, or
// one of the silent sounds given.
[[nodiscard]] constexpr bool may_stand(Place place, std::uint64_t ours, const Mutes& mutes = {}) noexcept {
  return ledger::may_stand(ledger::kTrialRules, place, ours, mutes);
}

class Ledger : public ledger::Ledger {
 public:
  static constexpr std::size_t kPlaces = ledger::kTrialRules.most_open;  // eight rows of a line's four
  static constexpr std::size_t kTold = ledger::kTrialRules.most;         // places a run may open at all

  explicit Ledger(Memory& memory) noexcept : ledger::Ledger(memory, ledger::kTrialRules) {}
};

// What eldennet-trial.dll gives eldennet.dll, by its one export, EldenNetTrial_Open(kAbi): nothing for another number.
// Every call is short and may be made from any thread.
struct Api {
  std::uint32_t abi = kAbi;
  std::uint32_t size = sizeof(Api);
  std::int32_t (*open)(const Ask* ask) noexcept = nullptr;
  void (*close)(std::int32_t id) noexcept = nullptr;
  void (*close_all)() noexcept = nullptr;
  void (*heard)() noexcept = nullptr;
  std::uint32_t (*stopped)() noexcept = nullptr;  // 1 once the tester's key was pressed
  std::uint32_t (*count)() noexcept = nullptr;
  std::uint32_t (*told)(std::int32_t id, Told* out) noexcept = nullptr;
  std::uint32_t (*give)(std::uint32_t longest, std::uint32_t shorter) noexcept = nullptr;  // the ledger's; 1 when taken
  // The turner's: its number or a No; another way; back softly, or at once (1). `heard`, `close_all` (at once), `stopped`
  // and the tester's key are for both.
  std::int32_t (*turn)(const TurnAsk* ask) noexcept = nullptr;
  void (*turn_aim)(float to) noexcept = nullptr;
  void (*turn_back)(std::uint32_t now) noexcept = nullptr;
  std::uint32_t (*turn_open)() noexcept = nullptr;  // 1 while somebody is turned, or on the way back
  std::uint32_t (*turn_told)(std::int32_t id, TurnTold* out) noexcept = nullptr;
  // The switcher's, under the same words: its number or a No; on again, now or when the menu that is open is closed.
  std::int32_t (*switch_off)(const SwitchAsk* ask) noexcept = nullptr;
  void (*switch_back)() noexcept = nullptr;
  std::uint32_t (*switch_open)() noexcept = nullptr;  // 1 while it is off by us, or to go back
  std::uint32_t (*switch_told)(std::int32_t id, SwitchTold* out) noexcept = nullptr;
};

}  // namespace en::trial
