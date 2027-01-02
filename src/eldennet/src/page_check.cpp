#include "en/shell/page_check.hpp"

#include <algorithm>
#include <bit>

namespace en::shell {

void PageCheck::judge(Cell& cell, const Ours& ours) const {
  if (cell.empty || cell.ours || !ours.known) return;
  cell.held = true;
  const bool sells = now_.side == Side::Sell;
  const auto it = std::ranges::find_if(ours.things, [&](const proto::OwnThing& t) {
    return t.ware == cell.ware && (!sells || t.one == cell.one);
  });
  if (it == ours.things.end()) return;
  cell.ours = true;
  cell.in_order = !sells && (cell.tab == 0 || cell.tab == proto::Ui::kNoTab) && it - ours.things.begin() == cell.at;
}

// By the newest look at each tab: our list may have come after the page's.
void PageCheck::count(const proto::Ui& ui, const Ours& ours) {
  const proto::Ui::Page& page = *ui.shop_page;
  const bool sells = now_.side == Side::Sell;
  const bool all = !sells && (page.tab == 0 || page.tab == proto::Ui::kNoTab);
  const unsigned tab = page.tab - (sells ? 0u : 1u);
  if (!ours.known || (!all && (!ours.rows || tab >= proto::kWareTabs.size()))) return;
  std::vector<proto::PageThing> have;
  if (!all) {
    for (const Row& r : *ours.rows) {
      if (r.tab == tab) have.push_back({proto::page_thing(r.ware.kind, r.ware.number), sells ? r.one : 0});
    }
  } else {
    for (const proto::OwnThing& t : ours.things) have.push_back({proto::page_thing(t.ware.kind, t.ware.number), 0});
  }
  const std::uint32_t bit = page.tab < 32 ? 1u << page.tab : 1u;
  const auto mark = [bit](std::uint32_t& which, bool yes) { which = yes ? which | bit : which & ~bit; };
  if (page.counted && (sells || all)) {
    counted_ |= bit;
    mark(count_ours_, page.filled == have.size());
  }
  if (ui.page_things.empty()) return;
  std::vector<proto::PageThing> there;
  for (const proto::PageThing& t : ui.page_things) {
    if (t.thing != 0) there.push_back({t.thing, sells ? t.one : 0});
  }
  if (!sells && !all) {
    kinds_ |= bit;
    mark(kinds_ours_, there == have);
    return;
  }
  orders_ |= bit;
  mark(orders_ours_, there == have);
  apart_[static_cast<std::size_t>(std::countr_zero(bit))] = apart(there, have);
}

PageCheck::Apart PageCheck::apart(const std::vector<proto::PageThing>& there, const std::vector<proto::PageThing>& have) {
  Apart out;
  std::vector<bool> met(have.size());
  std::optional<std::size_t> last;
  for (const proto::PageThing& t : there) {
    std::size_t at = 0;
    while (at < have.size() && (met[at] || have[at] != t)) ++at;
    if (at == have.size()) {
      ++out.lacks;
      continue;
    }
    met[at] = true;
    if (last && at < *last) ++out.turned;
    last = at;
  }
  out.extra = static_cast<std::uint32_t>(std::ranges::count(met, false));
  return out;
}

void PageCheck::look(const proto::Ui* ui, Side side, const Ours& ours, std::uint64_t now_ms) {
  const proto::Ui::Page* const page = ui != nullptr && ui->shop_page ? &*ui->shop_page : nullptr;
  const bool gone = ui == nullptr || ui->talk_window_number != window_ ||
                    (page == nullptr && now_ms - last_ms_ >= kPageGoneMs);
  if (up_ && gone) over();
  if (page == nullptr) return;
  if (!up_) {
    up_ = true;
    window_ = ui->talk_window_number;
    begun_ms_ = now_ms;
  }
  last_ms_ = now_ms;
  if (now_.side == Side::Unknown) now_.side = side;
  ++now_.looks;
  now_.cells = std::max<std::uint32_t>(now_.cells, page->cells);
  if (ours.known) now_.things = static_cast<std::uint32_t>(ours.things.size());
  if (page->tab < 32) tabs_ |= 1u << page->tab;
  if (page->box && !box_) ++now_.boxes;
  box_ = page->box;
  for (Cell& c : cells_) judge(c, ours);
  count(*ui, ours);
  if (!page->told) {
    if (page->cells != 0) ++now_.untold;
    return;
  }
  Cell cell{page->tab, page->lit, {page->kind, page->number}, page->one, page->many == 0};
  if (std::ranges::any_of(cells_, [&](const Cell& c) { return c.same(cell); }) || cells_.size() >= kPageCells) return;
  judge(cell, ours);
  cells_.push_back(cell);
}

void PageCheck::over() {
  now_.ms = last_ms_ - begun_ms_;
  now_.tabs = static_cast<std::uint32_t>(std::popcount(tabs_));
  now_.counted = static_cast<std::uint32_t>(std::popcount(counted_));
  now_.count_ours = static_cast<std::uint32_t>(std::popcount(count_ours_));
  now_.orders = static_cast<std::uint32_t>(std::popcount(orders_));
  now_.orders_ours = static_cast<std::uint32_t>(std::popcount(orders_ours_));
  now_.other = orders_ & ~orders_ours_;
  now_.kinds = static_cast<std::uint32_t>(std::popcount(kinds_));
  now_.kinds_ours = static_cast<std::uint32_t>(std::popcount(kinds_ours_));
  for (const Apart& a : std::exchange(apart_, {})) {
    now_.lacks += a.lacks;
    now_.extra += a.extra;
    now_.turned += a.turned;
  }
  now_.lit = static_cast<std::uint32_t>(cells_.size());
  for (const Cell& c : cells_) {
    now_.ours += c.ours ? 1 : 0;
    now_.in_order += c.in_order ? 1 : 0;
    now_.empty += c.empty ? 1 : 0;
    now_.strange += c.held && !c.ours ? 1 : 0;
    now_.unheld += !c.empty && !c.held ? 1 : 0;
  }
  note_ = std::exchange(now_, {});
  up_ = box_ = false;
  tabs_ = counted_ = count_ours_ = orders_ = orders_ours_ = kinds_ = kinds_ours_ = 0;
  cells_.clear();
}

}  // namespace en::shell
