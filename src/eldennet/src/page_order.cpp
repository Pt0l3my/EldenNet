// What the game's own page of goods is in order by (page_order.hpp).
#include "en/shell/page_order.hpp"

#include <algorithm>
#include <tuple>

namespace en::shell {

using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

ItemKind kind_of(std::uint32_t thing) { return static_cast<ItemKind>(thing >> 28); }
std::uint32_t number_of(std::uint32_t thing) { return thing & 0x0FFF'FFFFu; }

// The number in `wide` bytes of a row; four bytes may be below 0.
std::int64_t number_at(const std::vector<std::byte>& bytes, std::size_t at, std::size_t wide) {
  std::uint32_t n = 0;
  for (std::size_t i = wide; i-- > 0;) n = n << 8 | std::to_integer<std::uint32_t>(bytes[at + i]);
  return wide == 4 ? static_cast<std::int32_t>(n) : static_cast<std::int64_t>(n);
}

}  // namespace

void PageOrder::look(const proto::Ui* ui, bool sells) {
  up_ = ui != nullptr && ui->shop_page;
  if (!up_ || ui->page_things.empty()) return;
  const proto::Ui::Page& page = *ui->shop_page;
  if (page.tab == proto::Ui::kNoTab || done_.contains({sells, page.tab})) return;
  if (page_ && page_->sells == sells && page_->tab == page.tab) return;
  auto it = std::ranges::find_if(pages_, [&](const Page& p) { return p.sells == sells && p.tab == page.tab; });
  if (it == pages_.end()) it = pages_.insert(it, Page{sells, page.tab, 0, {}});
  it->across = page.across;
  it->cells.clear();
  for (const proto::PageThing& t : ui->page_things) it->cells.push_back(t.thing);
}

std::optional<WaresAsk> PageOrder::ask() {
  if (waits_ || up_) return std::nullopt;
  if (!page_) {
    if (pages_.empty()) return std::nullopt;
    page_ = std::move(pages_.back());
    pages_.pop_back();
    things_ = page_->cells;
    std::erase_if(things_, [](std::uint32_t t) { return t == 0 || t >> 28 >= proto::kItemKinds; });
    std::ranges::sort(things_);
    things_.erase(std::ranges::unique(things_).begin(), things_.end());
    rows_.clear();
  }
  if (rows_.size() == things_.size()) {
    judge();
    page_.reset();
    rows_.clear();
    return std::nullopt;
  }
  WaresAsk a;
  a.ref = ref_ = kSortedRefs | ((ref_ + 1) & (kSortedRefs - 1));
  a.kind = WaresAsk::Kind::Things;
  a.raw = true;
  const std::size_t from = rows_.size();
  a.how_many = static_cast<std::uint32_t>(std::min(things_.size() - from, a.some.size()));
  for (std::size_t i = 0; i < a.how_many; ++i) a.some[i] = {kind_of(things_[from + i]), number_of(things_[from + i])};
  rows_.resize(from + a.how_many);
  waits_ = true;
  return a;
}

void PageOrder::told(const WaresTold& told) {
  if (!waits_ || told.ref != ref_) return;
  if (told.what == WaresTold::What::End) {
    waits_ = false;
    return;
  }
  if (told.what != WaresTold::What::Good || told.got != WaresTold::Got::Read || told.bytes == 0) return;
  // The answers are to the last ones asked about: each question but the last was full.
  const std::size_t from = (rows_.size() - 1) / proto::kWareThings * proto::kWareThings;
  if (told.row >= rows_.size() - from) return;
  const auto bytes = static_cast<std::ptrdiff_t>(std::min<std::size_t>(told.bytes, told.raw.size()));
  rows_[from + told.row] = Row{told.order, told.group, told.tab, {told.raw.begin(), told.raw.begin() + bytes}};
}

void PageOrder::judge() {
  const Page& page = *page_;
  const std::size_t before = notes_.size();
  for (std::size_t k = 0; k < proto::kItemKinds; ++k) judge(static_cast<ItemKind>(k));
  // One that shows nothing yet may show more the next time.
  if (notes_.size() != before) done_.insert({page.sells, page.tab});
}

void PageOrder::judge(ItemKind kind) {
  const Page& page = *page_;
  const Of of{page.sells, page.tab, kind};
  // Each thing of this kind by its place in things_, and the pairs of neighbours.
  const auto at = [&](std::uint32_t cell) -> std::optional<std::size_t> {
    if (cell == 0 || kind_of(cell) != kind) return std::nullopt;
    const auto it = std::ranges::lower_bound(things_, cell);
    if (it == things_.end() || *it != cell) return std::nullopt;
    const auto i = static_cast<std::size_t>(it - things_.begin());
    return rows_[i] ? std::optional(i) : std::nullopt;
  };
  Note n;
  n.of = of;
  std::vector<Pair> pairs;
  std::size_t bytes = proto::kWareRow;
  std::optional<std::size_t> last;  // the thing before, by its cell
  for (std::size_t c = 0; c < page.cells.size(); ++c) {
    const auto now = at(page.cells[c]);
    if (!now) {
      if (page.cells[c] != 0) last.reset();  // something that can't be told: no neighbour of anything
      continue;
    }
    ++n.things;
    bytes = std::min(bytes, rows_[*now]->bytes.size());
    if (last) {
      const auto was = at(page.cells[*last]);
      const bool empty = c - *last > 1;
      const bool beside = page.sells ? page.across != 0 && *last / page.across == c / page.across
                                     : was && rows_[*was]->shelf == rows_[*now]->shelf;
      if (was && page.sells && empty) pairs.push_back({*was, *now, true});
      if (was && !empty && beside) pairs.push_back({*was, *now, false});
    }
    last = c;
  }
  if (n.things < 2) return;
  const auto run = [&](const auto& number) {
    Run r;
    for (const Pair& p : pairs) {
      if (p.line) continue;
      const auto a = number(p.a), b = number(p.b);
      r.rises += a < b ? 1 : 0;
      r.falls += a > b ? 1 : 0;
    }
    return r;
  };
  const auto off = [&](const auto& sort) {
    const auto wrong = [&](const Pair& p) { return (sort(p.a) == sort(p.b)) == p.line; };
    return static_cast<std::uint32_t>(std::ranges::count_if(pairs, wrong));
  };
  n.lines = static_cast<std::uint32_t>(std::ranges::count(pairs, true, &Pair::line));
  n.pairs = static_cast<std::uint32_t>(pairs.size()) - n.lines;
  n.by_order = run([&](std::size_t i) { return rows_[i]->order.value_or(0); });
  n.by_number = run([&](std::size_t i) { return things_[i]; });
  n.group_off = off([&](std::size_t i) { return rows_[i]->group; });
  notes_.push_back(n);

  // A number that never falls where it rises often. What is the same all along a sort says nothing of the order in it.
  if (n.pairs >= kSortedLeast) {
    std::vector<Sorted> found;
    for (const std::size_t wide : {std::size_t{4}, std::size_t{2}, std::size_t{1}}) {
      for (std::size_t place = 0; place + wide <= bytes; place += wide) {
        Run r = run([&](std::size_t i) { return number_at(rows_[i]->bytes, place, wide); });
        const bool down = r.falls > r.rises;
        if (down) std::swap(r.rises, r.falls);
        if (r.falls * 8 > r.rises || r.rises * 2 < n.pairs) continue;
        found.push_back({of, static_cast<std::uint32_t>(place), static_cast<std::uint32_t>(wide), r, down});
      }
    }
    std::ranges::stable_sort(found, {}, [](const Sorted& s) { return std::tuple(s.run.falls, ~s.run.rises); });
    if (found.size() > kSortedTold) found.resize(kSortedTold);
    sorted_.insert(sorted_.end(), found.begin(), found.end());
  }
  if (n.lines >= kLinedLeast && n.pairs != 0) {
    std::vector<Lined> found;
    for (std::size_t place = 0; place < bytes; ++place) {
      const std::uint32_t wrong = off([&](std::size_t i) { return rows_[i]->bytes[place]; });
      if (wrong * 8 <= n.lines) found.push_back({of, static_cast<std::uint32_t>(place), wrong});
    }
    std::ranges::stable_sort(found, {}, &Lined::off);
    if (found.size() > kLinedTold) found.resize(kLinedTold);
    lined_.insert(lined_.end(), found.begin(), found.end());
  }
}

}  // namespace en::shell
