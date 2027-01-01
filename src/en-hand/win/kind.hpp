// What the kinds of eldennet-hand.dll share (hand.hpp): the game's memory, the lock under which the callers and the
// file's own thread leave each other copies, and that thread, which alone looks and writes (dll.cpp). Each kind is a source of its own beside this one, in the file only
// where the build chose it (EN_HAND_LINES, EN_HAND_TURN).
#pragma once

#include <windows.h>

#include <cstdint>

#include "en/hand/hand.hpp"
#include "en/ledger/hands.hpp"

namespace en::hand {

struct Shared {
  ledger::Process memory;  // the thread's alone
  SRWLOCK lock = SRWLOCK_INIT;
  HANDLE wake = nullptr;  // set after a call that made something to look at
  std::int64_t per_second = 1;

  [[nodiscard]] std::uint64_t now_us() const noexcept {
    LARGE_INTEGER n{};
    QueryPerformanceCounter(&n);
    return static_cast<std::uint64_t>(n.QuadPart / per_second * 1'000'000 +
                                      n.QuadPart % per_second * 1'000'000 / per_second);
  }
};

class Held {
 public:
  explicit Held(Shared& shared) noexcept : shared_(shared) { AcquireSRWLockExclusive(&shared_.lock); }
  ~Held() { ReleaseSRWLockExclusive(&shared_.lock); }
  Held(const Held&) = delete;
  Held& operator=(const Held&) = delete;

 private:
  Shared& shared_;
};

// Called under the lock, all but `work`.
struct Kind {
  // The orders carried out, and a look at what it holds: in how many ms the next one is due, 0 for at once, and INFINITE
  // while it holds nothing. Under no lock, which it takes itself for what the two sides share, and never while it looks
  // at the game's memory: the caller is the game's own frame.
  DWORD (*work)(std::uint64_t now_us) noexcept = nullptr;
  void (*heard)(std::uint64_t now_us) noexcept = nullptr;
  void (*stop)(std::uint64_t now_us) noexcept = nullptr;
  bool (*stopped)() noexcept = nullptr;
};

// Each is called once, before the thread runs, makes what it needs for as long as the game lives, and puts its table
// into `api`.
Kind open_lines(Shared& shared, Api& api) noexcept;
Kind open_turn(Shared& shared, Api& api) noexcept;

}  // namespace en::hand
