#include "en/shell/talk_open.hpp"

#include <algorithm>

namespace en::shell {

using proto::Ui;

std::string_view to_string(OpenEnd e) noexcept {
  switch (e) {
    case OpenEnd::Opened: return "opened";
    case OpenEnd::NotOffered: return "not_offered";
    case OpenEnd::OtherAct: return "other_act";
    case OpenEnd::Refused: return "refused";
    case OpenEnd::Player: return "player";
    case OpenEnd::Unheard: return "unheard";
  }
  return "?";
}

core::TalkEnd told(OpenEnd e) noexcept {
  switch (e) {
    case OpenEnd::Opened: return core::TalkEnd::Opened;
    case OpenEnd::NotOffered: return core::TalkEnd::NotOffered;
    case OpenEnd::OtherAct: return core::TalkEnd::OtherAct;
    case OpenEnd::Refused:
    case OpenEnd::Player:
    case OpenEnd::Unheard: break;
  }
  return core::TalkEnd::ByHand;
}

void TalkOpen::want(proto::ChrHandle who, std::uint64_t now) noexcept {
  who_ = who;
  at_ = At::Waiting;
  since_ = now;
  first_ = true;
  looked_ = offered_ = spoken_ = 0;
}

TalkOpen::Out TalkOpen::ended(OpenEnd e) noexcept {
  who_.reset();
  return {false, e};
}

// A talk with them, and nothing else that the same key would do.
bool TalkOpen::offered(const Ui& ui) const noexcept {
  return ui.offer_talk == true && ui.offer_shown == true && ui.offer_at_hand == who_ && !ui.talk_list &&
         !ui.talk_question && !ui.talk_window.value_or(false);
}

TalkOpen::Out TalkOpen::step(const In& in) noexcept {
  if (!who_) return {};
  const Ui* const ui = in.ui;
  if (ui != nullptr && first_) {
    window_ = ui->talk_window_number;
    first_ = false;
  }
  const bool offers = ui != nullptr && offered(*ui);
  if (!offers) {
    offered_ = 0;
  } else if (in.at > looked_ && offered_ == 0) {
    offered_ = in.at;
  }
  looked_ = std::max(looked_, in.at);
  // Under way: the offer has gone and they speak, or a window of a talk has come up since. The player's own key may have
  // done it, or the game; one look alone doesn't tell that.
  const bool speak = ui != nullptr && ui->talk_speaker == who_ && !ui->offer_kind && !ui->offer_shown.value_or(false);
  if (!speak) {
    spoken_ = 0;
  } else if (spoken_ == 0) {
    spoken_ = in.at;
  }
  const bool begun = speak && (at_ != At::Waiting || in.at >= spoken_ + kOpenGoneMs);
  const bool up = ui != nullptr && (ui->talk_list || ui->talk_question) && ui->talk_window_number != window_;
  if (begun || up) return ended(OpenEnd::Opened);

  switch (in.tapped) {
    case Tapped::Nothing: break;
    case Tapped::Later: at_ = At::Waiting; break;
    case Tapped::Taken:
      at_ = At::Asked;
      since_ = in.now;
      break;
    case Tapped::Given:
      at_ = At::Pressed;
      since_ = in.now;
      break;
    case Tapped::Unread: return ended(OpenEnd::Unheard);
    case Tapped::Player: return ended(OpenEnd::Player);
    case Tapped::Refused: return ended(OpenEnd::Refused);
  }
  if (at_ != At::Waiting) {
    const bool late = in.now > since_ + (at_ == At::Pressed ? kOpenHeardMs : kOpenEndMs);
    return late ? ended(OpenEnd::Unheard) : Out{};
  }
  if (!in.stands) return ended(OpenEnd::Player);
  if (in.now > since_ + kOpenAskMs) {
    if (offers) return ended(OpenEnd::Refused);
    const bool other = ui != nullptr && ui->offer_shown == true && ui->offer_at_hand == who_ && ui->offer_talk == false;
    return ended(other ? OpenEnd::OtherAct : OpenEnd::NotOffered);
  }
  const bool twice = offered_ != 0 && in.at > offered_;
  return {twice && in.ours && in.now <= in.at + kOpenFreshMs && in.tapped != Tapped::Later, std::nullopt};
}

}  // namespace en::shell
