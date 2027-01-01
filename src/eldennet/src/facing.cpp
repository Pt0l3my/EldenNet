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
    const bool now = how == What::BackNow;
    if (!in.open || (now ? at_once_ : leaving_)) return {};
    leaving_ = true;
    at_once_ = at_once_ || now;
    return {how, 0};
  };
  const bool same = in.order.body == body_;
  over_ = over_ || (body_ && !same);
  if (over_) {
    if (in.open) return back(in.order.at_once ? What::BackNow : What::Back);
    clear();  // it is over, and whatever is ordered now may begin
  }
  if (!in.order.body) return {};
  if (body_) {
    if (!in.open || leaving_ || !in.body) return {};
    if (!(over_ground(in.body->feet, stood_) <= kFaceMovedM)) return back(What::BackNow);
    if (in.body->head_m && *in.body->head_m < kFaceLowM) return back(What::Back);
  }
  if (in.open && !body_) return {};  // the writer is still on its way back from before
  if (in.body && in.body->head_m && *in.body->head_m < kFaceLowM) return {};
  if (!in.body || !in.self || !(over_ground(in.body->feet, *in.self) >= kFaceNearM)) return {};
  const float to = way_to(in.body->feet, *in.self);
  if (!(std::abs(aside(body_ ? aimed_ : way_of(in.body->turn), to)) > kFaceFrom)) return {};
  aimed_ = to;
  if (body_) return {What::Aim, to};
  body_ = in.order.body;
  stood_ = in.body->feet;
  return {What::Open, to};
}

}  // namespace en::shell
