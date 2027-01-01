// What the caller of a turn and the thread that turns leave each other (en-hand's `turn`). The caller is the game's own
// frame, and a look at the place takes that thread milliseconds: the system's question about a stretch of memory some
// 3 ms in the running game, and each write 2 more, for Windows asks the same there. Under one lock the frame waited for
// them, as long as 24 ms (the owner's round of 2027-01-01).
//
// So nobody waits here. TurnPost holds the orders and the last outcome: every call of it is made under a lock that is
// held for a copy and nothing more. TurnWork has the Turner, and is the thread's alone, under no lock.
#pragma once

#include <cstdint>
#include <optional>

#include "en/ledger/turn.hpp"

namespace en::ledger {

class TurnPost {
 public:
  struct Orders {
    std::int32_t id = -1;         // of `open`
    std::optional<TurnAsk> open;  // first of all, then the way, then back
    std::optional<float> aim;
    bool back = false, back_now = false, stop = false;
    std::uint64_t heard_us = 0;   // 0: not since the last time
  };
  struct Outcome {
    std::int32_t id = -1;      // the last one taken on
    bool open = false;         // held, on its way back too
    std::int32_t refused = 0;  // the Turner's No to it, or 0
    TurnTold told{};           // nothing (no copies) of one refused
  };

  // The caller's. The number of this one, at once: it is looked at and begun, or refused, by the thread. A No where one
  // is held still, and after a stop.
  [[nodiscard]] std::int32_t open(const TurnAsk& ask) noexcept;
  void aim(float to) noexcept;
  void back(bool now) noexcept;
  void stop() noexcept;
  void heard(std::uint64_t now_us) noexcept { orders_.heard_us = now_us; }
  // From the moment it is asked for until it is back, or refused.
  [[nodiscard]] bool open_now() const noexcept { return open_; }
  [[nodiscard]] bool stopped() const noexcept { return stopped_; }
  // Of the last one asked for alone: the No it got from the thread, or 0; and what is told of it, nothing of another.
  [[nodiscard]] std::int32_t refused(std::int32_t id) const noexcept;
  [[nodiscard]] TurnTold told(std::int32_t id) const noexcept;

  // The thread's: what was asked for since the last time, and what came of it.
  [[nodiscard]] Orders take() noexcept;
  void give(const Outcome& outcome) noexcept;

 private:
  Orders orders_;
  Outcome outcome_;
  std::int32_t last_ = -1;  // the last one asked for
  bool open_ = false, stopped_ = false;
};

class TurnWork {
 public:
  TurnWork(Memory& memory, const TurnRules& rules) noexcept : turner_(memory, rules) {}
  // The orders carried out, and a look at whoever is held.
  TurnPost::Outcome step(const TurnPost::Orders& orders, std::uint64_t now_us) noexcept;

 private:
  Turner turner_;
  std::int32_t id_ = -1, in_turner_ = -1, refused_ = 0;
};

}  // namespace en::ledger
