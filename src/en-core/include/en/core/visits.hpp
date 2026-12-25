#pragma once
// The visits of a companion with no body (O245; docs/proposals/0016-companions-without-a-body.md §12): one who later
// travels with the Tarnished comes to them before that, now and then, when she chooses. A moment that concerns her
// brings her (content.hpp's VisitMoment): she is put beside the Tarnished as a companion is (companions.hpp), says one
// line, and stays for a talk until the player closes it, a fight begins or a quiet while passes. She is never called:
// until her line is on the screen nobody can tell that she is there, and a line that does not come leaves no trace.
//
// One visit at a time. Between two there is a gap of play, longer for a visit that nothing brought, both told as periods
// of the autonomy setting, so that the pacing presets move them; what holds the line itself (the gates, the pacer) is
// the scheduler's, as for any line said unasked (own_lines.hpp). Silence is the safe side here too: she stays away while a
// later stage of hers can't be read (she may be asleep by then, or have sent them away), but for those at which she
// travels with them, which nothing but a stage between can lead to. Pure.
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/companions.hpp"
#include "en/core/content.hpp"
#include "en/core/gate.hpp"      // Mono
#include "en/core/schedule.hpp"  // PlayMs

namespace en::core {

struct VisitTimes {
  static constexpr Mono kMomentMs = 120'000;  // a moment that has not brought her by then is past
  static constexpr Mono kComeMs = 45'000;     // from her coming to her line, else she was never there
  static constexpr Mono kStayMs = 120'000;    // from her line, with no talk opened: a talk's own idle limit (K618)
  static constexpr PlayMs kGap = 10;          // periods of play since the two last spoke, for a moment to bring her
  static constexpr PlayMs kQuiet = 20;        // and for a long quiet stretch
};

class VisitRun {
 public:
  // Something that may bring one: a stage of the world just reached (`is` its id), a region the Tarnished first stands
  // in (`is` its key, `land` its name), or a great foe's fall.
  struct Moment {
    VisitMoment::On on = VisitMoment::On::Land;
    std::string is, land;
    Mono at = 0;
  };
  struct In {
    Mono now = 0;
    PlayMs play = 0;
    const Directory* cast = nullptr;
    StageOf stage_of;
    std::function<std::span<const std::size_t>(std::size_t)> unread;  // a persona's later stages that can't be read
    std::string_view region;
    bool on = false;                                         // the switches of a line said unasked
    std::function<bool(const Presence&)> let;                // her own switch
    PlayMs period_ms = 0;                                    // autonomy's
    bool calm = false;                                       // she may come: no danger, no talk, the game as in play
    bool fight = false;                                      // the Tarnished in danger: she goes
    std::optional<std::size_t> talking;                      // with whom a talk is open now
    bool other = false;                                      // the call-out's box is up, or a talk of the game's own
    std::function<std::optional<PlayMs>(std::size_t)> last;  // when she and the Tarnished last spoke
    std::function<bool(std::size_t)> bodied;                 // whether she stands there herself
    std::function<bool(std::size_t)> wronged;                // whether the Tarnished has attacked her, unmended
  };
  struct Here {
    std::size_t persona = 0;
    std::string words;         // what brought her, as her task has it
    Mono came = 0;
    std::optional<Mono> said;  // her line on the screen
    std::string line;          // its words
    std::optional<proto::Clock> clock;  // and the game's time then
    bool talked = false;       // a talk with her has been open since
    bool told = false;         // the scheduler has the moment
  };

  void moment(Moment m);
  void step(const In& in);
  void told() noexcept {
    if (here_) here_->told = true;
  }
  void said(std::size_t persona, std::string line, const std::optional<proto::Clock>& clock, Mono at);
  void leave() noexcept { here_.reset(); }  // a load, a Forget of her: what may still bring her stays
  void clear() noexcept;                    // the title, another content
  [[nodiscard]] const std::optional<Here>& here() const noexcept { return here_; }
  // Whether it is this persona who visits now.
  [[nodiscard]] bool visiting(std::size_t persona) const noexcept { return here_ && here_->persona == persona; }

 private:
  [[nodiscard]] bool may(const In& in, std::size_t persona) const;

  std::vector<Moment> moments_;
  std::optional<Here> here_;
  std::optional<PlayMs> since_;  // the play time this run began at: a quiet stretch starts there at the earliest
  PlayMs again_ = 0;             // after a coming with no line: none before this play time
};

}  // namespace en::core
