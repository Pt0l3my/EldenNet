#pragma once
// The way somebody is turned to the Tarnished (O261): the core says who and until when (Outputs::turn), the reader where
// they stand and which way they face (en-gal's body_facing), and a file of its own writes, in small steps and with checks
// of its own before each (en-ledger's Turner). This decides what that file is asked for. Pure.
//
// - **Not for a little.** Whoever has the Tarnished before them, within kFaceFrom, isn't turned at all, and one who was
//   turned is only aimed anew once the Tarnished is as far aside again: their feet slide, for the game has no step for it.
// - **Given back with the order**: by a slide, or in one write where a fight or a scene has begun (TurnOrder::at_once),
//   on the way back too. The next order, for the same one as well, begins once the writer holds nobody any more.
// - **Not one who is low.** Whoever's head is lower than anybody's on their feet sits, kneels or crouches, whatever the
//   core knows of them: not begun, and given back if it comes to that.
// - **Moved by the game**, or let go by the writer for a reason of its own: not begun again for this order.
#include <array>
#include <cstdint>
#include <optional>

#include "en/core/turning.hpp"

namespace en::shell {

inline constexpr float kDegree = 3.14159265f / 180.0f;
inline constexpr float kFaceFrom = 30.0f * kDegree;  // the Tarnished this far aside, or farther, for a turn
inline constexpr float kFaceNearM = 0.4f;            // nearer than this no way can be told
inline constexpr float kFaceLowM = 1.3f;             // a head this low; standing 1.43 to 1.54, crouched 0.82 (O261)
inline constexpr float kFaceMovedM = 0.3f;           // the body went elsewhere: the game moves it

// The way from one place to another over the ground, as a heading: turned by it, a body looks there.
[[nodiscard]] float way_to(const std::array<float, 3>& from, const std::array<float, 3>& to) noexcept;
// The way that a turn about the upright axis looks: x, y, z and w.
[[nodiscard]] float way_of(const std::array<float, 4>& turn) noexcept;
// The shorter way round from one to the other, at most half a round either side.
[[nodiscard]] float aside(float from, float to) noexcept;

struct FacingAsk {
  enum class What : std::uint8_t { Nothing, Open, Aim, Back, BackNow };  // BackNow: in one write, not by a slide
  What what = What::Nothing;
  float to = 0;  // Open and Aim: the way wanted

  friend bool operator==(const FacingAsk&, const FacingAsk&) = default;
};

class Facing {
 public:
  struct In {
    core::TurnOrder order;
    // The body the order names, as it was just looked at; empty where that look found none.
    struct Body {
      std::array<float, 3> feet{};
      std::array<float, 4> turn{};
      std::optional<float> head_m = {};  // over their feet, where that can be told
    };
    std::optional<Body> body;
    std::optional<std::array<float, 3>> self;  // the Tarnished's feet
    bool open = false;                         // the writer holds one, on its way back too
  };
  // What to ask the writer for now. An Open that it refuses is told by `open` staying false: not asked for again.
  FacingAsk step(const In& in) noexcept;
  void clear() noexcept { *this = Facing{}; }

 private:
  std::optional<proto::ChrHandle> body_;  // whom Open was asked for: not again for this order
  bool over_ = false;                     // that order is gone, whatever came after it
  bool leaving_ = false;                  // Back was asked for
  bool at_once_ = false;                  // and BackNow
  std::array<float, 3> stood_{};
  float aimed_ = 0;
};

}  // namespace en::shell
