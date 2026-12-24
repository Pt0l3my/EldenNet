#pragma once
// Letting the game speak first (DESIGN §8.9 rule 2; NPC §5.8). The game has lines of its own for when the Tarnished
// comes, with no key pressed. Which characters have one, at which stage and from how far, no file of ours says for most
// of them; so where the record has no word (`approach` unset or `unknown`), the scheduler watches instead. While the
// Tarnished is with a character, its calm lines wait until the game has spoken for it, or until nothing has been said
// near for kGameFirstMs. Where the record says `native`, a line of the game's own is known to come, and only that line
// lets them go. `none` waits for nothing.
//
// It rests on the talk observer (S3): before that has passed, no character says a calm line at all (Held::BeforeS3).
// Should the game speak after all while a line of ours shows, ours goes (Barks::sweep, OwnLines::step). Pure.
#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "en/core/bark_world.hpp"
#include "en/core/schedule.hpp"

namespace en::core {

// The game's own line comes as the Tarnished does: this long with nothing said near is taken for its silence. LIKELY,
// until a round of the game times those lines.
inline constexpr Mono kGameFirstMs = 5000;
inline constexpr float kVisitAddM = 4.0f;  // a visit begins within range.talk_m and ends beyond it by this (CameNear's)

class ApproachWatch {
 public:
  // Follows each character's visit and sets BarkActor::game_first on those the game may still be about to speak for.
  void step(BarkWorld& w, float talk_m);
  void clear() noexcept { visits_.clear(); }

 private:
  struct Visit {
    std::size_t stage = 0;
    Mono quiet_since = 0;   // since when nothing of the game's own has been said near
    bool speaking = false;  // the game speaks for this one now
    bool spoken = false;    // and has, in this visit and at this stage
  };
  std::unordered_map<std::uint64_t, Visit> visits_;
};

}  // namespace en::core
