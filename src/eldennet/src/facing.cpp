#include "en/shell/facing.hpp"

#include <cmath>

namespace en::shell {

namespace {

constexpr float kRound = 360.0f * kDegree;

float over_ground(const std::array<float, 3>& a, const std::array<float, 3>& b) noexcept {
  return std::hypot(a[0] - b[0], a[2] - b[2]);
}

}  // namespace

float way_to(const std::array<float, 3>& from, const std::array<float, 3>& to) noexcept {
  return std::atan2(from[0] - to[0], from[2] - to[2]);
}

float way_of(const std::array<float, 4>& turn) noexcept { return 2.0f * std::atan2(turn[1], turn[3]); }

float aside(float from, float to) noexcept { return std::remainder(to - from, kRound); }

FacingAsk Facing::step(const In& in) noexcept {
  using What = FacingAsk::What;
  const auto back = [&](What how) -> FacingAsk {
    if (!in.open || leaving_) return {};
    leaving_ = true;
    return {how, 0};
  };
  if (body_ && (gone_ || !in.order || in.order->body != *body_)) {
    gone_ = true;  // for good: an order for them again is a new one, once they are back
    const FacingAsk ask = back(What::Back);
    if (!in.open) clear();  // it is over: the next order may begin
    return ask;
  }
  if (!in.order) return {};
  if (asked_) {
    if (!in.open || leaving_ || !in.body) return {};
    if (!(over_ground(in.body->feet, stood_) <= kFaceMovedM)) return back(What::BackNow);
    if (in.body->head_m && *in.body->head_m < kFaceLowM) return back(What::Back);
  }
  if (in.open && !asked_) return {};  // still on its way back from another's
  if (in.body && in.body->head_m && *in.body->head_m < kFaceLowM) return {};
  if (!in.order->face || !in.body || !in.self || !(over_ground(in.body->feet, *in.self) >= kFaceNearM)) return {};
  const float to = way_to(in.body->feet, *in.self);
  if (!(std::abs(aside(asked_ ? aimed_ : way_of(in.body->turn), to)) > kFaceFrom)) return {};
  aimed_ = to;
  if (asked_) return {What::Aim, to};
  body_ = in.order->body;
  asked_ = true;
  stood_ = in.body->feet;
  return {What::Open, to};
}

}  // namespace en::shell
