// Whole rows of the list of lines, held unseen and unheard (O267): the ledger's four places of a row as one thing, for
// whoever takes a talk over. A row is held whole or not at all, from the first write to the last: when the ledger gives
// up one of its places (the game put something else there, the row is another), the others go back at the next step.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "en/ledger/ledger.hpp"

namespace en::ledger {

class HeldRows {
 public:
  static constexpr std::size_t kMost = Ledger::kSlots / 4;  // at one time

  explicit HeldRows(Memory& memory, const Rules& rules = kTalkRules) noexcept : ledger_(memory, rules) {}

  // The silent sounds, once and before any row: Ledger::give.
  [[nodiscard]] bool give(const Mutes& mutes) noexcept { return ledger_.give(mutes); }
  // Holds a row with one of the sounds given. Its number (0 and up), or a No, and then nothing of it is changed.
  [[nodiscard]] std::int32_t hold(const RowPlace& row, std::uint32_t sound, std::uint64_t now_us) noexcept;
  // The other sound for a row held, in one write a voice: its own voice never shows between the two. 0, or a No. Where
  // the write did not take, or the sound may not stand there, the row is held as before; where the row is no longer
  // ours, all of it is let go.
  [[nodiscard]] std::int32_t exchange(std::int32_t id, std::uint32_t sound, std::uint64_t now_us) noexcept;
  void let_go(std::int32_t id, std::uint64_t now_us) noexcept;
  void let_go_all(std::uint64_t now_us) noexcept;
  // Does all of it still stand, as of the last step? False for a number that is not one of ours, or no longer.
  [[nodiscard]] bool stands(std::int32_t id) const noexcept;

  // Somebody still calls; without it for the rules' time everything goes back.
  void heard(std::uint64_t now_us) noexcept { ledger_.heard(now_us); }
  // The step of the file's own thread: every 25 ms or so.
  void tick(std::uint64_t now_us) noexcept;
  // Everything goes back, and nothing is held from here on.
  void stop(std::uint64_t now_us) noexcept;
  [[nodiscard]] bool stopped() const noexcept { return ledger_.stopped(); }

  [[nodiscard]] std::uint32_t held() const noexcept;                       // rows, now
  [[nodiscard]] std::uint32_t count() const noexcept { return taken_; }    // rows, so far
  [[nodiscard]] const Ledger& places() const noexcept { return ledger_; }  // for a log's counts

 private:
  struct Row {
    std::int32_t id = -1;
    bool open = false;
    std::uint32_t sound = 0;
    std::array<std::int32_t, 4> ids{-1, -1, -1, -1};
  };
  [[nodiscard]] Row* row(std::int32_t id) noexcept;
  [[nodiscard]] bool whole(const Row& r) const noexcept;
  void put_back(Row& r, std::uint64_t now_us) noexcept;

  Ledger ledger_;
  std::array<Row, kMost> rows_{};
  std::uint32_t taken_ = 0;
};

}  // namespace en::ledger
