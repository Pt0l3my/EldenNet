// What a job of the trials (O268) asks of eldennet-trial.dll, and when. It decides from what EldenNet's reader saw, and
// writes nothing itself: the file with the hands looks at each place again before it writes (trial.hpp).
//
// A job names spans of its own steps and one of the owner's changes in each: a person's look at the Tarnished; a person's
// body turned to the Tarnished and back (first-writes §9); the compass put away by its switch (§10);
// the last row of the game's list of lines with no number for its text, while the game saves; and a talk already
// heard with its lines' texts, voices or both at none, or with their voices led to a number that no sound has, or to a
// silent sound of the game's own. For the talk the rows are learned from the talk as it is, in memory alone: no number
// of a row, of a text or of a voice is in a report, a log or a message. The soundless number is made from the row's own
// by a rule, and the silent sound's comes from the reader of the player's files (give).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "en/trial/trial.hpp"

namespace en::trial {

// Hush: the voice led to a number near its own that no sound has (round 58: with none at all the game skips the line);
// HushFar: to one far from any; HushBoth: as Hush, and the text at none. Mute: the voice led to the longest silent sound
// of the game's own (first-writes §7); MuteShort: to a shorter one; MuteBoth: as Mute, and the text at none. Turn: the
// first place of a body's heading alone; TurnAll: every place of it that was read. SwitchOff: the compass's switch at 0
// by one write; SwitchHold: by one whenever the game has put it on again.
enum class What : std::uint8_t {
  Look, Row, Learn, Text, Voice, Both, Hush, HushFar, HushBoth, Mute, MuteShort, MuteBoth, Turn, TurnAll,
  SwitchOff, SwitchHold
};
[[nodiscard]] constexpr bool turns(What what) noexcept { return what == What::Turn || what == What::TurnAll; }
[[nodiscard]] constexpr bool switches(What what) noexcept { return what == What::SwitchOff || what == What::SwitchHold; }
// The steps that listen to a talk.
[[nodiscard]] constexpr bool talks(What what) noexcept {
  return what != What::Look && what != What::Row && !turns(what) && !switches(what);
}
[[nodiscard]] std::string_view to_string(What what) noexcept;

inline constexpr std::uint32_t kUntilNext = 0xFFFFFFFF;

// From `from_ms` after the press number `mark` (1 the first) to `to_ms` after it, or to the next press.
struct Span {
  What what = What::Look;
  std::uint32_t mark = 0, from_ms = 0, to_ms = kUntilNext;
  friend constexpr bool operator==(const Span&, const Span&) = default;
};

// How somebody stands: where the heading of their body lies, each place of it and what it holds, and the words that
// lead to the parts they lie in.
struct Stance {
  std::uint32_t copies = 0;  // 0: not read
  std::array<std::uint64_t, TurnAsk::kCopies> at{};
  std::array<Heading, TurnAsk::kCopies> is{};
  std::uint32_t guards = 0;  // of the parts: 1 or 2
  std::array<Guard, TurnAsk::kGuards - 1> part{};
  std::array<float, 3> place{};
  float to = 0;              // the way that faces the Tarnished
  bool to_told = false;      // false where the Tarnished stands too near to tell
  bool rests = true;         // in a pose of rest, or what they do was not read
};

// Somebody near, as the reader found them in this look.
struct Person {
  std::uint64_t handle = 0, handle_at = 0;  // their number, and where it stands on the body
  std::uint64_t speech = 0, speech_at = 0;  // their speech part, and where the body names it
  std::uint64_t look_at = 0, looks = 0;     // where the look stands, and what stands there now
  std::uint32_t distance_cm = 0;
  bool fit = false;                         // alive, at peace, on their feet and no foe
  Stance stance;                            // where a step turns somebody
};

// The compass's switch, as the reader found it in this look, with the words that lead there.
struct Compass {
  bool read = false;
  std::array<Guard, 2> guard{};  // the HUD's static, and its object's first word
  std::uint64_t address = 0, cover = 0;
};

struct Seen {
  std::uint32_t marks = 0, since_mark_ms = 0;
  bool busy = false;       // a danger, a loading screen, a filmed scene, the page for quitting: no trial
  std::uint64_t me = 0;    // the Tarnished's number
  const Person* person = nullptr;  // the nearest person, or nobody
  Compass compass;                 // where a step puts it away
  std::uint32_t line = 0;  // the row spoken now, 0 for none
  std::uint64_t now_us = 0;
};

class Hands {
 public:
  virtual ~Hands() = default;
  virtual std::int32_t open(const Ask& ask) noexcept = 0;
  virtual void close(std::int32_t id) noexcept = 0;
  virtual void close_all() noexcept = 0;
  virtual bool give(const Mutes& mutes) noexcept = 0;
  virtual std::int32_t turn(const TurnAsk& ask) noexcept = 0;
  virtual void turn_aim(float to) noexcept = 0;
  virtual void turn_back(bool now) noexcept = 0;
  [[nodiscard]] virtual bool turn_open() noexcept = 0;
  virtual std::int32_t switch_off(const SwitchAsk& ask) noexcept = 0;
  virtual void switch_back() noexcept = 0;
  [[nodiscard]] virtual bool switch_open() noexcept = 0;
};
class Rows {
 public:
  virtual ~Rows() = default;
  [[nodiscard]] virtual bool row(std::uint32_t id, RowPlace& out) noexcept = 0;
  [[nodiscard]] virtual bool last(RowPlace& out) noexcept = 0;
};

class Director {
 public:
  static constexpr std::uint32_t kNone = 0xFFFFFFFF;       // the number of no text and of no voice
  static constexpr std::size_t kMostLines = 24;            // of the talk learned
  static constexpr std::uint32_t kAhead = 8;               // rows changed at one time, the spoken one the first
  static constexpr std::uint32_t kReachCm = 400, kLeaveCm = 600;
  static constexpr std::uint64_t kOverUs = 1'000'000;      // a talk is over when no line is spoken for so long
  static constexpr std::uint32_t kTries = 200;             // of a place that is refused, a look each
  static constexpr float kTurnAgain = 0.5235988f;          // the Tarnished so far off their way (30 degrees): once more
  static constexpr float kMovedM = 0.3f;                   // so far from where they stood, the game moves them

  // Why a span came to nothing or ended before its time.
  // LetGo: the file with the hands let go of a turn or of the switch by itself (its own count says how).
  enum class Why : std::uint8_t {
    None, Busy, Nobody, Far, NoRow, NothingLearned, Strayed, Refused, NoSound, Moved, LetGo
  };
  struct SpanTold {
    What what = What::Look;
    bool begun = false, ended = false;
    Why why = Why::None;
    std::int32_t refused = 0;                  // the last No
    std::uint32_t opened = 0, lines = 0;       // places taken; different lines spoken in it
    std::uint32_t learned = 0;                 // rows the talk is known to have by its beginning
    std::uint32_t begun_ms = 0;                // after its press
    std::vector<std::int32_t> ids;             // the places' numbers, for the file's own counts
    std::int32_t turn = -1;                    // and the turn's
    std::int32_t away = -1;                    // and the switch's
  };

  // A line spoken in a span of the talk's: by the press before it, which it is of the lines since that press (from 1),
  // its place in the talk learned (from 1; 0 for another line), when it began after the first one there, and how long
  // it stood.
  struct Stood {
    std::uint32_t mark = 0, nth = 0, place = 0, from_ms = 0, ms = 0;
    friend constexpr bool operator==(const Stood&, const Stood&) = default;
  };
  static constexpr std::size_t kStood = 128;

  Director(Hands& hands, Rows& rows, std::span<const Span> spans);
  // The number a voice is led to: its own with the last three digits at 999, or nine nines. Never the row's own.
  [[nodiscard]] static constexpr std::uint32_t soundless(std::uint32_t voice, bool afar) noexcept {
    const std::uint32_t to = afar ? 999'999'999 : voice - voice % 1000 + 999;
    return to != voice ? to : to - 1;
  }
  // What the asking for silent sounds came to: the sounds, once, as Ledger::give, or none (a longest of 0). False
  // without one, or when the hands refused them. A step that wants one waits for this, until somebody speaks.
  bool give(const Mutes& mutes) noexcept;
  // The first line of the talk learned: whose voice is asked about. 0 while none is.
  [[nodiscard]] std::uint32_t learned() const noexcept { return talk_.empty() ? 0 : talk_.front(); }
  // One look of the reader's.
  void look(const Seen& seen) noexcept;
  // The line spoken now, 0 for none, asked for far more often than a look comes: how long each one stands.
  void heard(std::uint32_t marks, std::uint32_t line, std::uint64_t now_us) noexcept;
  // The round leaves: everything goes back.
  void leave() noexcept;

  [[nodiscard]] std::span<const SpanTold> told() const noexcept { return told_; }
  [[nodiscard]] std::span<const Stood> stood() const noexcept { return stood_; }

 private:
  struct Open {
    std::uint32_t row = 0;  // its place in the talk learned
    std::array<std::int32_t, 4> ids{-1, -1, -1, -1};
  };
  void begin(std::size_t i, const Seen& seen) noexcept;
  void finish(Why why) noexcept;
  void step_look(const Seen& seen) noexcept;
  void step_turn(const Seen& seen) noexcept;
  void step_switch(const Seen& seen) noexcept;
  void step_row() noexcept;
  void step_talk(const Seen& seen) noexcept;
  void learn(const Seen& seen) noexcept;
  bool take(const Ask& ask, std::int32_t* id) noexcept;
  bool open_row(std::uint32_t at) noexcept;
  void close_rows_before(std::uint32_t at) noexcept;
  [[nodiscard]] Ask ask_of(const RowPlace& row, Place place, What what) const noexcept;

  Hands& hands_;
  Rows& rows_;
  std::vector<Span> spans_;
  std::vector<SpanTold> told_;
  std::size_t now_ = SIZE_MAX;      // the span under way
  std::uint32_t tries_ = 0;
  bool done_ = false;               // what the span wants is open, or it is given up
  std::uint64_t person_ = 0;
  std::array<float, 3> stood_at_{};  // where whoever is turned stood when it began
  float to_ = 0;                     // and the way last asked for
  std::vector<std::uint32_t> talk_;  // the rows learned, in their order
  std::vector<Open> open_;
  Mutes mutes_;                      // as the hands took them
  bool answered_ = false;            // the asking for them is over
  std::uint32_t line_ = 0;           // the line of the last look that had one
  std::uint64_t line_us_ = 0;
  std::uint32_t next_ = 0;           // the first row of the talk not yet asked for
  std::vector<Stood> stood_;
  std::uint32_t heard_ = 0;          // the line that stands now, the last of `stood_` while there is room
  std::uint32_t heard_mark_ = 0;
  std::uint64_t heard_us_ = 0, first_us_ = 0;
};

}  // namespace en::trial
