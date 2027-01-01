// One or two numbers of something the game draws, moved by a step for a while and put back: where its compass stands
// (the owner's "Allow compass changes", O280; docs/ops/spikes/2026-12-25-first-writes.md §11). As the ledger, it is
// portable, writes through Memory alone and looks for itself before each write: that every pointer on the way from the
// static still leads where it did (the guards), that the memory is the game's plain data, and what the numbers are now.
//
// The game may set such a number again, or move it on. What stands there is then one of three: our number; the game's
// own, whether the old one or another, which the step is added to once more; or ours moved on by the game, which stays
// where it is. The last two are told apart by which of the two places the number is nearer to, so the step must be a
// large one beside what the game moves in a look: the caller's least is kLeastStep.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "en/ledger/ledger.hpp"

namespace en::ledger {

struct ShiftRules {
  std::uint32_t most = 0;       // times in a run, one after another: kTimes at most
  std::uint64_t most_us = 0;    // until they go back by themselves; 0: when the caller says so
  std::uint64_t silent_us = 0;  // of the caller
};
// The trials', as the switch's.
inline constexpr ShiftRules kTrialShift{.most = 8, .most_us = 12'000'000, .silent_us = 2'000'000};

enum class Form : std::uint32_t { F32, I32 };

struct ShiftAsk {
  static constexpr std::size_t kGuards = 8, kNumbers = 2;
  // The way: the static that holds the first object's address, each pointer after it, and what else the caller read and
  // wants held, 8 bytes each; the last of them but the class words holds the address of the object with the numbers.
  std::array<Guard, kGuards> guard{};
  std::uint32_t guards = 0;
  Form form = Form::F32;
  std::uint64_t object = 0;                       // the object with the numbers: the value of one of the guards
  std::array<std::uint64_t, kNumbers> address{};  // the numbers, 4 bytes each within it; 0: the second isn't moved
  std::array<float, kNumbers> by{};               // the step, in the number's own measure; for I32 a whole number
};

enum class ShiftEnd : std::uint32_t {
  Open,
  Back,   // ours was there, and the game's own stands there again
  Rest,   // the game's own was there again at the end, by the game
  Taken,  // something stands there that is no such number: we let go
  Gone,   // a guard no longer holds, or the memory went: we let go
};

// What a report says of one time: counts and times, and no number that stood there.
struct ShiftTold {
  static constexpr std::uint32_t kNever = 0xFFFFFFFF;
  ShiftEnd end = ShiftEnd::Open;
  std::uint32_t open_ms = 0;
  std::uint32_t looks = 0;   // by the file's own thread
  std::uint32_t writes = 0;  // of ours, a number each
  struct Number {
    std::uint32_t held = 0;     // looks that found ours
    std::uint32_t rested = 0;   // that found the game's own number again, the same as before
    std::uint32_t moved = 0;    // another one of the game's
    std::uint32_t carried = 0;  // ours, moved on by the game
  };
  std::array<Number, ShiftAsk::kNumbers> number{};
  std::uint32_t first_us = kNever;  // from the first write to the first look that found one of them not ours
};

class Shifter {
 public:
  static constexpr std::size_t kTimes = 8;
  static constexpr float kLeastStep = 1.0f, kMost = 1'000'000.0f;  // a step's least, and a number's most, either way
  static constexpr std::uint64_t kMostSpan = 0x10000;              // of the object that holds the numbers

  Shifter(Memory& memory, const ShiftRules& rules) noexcept : memory_(memory), rules_(rules) {}

  // Moves them, a write each. Its number (0 and up), or a No: then nothing stays written.
  [[nodiscard]] std::int32_t open(const ShiftAsk& ask, std::uint64_t now_us) noexcept;
  // To where the game has them, now.
  void back(std::uint64_t now_us) noexcept;
  // The same, and no order is taken from here on.
  void stop(std::uint64_t now_us) noexcept;
  void heard(std::uint64_t now_us) noexcept { heard_us_ = now_us; }
  // The file's own thread, about once a millisecond while one is open.
  void tick(std::uint64_t now_us) noexcept;

  [[nodiscard]] bool open_now() const noexcept { return at_ != nullptr && at_->end == ShiftEnd::Open; }
  [[nodiscard]] std::uint32_t count() const noexcept { return taken_; }
  // Nothing (no writes) for a number that is not one of ours.
  [[nodiscard]] ShiftTold told(std::int32_t id) const noexcept;

 private:
  [[nodiscard]] bool guarded(const ShiftAsk& ask) noexcept;
  // The number that stands at a place of the one under way, as it is written there; false: the memory went.
  [[nodiscard]] bool read(std::size_t k, std::uint32_t& bits) noexcept;
  void look(std::uint64_t now_us, bool leaves) noexcept;
  void let_go(ShiftEnd how, std::uint64_t now_us) noexcept;

  Memory& memory_;
  ShiftRules rules_;
  std::array<ShiftTold, kTimes> told_{};
  ShiftTold* at_ = nullptr;  // the one under way, or the last
  ShiftAsk ask_;
  std::array<std::uint32_t, ShiftAsk::kNumbers> rest_{}, ours_{};  // as they are written in memory
  std::uint64_t since_us_ = 0, heard_us_ = 0;
  std::uint32_t taken_ = 0;
  bool stopped_ = false;
};

}  // namespace en::ledger
