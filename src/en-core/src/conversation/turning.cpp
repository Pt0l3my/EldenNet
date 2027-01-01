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

const std::optional<TurnOrder>& Turning::step(const In& in) {
  const auto gone = [&]() -> const std::optional<TurnOrder>& {
    clear();
    return order_;
  };
  if (!in.calm) return gone();

  const bool talks = in.partner.has_value();
  if (order_ && talks && *in.partner != order_->body) return gone();  // another one: the first is given back before
  if (order_) order_->face = talks;

  if (in.fresh == nullptr) return order_;
  if (!order_) {
    if (!talks || !in.free) return order_;
    const proto::Chr* const c = find(*in.fresh, *in.partner);
    if (c != nullptr && fit(*c) && c->dist_m <= kTurnBeginM) order_ = TurnOrder{*in.partner, true};
    return order_;
  }
  const proto::Chr* const c = find(*in.fresh, order_->body);
  if (c == nullptr) {
    if (++missed_ >= kTurnMisses) return gone();
    return order_;
  }
  missed_ = 0;
  if (!fit(*c) || c->dist_m > kTurnLeaveM) return gone();
  if (talks || c->on_screen) {
    unseen_since_.reset();
  } else if (!unseen_since_) {
    unseen_since_ = in.now;
  } else if (in.now >= *unseen_since_ + kTurnStayMs) {
    return gone();
  }
  return order_;
}

}  // namespace en::core
