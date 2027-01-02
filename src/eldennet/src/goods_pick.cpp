#include "en/shell/goods_pick.hpp"

#include <algorithm>

namespace en::shell {

std::string_view to_string(GoodsEnd e) noexcept {
  switch (e) {
    case GoodsEnd::Bought: return "bought";
    case GoodsEnd::Sold: return "sold";
    case GoodsEnd::Shown: return "shown";
    case GoodsEnd::Gone: return "gone";
    case GoodsEnd::Changed: return "changed";
    case GoodsEnd::Lost: return "lost";
    case GoodsEnd::Far: return "far";
    case GoodsEnd::Unsure: return "unsure";
    case GoodsEnd::Differs: return "differs";
    case GoodsEnd::Player: return "player";
    case GoodsEnd::Refused: return "refused";
    case GoodsEnd::Late: return "late";
    case GoodsEnd::Asks: return "asks";
    case GoodsEnd::Nothing: return "nothing";
    case GoodsEnd::Untold: return "untold";
    case GoodsEnd::Wrong: return "wrong";
    case GoodsEnd::Short: return "short";
  }
  return "?";
}

namespace {

std::uint32_t apart(std::uint32_t a, std::uint32_t b) noexcept { return a < b ? b - a : a - b; }
std::uint32_t steps(std::uint32_t from, std::uint32_t to, std::uint32_t across, bool along) noexcept {
  return along ? apart(from, to) : apart(from / across, to / across) + apart(from % across, to % across);
}

}  // namespace

PageStep page_step(std::uint32_t from, std::uint32_t to, std::uint32_t across, bool along) noexcept {
  if (across == 0 || from == to) return {PageTap::None, from};
  if (along) return from < to ? PageStep{PageTap::Right, from + 1} : PageStep{PageTap::Left, from - 1};
  const std::uint32_t row = from / across, column = from % across;
  if (row > to / across) return {PageTap::Up, from - across};
  if (column < to % across) return {PageTap::Right, from + 1};
  if (column > to % across) return {PageTap::Left, from - 1};
  return {PageTap::Down, from + across};
}

bool GoodsPick::begin(const GoodWanted& wanted, std::uint32_t runes, std::uint64_t now) {
  const bool sells = wanted.sells.has_value();
  if (want_ || spoiled(sells) || wanted.numbers.size() + wanted.left_out.size() > kGoodsMost ||
      wanted.place >= wanted.numbers.size()) {
    return false;
  }
  const std::uint32_t it = wanted.numbers[wanted.place];
  if (std::ranges::count(wanted.numbers, it) + std::ranges::count(wanted.left_out, it) != 1) return false;
  // One thing that we don't show can push all behind it on by a row, or have a row that we don't know of.
  if (sells && (it == 0 || !wanted.left_out.empty())) return false;
  if (!wanted.only_show && (!trusted(sells) || wanted.price == 0 || (!sells && wanted.price > runes))) return false;
  want_ = wanted;
  along_ = sells || std::ranges::find(wanted.numbers, 0u) != wanted.numbers.end();
  stage_ = Stage::Go;
  runes_ = runes;
  since_ = over_at_ = now;
  page_.reset();
  count_.reset();
  last_.reset();
  asked_ = PageTap::None;
  place_ = wanted.place;
  from_.reset();
  left_.reset();
  past_ = to_ = taps_ = 0;
  counted_ = moved_ = went_ = hands_off_ = back_ = shown_ = false;
  return true;
}

GoodsPick::Out GoodsPick::ended(GoodsEnd e) {
  const std::size_t which = want_->sells ? 1 : 0;
  want_.reset();
  stage_ = Stage::Go;
  if (e == GoodsEnd::Differs) spoiled_[which] = true;
  if (e == GoodsEnd::Wrong || e == GoodsEnd::Short) spoiled_ = {true, true};
  if (e == GoodsEnd::Shown && went_) trusted_[which] = true;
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
  last_.reset();  // what was seen before a tap that is only put off still counts
  if (asked_ == PageTap::Choose) stage_ = stage_ == Stage::Go ? Stage::Chose : Stage::Count;
  else if (asked_ == PageTap::Back) back_ = true;
  else ++taps_;
}

GoodsPick::Out GoodsPick::asked(PageTap tap) {
  asked_ = tap;
  counted_ = false;
  return {tap, std::nullopt};
}

// The page that it goes on; and how many places there are for the light.
PageSeen::Kind GoodsPick::page() const noexcept {
  return want_->sells ? PageSeen::Kind::Own : PageSeen::Kind::Goods;
}
std::uint32_t GoodsPick::places() const {
  return want_->sells ? static_cast<std::uint32_t>(want_->numbers.size()) : count_.value_or(0);
}

// Whether that number may stand at that place of the game's page: as we have it, pushed on by those we left out, or one
// of these.
bool GoodsPick::ours(std::uint32_t place, std::uint32_t number) const {
  if (std::ranges::find(want_->left_out, number) != want_->left_out.end()) return true;
  const std::size_t first = place - std::min<std::size_t>(place, want_->left_out.size());
  for (std::size_t i = first; i <= place && i < want_->numbers.size(); ++i) {
    if (want_->numbers[i] == number) return true;
  }
  return false;
}

bool GoodsPick::stands_once(std::uint32_t number) const {
  return std::ranges::count(want_->numbers, number) + std::ranges::count(want_->left_out, number) == 1;
}

// Whether a look before this one, and not just before it, said the very same. To sell, the runes are no part of it: they
// rise for other reasons too, and the list has the word.
bool GoodsPick::twice(const In& in) {
  if (last_) {
    PageSeen then = last_->seen;
    then.at = in.seen.at;
    if (then == in.seen && (want_->sells || last_->runes == in.runes)) return in.seen.at >= last_->seen.at + kGoodsTwiceMs;
  }
  last_ = in;
  return false;
}

GoodsPick::Out GoodsPick::go(const In& in) {
  const PageSeen& s = in.seen;
  if (in.now >= since_ + kGoodsMs) return ended(GoodsEnd::Late);
  if (!want_->sells && in.runes && *in.runes != runes_) return ended(GoodsEnd::Changed);
  if (s.kind != page()) {
    // The other of the two pages: one press there would sell what was to be bought, or buy what was to be sold.
    if (s.kind == PageSeen::Kind::Goods || s.kind == PageSeen::Kind::Own) return ended(GoodsEnd::Unsure);
    return page_ ? ended(GoodsEnd::Gone) : Out{};  // it may still be on its way
  }
  if (!page_) {
    page_ = s.id;
    count_ = s.count;
    const std::size_t ours = want_->numbers.size();
    bool fits = s.count && *s.count >= ours && *s.count <= ours + want_->left_out.size();
    if (want_->sells && s.count) {  // whether the game counts the empty places nobody has seen
      fits = *s.count == ours || *s.count == ours - static_cast<std::size_t>(std::ranges::count(want_->numbers, 0u));
    }
    if (!fits) return ended(GoodsEnd::Unsure);
  }
  if (s.id != *page_ || s.count != count_ || s.across == 0 || (s.place && *s.place >= places())) {
    return ended(GoodsEnd::Changed);
  }
  if (asked_ != PageTap::None) return {};

  const bool looked = s.at > over_at_ && in.now <= s.at + kPickFreshMs;
  if (moved_) {
    // The number has to come along: with a new place alone it may still be the one before it.
    // To sell, each place's own is known, so the old one is told from it, an empty place's 0 as well.
    const bool same = s.number == left_;
    const bool behind = !s.number || (same && (want_->sells ? want_->numbers[to_] != *left_ : stands_once(*s.number)));
    if (!looked || s.place != to_ || behind) return in.now < over_at_ + kPickLookMs ? Out{} : ended(GoodsEnd::Lost);
    moved_ = false;
    went_ = true;
  }
  if (!looked || !in.ours || !in.runes) return {};
  const bool told = s.place && s.number, again = twice(in);
  if (!told || !ours(*s.place, *s.number)) {
    return again ? ended(told ? GoodsEnd::Differs : GoodsEnd::Unsure) : Out{};
  }
  if (!from_) {
    from_ = *s.place;
    if (steps(*from_, place_, s.across, along_) > kGoodsTaps) return ended(GoodsEnd::Far);
  }

  if (shown_ && *s.place == from_) return ended(GoodsEnd::Shown);
  const bool it = !shown_ && *s.number == want_->numbers[want_->place];
  if ((it || *s.place == place_) && !again) return {};
  if (it && !want_->only_show) {
    place_ = *s.place;
    return asked(PageTap::Choose);
  }
  if (it && (went_ || places() == 1)) {
    // Back over a row's end to the left nobody has seen it go, and only the way there is gone again.
    if (*s.place == from_ || (along_ && *s.place / s.across != *from_ / s.across)) return ended(GoodsEnd::Shown);
    shown_ = true;
    place_ = *from_;
    const PageStep back = page_step(*s.place, *from_, s.across, along_);
    to_ = back.to;
    left_ = s.number;
    return asked(back.tap);
  }
  std::uint32_t where = place_;
  if (it) {
    // It is lit already: one place away and back, or nothing would have been shown.
    place_ = *s.place;
    const std::uint32_t column = place_ % s.across;
    if (column + 1 < s.across && place_ + 1 < places()) where = place_ + 1;
    else if (column > 0) where = place_ - 1;
    else where = place_ >= s.across ? place_ - s.across : place_ + s.across;
  } else if (*s.place == place_) {
    // Ours isn't here. Each good that we left out may have pushed it one place on.
    if (past_ >= want_->left_out.size()) return ended(GoodsEnd::Unsure);
    ++past_;
    where = ++place_;
    if (place_ >= places()) return ended(GoodsEnd::Unsure);
  }
  if (taps_ >= kGoodsTaps) return ended(GoodsEnd::Lost);
  const PageStep next = page_step(*s.place, where, s.across, along_);
  to_ = next.to;
  left_ = s.number;
  return asked(next.tap);
}

GoodsPick::Out GoodsPick::after(const In& in) {
  if (want_->sells) return sold(in);
  const PageSeen& s = in.seen;
  const bool newer = s.at > over_at_;
  const bool fallen = newer && in.runes && *in.runes < runes_;
  if (fallen && runes_ - *in.runes == want_->price) {
    stage_ = Stage::Leave;
    over_at_ = in.now;
    return leave(in);
  }
  if (fallen && twice(in)) return ended(hands_off_ ? GoodsEnd::Player : GoodsEnd::Wrong);
  const bool box = s.kind == PageSeen::Kind::Pieces && stage_ == Stage::Chose;
  if (in.now >= over_at_ + kGoodsPaidMs) {
    if (hands_off_) return ended(GoodsEnd::Player);
    if (!newer || in.runes != runes_) return ended(GoodsEnd::Untold);
    return ended(box ? GoodsEnd::Asks : GoodsEnd::Nothing);
  }
  return fallen ? Out{} : accept(in);
}

// The same after a sale, where the list of the player's things has the word.
GoodsPick::Out GoodsPick::sold(const In& in) {
  if (in.sale == SaleEnd::Sold) {
    stage_ = Stage::Leave;
    over_at_ = in.now;
    return leave(in);
  }
  if (in.sale || in.now >= over_at_ + kGoodsProofMs) {
    // What went wrong shuts it, whoever's hand came after the choice: nobody can say that it wasn't ours.
    if (in.sale == SaleEnd::Short) return ended(GoodsEnd::Short);
    if (in.sale == SaleEnd::Wrong) return ended(GoodsEnd::Wrong);
    if (hands_off_) return ended(GoodsEnd::Player);
    const bool box = in.seen.kind == PageSeen::Kind::Pieces && stage_ == Stage::Chose;
    if (in.sale == SaleEnd::Nothing) return ended(box ? GoodsEnd::Asks : GoodsEnd::Nothing);
    return ended(!in.sale && box ? GoodsEnd::Asks : GoodsEnd::Untold);
  }
  return accept(in);
}

// The box that asks how many, if one came: 1 is accepted, and all else is the player's. So is one over another thing:
// they shut ours and chose that by hand.
GoodsPick::Out GoodsPick::accept(const In& in) {
  const PageSeen& s = in.seen;
  if (s.at <= over_at_ || hands_off_ || asked_ != PageTap::None) return {};
  if (s.kind == PageSeen::Kind::Question) return ended(GoodsEnd::Asks);
  if (s.kind != PageSeen::Kind::Pieces || stage_ != Stage::Chose || !s.pieces) return {};  // it may be on its way
  if (!twice(in)) return {};
  if (*s.pieces != 1 || s.id != page_ || s.place != place_) return ended(GoodsEnd::Asks);
  if (in.now > s.at + kPickFreshMs || !in.ours) return {};
  return asked(PageTap::Choose);
}

GoodsPick::Out GoodsPick::leave(const In& in) {
  const GoodsEnd done = want_->sells ? GoodsEnd::Sold : GoodsEnd::Bought;
  const bool there = in.seen.kind == page() && in.seen.id == page_;
  if (in.now >= over_at_ + kGoodsLeaveMs || hands_off_) return ended(done);
  if (in.seen.at <= over_at_) return {};
  if (back_) return there ? Out{} : ended(done);
  if (!there || !in.ours || asked_ != PageTap::None || in.now > in.seen.at + kPickFreshMs) return {};
  return asked(PageTap::Back);
}

}  // namespace en::shell
