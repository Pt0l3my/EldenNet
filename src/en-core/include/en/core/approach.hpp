#pragma once
// Letting the game speak first (DESIGN §8.9 rule 2; NPC §5.8). The game has lines of its own for when the Tarnished
// comes, with no key pressed. Which characters have one, at which stage and from how far, no file of ours says for most
// of them; so where the record has no word (`approach` unset or `unknown`), the scheduler watches instead. While the
// Tarnished is with a character, its calm lines wait until the game has spoken for it, or until nothing has been said
// near for kGameFirstMs. Where the record says `native`, a line of the game's own is known to come, and only that line
// lets them go. `none` waits for nothing.
//
// Some call again and again while the Tarnished is about, and begin from far beyond talking range. The game has spoken
// for such a one, and will again: whoever it has spoken for twice, neither time long after the other, waits until it has
// been silent for kGameAgainMs. That is followed from any distance, a visit or none.
//
// It rests on the talk observer (S3): before that has passed, no character says a calm line at all (Held::BeforeS3).
// Should the game speak after all while a line of ours shows, ours goes (Barks::sweep, OwnLines::step). Pure.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>

#include "en/core/bark_world.hpp"
#include "en/core/schedule.hpp"

namespace en::core {

// The game's own line comes as the Tarnished does: this long with nothing said near is taken for its silence. Timed in
// the game: whoever waits for the Tarnished near began 2 s after they had come within 8 m (WHY 1745).
inline constexpr Mono kGameFirstMs = 5000;
// So the wait begins within kGameWaitM, and again within kGameNearM. Its silence farther off says nothing about that
// line, so there nothing is waited for but the end of what the game is saying, and 5 s more: whoever is heard from
// there (range.talk_m) greets the Tarnished from afar, at a run too (the owner, 2026-12-26).
inline constexpr float kGameNearM = 8.0f;
inline constexpr float kGameWaitM = 10.0f;
// And whoever calls again and again was silent for 8 to 20 s between two calls, in the same rounds.
inline constexpr Mono kGameAgainMs = 25000;
inline constexpr float kVisitAddM = 4.0f;  // a visit begins within range.talk_m and ends beyond it by this (CameNear's)

class ApproachWatch {
 public:
  // Follows each character's visit and sets BarkActor::game_first on those the game may still be about to speak for.
  void step(BarkWorld& w, float talk_m);
  void clear() noexcept {
    visits_.clear();
    calls_.clear();
  }

 private:
  struct Visit {
    std::size_t stage = 0;
    // Since when nothing of the game's own has been said near, or the Tarnished has been near; none from afar.
    std::optional<Mono> quiet_since;
    bool speaking = false;  // the game speaks for this one now
    bool spoken = false;    // and has, in this visit and at this stage
    int ring = 0;           // the Tarnished came within kGameWaitM (1) or kGameNearM (2), and hasn't gone since
  };
  struct Calls {
    int n = 0;              // lines or talks of the game's own for this one, each within kGameAgainMs of the last
    bool speaking = false;  // one goes on now
    Mono ended = 0;         // when the last was over
  };
  void hear(const BarkWorld& w);
  [[nodiscard]] bool calls_again(std::uint64_t who, Mono now) const;
  std::unordered_map<std::uint64_t, Visit> visits_;
  std::unordered_map<std::uint64_t, Calls> calls_;
};

}  // namespace en::core
