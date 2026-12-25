#pragma once
// The steps' numbers borne out in play (Lore's sheet W4, docs/lore/reviews/W4-the-new-numbers-in-play.md; roadmap
// S14.1.a). A step's number is read in the game's files, by what puts a character's body in a place. This watch
// compares that reading with the game as it is played, by itself, and writes one line for us to read:
// - Met: a body that a step puts in its place has stood near for kStayMs without a gap. Is the step's number set, and
//   are the numbers beside it as the files say?
// - Rose: a step's number was read not set and now is set, for the first time in its journey. For the steps that no
//   body tells, the moment is the evidence.
// The game puts its bodies in place as it loads. A step that moves on in play leaves its character standing where the
// step before put them until the next load, so what is read of them till then is marked `moved`: it proves nothing.
// It reads nothing that isn't read already: a number that is in no row of the catalogue is told as unread. What it
// finds goes to the log and the recording, as numbers alone: never on a page, never in a prompt, and it changes
// nothing (the Engine's K581): `verified = true` stays an edit by hand. Pure.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/gate.hpp"
#include "en/core/met.hpp"

namespace en::core {

// A row of flags/bodies.toml: a step of the catalogue, the bodies its number puts in a place (the game's entity
// numbers), the numbers that must be set or clear beside it, and the others that put one of the same bodies there.
struct StepBodies {
  std::uint32_t number = 0;  // the catalogue's
  std::vector<std::uint32_t> bodies, set, clear, other;
  bool likely = false;  // what the step means is not sure, whatever its number is
  std::string who;      // whose step it is (whose())
};
// The character of a step's alias: "blaidd" of blaidd.sworn.
[[nodiscard]] constexpr std::string_view whose(std::string_view alias) noexcept {
  return alias.substr(0, alias.find('.'));
}

struct StepSeen {
  enum class What : std::uint8_t { Met, Rose };
  // Right: the number is set, and all beside it is as the files say. Wrong: neither it nor another that puts the body
  // there is set. Mixed: it is set, and something beside it is not as the files say. Unsure: it is not set, and one of
  // the others can't be read.
  enum class Reading : std::uint8_t { Right, Wrong, Mixed, Unsure };
  static constexpr std::size_t kMost = 8;  // of each list below

  What what = What::Met;
  Reading reading = Reading::Right;    // of a Met one
  std::uint32_t number = 0;
  std::uint32_t body = 0;              // of a Met one
  std::uint16_t journey = 0;           // from 1
  bool likely = false;
  bool moved = false;                  // of a Met one: a step of theirs moved since the game last loaded
  std::vector<std::uint32_t> against;  // beside it, not as the files say
  std::vector<std::uint32_t> unread;   // beside it, in no row of ours
  std::vector<std::uint32_t> also;     // the same character's other steps that are set
  Mono at = 0;

  friend bool operator==(const StepSeen&, const StepSeen&) = default;
};
[[nodiscard]] std::string_view to_string(StepSeen::What w) noexcept;
[[nodiscard]] std::string_view to_string(StepSeen::Reading r) noexcept;

// Whether a number is set; nothing where it isn't read.
using ReadNumber = std::function<std::optional<bool>(std::uint32_t)>;

// What meeting `body` says of the row; nothing where its number isn't read, or where another's row is the one met.
[[nodiscard]] std::optional<StepSeen> judge(const StepBodies& row, std::uint32_t body, const ReadNumber& read);

class StepWatch {
 public:
  // A character's own body, alive and seen, in this snapshot. What it says, once for each step, reading and journey;
  // where a step of theirs has moved, only of a step that nothing is said of yet.
  void stands(const std::vector<StepBodies>& rows, proto::ChrHandle handle, std::uint32_t body, std::uint16_t journey,
              Mono now, const ReadNumber& read, std::vector<StepSeen>& out);
  // The snapshot is read: a body it did not find begins again.
  void swept(Mono now) { stay_.swept(now); }
  void moved(std::string_view who);                 // a step of theirs was set or cleared in play
  void loading() noexcept { moved_.clear(); }       // the game puts its bodies in place anew
  // Another playthrough, or none.
  void clear() noexcept;

 private:
  struct Said {
    std::uint32_t number = 0;
    std::uint16_t journey = 0;
    StepSeen::Reading reading = StepSeen::Reading::Right;
    bool moved = false;
  };
  MeetWatch stay_;
  std::vector<Said> said_;
  std::vector<std::string> moved_;  // the characters a step of whose moved since the game last loaded
};

}  // namespace en::core
