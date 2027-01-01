#include "en/core/turning.hpp"

#include <algorithm>

namespace en::core {

namespace {

const proto::Chr* find(const proto::WorldSnapshot& s, const proto::ChrHandle& body) {
  const auto c = std::find_if(s.chars.begin(), s.chars.end(), [&](const proto::Chr& x) { return x.handle == body; });
  return c == s.chars.end() ? nullptr : &*c;
}

// Whether this body may be turned at all, whoever it is: alive and there, not of a call, on its feet and awake.
bool fit(const proto::Chr& c) {
  return !c.dead && !proto::is_called(c) && !c.off.value_or(false) && !c.rests.value_or(false) &&
         !c.asleep.value_or(false) && !c.reels && c.throw_state == 0;
}

}  // namespace

TurnOrder Turning::step(const In& in) {
  const auto nobody = [&](TurnNot why) -> TurnOrder {
    *this = Turning{};
    return {std::nullopt, !in.calm, why};
  };
  if (!in.may || !in.calm || !in.partner) {
    return nobody(!in.calm ? TurnNot::Danger : !in.may ? TurnNot::MayNot : TurnNot::NoTalk);
  }
  if (body_ && *body_ != *in.partner) return nobody(TurnNot::Another);  // the first is given back before
  if (body_ && !in.spoke) return nobody(TurnNot::Silent);

  if (in.fresh == nullptr) return {body_, false};
  const proto::Chr* const c = find(*in.fresh, *in.partner);
  if (!body_) {
    if (in.spoke && in.free && c != nullptr && fit(*c) && c->dist_m <= kTurnBeginM) body_ = in.partner;
    return {body_, false};
  }
  if (c == nullptr) {
    if (++missed_ >= kTurnMisses) return nobody(TurnNot::Missing);
    return {body_, false};
  }
  missed_ = 0;
  if (!fit(*c) || c->dist_m > kTurnLeaveM) return nobody(fit(*c) ? TurnNot::Far : TurnNot::Unfit);
  return {body_, false};
}

}  // namespace en::core
