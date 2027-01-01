// What the caller of held rows and the thread that holds them leave each other (en-hand's `lines`), for the reason that
// turn_post.hpp gives: the caller is the game's own frame, and one row is up to four writes and as many questions to
// the system, LIKELY near 20 ms in the running game, by what the turn's took (the owner's round of 2027-01-01).
//
// So nobody waits here. RowsPost holds what is wanted of each row and what came of it: every call of it is made under a
// lock that is held for a copy and nothing more. RowsWork has the HeldRows, and is the thread's alone, under no lock. It
// carries out one order a step, those that let go before all others, so that the outcome of each is told at once.
//
// A row counts as held for the caller only once RowsWork has told so: until then the game may still read it as it was.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "en/ledger/ledger.hpp"
#include "en/ledger/rows.hpp"

namespace en::ledger {

// How it stands with a row that was asked for.
struct RowNow {
  enum class At : std::uint32_t {
    Gone,   // refused, taken back by the game or the ledger, or let go
    Asked,  // not written yet
    Held,
  };
  At at = At::Gone;
  std::uint32_t sound = 0;  // held: the one that it has
  std::uint32_t busy = 0;   // an order for it isn't carried out yet
};

class RowsPost {
 public:
  static constexpr std::size_t kMost = HeldRows::kMost;
  struct Order {
    std::int32_t id = -1;
    std::uint32_t sound = 0;
    std::uint32_t turn = 0;  // how many changes of its sound were asked for
    bool out = false;        // it is to go back
    RowPlace row;
  };
  struct Orders {
    std::array<Order, kMost> rows{};
    Mutes mutes;
    bool stop = false;
    std::uint64_t heard_us = 0;
  };
  struct Outcome {
    struct Row {
      std::int32_t id = -1;  // the last one taken on in this place
      bool held = false;
      std::uint32_t sound = 0, turn = 0;
    };
    std::array<Row, kMost> rows{};
    std::uint32_t held = 0, count = 0;  // rows: now, and so far
    std::array<std::uint32_t, kEnds> ended{};
    bool more = false;  // orders are left: another step at once
  };

  // The caller's. The silent sounds, once and before any row; false when they can't be taken.
  [[nodiscard]] bool give(const Mutes& mutes) noexcept;
  // Its number at once, or a No where no row can be taken on; what the thread's look says against it, `row` tells.
  [[nodiscard]] std::int32_t hold(const RowPlace& row, std::uint32_t sound) noexcept;
  // Another of the sounds given: 0, or a No. Where the write doesn't take, the row keeps the one that it has.
  [[nodiscard]] std::int32_t change(std::int32_t id, std::uint32_t sound) noexcept;
  void let_go(std::int32_t id) noexcept;
  void let_go_all() noexcept;
  void stop() noexcept;
  void heard(std::uint64_t now_us) noexcept { orders_.heard_us = now_us; }
  [[nodiscard]] RowNow row(std::int32_t id) const noexcept;
  [[nodiscard]] bool stopped() const noexcept { return orders_.stop; }
  [[nodiscard]] const Outcome& outcome() const noexcept { return outcome_; }  // for a log's counts

  // The thread's: what is wanted, and what came of it.
  [[nodiscard]] const Orders& orders() const noexcept { return orders_; }
  void give_back(const Outcome& outcome) noexcept { outcome_ = outcome; }

 private:
  [[nodiscard]] bool given(std::uint32_t sound) const noexcept;
  [[nodiscard]] bool free(std::size_t k) const noexcept;

  Orders orders_;
  Outcome outcome_;
  bool any_ = false;  // a row was asked for
};

class RowsWork {
 public:
  explicit RowsWork(Memory& memory, const Rules& rules = kTalkRules) noexcept : rows_(memory, rules) {}
  // One order carried out, and a look at all that is held.
  RowsPost::Outcome step(const RowsPost::Orders& orders, std::uint64_t now_us) noexcept;

 private:
  struct Row {
    std::int32_t id = -1, in_rows = -1;  // below 0: not held
    std::uint32_t sound = 0, turn = 0;
  };
  [[nodiscard]] bool one(const RowsPost::Orders& orders, std::uint64_t now_us) noexcept;

  HeldRows rows_;
  std::array<Row, RowsPost::kMost> mine_{};
};

}  // namespace en::ledger
