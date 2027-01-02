#pragma once
// Which of the game's own lines are hidden now, and which silence each has (O267, O279; proposal 0018 §3): between the
// core, which names the lines and for how long (Core's Outputs::hide_lines), and the hand that writes, which is a file
// of its own (eldennet-hand.dll). This writes nothing itself, and touches no address: it gives the hand its orders, a
// row at a time, and tells the core what is hidden in truth (core::HushNow).
//
// - **A row whole or not at all:** its text and its voice, for both bodies of the Tarnished's. A row that the hand
//   refuses is the game's, and the core hears so.
// - **Never a row that is being said.** The game has read it, so hiding it changes nothing of this line and could be
//   found by another; whoever says it. One that is held and said keeps its silence.
// - **Held once the hand says so,** which writes a little later, on a thread of its own (en-ledger's rows_post.hpp). A
//   line that begins before is the game's: nobody can tell whether it read the row as it was, so the order is taken back.
// - **Without a silent sound, nothing:** a line whose voice is none has no length, and the talk would rush by.
// - **Everything goes back** as soon as the core names it no more, no order came for kTakenLeaseMs, or the hand stops.
//   The hand puts back by itself when nobody calls it any longer.
//
// It runs on the thread that reads the game: nothing here waits or allocates, and its two ends are plain values that go
// over between two threads whole (HushOrder, HushTold). The game's numbers for its sounds and lines are in memory alone:
// no log and no file has one. Pure.
#include <array>
#include <cstdint>
#include <span>

#include "en/core/taken_pace.hpp"

namespace en::shell {

// One of the game's silent sounds, by its number, and how long it lasts.
struct SilentSound {
  std::uint32_t number = 0;
  std::uint32_t ms = 0;
};

inline constexpr std::size_t kMostHushed = 16;  // rows at one time: three passages of four lines, and some room

// From the core's thread, at least once a second while it stands.
struct HushOrder {
  std::array<core::Hush, kMostHushed> rows{};
  std::uint32_t count = 0;
  std::array<SilentSound, 2> sounds{};  // 0: none
  bool on = false;                      // false: everything goes back at once, whatever is named
};

// For the log, since the start: rows, and never which.
struct HushCount {
  std::uint32_t held = 0, changed = 0, refused = 0, lost = 0, late = 0;
  std::uint32_t most = 0;  // at one time

  friend bool operator==(const HushCount&, const HushCount&) = default;
};

// And back to it: what is hidden in truth.
struct HushTold {
  std::array<std::uint32_t, 2> lengths_ms{};  // 0: none
  std::array<std::uint32_t, kMostHushed> held{};
  std::uint32_t rows = 0;
  bool stopped = false;  // the hand takes no order any more
  HushCount count;

  friend bool operator==(const HushTold&, const HushTold&) = default;
};
[[nodiscard]] core::HushNow now_of(const HushTold& told);  // for the core, on its own thread

class RowHand {
 public:
  struct Now {
    enum class At : std::uint8_t {
      Gone,   // refused, or the game or the hand's own guards took it back: no longer one of ours
      Asked,  // not written yet
      Held,   // all of it stands as it was written
    };
    At at = At::Gone;
    std::uint32_t sound = 0;  // held: the one that it has
    bool busy = false;        // another was asked for, and isn't written yet
  };
  virtual ~RowHand() = default;
  // The row of a line is to be hidden, with that sound for a voice: its number (0 and up) for the calls below, or below
  // zero where that can't be.
  virtual std::int32_t hold(std::uint32_t line, std::uint32_t sound) noexcept = 0;
  // Another silence for it. Where that can't be written it stays as it is.
  virtual void change(std::int32_t id, std::uint32_t sound) noexcept = 0;
  virtual void let_go(std::int32_t id) noexcept = 0;
  [[nodiscard]] virtual Now now(std::int32_t id) noexcept = 0;
  // Once a step, whatever there is to do: somebody still calls.
  virtual void heard() noexcept = 0;
  [[nodiscard]] virtual bool stopped() noexcept = 0;  // it takes no order any more
};

class Hushed {
 public:
  static constexpr std::size_t kMostRows = kMostHushed;
  static constexpr std::uint64_t kAgainMs = 500;     // before a row that was refused is tried again

  explicit Hushed(RowHand& hand) noexcept : hand_(hand) {}

  void order(const HushOrder& order, std::uint64_t now_ms) noexcept;
  // The parts of it. Sounds: once found, for good; the first two of different lengths are used, or the only one.
  void sounds(std::span<const SilentSound> found) noexcept;
  // The core's list, the whole of it; the first kMostRows are taken. `lease_ms` from now on it holds.
  void want(std::span<const core::Hush> list, std::uint64_t now_ms, std::uint32_t lease_ms = 1'000) noexcept;
  // Everything goes back: another world, the switch, the end.
  void leave() noexcept;

  // Anything to look after: without it a step needs no line.
  [[nodiscard]] bool busy() const noexcept { return used_ != 0; }
  // One look: `said`, the line that anybody says now, 0 for none. True when there is something new to tell (told()).
  [[nodiscard]] bool step(std::uint32_t said, std::uint64_t now_ms) noexcept;
  [[nodiscard]] const HushTold& told() const noexcept { return told_; }

 private:
  struct Row {
    std::uint32_t line = 0, ms = 0;
    std::int32_t id = -1;            // below 0: nothing asked of the hand
    std::uint32_t asked = 0;         // the sound asked for last
    std::uint32_t has = 0;           // held: the one that it has, as it was told last; 0: not held yet
    std::uint64_t again_ms = 0;      // of an order refused
    bool wanted = false, late = false;
  };
  void look(Row& row, std::uint32_t said, std::uint64_t now_ms, HushCount& count) noexcept;
  [[nodiscard]] std::uint32_t sound_of(std::uint32_t ms) const noexcept;
  [[nodiscard]] std::span<Row> rows() noexcept { return {rows_.data(), used_}; }

  RowHand& hand_;
  std::array<SilentSound, 2> sounds_{};
  std::array<Row, 2 * kMostRows> rows_{};  // those of the last list may still be held as the next one comes
  std::size_t used_ = 0;
  std::uint64_t until_ms_ = 0;
  HushTold told_;
};

}  // namespace en::shell
