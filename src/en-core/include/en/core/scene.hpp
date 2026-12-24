#pragma once
// A filmed scene of the game's (DESIGN §8.7; NPC §5.8). A great foe's entrance is one: the game films it with a camera
// of its own, the Tarnished stands still, and lines are spoken that neither the talk record nor the subtitles' places
// tell of. The HUD keeps its everyday value all the while, so nothing else that EldenNet reads tells it from play. The
// picture's angle does: a scene is filmed narrower than the game is ever played, and from far off the Tarnished.
//
// Two things in play are narrow as well. With a bow drawn or through a spyglass the camera stays by the Tarnished, so
// it counts only from beyond kSceneFarM. And a player may play with a narrow view: whoever walks about is playing, so a
// narrow stretch in which the Tarnished has walked for kSceneWalkMs is play until it ends. No scene is taken for one
// before both have held for kSceneBeginMs, and kSceneAfterMs more is held after its end.
//
// Core hides the HUD of a snapshot this finds in a scene (HideAll): every gate that asks for the HUD holds, and an own
// line that is up goes, as at any HUD the game hides. A scene filmed at the everyday angle isn't found. Pure.
#include <array>
#include <optional>

#include "en/core/gate.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr float kSceneFov = 0.8f;         // radians; in play it was never under 0.838
inline constexpr float kSceneFarM = 2.5f;        // the camera's place from the Tarnished's head
inline constexpr float kSceneHeadM = 1.4f;       // which is this far above the feet
inline constexpr Mono kSceneBeginMs = 300;
inline constexpr Mono kSceneNearMs = 1000;       // a scene goes on while the camera comes this shortly near
inline constexpr Mono kSceneAfterMs = 1000;
inline constexpr Mono kSceneWalkMs = 2000;
inline constexpr float kSceneStepM = 0.02f;      // a look's step of the Tarnished's, no less: standing
inline constexpr float kSceneLeapM = 2.0f;       // and no more: placed there by the game

class FilmedScene {
 public:
  // The next snapshot, by its own time: whether the game's own camera films, or did a moment ago. A snapshot without a
  // camera changes nothing but the time.
  bool look(const proto::WorldSnapshot& s) { return held_ = holds(s); }
  // As the last look left it.
  [[nodiscard]] bool on() const noexcept { return held_; }
  void clear() noexcept { *this = FilmedScene{}; }

 private:
  bool holds(const proto::WorldSnapshot& s);

  bool held_ = false;
  std::optional<Mono> narrow_at_;  // the last narrow look, while the stretch goes on
  std::optional<Mono> far_since_;  // narrow and far since then, before a scene is taken for one
  std::optional<Mono> far_at_;     // the last look that was both
  std::optional<Mono> ended_;
  std::optional<std::array<float, 3>> stood_;  // the Tarnished's place at the last narrow look
  Mono walked_ = 0;                            // in this narrow stretch
  bool on_ = false;
};

}  // namespace en::core
