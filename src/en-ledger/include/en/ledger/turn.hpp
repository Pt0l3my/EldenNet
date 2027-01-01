// One standing person turned to a way and back again (O261, O268; docs/ops/spikes/2026-12-25-first-writes.md §9): the
// heading of their body, led there in small steps. As the ledger, it is portable, writes through Memory alone and looks
// for itself before each write: that the words which tell whose heading it is still stand (the guards: the person's
// handle, and the word that leads to each of their parts), that the memory is the game's plain data, and that an
// upright heading stands there, ours or the one from before. Otherwise it lets go.
//
// A heading may stand in more than one place of a body. The first of them leads: when the game puts something else into
// it, the game turns them itself, and we let go. The others are copies, and what the game puts there is only counted.
//
// Everything goes back: softly at the caller's word and when its time is over, and in one write at the tester's key,
// when the caller has not been heard for its time, and when the caller says `now`. What stood there goes back to the
// last bit, wherever ours still stands.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "en/ledger/ledger.hpp"

namespace en::ledger {

struct TurnRules {
  float most_speed = 0;  // radians a second
  float gain = 0;        // and how fast the speed is gained and lost, a second
  std::uint32_t most = 0;       // persons turned in a run, one after another; 0: as many as come
  std::uint64_t most_us = 0;    // until it turns back by itself; 0: it doesn't, it waits for the caller's word
  std::uint64_t leave_us = 0;   // for the way back, before it is cut short
  std::uint64_t silent_us = 0;  // of the caller
  // How long the system's word stands that a heading lies in the game's plain data; 0: it is asked at every look. The
  // question took some 3 ms in the running game (2027-01-01), for it is answered by walking the whole stretch of
  // memory. The guards and the heading itself are looked at every time.
  std::uint64_t plain_us = 0;
};
// The trials': a half turn in two seconds.
inline constexpr TurnRules kTrialTurn{.most_speed = 2.0943951f,  // 120 degrees
                                      .gain = 4.1887902f,        // 240 degrees
                                      .most = 8,
                                      .most_us = 60'000'000,
                                      .leave_us = 4'000'000,
                                      .silent_us = 2'000'000};
// Play's (O261, the owner's "Add turning people" of 2026-12-28): as softly, for as long as the talk needs it and for
// everybody one talks to. What ends it is the caller: by their word, or by being silent, as a caller that hangs or has
// gone is.
inline constexpr TurnRules kPlayTurn{.most_speed = kTrialTurn.most_speed,
                                     .gain = kTrialTurn.gain,
                                     .most = 0,
                                     .most_us = 0,
                                     .leave_us = kTrialTurn.leave_us,
                                     .silent_us = kTrialTurn.silent_us,
                                     .plain_us = 250'000};

// The way a heading looks, in radians: twice the angle of its two numbers. Not brought into one round, so that a
// heading made from it has the signs of the one it came from.
[[nodiscard]] float way_of(const Heading& h) noexcept;
[[nodiscard]] Heading heading_of(float way) noexcept;
// About the upright axis alone, and whole.
[[nodiscard]] bool upright(const Heading& h) noexcept;
// From one way to another, the shorter way round: above -half a round, and up to half a round.
[[nodiscard]] float round_to(float from, float to) noexcept;

struct TurnAsk {
  static constexpr std::size_t kCopies = 4, kGuards = 3;
  std::uint32_t guards = 0;  // 2 or 3
  std::uint32_t copies = 0;  // 1 to 4, the first one leads
  std::array<Guard, kGuards> guard{};           // the handle, then the words that lead to the parts
  std::array<std::uint64_t, kCopies> address{};  // each within a part that a guard names
  std::array<Heading, kCopies> rest{};           // what stands there
  float to = 0;                                  // the way wanted
};

enum class TurnEnd : std::uint32_t {
  Open,     // turned, or on the way
  Leaving,  // on the way back
  Back,     // what stood there stands there again
  Taken,    // the game put another heading into the first place: we let go
  Gone,     // a guard no longer holds, or the memory went: we let go
};

// What a report says of one turn: counts, times, and how far it went.
struct TurnTold {
  TurnEnd end = TurnEnd::Open;
  std::uint32_t copies = 0;
  std::uint32_t open_ms = 0;     // from the first write to the end
  std::uint32_t leaving_ms = 0;  // of them, the way back
  std::uint32_t looks = 0;       // at the places, by the file's own thread
  std::uint32_t writes = 0;      // looks after which we wrote
  std::array<std::uint32_t, TurnAsk::kCopies> held{};     // looks that found ours in each place
  std::array<std::uint32_t, TurnAsk::kCopies> at_rest{};  // that found what stood there before
  std::array<std::uint32_t, TurnAsk::kCopies> other{};    // that found another heading
  std::uint32_t farthest = 0;    // from rest, in tenths of a degree
  std::uint32_t aims = 0;        // ways wanted, the first one included
};

class Turner {
 public:
  static constexpr std::size_t kTurns = 8;  // told of: the last ones

  Turner(Memory& memory, const TurnRules& rules) noexcept : memory_(memory), rules_(rules) {}

  // Takes one person: nothing is written yet, the steps begin with the next tick. Its number (0 and up), or a No.
  [[nodiscard]] std::int32_t open(const TurnAsk& ask, std::uint64_t now_us) noexcept;
  // Another way wanted, while it is open.
  void aim(float to) noexcept;
  // Back to where they stood: softly, or in one write.
  void back(bool now, std::uint64_t now_us) noexcept;
  // Back in one write, and no order is taken from here on.
  void stop(std::uint64_t now_us) noexcept;
  void heard(std::uint64_t now_us) noexcept { heard_us_ = now_us; }
  // The file's own thread, about once a millisecond while one is open.
  void tick(std::uint64_t now_us) noexcept;

  [[nodiscard]] bool open_now() const noexcept {
    return at_ != nullptr && (at_->end == TurnEnd::Open || at_->end == TurnEnd::Leaving);
  }
  [[nodiscard]] std::uint32_t count() const noexcept { return taken_; }
  // Nothing (no copies) for a number that is not one of ours, or is older than the last kTurns.
  [[nodiscard]] TurnTold told(std::int32_t id) const noexcept;

 private:
  using Found = std::array<Heading, TurnAsk::kCopies>;
  [[nodiscard]] bool guarded(const TurnAsk& ask) noexcept;
  [[nodiscard]] bool read_all(const TurnAsk& ask, Found& found, std::uint64_t now_us, bool anew = false) noexcept;
  void let_go(TurnEnd how, std::uint64_t now_us) noexcept;
  void step(std::uint64_t dt_us) noexcept;

  Memory& memory_;
  TurnRules rules_;
  std::array<TurnTold, kTurns> told_{};
  TurnTold* at_ = nullptr;  // the one under way, or the last
  TurnAsk ask_;
  float rest_way_ = 0, way_ = 0, goal_ = 0, speed_ = 0;
  std::uint64_t since_us_ = 0, last_us_ = 0, leaving_us_ = 0, heard_us_ = 0, plain_at_us_ = 0;
  std::uint32_t taken_ = 0;
  bool stopped_ = false;
};

}  // namespace en::ledger
