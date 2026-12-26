#include "en/core/talk_watch.hpp"

#include <algorithm>

namespace en::core {

TalkWatch::Now TalkWatch::look(const proto::WorldSnapshot& s, Mono now,
                               const std::function<bool(proto::ChrHandle)>& ours) {
  const proto::Ui& ui = s.ui;
  const auto here = [&](float within) {
    return std::any_of(s.chars.begin(), s.chars.end(), [&](const proto::Chr& c) {
      return c.handle == now_.with && !c.dead && c.dist_m <= within;
    });
  };
  if (now_.talking) {
    const bool menu = ui.hud == proto::HudState::PopupMenu || ui.talk_cam || ui.popup_talk_id.has_value();
    if (ui.talk_speaker || menu) told_at_ = now;
    if (now - told_at_ < kRestMs && here(1e9f)) {
      now_.line = ui.talk_speaker == now_.with ? ui.talk_line.value_or(0) : 0;
      return now_;
    }
    now_.talking = false;
    ++now_.talks;
    offered_ = {};
  }
  now_.line = 0;
  const bool offer = ui.offer_kind && ui.offer_shown.value_or(true) && ui.offer_at_hand;
  if (offer) {
    offered_ = *ui.offer_at_hand;
    offered_at_ = now;
    now_.with = ours(offered_) ? offered_ : proto::ChrHandle{};
  } else if (now_.with.raw != 0 && !here(kNearM)) {
    now_.with = {};
  }
  // With the offer still up, a line of theirs is one in passing.
  if (!offer && now_.with.raw != 0 && now_.with == offered_ && ui.talk_speaker == offered_ &&
      now - offered_at_ < kOfferBeforeMs) {
    now_.talking = true;
    now_.line = ui.talk_line.value_or(0);
    told_at_ = now;
  }
  return now_;
}

void TalkWatch::clear() {
  const std::uint32_t talks = now_.talks + 1;  // whatever was read for the talk before is not this one's
  *this = TalkWatch{};
  now_.talks = talks;
}

}  // namespace en::core
