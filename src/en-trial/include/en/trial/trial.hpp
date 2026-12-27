// The trials that change something in the running game (O268, the owner's yes of 2026-12-25; docs/ops/spikes/
// 2026-12-25-first-writes.md §6). This is the only code of EldenNet's that writes into the game's memory, and it is
// built into a file of its own, eldennet-trial.dll, which only the package of the trials carries: eldennet.dll holds
// none of it, in no build.
//
// It knows five places and no other, each with its own size: a caller names the place's kind and says where it lies,
// whose it is, what stands there at rest and what is to stand there. The ledger looks for itself, straight before
// each write: that the memory is the game's plain data, that whose place it is still stands beside it (the guards: a
// person's handle, a row's own number), and that the place holds what it held at rest or what we wrote. Otherwise it
// writes nothing and gives the place up. It puts everything back at the caller's word, when a place's time is over,
// when the caller has not been heard for two seconds, and at the tester's key, after which it takes no order.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace en::trial {

inline constexpr std::uint32_t kAbi = 2;

enum class Place : std::uint32_t {
  Look = 1,        // whom a person looks at in a talk: a handle in their speech part, 8 bytes
  LineText,        // of a row of the game's list of lines: the number of its text, 4 bytes
  LineVoice,       // the number of its voice
  LineTextOther,   // and the same two for the other body of the Tarnished's
  LineVoiceOther,
};
[[nodiscard]] constexpr std::uint32_t size_of(Place place) noexcept {
  switch (place) {
    case Place::Look: return 8;
    case Place::LineText:
    case Place::LineVoice:
    case Place::LineTextOther:
    case Place::LineVoiceOther: return 4;
  }
  return 0;  // not a place: nothing is written
}

// Why a place was not taken, below zero, in `open`'s answer.
enum class No : std::int32_t {
  Stopped = -1,   // the tester's key was pressed
  Unknown = -2,   // no such place, or not where such a one can lie
  Unguarded = -3, // no guard, or one that does not hold
  NotPlain = -4,  // not the game's plain data
  NotAtRest = -5, // something else stands there than the caller said
  Full = -6,      // as many are open as may be, or this very place is, or a second look
  Failed = -7,    // the write did not take
};

enum class End : std::uint32_t {
  Open,    // ours stands there
  Leaving, // a look that is no longer named: does the game empty it by itself?
  Back,    // we put back what stood there
  Rest,    // what stood there stands there again, and the game did it
  Taken,   // the game put something else there: we let go
  Gone,    // a guard no longer holds, or the memory went: we let go
};

struct Guard {
  std::uint64_t address = 0;
  std::uint64_t value = 0;
  std::uint32_t size = 0;  // 4 or 8
  std::uint32_t spare = 0;
};

// The numbers of the game's own silent sounds, as the reader of the player's files found them (first-writes §7): a long
// one and a shorter one, 0 for none. They are given once, before anything is written, and stand in memory alone.
struct Mutes {
  std::uint32_t longest = 0, shorter = 0;
};
inline constexpr std::uint32_t kMostSound = 999'999'999;  // a voice's number has nine digits at most

// What may be put into a row's number, whoever asks: none; and into a voice's, a number of the soundless kind too, which
// ends in 999 (or 998, should the row's own be that very number), or one of the silent sounds given. Never another
// text, and never another line's voice.
[[nodiscard]] constexpr bool may_stand(Place place, std::uint64_t ours, const Mutes& mutes = {}) noexcept {
  if (place == Place::Look) return true;
  if (ours == 0xFFFFFFFF) return true;
  const bool voice = place == Place::LineVoice || place == Place::LineVoiceOther;
  if (!voice || ours == 0 || ours > kMostSound) return false;
  return ours % 1000 >= 998 || ours == mutes.longest || ours == mutes.shorter;
}

struct Ask {
  Place place = Place::Look;
  std::uint32_t guards = 0;  // 1 to 3
  std::uint64_t address = 0;
  std::uint64_t rest = 0;
  std::uint64_t ours = 0;
  Guard guard[3];
};

// What a report says of one place: counts and times, and never what stood there.
struct Told {
  Place place = Place::Look;
  End end = End::Open;
  std::uint32_t open_ms = 0;     // from the first write to the end
  std::uint32_t writes = 0;      // of ours
  std::uint32_t looks = 0;       // at the place, by the file's own thread
  std::uint32_t held = 0;        // of them, those that found ours
  std::uint32_t emptied = 0;     // that found it at rest again, by the game
  std::uint32_t leaving_ms = 0;  // of a look: from our last word to its rest
};

class Memory {
 public:
  virtual ~Memory() = default;
  // Committed, private to the process, readable and writable, and neither the program's code nor a guard page.
  [[nodiscard]] virtual bool plain(std::uint64_t address, std::uint32_t size) noexcept = 0;
  [[nodiscard]] virtual bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept = 0;
  virtual bool write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept = 0;
};

class Ledger {
 public:
  static constexpr std::size_t kPlaces = 32;                   // open at one time: eight rows of a line's four
  static constexpr std::size_t kTold = 64;                     // places a run may open at all
  static constexpr std::uint64_t kLookUs = 12'000'000;         // a look's time, and a row's
  static constexpr std::uint64_t kRowUs = 110'000'000;
  static constexpr std::uint64_t kSilentUs = 2'000'000;        // of the caller
  static constexpr std::uint64_t kLeaveUs = 2'000'000;         // that a look may take to empty itself
  static constexpr std::uint64_t kRowEveryUs = 50'000;         // how often a row is looked at

  explicit Ledger(Memory& memory) noexcept : memory_(memory) {}

  // The silent sounds a voice may be led to: taken once, and only while no place has been. False when it was refused.
  [[nodiscard]] bool give(const Mutes& mutes) noexcept;
  // Takes a place and writes it once. Its number (0 and up) for `close` and `told`, or a No.
  [[nodiscard]] std::int32_t open(const Ask& ask, std::uint64_t now_us) noexcept;
  // One of ours is to go back.
  void close(std::int32_t id, std::uint64_t now_us) noexcept;
  void close_all(std::uint64_t now_us) noexcept;
  // The tester's key: everything goes back, and no order is taken from here on.
  void stop(std::uint64_t now_us) noexcept;
  void heard(std::uint64_t now_us) noexcept { heard_us_ = now_us; }
  // The file's own thread, about once a millisecond while a look is open.
  void tick(std::uint64_t now_us) noexcept;

  [[nodiscard]] bool stopped() const noexcept { return stopped_; }
  [[nodiscard]] bool look_open() const noexcept;
  [[nodiscard]] std::uint32_t open_count() const noexcept;
  [[nodiscard]] std::uint32_t count() const noexcept { return used_; }
  [[nodiscard]] Told told(std::int32_t id) const noexcept;

 private:
  struct Slot {
    Ask ask;
    Told told;
    std::uint64_t since_us = 0, seen_us = 0, leaving_us = 0;
  };
  [[nodiscard]] static bool open_still(const Slot& s) noexcept {
    return s.told.end == End::Open || s.told.end == End::Leaving;
  }
  [[nodiscard]] bool guarded(const Ask& ask) noexcept;
  void look_at(Slot& s, std::uint64_t now_us) noexcept;
  void put_back(Slot& s, std::uint64_t now_us) noexcept;
  void let_go(Slot& s, std::uint64_t now_us, bool now) noexcept;
  void end(Slot& s, End how, std::uint64_t now_us) noexcept;

  Memory& memory_;
  std::array<Slot, kTold> slots_{};
  std::uint32_t used_ = 0;
  Mutes mutes_;
  std::uint64_t heard_us_ = 0;
  bool stopped_ = false;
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
};

}  // namespace en::trial
