#pragma once
// The picker (line_pick.hpp; O286) between what it looks at and what it asks: the window a talk has up, as a snapshot
// tells it, and GraceUI's taps, each answered at once and over some time later. Pure: the DLL brings the snapshots, asks
// GraceUI, and tells the core how it ended (win/line_taps.cpp).
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "en/core/game_question.hpp"
#include "en/proto/snapshot.hpp"
#include "en/shell/line_pick.hpp"

namespace en::shell {

// The window, look by look.
class WindowLook {
 public:
  static constexpr std::uint64_t kGoneMs = 300;  // a look or two that read no lines are no window gone

  // As `ui` has it, read at `at_ms`; none once no window is up. What was chosen in it is told after it has gone too, and
  // a look that reads nothing leaves the one before as it was, with its own time: no tap is asked for on that. So does one
  // that finds the next window up, of neither kind, with a number in it: that is LIKELY what was chosen in this one.
  const std::optional<WindowSeen>& look(const proto::Ui& ui, std::uint64_t at_ms);
  void clear() noexcept { seen_.reset(); }

 private:
  std::optional<WindowSeen> seen_;
};

// The player's own hand out of the way of the two keys that must be the only answer: the choice, and the talk key. Where
// our screen holds the keyboard, the mouse and the pad, it is already. A box opened with the pad leaves the mouse to the
// game: there GraceUI holds that back too, for 150 ms, and to the end of the key asked for within them (its D530).
class HeldBack {
 public:
  static constexpr std::uint64_t kHeldMs = 140;     // asked for a little before GraceUI lets go
  static constexpr std::uint64_t kAgainMs = 700;    // from one to the next: GraceUI gives none within half a second
  static constexpr std::uint64_t kDueMs = 110;      // the next look has to come within so much of its beginning
  static constexpr std::uint64_t kSettleMs = 50;    // and no sooner, for the light shows a little later than it moved

  using Ask = std::function<Tapped()>;  // GraceUI's word, at once

  void look(std::uint64_t at_ms) noexcept;  // each look at the game, by its time
  // Whether the key may be asked for now: Taken, or Later, or what GraceUI said to it. `all`: our screen holds all three.
  // `anew`: only on a look newer than the holding back, as for a choice, whose light the mouse can have moved until then.
  Tapped now(bool all, bool anew, std::uint64_t now, const Ask& ask);

 private:
  std::uint64_t from_ = 0;  // 0: none yet
  std::uint64_t at_ = 0, gap_ = 0;
};

class LineTaps {
 public:
  // GraceUI's word on a tap, at once, with the number its end comes with.
  struct Asked {
    Tapped now = Tapped::Refused;
    std::uint64_t ticket = 0;
  };
  using Ask = std::function<Asked(Tap)>;
  struct Over {  // a tap's end
    std::uint64_t ticket = 0;
    Tapped how = Tapped::Given;
  };
  // Our own screen and the player's hands: `ours` while it holds their keys and pad, `turns` while they turn the camera
  // under it with the mouse's right button held (GraceUI's D540), and at the next wake after a turn too short for any to
  // find it under way. The mouse moves the lit line too, and GraceUI taps nothing meanwhile: the answer waits, and begins
  // anew from wherever the light is then.
  struct Hand {
    bool ours = false, turns = false;
  };
  static constexpr std::uint64_t kTurnsMs = 15'000;  // it waits no longer than that, counted from the answer
  struct End {
    std::uint32_t id = 0;  // the question's
    PickEnd how = PickEnd::Done;
    std::uint32_t taps = 0;  // moves asked for
    std::uint64_t ms = 0;
    bool chose = false;      // the choice's tap was taken
    PickSaid said = PickSaid::None;
  };

  // The answer that the core asks for, in a window of `lines`. One that can't be begun ends at once, at the next step.
  void want(const core::ChosenAnswer& answer, std::uint32_t lines, std::uint64_t now);
  // A tap is over, as GraceUI told it.
  void over(const Over& o) { news_.push_back(o); }
  // Each wake: `seen` as WindowLook has it. `stands`: the box in which it was said is still the core's. Once it went (a
  // fight, Escape, another talk) the answer is over for good, and no box after it brings it back; only a choice already
  // pressed is followed to its end.
  [[nodiscard]] std::optional<End> step(const std::optional<WindowSeen>& seen, Hand hand, bool stands, std::uint64_t now,
                                        const Ask& ask);
  // The feature is turned off or the world is left: nothing more is pressed, and nobody is told.
  void stop() noexcept;

  [[nodiscard]] bool busy() const noexcept { return end_.has_value() || pick_.busy(); }
  [[nodiscard]] bool spoiled() const noexcept { return pick_.spoiled(); }

 private:
  void take(const LinePick::In& in, const Ask& ask);

  LinePick pick_;
  core::ChosenAnswer wanted_;
  std::uint32_t lines_ = 0;
  std::uint32_t id_ = 0;
  std::uint64_t since_ = 0;
  std::uint64_t ticket_ = 0;  // the tap under way; 0: none
  bool later_ = false;        // the last ask was put off
  bool chose_ = false;        // the choice's tap was taken
  bool turned_ = false;       // the camera turned at the last wake
  std::vector<Over> news_;
  std::optional<End> end_;
};

}  // namespace en::shell
