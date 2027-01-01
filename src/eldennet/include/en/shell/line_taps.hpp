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
  // a look that reads nothing leaves the one before as it was, with its own time: no tap is asked for on that.
  const std::optional<WindowSeen>& look(const proto::Ui& ui, std::uint64_t at_ms);
  void clear() noexcept { seen_.reset(); }

 private:
  std::optional<WindowSeen> seen_;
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
  struct End {
    std::uint32_t id = 0;  // the question's
    PickEnd how = PickEnd::Done;
    std::uint32_t taps = 0;  // moves asked for
    std::uint64_t ms = 0;
  };

  // The answer that the core asks for, in a window of `lines`. One that can't be begun ends at once, at the next step.
  void want(const core::ChosenAnswer& answer, std::uint32_t lines, std::uint64_t now);
  // A tap is over, as GraceUI told it.
  void over(const Over& o) { news_.push_back(o); }
  // Each wake: `seen` as WindowLook has it, `ours` while our own box holds all of the player's input. `stands`: the box
  // in which it was said is still the core's. Once it went (a fight, Escape, another talk) the answer is over for good,
  // and no box after it brings it back; only a choice already pressed is followed to its end.
  [[nodiscard]] std::optional<End> step(const std::optional<WindowSeen>& seen, bool ours, bool stands, std::uint64_t now,
                                        const Ask& ask);
  // The feature is turned off or the world is left: nothing more is pressed, and nobody is told.
  void stop() noexcept;

  [[nodiscard]] bool busy() const noexcept { return end_.has_value() || pick_.busy(); }
  [[nodiscard]] bool spoiled() const noexcept { return pick_.spoiled(); }

 private:
  void take(const LinePick::In& in, const Ask& ask);

  LinePick pick_;
  std::uint32_t id_ = 0;
  std::uint64_t since_ = 0;
  std::uint64_t ticket_ = 0;  // the tap under way; 0: none
  bool later_ = false;        // the last ask was put off
  bool chose_ = false;        // the choice's tap was taken
  std::vector<Over> news_;
  std::optional<End> end_;
};

}  // namespace en::shell
