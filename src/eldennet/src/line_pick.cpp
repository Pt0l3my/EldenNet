#include "en/shell/line_pick.hpp"

namespace en::shell {

std::string_view to_string(PickEnd e) noexcept {
  switch (e) {
    case PickEnd::Done: return "done";
    case PickEnd::Gone: return "gone";
    case PickEnd::Changed: return "changed";
    case PickEnd::Lost: return "lost";
    case PickEnd::Player: return "player";
    case PickEnd::Refused: return "refused";
    case PickEnd::Late: return "late";
    case PickEnd::Wrong: return "wrong";
  }
  return "?";
}

std::string_view to_string(PickSaid s) noexcept {
  switch (s) {
    case PickSaid::None: return "none";
    case PickSaid::Wanted: return "wanted";
    case PickSaid::Other: return "other";
  }
  return "none";
}

std::optional<core::ChoiceEnd> told(PickEnd e) noexcept {
  switch (e) {
    case PickEnd::Done: return core::ChoiceEnd::Done;
    case PickEnd::Gone:
    case PickEnd::Wrong: return std::nullopt;  // something was chosen: there is nothing left to choose by hand
    case PickEnd::Changed:
    case PickEnd::Lost:
    case PickEnd::Player:
    case PickEnd::Refused:
    case PickEnd::Late: break;
  }
  return core::ChoiceEnd::ByHand;
}

bool LinePick::begin(const core::ChosenAnswer& wanted, std::uint32_t lines, std::uint64_t now, bool moving) {
  if (want_ || spoiled_ || lines == 0 || lines > kPickLines || wanted.index >= lines) return false;
  if (wanted.lines != 0 && wanted.lines != lines) return false;
  want_ = wanted;
  lines_ = lines;
  since_ = now;
  over_at_ = now + (moving ? kPickSettleMs : 0);
  asked_ = Tap::None;
  chose_ = moved_ = false;
  said_ = PickSaid::None;
  to_ = taps_ = 0;
  most_ = lines - 1 + kPickSpareTaps + (proven_ ? 0 : 2);
  return true;
}

LinePick::Out LinePick::ended(PickEnd e) {
  want_.reset();
  if (e == PickEnd::Wrong) spoiled_ = true;
  return {Tap::None, e};
}

LinePick::Out LinePick::step(const In& in) {
  if (!want_) return {};

  // What became of the tap that was asked for.
  if (asked_ != Tap::None) {
    switch (in.tapped) {
      case Tapped::Nothing: break;
      case Tapped::Taken:
        // From here on the game may have read it, whatever is said of its end.
        if (asked_ == Tap::Choose) chose_ = true, over_at_ = in.now;
        else ++taps_;
        break;
      case Tapped::Given:
      case Tapped::Unread:
        moved_ = in.tapped == Tapped::Given && asked_ != Tap::Choose;
        if (asked_ == Tap::Choose) chose_ = true;  // an unread one too: it isn't pressed twice
        asked_ = Tap::None;
        // One that is said never to have arrived: should it have, the light is given the time to show it.
        over_at_ = in.now + (in.tapped == Tapped::Unread && !chose_ ? kPickSettleMs : 0);
        break;
      case Tapped::Later: asked_ = Tap::None; break;
      case Tapped::Player:
        if (!chose_) return ended(PickEnd::Player);
        asked_ = Tap::None;
        break;
      case Tapped::Refused: return ended(PickEnd::Refused);
    }
  }

  const bool same = in.seen && in.seen->id == want_->id;
  if (chose_) {
    const auto said = !same ? std::nullopt : in.seen->chosen ? in.seen->chosen : in.seen->after;
    if (said) said_ = *said == want_->number ? PickSaid::Wanted : PickSaid::Other;
    if (said_ == PickSaid::Wanted) return ended(PickEnd::Done);
    if (said && in.seen->chosen) return ended(PickEnd::Wrong);
    if (in.now < over_at_ + kPickChosenMs) return {};
    return ended(same ? PickEnd::Lost : PickEnd::Gone);  // the window still waits, or went without a word
  }

  if (!in.seen) return ended(PickEnd::Gone);
  if (!same || in.seen->lines != lines_ || in.seen->lit >= lines_) return ended(PickEnd::Changed);
  if (in.seen->chosen || in.seen->after) return ended(PickEnd::Gone);  // by hand
  if (in.now >= since_ + kPickMs) return ended(PickEnd::Late);
  if (asked_ != Tap::None) return {};

  const bool looked = in.seen->at > over_at_ && in.now <= in.seen->at + kPickFreshMs;
  if (moved_) {
    if (!looked || in.seen->lit != to_) {
      return in.now < over_at_ + kPickLookMs ? Out{} : ended(PickEnd::Lost);
    }
    moved_ = false;
    proven_ = true;
  }
  if (!looked || !in.ours) return {};
  const bool there = in.seen->lit == want_->index;
  if (there && (proven_ || lines_ == 1)) {
    asked_ = Tap::Choose;
    return {asked_, std::nullopt};
  }
  if (taps_ >= most_) return ended(PickEnd::Lost);
  const bool down = there ? in.seen->lit + 1 < lines_ : want_->index > in.seen->lit;
  asked_ = down ? Tap::Down : Tap::Up;
  to_ = down ? in.seen->lit + 1 : in.seen->lit - 1;
  return {asked_, std::nullopt};
}

}  // namespace en::shell
