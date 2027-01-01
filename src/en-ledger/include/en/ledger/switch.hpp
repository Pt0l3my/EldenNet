// One switch of the game's put off for a while and on again: the byte that says whether its compass is shown (O280;
// docs/ops/spikes/2026-12-25-first-writes.md §10). As the ledger, it is portable, writes through Memory alone and looks
// for itself before each write: that the static still leads to the same object and the object is still of its class (the
// guards), that the memory is the game's plain data, and that the byte holds 1, or our 0.
//
// While a menu is open (the cover, a byte beside it, is not 0) the switch is the game's to set: nothing is written, and
// what is to go back waits until the menu is closed. Then it goes back unless the game has set it by itself.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "en/ledger/ledger.hpp"

namespace en::ledger {

struct SwitchRules {
  std::uint32_t most = 0;       // times in a run, one after another: kTimes at most
  std::uint64_t most_us = 0;    // until it goes back by itself
  std::uint64_t silent_us = 0;  // of the caller
};
// The trials': the ten seconds the owner said yes to, with a little room for the look that ends them.
inline constexpr SwitchRules kTrialSwitch{.most = 8, .most_us = 12'000'000, .silent_us = 2'000'000};

struct SwitchAsk {
  // The static that holds the object's address, and the object's first word: 8 bytes each.
  std::array<Guard, 2> guard{};
  std::uint64_t address = 0;  // the switch, one byte within the object: 1 at rest, 0 is ours
  std::uint64_t cover = 0;    // the byte beside it that is not 0 while a menu is open
  std::uint32_t hold = 0;     // 0: written once; 1: again whenever the game has put 1 there
  std::uint32_t spare = 0;
};

enum class SwitchEnd : std::uint32_t {
  Open,     // off by our word
  Leaving,  // to go back, and a menu is open
  Back,     // we put it on again
  Rest,     // it was on again, and the game did it
  Taken,    // something else than 0 or 1 stands there: we let go
  Gone,     // a guard no longer holds, or the memory went: we let go
};

// What a report says of one time: counts and times.
struct SwitchTold {
  static constexpr std::uint32_t kNever = 0xFFFFFFFF;
  SwitchEnd end = SwitchEnd::Open;
  std::uint32_t open_ms = 0;     // from the first write to the end
  std::uint32_t leaving_ms = 0;  // of them, waiting to go back
  std::uint32_t looks = 0;       // at the switch, by the file's own thread
  std::uint32_t writes = 0;      // of 0
  std::uint32_t held = 0;        // looks that found it off
  std::uint32_t rested = 0;      // that found it on again
  std::uint32_t covered = 0;     // while a menu was open: the switch isn't judged then
  std::uint32_t first_us = kNever;  // from the first write to the first look that found it on again
};

class Switcher {
 public:
  static constexpr std::size_t kTimes = 8;

  Switcher(Memory& memory, const SwitchRules& rules) noexcept : memory_(memory), rules_(rules) {}

  // Puts it off, in one write. Its number (0 and up), or a No.
  [[nodiscard]] std::int32_t open(const SwitchAsk& ask, std::uint64_t now_us) noexcept;
  // On again: at once, or when the menu that is open is closed.
  void back(std::uint64_t now_us) noexcept;
  // The same, and no order is taken from here on.
  void stop(std::uint64_t now_us) noexcept;
  void heard(std::uint64_t now_us) noexcept { heard_us_ = now_us; }
  // The file's own thread, about once a millisecond while one is open.
  void tick(std::uint64_t now_us) noexcept;

  [[nodiscard]] bool open_now() const noexcept {
    return at_ != nullptr && (at_->end == SwitchEnd::Open || at_->end == SwitchEnd::Leaving);
  }
  [[nodiscard]] std::uint32_t count() const noexcept { return taken_; }
  // Nothing (no writes) for a number that is not one of ours.
  [[nodiscard]] SwitchTold told(std::int32_t id) const noexcept;

 private:
  [[nodiscard]] bool guarded(const SwitchAsk& ask) noexcept;
  void look(std::uint64_t now_us) noexcept;
  void let_go(SwitchEnd how, std::uint64_t now_us) noexcept;

  Memory& memory_;
  SwitchRules rules_;
  std::array<SwitchTold, kTimes> told_{};
  SwitchTold* at_ = nullptr;  // the one under way, or the last
  SwitchAsk ask_;
  std::uint64_t since_us_ = 0, leaving_us_ = 0, heard_us_ = 0;
  std::uint32_t taken_ = 0;
  bool stopped_ = false;
};

}  // namespace en::ledger
