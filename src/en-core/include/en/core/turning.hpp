#pragma once
// Whom the game's body is turned for (O261): the one who speaks to the Tarnished turns to them. This says who and until
// when; which way, how fast and by which place in the game is the shell's (its `facing`), and the writing is done by a
// file of its own. A person is turned only where nothing speaks against it:
//
// - **Only who is known to stand free** (`pose = "free"` of their body's row, identity/personas.toml). Who sits, leans
//   or lies is left alone (the owner, 2026-12-28), and so is everybody of whom it isn't known: no number of the game's
//   tells who leans.
// - **Only once they speak** (the owner, 2027-01-01: "NPCs should only turn when they speak to me, not when the player
//   uses chatbox"; "both by request or voluntarily. they should also turn back after 10 seconds they are finished
//   talking"): from the first page of theirs in a talk of ours, and for a line of their own accord, said to the
//   Tarnished or to nobody in particular; until ten seconds after their last word. A box that opens turns nobody, and
//   holds nobody.
// - **Only at peace**: the Tarnished is near, and there is no fight, no filmed scene and no talk of the game's own.
// - **One look without them ends nothing**: the list of who is near was missing somebody in 12 of 659 looks, while the
//   game filled it.
// - **The end of it is the turn's**: they are given back with it, by the slide of the feet that turned them. A fight or
//   a scene that begins while somebody is turned, or on their way back, gives them back at once: in one write, and then
//   nothing more is written.
//
// Pure.
#include <cstdint>
#include <optional>

#include "en/core/gate.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr float kTurnBeginM = 5.0f;     // the Tarnished stands so near when it begins
inline constexpr float kTurnLeaveM = 8.0f;     // and is let go of beyond this
inline constexpr Mono kTurnSaidMs = 10'000;    // after the last of their words is off and their voice still
inline constexpr std::uint32_t kTurnMisses = 2;  // snapshots without them, one after another, before they count as gone

// Why nobody is to be turned, for the log: the switch, the world or a talk of the game's own; a fight or a scene;
// nobody speaks to the Tarnished; another one's; not among who is near any more; no body to turn now; gone too far off;
// silent for a while, the talk still open.
enum class TurnNot : std::uint8_t { None, MayNot, Danger, NoTalk, Another, Missing, Unfit, Far, Silent };
inline constexpr const char* kTurnNot[] = {"none",    "may_not", "danger", "no_talk", "another",
                                           "missing", "unfit",   "far",    "silent"};

// What is told anew with every step.
struct TurnOrder {
  std::optional<proto::ChrHandle> body;  // turned to the Tarnished as they move; none: whoever was is given back
  bool at_once = false;                  // a fight or a scene: given back in one write, not by a slide
  TurnNot why = TurnNot::None;           // and why they are, in the step that ends it

  friend bool operator==(const TurnOrder& a, const TurnOrder& b) { return a.body == b.body && a.at_once == b.at_once; }
};

class Turning {
 public:
  struct In {
    const proto::WorldSnapshot* fresh = nullptr;  // a new one; else null
    std::optional<proto::ChrHandle> partner;      // whom a talk of ours is open with, or who spoke up just now
    bool spoke = false;                           // and has said something of ours to the Tarnished, not long ago
    bool free = false;                            // their body is known to stand free
    bool may = false;                             // switched on, in the world, and no talk of the game's own
    bool calm = false;                            // no fight and no filmed scene
  };
  TurnOrder step(const In& in);
  // Whoever is turned now.
  [[nodiscard]] const std::optional<proto::ChrHandle>& body() const noexcept { return body_; }

 private:
  std::optional<proto::ChrHandle> body_;
  std::uint32_t missed_ = 0;
};

}  // namespace en::core
