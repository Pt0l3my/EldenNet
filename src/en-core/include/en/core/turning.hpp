#pragma once
// Whom the game's body is turned for (O261): the one the Tarnished talks with turns to them, as long as the talk lasts.
// This says who and until when; which way, how fast and by which place in the game is the shell's (its `facing`), and
// the writing is done by a file of its own. A person is turned only where nothing speaks against it:
//
// - **Only who is known to stand free** (`pose = "free"` of their body's row, identity/personas.toml). Who sits, leans or
//   lies is left alone (the owner, 2026-12-28), and so is everybody of whom it isn't known: no number of the game's tells
//   who leans.
// - **Only at peace**: a talk of ours with them is open, the Tarnished is near, and there is no fight, no filmed scene
//   and no talk of the game's own.
// - **One look without them ends nothing**: the list of who is near was missing somebody in 12 of 659 looks, while the
//   game filled it.
// - **At the talk's end they stay as they stand** while the Tarnished is near and has them in view, for the way back is a
//   slide of the feet too; then they are given back.
//
// Pure.
#include <cstdint>
#include <optional>

#include "en/core/gate.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr float kTurnBeginM = 5.0f;     // the Tarnished stands so near when it begins
inline constexpr float kTurnLeaveM = 8.0f;     // and is let go of beyond this
inline constexpr std::uint32_t kTurnMisses = 2;  // snapshots without them, one after another, before they count as gone
inline constexpr Mono kTurnStayMs = 1'500;  // out of view for so long, once the talk is over: given back

struct TurnOrder {
  proto::ChrHandle body;
  bool face = false;  // turned to the Tarnished as they move; else as they stand now, until the order goes

  friend bool operator==(const TurnOrder&, const TurnOrder&) = default;
};

class Turning {
 public:
  struct In {
    Mono now = 0;
    const proto::WorldSnapshot* fresh = nullptr;  // a new one; else null
    std::optional<proto::ChrHandle> partner;      // whom a talk of ours is open with
    bool free = false;                            // their body is known to stand free
    bool calm = false;                            // no fight, no filmed scene, no talk of the game's, in the world
  };
  // What stands from now on; empty: nobody is turned, and whoever was is given back.
  const std::optional<TurnOrder>& step(const In& in);
  void clear() noexcept { *this = Turning{}; }
  [[nodiscard]] const std::optional<TurnOrder>& order() const noexcept { return order_; }

 private:
  std::optional<TurnOrder> order_;
  std::uint32_t missed_ = 0;
  std::optional<Mono> unseen_since_;
};

}  // namespace en::core
