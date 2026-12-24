#include "en/core/scene.hpp"

#include <cmath>

namespace en::core {

namespace {

float apart(const std::array<float, 3>& a, const std::array<float, 3>& b) noexcept {
  return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

}  // namespace

bool FilmedScene::holds(const proto::WorldSnapshot& s) {
  const Mono now = s.mono_ms;
  const auto end = [&](bool held_after) {
    if (on_ && held_after) ended_ = now;
    on_ = false;
    far_since_.reset();
    far_at_.reset();
  };
  const auto held = [&] { return on_ || (ended_ && now - *ended_ <= kSceneAfterMs); };
  if (!s.camera) {
    if (on_ && now - *far_at_ > kSceneNearMs) end(true);  // nothing tells of it any more
    return held();
  }
  if (s.camera->fov_rad >= kSceneFov) {
    end(true);
    narrow_at_.reset();
    stood_.reset();
    walked_ = 0;
    return held();
  }

  bool far = false;
  if (s.player) {
    const std::array<float, 3>& at = s.player->pos;
    if (stood_ && narrow_at_) {
      const float step = apart(*stood_, at);
      if (step >= kSceneStepM && step <= kSceneLeapM) walked_ += now - *narrow_at_;
    }
    stood_ = at;
    const std::array<float, 16>& v = s.camera->view;
    far = apart({v[12], v[13], v[14]}, {at[0], at[1] + kSceneHeadM, at[2]}) > kSceneFarM;
  }
  narrow_at_ = now;
  if (walked_ >= kSceneWalkMs) {  // a player's own narrow view, until it widens
    end(false);
    ended_.reset();
    return false;
  }
  if (far) {
    if (!far_since_) far_since_ = now;
    far_at_ = now;
    if (now - *far_since_ >= kSceneBeginMs) on_ = true;
  } else if (!on_) {
    far_since_.reset();
  } else if (now - *far_at_ > kSceneNearMs) {
    end(true);
  }
  return held();
}

}  // namespace en::core
