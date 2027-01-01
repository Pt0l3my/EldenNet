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
    const bool window = ui.talk_window == true || ui.hud == proto::HudState::PopupMenu || ui.talk_cam ||
                        ui.popup_talk_id.has_value();
    const bool again = !ui.talk_speaker && !window && ui.offer_kind && ui.offer_shown == true && ui.offer_at_hand;
    if (ui.talk_entry != entry_) {
      chosen_ = entry_ && ui.talk_entry.value_or(0) != 0 && ui.talk_entry != proto::Ui::kNoEntry;
      chosen_at_ = now;
      entry_ = ui.talk_entry;
    }
    if (ui.hud != proto::HudState::Default && ui.hud != proto::HudState::ShowAll) chosen_at_ = now;
    const bool answered = chosen_ && now - chosen_at_ < kChosenMs && here(kNearM);
    if (ui.talk_speaker || window || answered) told_at_ = now;
    if (!again && now - told_at_ < kRestMs && here(1e9f)) {
      const std::uint32_t line = ui.talk_speaker == now_.with ? ui.talk_line.value_or(0) : 0;
      if (line != 0) said_at_ = now;
      if (line != 0 || ui.talk_speaker || now - said_at_ >= kGapMs) now_.line = line;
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
  // With the offer still up, a line of theirs is one in passing. A list may come before any line.
  const bool says = ui.talk_speaker == offered_;
  if (!offer && now_.with.raw != 0 && now_.with == offered_ && now - offered_at_ < kOfferBeforeMs &&
      (says || (!ui.talk_speaker && ui.talk_window == true))) {
    now_.talking = true;
    now_.line = says ? ui.talk_line.value_or(0) : 0;
    told_at_ = said_at_ = now;
    chosen_ = false;
  } else {
    entry_ = ui.talk_entry;  // another talk's, for all that is known
  }
  return now_;
}

void TalkWatch::clear() {
  const std::uint32_t talks = now_.talks + 1;  // whatever was read for the talk before is not this one's
  *this = TalkWatch{};
  now_.talks = talks;
}

}  // namespace en::core
