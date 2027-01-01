#include "en/shell/goods_pick.hpp"

#include <algorithm>

namespace en::shell {

std::string_view to_string(GoodsEnd e) noexcept {
  switch (e) {
    case GoodsEnd::Bought: return "bought";
    case GoodsEnd::Shown: return "shown";
    case GoodsEnd::Gone: return "gone";
    case GoodsEnd::Changed: return "changed";
    case GoodsEnd::Lost: return "lost";
    case GoodsEnd::Unsure: return "unsure";
    case GoodsEnd::Differs: return "differs";
    case GoodsEnd::Player: return "player";
    case GoodsEnd::Refused: return "refused";
    case GoodsEnd::Late: return "late";
    case GoodsEnd::Asks: return "asks";
    case GoodsEnd::Nothing: return "nothing";
    case GoodsEnd::Wrong: return "wrong";
  }
  return "?";
}

PageStep page_step(std::uint32_t from, std::uint32_t to, std::uint32_t across) noexcept {
  if (across == 0 || from == to) return {PageTap::None, from};
  const std::uint32_t row = from / across, column = from % across;
  if (row > to / across) return {PageTap::Up, from - across};
  if (column < to % across) return {PageTap::Right, from + 1};
  if (column > to % across) return {PageTap::Left, from - 1};
  return {PageTap::Down, from + across};
}

bool GoodsPick::begin(const GoodWanted& wanted, std::uint32_t runes, std::uint64_t now) {
  if (want_ || spoiled_ || wanted.numbers.size() > kGoodsMost || wanted.place >= wanted.numbers.size() ||
      wanted.left_out > kGoodsMost) {
    return false;
  }
  if (!wanted.only_show && (!trusted_ || wanted.price == 0 || wanted.price > runes)) return false;
  want_ = wanted;
  stage_ = Stage::Go;
  runes_ = runes;
  since_ = over_at_ = now;
  page_.reset();
  count_.reset();
  asked_ = PageTap::None;
  place_ = wanted.place;
  from_ = past_ = to_ = taps_ = 0;
  counted_ = moved_ = went_ = hands_off_ = back_ = shown_ = false;
  return true;
}

GoodsPick::Out GoodsPick::ended(GoodsEnd e) {
  want_.reset();
  stage_ = Stage::Go;
  if (e == GoodsEnd::Wrong || e == GoodsEnd::Differs) spoiled_ = true;
  if (e == GoodsEnd::Shown && went_) trusted_ = true;
  return {PageTap::None, e};
}

GoodsPick::Out GoodsPick::step(const In& in) {
  if (!want_) return {};

  // What became of the tap that was asked for. From `Taken` on the game may have read it, whatever is said of its end.
  if (asked_ != PageTap::None) {
    switch (in.tapped) {
      case Tapped::Nothing: break;
      case Tapped::Taken: taken(in.now); break;
      case Tapped::Given:
      case Tapped::Unread:
        taken(in.now);
        moved_ = in.tapped == Tapped::Given && asked_ != PageTap::Choose && asked_ != PageTap::Back;
        asked_ = PageTap::None;
        // One that never arrived ends it on the way: after a press that went wrong there is no other.
        if (stage_ == Stage::Go && !moved_) return ended(GoodsEnd::Lost);
        break;
      case Tapped::Later: asked_ = PageTap::None; break;
      case Tapped::Player:
      case Tapped::Refused:
        if (stage_ == Stage::Go) return ended(in.tapped == Tapped::Player ? GoodsEnd::Player : GoodsEnd::Refused);
        asked_ = PageTap::None;
        hands_off_ = true;  // chosen already: only looked at from here on
        break;
    }
  } else if (in.tapped == Tapped::Player) {
    if (stage_ == Stage::Go) return ended(GoodsEnd::Player);
    hands_off_ = true;
  }

  switch (stage_) {
    case Stage::Go: return go(in);
    case Stage::Chose:
    case Stage::Count: return after(in);
    case Stage::Leave: return leave(in);
  }
  return {};
}

// The tap asked for is under way, counted once however often it is told.
void GoodsPick::taken(std::uint64_t now) {
  over_at_ = now;
  if (counted_) return;
  counted_ = true;
  if (asked_ == PageTap::Choose) stage_ = stage_ == Stage::Go ? Stage::Chose : Stage::Count;
  else if (asked_ == PageTap::Back) back_ = true;
  else ++taps_;
}

GoodsPick::Out GoodsPick::asked(PageTap tap) {
  asked_ = tap;
  counted_ = false;
  return {tap, std::nullopt};
}

// Whether that number may stand at that place of the game's page: as we have it, pushed on by those we left out, or one
// of these.
bool GoodsPick::ours(std::uint32_t place, std::uint32_t number) const {
  const auto at = std::ranges::find(want_->numbers, number);
  if (at == want_->numbers.end()) return want_->left_out != 0;
  const auto mine = static_cast<std::uint32_t>(at - want_->numbers.begin());
  return place >= mine && place - mine <= want_->left_out;
}

GoodsPick::Out GoodsPick::go(const In& in) {
  const PageSeen& s = in.seen;
  if (in.now >= since_ + kGoodsMs) return ended(GoodsEnd::Late);
  if (in.runes && *in.runes != runes_) return ended(GoodsEnd::Changed);
  if (s.kind != PageSeen::Kind::Goods) return page_ ? ended(GoodsEnd::Gone) : Out{};  // it may still be on its way
  if (!page_) {
    page_ = s.id;
    count_ = s.count;
    from_ = s.place.value_or(0);
  }
  if (s.id != *page_ || s.count != count_ || s.across == 0 || (s.count && s.place && *s.place >= *s.count)) {
    return ended(GoodsEnd::Changed);
  }
  if (!s.number) return ended(GoodsEnd::Unsure);
  if (asked_ != PageTap::None) return {};

  const bool looked = s.at > over_at_ && in.now <= s.at + kPickFreshMs;
  if (moved_) {
    if (!looked || s.place != to_) return in.now < over_at_ + kPickLookMs ? Out{} : ended(GoodsEnd::Lost);
    moved_ = false;
    went_ = true;
  }
  if (!looked || !in.ours || !in.runes) return {};
  if (!s.place) return ended(GoodsEnd::Unsure);
  if (!ours(*s.place, *s.number)) return ended(GoodsEnd::Differs);

  if (shown_ && *s.place == from_) return ended(GoodsEnd::Shown);
  const bool it = !shown_ && *s.number == want_->numbers[want_->place];
  if (it && !want_->only_show) return asked(PageTap::Choose);
  if (it && (went_ || s.count == 1u)) {
    shown_ = true;
    place_ = from_;
    if (*s.place == from_) return ended(GoodsEnd::Shown);
    const PageStep back = page_step(*s.place, from_, s.across);
    to_ = back.to;
    return asked(back.tap);
  }
  std::uint32_t where = place_;
  if (it) {
    // It is lit already: one place away and back, or nothing would have been shown.
    place_ = *s.place;
    const std::uint32_t column = place_ % s.across;
    if (column + 1 < s.across && (!s.count || place_ + 1 < *s.count)) where = place_ + 1;
    else if (column > 0) where = place_ - 1;
    else where = place_ >= s.across ? place_ - s.across : place_ + s.across;
  } else if (*s.place == place_) {
    // Ours isn't here. Each good that we left out may have pushed it one place on.
    if (past_ >= want_->left_out) return ended(GoodsEnd::Unsure);
    ++past_;
    where = ++place_;
    if (s.count && place_ >= *s.count) return ended(GoodsEnd::Unsure);
  }
  if (taps_ >= kGoodsTaps) return ended(GoodsEnd::Lost);
  const PageStep next = page_step(*s.place, where, s.across);
  to_ = next.to;
  return asked(next.tap);
}

GoodsPick::Out GoodsPick::after(const In& in) {
  const PageSeen& s = in.seen;
  const bool newer = s.at > over_at_;
  if (newer && in.runes && *in.runes < runes_) {
    if (runes_ - *in.runes != want_->price) return ended(GoodsEnd::Wrong);
    stage_ = Stage::Leave;
    over_at_ = in.now;
    return leave(in);
  }
  if (in.now >= over_at_ + kGoodsPaidMs) return ended(hands_off_ ? GoodsEnd::Player : GoodsEnd::Nothing);
  if (!newer || hands_off_ || asked_ != PageTap::None) return {};
  if (s.kind == PageSeen::Kind::Question) return ended(GoodsEnd::Asks);
  if (s.kind != PageSeen::Kind::Pieces || stage_ != Stage::Chose) return {};
  if (s.pieces != 1u) return ended(GoodsEnd::Asks);
  if (in.now > s.at + kPickFreshMs || !in.ours) return {};
  return asked(PageTap::Choose);
}

GoodsPick::Out GoodsPick::leave(const In& in) {
  const bool there = in.seen.kind == PageSeen::Kind::Goods && in.seen.id == page_;
  if (in.now >= over_at_ + kGoodsLeaveMs || hands_off_) return ended(GoodsEnd::Bought);
  if (in.seen.at <= over_at_) return {};
  if (back_) return there ? Out{} : ended(GoodsEnd::Bought);
  if (!there || !in.ours || asked_ != PageTap::None || in.now > in.seen.at + kPickFreshMs) return {};
  return asked(PageTap::Back);
}

}  // namespace en::shell
