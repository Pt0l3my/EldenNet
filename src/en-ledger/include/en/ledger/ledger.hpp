// The ledger of the few numbers in the game's memory that EldenNet may change for a while (O268; docs/ops/spikes/
// 2026-12-25-first-writes.md §6). It is portable and calls nothing of the system: the file that has it brings the
// hands (Memory; hands.hpp), and that file alone can write. eldennet.dll holds neither, in no build.
//
// It knows five places and no other, each with its own size: a caller names the place's kind and says where it lies,
// whose it is, what stands there at rest and what is to stand there. The ledger looks for itself, straight before
// each write: that the memory is the game's plain data, that whose place it is still stands beside it (the guards: a
// person's handle, a row's own number), and that the place holds what it held at rest or what we wrote. Otherwise it
// writes nothing and gives the place up. It puts everything back at the caller's word, when a place's time is over,
// when the caller has not been heard for its time, and when it is stopped, after which it takes no order.
//
// What it may do beyond that is given once, by whoever makes it: its Rules. kTrialRules are the trials' (en/trial/
// trial.hpp); kTalkRules those of a talk taken over (O267; proposal 0018): a line's four numbers alone.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace en::ledger {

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
[[nodiscard]] constexpr bool is_voice(Place place) noexcept {
  return place == Place::LineVoice || place == Place::LineVoiceOther;
}

// Why a place was not taken, below zero, in `open`'s answer.
enum class No : std::int32_t {
  Stopped = -1,   // it was stopped: the trials' by the tester's key
  Unknown = -2,   // no such place, one the rules leave out, or not where such a one can lie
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
inline constexpr std::size_t kEnds = 6;

struct Guard {
  std::uint64_t address = 0;
  std::uint64_t value = 0;
  std::uint32_t size = 0;  // 4 or 8
  std::uint32_t spare = 0;
};

// The numbers of the game's own silent sounds, as the reader of the player's files found them (first-writes §7): a
// long one and a shorter one, 0 for none. They are given once, before anything is written, and stand in memory alone.
struct Mutes {
  std::uint32_t longest = 0, shorter = 0;
};
inline constexpr std::uint32_t kMostSound = 999'999'999;  // a voice's number has nine digits at most
inline constexpr std::uint32_t kNoNumber = 0xFFFFFFFF;    // of no text and of no voice

struct Rules {
  std::uint32_t kinds = 0;       // the places it takes, a bit each: bit_of
  bool voice_without = false;    // a voice may be led to none, or to a number of the soundless kind
  bool free_again = false;       // an ended place's slot is taken anew; false: a run opens `most` in all
  std::uint32_t most = 0;        // kSlots at most
  std::uint32_t most_open = 0;   // at one time
  std::uint64_t look_us = 0;     // a look's time, and a row's
  std::uint64_t row_us = 0;
  std::uint64_t silent_us = 0;   // of the caller
  std::uint64_t leave_us = 0;    // that a look may take to empty itself
  std::uint64_t row_every_us = 0;  // how often a row is looked at
  // How long the system's word stands that a stretch of memory is the game's plain data; 0: it is asked each time. The
  // question took some 3 ms in the running game (2027-01-01; turn.hpp says why), and all rows lie in one stretch. The
  // guards are read each time either way, and a read or a write that fails ends the word at once.
  std::uint64_t plain_us = 0;
};
[[nodiscard]] constexpr std::uint32_t bit_of(Place place) noexcept {
  return size_of(place) == 0 ? 0u : 1u << static_cast<std::uint32_t>(place);
}
inline constexpr std::uint32_t kLineKinds = bit_of(Place::LineText) | bit_of(Place::LineVoice) |
                                            bit_of(Place::LineTextOther) | bit_of(Place::LineVoiceOther);

// The trials': eight rows of a line's four at one time, and 64 places in a run.
inline constexpr Rules kTrialRules{.kinds = kLineKinds | bit_of(Place::Look),
                                   .voice_without = true,
                                   .free_again = false,
                                   .most = 64,
                                   .most_open = 32,
                                   .look_us = 12'000'000,
                                   .row_us = 110'000'000,
                                   .silent_us = 2'000'000,
                                   .leave_us = 2'000'000,
                                   .row_every_us = 50'000};
// A talk's taken over: a line's numbers alone, its text at none and its voice at a silent sound that was given; for as
// long as the caller is heard within a second, and half an hour at most (a list of wares may stand open that long); as
// many talks as a session has. A voice at none, or at a number without a sound, ends the talk at once (rounds 58 and
// 59): never here.
inline constexpr Rules kTalkRules{.kinds = kLineKinds,
                                  .voice_without = false,
                                  .free_again = true,
                                  .most = 128,
                                  .most_open = 128,
                                  .look_us = 0,
                                  .row_us = 1'800'000'000,
                                  .silent_us = 1'000'000,
                                  .leave_us = 0,
                                  .row_every_us = 50'000,
                                  .plain_us = 250'000};

// What may be put into a row's number under these rules: none for a text, and never another text; for a voice one of
// the silent sounds given, and where the rules have it none, or a number of the soundless kind, which ends in 999 (or
// 998, should the row's own be that very number). Never another line's voice.
[[nodiscard]] constexpr bool may_stand(const Rules& rules, Place place, std::uint64_t ours,
                                       const Mutes& mutes = {}) noexcept {
  if (place == Place::Look) return true;
  if (!is_voice(place)) return ours == kNoNumber;
  if (rules.voice_without && ours == kNoNumber) return true;
  if (ours == 0 || ours > kMostSound) return false;
  return ours == mutes.longest || ours == mutes.shorter || (rules.voice_without && ours % 1000 >= 998);
}

struct Ask {
  Place place = Place::Look;
  std::uint32_t guards = 0;  // 1 to 3
  std::uint64_t address = 0;
  std::uint64_t rest = 0;
  std::uint64_t ours = 0;
  Guard guard[3];
};

// A row of the list of lines, as ErBackend::line_place finds it: where its number and its data's place stand in the
// list's own table, and its four numbers.
struct RowPlace {
  std::uint32_t id = 0;
  std::uint64_t id_at = 0, offset = 0, offset_at = 0;
  struct Number {
    std::uint64_t at = 0;
    std::uint32_t is = 0;
  };
  Number text, voice, text_other, voice_other;
};
[[nodiscard]] constexpr const RowPlace::Number& number_of(const RowPlace& row, Place place) noexcept {
  switch (place) {
    case Place::LineVoice: return row.voice;
    case Place::LineTextOther: return row.text_other;
    case Place::LineVoiceOther: return row.voice_other;
    default: return row.text;
  }
}
// The order for one of a row's four, guarded by the row's number and its data's place.
[[nodiscard]] constexpr Ask ask_of(const RowPlace& row, Place place, std::uint32_t ours) noexcept {
  Ask a;
  a.place = place;
  a.guards = 2;
  a.address = number_of(row, place).at;
  a.rest = number_of(row, place).is;
  a.ours = ours;
  a.guard[0] = {row.id_at, row.id, 4, 0};
  a.guard[1] = {row.offset_at, row.offset, 8, 0};
  return a;
}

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

// A body's heading as the game keeps it: a rotation in four numbers, for somebody upright (0, y, 0, w). turn.hpp.
struct Heading {
  float x = 0, y = 0, z = 0, w = 1;
};
static_assert(sizeof(Heading) == 16);

class Memory {
 public:
  virtual ~Memory() = default;
  // Committed, private to the process, readable and writable, and neither the program's code nor a guard page.
  [[nodiscard]] virtual bool plain(std::uint64_t address, std::uint32_t size) noexcept = 0;
  // The same, and how far around it that holds.
  [[nodiscard]] virtual bool plain_around(std::uint64_t address, std::uint32_t size, std::uint64_t& from,
                                          std::uint64_t& to) noexcept {
    from = address;
    to = address + size;
    return plain(address, size);
  }
  [[nodiscard]] virtual bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept = 0;
  virtual bool write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept = 0;
  // A heading whole, in one copy each: for the Turner alone, and never there where nobody is turned.
  [[nodiscard]] virtual bool read_heading(std::uint64_t, Heading&) noexcept { return false; }
  virtual bool write_heading(std::uint64_t, const Heading&) noexcept { return false; }
};

class Ledger {
 public:
  static constexpr std::size_t kSlots = 128;

  Ledger(Memory& memory, const Rules& rules) noexcept : memory_(memory), rules_(rules) {}

  // The silent sounds a voice may be led to: taken once, and only while no place has been. False when it was refused.
  [[nodiscard]] bool give(const Mutes& mutes) noexcept;
  // Takes a place and writes it once. Its number (0 and up) for `close` and `told`, or a No.
  [[nodiscard]] std::int32_t open(const Ask& ask, std::uint64_t now_us) noexcept;
  // A whole row unseen and unheard, for both bodies: its texts at none and its voices at `mute`, one of the silent
  // sounds given. All of it or nothing: without room for all nothing is written, and when one place is refused those
  // before it go back at once. A number that is none as it is (or 0) is left as it is, and so is a voice that is that
  // very sound; a row without a voice is refused, for the game reads none such. 0, with the numbers of the places in
  // `ids` (-1 for one left), or a No.
  [[nodiscard]] std::int32_t open_row(const RowPlace& row, std::uint32_t mute, std::array<std::int32_t, 4>& ids,
                                      std::uint64_t now_us) noexcept;
  // Another of what may stand there in place of ours, in one write: what stood there at rest never shows between the
  // two. The place's time runs on. 0, or a No; the place stays open as it was, unless a guard or the memory went.
  [[nodiscard]] std::int32_t exchange(std::int32_t id, std::uint64_t ours, std::uint64_t now_us) noexcept;
  // One of ours is to go back.
  void close(std::int32_t id, std::uint64_t now_us) noexcept;
  void close_all(std::uint64_t now_us) noexcept;
  // Everything goes back, and no order is taken from here on.
  void stop(std::uint64_t now_us) noexcept;
  void heard(std::uint64_t now_us) noexcept { heard_us_ = now_us; }
  // The file's own thread, about once a millisecond while a look is open.
  void tick(std::uint64_t now_us) noexcept;

  [[nodiscard]] bool stopped() const noexcept { return stopped_; }
  [[nodiscard]] bool look_open() const noexcept;
  [[nodiscard]] std::uint32_t open_count() const noexcept;
  // Places taken so far. Where no slot is free again they have the numbers from 0 on.
  [[nodiscard]] std::uint32_t count() const noexcept { return taken_; }
  // How many of them ended so, by End; those still open are in none.
  [[nodiscard]] const std::array<std::uint32_t, kEnds>& ended() const noexcept { return ended_; }
  // Nothing (End::Open, no writes) for a number that is not one of ours, or whose slot has been taken anew.
  [[nodiscard]] Told told(std::int32_t id) const noexcept;

 private:
  struct Slot {
    Ask ask;
    Told told;
    std::uint64_t since_us = 0, seen_us = 0, leaving_us = 0;
    std::int32_t id = -1;
  };
  [[nodiscard]] static bool open_still(const Slot& s) noexcept {
    return s.id >= 0 && (s.told.end == End::Open || s.told.end == End::Leaving);
  }
  [[nodiscard]] Slot* slot(std::int32_t id) noexcept;
  [[nodiscard]] Slot* free_slot() noexcept;
  [[nodiscard]] bool guarded(const Ask& ask) noexcept;
  // The place read, if it is the game's plain data still.
  [[nodiscard]] bool read_plain(const Ask& ask, std::uint64_t& value, std::uint64_t now_us) noexcept;
  [[nodiscard]] bool write(const Ask& ask, std::uint64_t value) noexcept;
  void look_at(Slot& s, std::uint64_t now_us) noexcept;
  void put_back(Slot& s, std::uint64_t now_us) noexcept;
  void let_go(Slot& s, std::uint64_t now_us, bool now) noexcept;
  void end(Slot& s, End how, std::uint64_t now_us) noexcept;

  Memory& memory_;
  Rules rules_;
  std::array<Slot, kSlots> slots_{};
  std::array<std::uint32_t, kEnds> ended_{};
  std::uint32_t taken_ = 0;
  Mutes mutes_;
  std::uint64_t heard_us_ = 0;
  std::uint64_t plain_from_ = 0, plain_to_ = 0, plain_at_us_ = 0;  // Rules::plain_us
  bool stopped_ = false;
};

}  // namespace en::ledger
