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
  cell.in_order = !sells && it - ours.things.begin() == cell.at;
}

// By the newest look at each tab: our list may have come after the page's.
void PageCheck::count(const proto::Ui::Page& page, const Ours& ours) {
  if (!page.counted || !ours.known) return;
  const bool sells = now_.side == Side::Sell;
  if (sells && (!ours.by_tab || page.tab >= ours.by_tab->size())) return;
  const std::uint32_t have = sells ? (*ours.by_tab)[page.tab] : static_cast<std::uint32_t>(ours.things.size());
  const std::uint32_t bit = page.tab < 32 ? 1u << page.tab : 1u;
  counted_ |= bit;
  count_ours_ = page.filled == have ? count_ours_ | bit : count_ours_ & ~bit;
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
  count(*page, ours);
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
  tabs_ = counted_ = count_ours_ = 0;
  cells_.clear();
}

}  // namespace en::shell
