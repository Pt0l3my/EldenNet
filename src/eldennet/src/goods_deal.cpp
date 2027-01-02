#include "en/shell/goods_deal.hpp"

#include <algorithm>
#include <utility>

namespace en::shell {

core::BuyEnd told(GoodsEnd e) noexcept {
  using core::BuyEnd;
  switch (e) {
    case GoodsEnd::Bought:
    case GoodsEnd::Sold: return BuyEnd::Bought;
    case GoodsEnd::Shown: return BuyEnd::Shown;
    case GoodsEnd::Gone: return BuyEnd::Gone;
    case GoodsEnd::Changed:
    case GoodsEnd::Lost:
    case GoodsEnd::Far:
    case GoodsEnd::Unsure:
    case GoodsEnd::Late: return BuyEnd::Unsure;
    case GoodsEnd::Differs: return BuyEnd::Differs;
    case GoodsEnd::Player: return BuyEnd::Player;
    case GoodsEnd::Refused: return BuyEnd::Refused;
    case GoodsEnd::Asks: return BuyEnd::Asks;
    case GoodsEnd::Nothing: return BuyEnd::Nothing;
    case GoodsEnd::Untold: return BuyEnd::Untold;
    case GoodsEnd::Wrong:
    case GoodsEnd::Short: return BuyEnd::Wrong;
  }
  return BuyEnd::Untold;
}

void GoodsDeal::want(const core::BuyGood& good, const std::optional<What>& what, std::uint64_t now) {
  if (order_) {
    refused_ = good;
    return;
  }
  order_ = Order{good, what, now};
  came_ = false;
  cells_.clear();
  cells_at_ = 0;
  ticket_ = given_ms_ = 0;
  from_ms_ = led_ms_ = now;
  tapped_.reset();
  next_.reset();
  kinds_ = 0;
  kind_ = proto::Ui::kNoTab;
  kind_at_ = 0;
}

void GoodsDeal::over(const LineTaps::Over& o) {
  if (ticket_ == 0 || o.ticket != ticket_) {
    taps_.over(o);
    return;
  }
  ticket_ = 0;
  tapped_ = o.how;
}

// Each cell's own number on the whole page: of a shop's goods the kind with the number, for a weapon and a tool may
// have the same; of the player's own their handle. 0: nothing stands there.
std::vector<std::uint32_t> GoodsDeal::ids(const proto::Ui& ui) const {
  std::vector<std::uint32_t> out;
  out.reserve(ui.page_things.size());
  for (const proto::PageThing& t : ui.page_things) out.push_back(order_->good.selling ? t.one : t.thing);
  return out;
}

// What the taps are told of a look.
PageSeen GoodsDeal::seen(const Look& look) const {
  PageSeen out;
  out.at = look.at;
  if (look.ui == nullptr) return out;
  const auto& page = look.ui->shop_page;
  if (!page) {
    if (look.ui->talk_kind == proto::Ui::Window::Question) out.kind = PageSeen::Kind::Question;
    return out;
  }
  out.id = look.ui->talk_window_number << 8 | page->tab;  // each kind of their own things is a page of its own
  if (page->box) {  // over the thing that it is for
    out.kind = PageSeen::Kind::Pieces;
    out.pieces = page->pieces;
    out.place = page->lit;
    return out;
  }
  if (look.side == Side::Unknown) return out;
  out.kind = look.side == Side::Sell ? PageSeen::Kind::Own : PageSeen::Kind::Goods;
  out.across = page->across;
  out.count = page->cells;
  if (page->told) {
    out.place = page->lit;
    out.number = page->many == 0          ? 0
                 : order_->good.selling ? page->one
                                        : proto::page_thing(page->kind, page->number);
  }
  return out;
}

// One kind of things on or back, and the next only once the page shows the one it was sent to.
std::optional<GoodsEnd> GoodsDeal::to_kind(const Look& look, std::uint8_t to, std::uint64_t now,
                                           const GoodsTaps::Ask& ask) {
  const std::uint8_t at = look.ui->shop_page->tab;
  if (at != kind_) {
    kind_ = at;
    kind_at_ = look.at;
  }
  if (const auto how = std::exchange(tapped_, std::nullopt)) {
    if (*how != Tapped::Given) return *how == Tapped::Player ? GoodsEnd::Player : GoodsEnd::Lost;
    given_ms_ = now;
  }
  if (ticket_ != 0) return std::nullopt;
  if (next_ && at != *next_) return now < given_ms_ + kPickLookMs ? std::nullopt : std::optional(GoodsEnd::Lost);
  if (next_) from_ms_ = now;
  next_.reset();
  if (at == to) return std::nullopt;
  const bool sure = look.at >= kind_at_ + kGoodsTwiceMs && !look.ui->shop_page->box;
  if (at >= proto::kWareTabs.size() || !sure) return std::nullopt;
  if (!look.kinds) return GoodsEnd::Unsure;
  const LineTaps::Asked said = ask(at < to ? PageTap::NextKind : PageTap::PreviousKind);
  if (said.now == Tapped::Later) return std::nullopt;
  if (said.now != Tapped::Taken) return said.now == Tapped::Player ? GoodsEnd::Player : GoodsEnd::Refused;
  ticket_ = said.ticket;
  next_ = static_cast<std::uint8_t>(at < to ? at + 1 : at - 1);
  ++kinds_;
  return std::nullopt;
}

// The page is up: the thing found on it, and the light sent there. Nothing as long as it doesn't tell enough.
std::optional<GoodsEnd> GoodsDeal::begin(const Look& look, std::uint64_t now, const GoodsTaps::Ask& ask) {
  const core::BuyGood& good = order_->good;
  const auto& page = look.ui->shop_page;
  if (good.selling && order_->what->tab) {
    const auto to = static_cast<std::uint8_t>(*order_->what->tab);
    if (const auto end = to_kind(look, to, now, ask)) return end;
    if (ticket_ != 0 || next_ || page->tab != to) return std::nullopt;
  }
  const auto& things = look.ui->page_things;
  const bool whole = !things.empty() && things.size() == page->cells && !page->box && page->across != 0;
  if (!whole || !look.runes) return std::nullopt;
  std::vector<std::uint32_t> all = ids(*look.ui);
  if (look.ui->talk_window_number != window_ || page->tab != tab_ || all != cells_ || cells_at_ == 0) {
    window_ = look.ui->talk_window_number;
    tab_ = page->tab;
    cells_ = std::move(all);
    cells_at_ = look.at;
    return std::nullopt;
  }
  if (look.at < cells_at_ + kGoodsTwiceMs) return std::nullopt;

  const proto::WareThing& ware = order_->what->ware;
  const std::uint32_t is = proto::page_thing(ware.kind, ware.number);
  const auto at = std::ranges::find_if(things, [&](const proto::PageThing& t) {
    return t.thing == is && (!good.selling || t.one == good.ware);
  });
  if (is == 0 || at == things.end()) return GoodsEnd::Unsure;
  const auto place = static_cast<std::uint32_t>(at - things.begin());
  if (cells_[place] == 0 || std::ranges::count(cells_, cells_[place]) != 1) return GoodsEnd::Unsure;
  GoodWanted wanted{.numbers = cells_, .place = place, .left_out = {}, .price = good.price,
                    .only_show = !taps_.trusted(good.selling)};
  if (good.selling) wanted.sells = ware;
  if (taps_.spoiled(good.selling)) return GoodsEnd::Differs;
  return taps_.want(wanted, *look.runes, now) ? std::nullopt : std::optional(GoodsEnd::Unsure);
}

GoodsDeal::End GoodsDeal::ended(GoodsEnd how, std::uint64_t now) {
  const End e{order_->good, how, kinds_, static_cast<std::uint32_t>(cells_.size()), now - order_->since, false};
  order_.reset();
  return e;
}

std::optional<GoodsDeal::End> GoodsDeal::step(const Look& look, LineTaps::Hand hand, bool stands, std::uint64_t now,
                                              const GoodsTaps::Ask& ask) {
  if (const auto other = std::exchange(refused_, std::nullopt)) return End{*other, GoodsEnd::Refused};
  if (!order_) return std::nullopt;
  const bool up = look.ui != nullptr && look.ui->shop_page.has_value();
  const Side side = order_->good.selling ? Side::Sell : Side::Buy;
  if (now >= order_->since + kDealMs && !taps_.chose()) {
    End e = ended(GoodsEnd::Late, now);
    if (taps_.busy()) e.taps += taps_.moves();
    taps_.stop();
    return e;
  }
  if (!taps_.busy()) {
    if (!order_->what) return ended(GoodsEnd::Unsure, now);
    if (!stands) return ended(GoodsEnd::Player, now);
    if (look.leading) from_ms_ = led_ms_ = now;
    if (look.at < order_->since) return std::nullopt;  // from before it
    if (up && look.side == side) {
      came_ = true;
      if (const auto end = begin(look, now, ask)) return ended(*end, now);
    } else if (came_) {
      return ended(up ? GoodsEnd::Unsure : GoodsEnd::Gone, now);
    }
    if (!taps_.busy()) {
      if (now < from_ms_ + kDealPageMs && now < led_ms_ + kDealFindMs) return std::nullopt;
      return ended(up ? GoodsEnd::Unsure : GoodsEnd::Gone, now);
    }
  } else if (!taps_.chose() && up && !look.ui->page_things.empty() &&
             (look.ui->shop_page->tab != tab_ || ids(*look.ui) != cells_)) {
    // Another list than the one it goes by.
    End e = ended(GoodsEnd::Changed, now);
    e.taps += taps_.moves();
    taps_.stop();
    return e;
  }
  const auto end = taps_.step({seen(look), look.runes}, hand, stands, now, ask);
  if (!end) return std::nullopt;
  End e = ended(end->how, now);
  e.taps += end->taps;
  e.chose = end->chose;
  return e;
}

}  // namespace en::shell
