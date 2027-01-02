// Whether a merchant's goods can be put in the game's own order (wares_order.hpp).
#include "en/shell/wares_order.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <tuple>
#include <utility>

namespace en::shell {

using proto::ItemKind;
using proto::WaresAsk;
using proto::WaresTold;

namespace {

std::optional<std::uint32_t> number_at(const std::vector<std::byte>& bytes, std::size_t at) {
  if (at + 4 > bytes.size()) return std::nullopt;
  std::uint32_t n = 0;
  for (std::size_t i = 4; i-- > 0;) n = n << 8 | std::to_integer<std::uint32_t>(bytes[at + i]);
  return n == 0 || n > 0x7FFF'FFFF ? std::nullopt : std::optional(n);
}

std::optional<std::int32_t> sum_at(const std::vector<std::byte>& bytes, std::size_t at) {
  if (at + 4 > bytes.size()) return std::nullopt;
  std::int32_t n = 0;
  std::memcpy(&n, bytes.data() + at, sizeof n);
  return n;
}

constexpr std::uint32_t kApartLeast = 4;  // different bytes, or it is no more than a flag

// At least half the way from what chance gives to each sort in one stretch, for a sort may stand in two or three places;
// and only where chance would show. Of 150,000 tables made by chance 3 passed; of 3,000 with each of 14 sorts in two
// places all did (2027-01-01).
bool together(std::uint32_t sorts, std::uint32_t runs, std::uint32_t chance) {
  return sorts >= 2 && chance >= sorts + 16 && (runs - sorts) * 2 <= chance - sorts && chance >= runs + 12;
}

// Where nearly every thing is a sort of its own, as of the talismans, of which some have better ones: chance has as many
// stretches as there are things, and the few that belong together say it. All of them stand side by side, and by chance
// that many would less than once in ten million times (Chernoff's bound for what comes seldom). Seen in play on
// 2027-01-01: 79 talismans of 73 sorts in 73 stretches, LIKELY six pairs of two, for only every second row was looked at.
bool side_by_side(std::uint32_t held, std::uint32_t sorts, std::uint32_t runs, std::uint64_t pairs) {
  if (sorts < 2 || runs != sorts || held - runs < 4 || pairs == 0) return false;
  const double seen = held - runs, by_chance = static_cast<double>(pairs) / held;
  return seen > by_chance && seen * std::log(seen / by_chance) - seen + by_chance >= 16.2;
}

}  // namespace

void WaresOrder::told(const WaresTold& told) {
  if (now_ != Now::Rows || told.ref != ref_) return;
  if (told.what == WaresTold::What::Raw && told.got == WaresTold::Got::Read) {
    // Once more, for the sums: a small table gives the same rows again.
    if (more_ != 0 && std::ranges::find(rows_, told.row, &Row::row) != rows_.end()) return;
    Row r{told.row, told.order, told.group, told.tab, told.sell, {}};
    if (search_) r.bytes.assign(told.raw.begin(), told.raw.begin() + static_cast<std::ptrdiff_t>(told.bytes));
    rows_.push_back(std::move(r));
  }
  if (told.what != WaresTold::What::End) return;
  now_ = Now::Begin;
  if (more_ == 0 && places_[kind_]) gather_order();
  if (worths_[kind_]) {
    const bool others = rows_.size() > had_;  // the last question brought rows that weren't there
    if (others && more_ + 1 < kWorthAsks && few_sums()) {
      had_ = rows_.size();
      ++more_;
      return;
    }
    gather_worth();
  }
  rows_.clear();
  had_ = 0;
  more_ = 0;
  ++kind_;
}

// Whether the rows say neither yes nor no about the sums, and more of them may: too few have a sum to say that it is the
// same few over and over, the others have the mark for none, and nothing speaks against it.
bool WaresOrder::few_sums() const {
  const Worth w = look_worth(*worths_[kind_], true);
  return w.rows >= kOrderLeast && !w.holds && w.odd == 0 && w.none * 2 >= w.rows - w.some &&
         w.some < 4 * kOrderLeast;
}

std::uint64_t WaresOrder::count(std::vector<Numbered>& of, Note& out) {
  // Things of one number stand by their sort, so that what they have in common breaks no stretch.
  std::ranges::sort(of, {}, [](const Numbered& n) { return std::tuple(n.number, n.sort, n.row); });
  out.held = static_cast<std::uint32_t>(of.size());
  for (std::size_t i = 0; i < of.size(); ++i) {
    if (i == 0 || of[i].number != of[i - 1].number) ++out.numbers;
    if (i == 0 || of[i].sort != of[i - 1].sort) ++out.runs;
    if (i != 0 && of[i].row < of[i - 1].row) ++out.back;
  }
  std::vector<std::uint32_t> sorts;
  for (const Numbered& n : of) sorts.push_back(n.sort);
  std::ranges::sort(sorts);
  std::uint64_t pairs = 0;  // of things of one sort, each counted both ways
  for (std::size_t i = 0; i < sorts.size();) {
    const std::size_t to = static_cast<std::size_t>(std::ranges::upper_bound(sorts, sorts[i]) - sorts.begin());
    pairs += std::uint64_t{to - i} * (to - i - 1);
    ++out.sorts;
    i = to;
  }
  // Two that stand side by side by chance are of one sort as often as any two.
  if (!of.empty()) out.chance = static_cast<std::uint32_t>(of.size() - pairs / of.size());
  return pairs;
}

WaresOrder::Note WaresOrder::look(std::uint32_t place, bool own) const {
  std::vector<Numbered> of;
  for (const Row& r : rows_) {
    const auto number = own ? r.order : number_at(r.bytes, place);
    if (number && r.group) of.push_back({*number, *r.group, r.row});
  }
  return note_of(of, place, own);
}

WaresOrder::Note WaresOrder::note_of(std::vector<Numbered>& of, std::uint32_t place, bool own) const {
  Note n;
  n.thing = static_cast<ItemKind>(kind_);
  n.place = place;
  n.own = own;
  n.rows = static_cast<std::uint32_t>(rows_.size());
  const std::uint64_t pairs = count(of, n);
  n.holds = n.rows >= kOrderLeast && n.held * 2 >= n.rows && n.numbers * 2 >= n.held &&
            (together(n.sorts, n.runs, n.chance) || side_by_side(n.held, n.sorts, n.runs, pairs));
  return n;
}

WaresOrder::Worth WaresOrder::look_worth(std::uint32_t place, bool own) const {
  Worth w;
  w.thing = static_cast<ItemKind>(kind_);
  w.place = place;
  w.own = own;
  w.rows = static_cast<std::uint32_t>(rows_.size());
  std::vector<std::int32_t> sums;
  for (const Row& r : rows_) {
    const auto sum = own ? r.sell : sum_at(r.bytes, place);
    if (!sum || *sum < -1 || *sum > kWorthMost) {
      ++w.odd;
    } else if (*sum <= 0) {
      ++(*sum == 0 ? w.zero : w.none);
    } else {
      sums.push_back(*sum);
      if (*sum % 10 == 0) ++w.round;
    }
  }
  w.some = static_cast<std::uint32_t>(sums.size());
  std::ranges::sort(sums);
  w.sums = static_cast<std::uint32_t>(std::ranges::unique(sums).begin() - sums.begin());
  // Of weapons nearly each has a sum. Of the goods few do, for the spells, the notes and each step of a spirit are rows
  // of their table too: then enough must have one, and most of the others the mark for none.
  // That speaks for the place already, so it takes more different sums too: 7 of 9 in play (2027-01-02).
  const bool marked = w.some >= kOrderLeast && w.none * 2 >= w.rows - w.some;
  const bool again = w.sums * 2 <= w.some || (marked && w.sums * 4 <= w.some * 3);
  w.holds = w.rows >= kOrderLeast && w.odd == 0 && (w.some * 4 >= w.rows || marked) && w.sums >= 2 && again &&
            w.round * 4 >= w.some * 3;
  return w;
}

void WaresOrder::gather_worth() {
  const std::uint32_t at = *worths_[kind_];
  worth_notes_.push_back(look_worth(at, true));
  if (worth_notes_.back().holds) valued_.push_back(static_cast<ItemKind>(kind_));
  if (!search_ || rows_.empty()) return;
  std::size_t bytes = rows_.front().bytes.size();
  for (const Row& r : rows_) bytes = std::min(bytes, r.bytes.size());
  std::vector<Worth> others;
  for (std::uint32_t place = 0; place + 4 <= bytes; place += 4) {
    if (place == at) continue;
    if (Worth w = look_worth(place, false); w.holds) others.push_back(w);
  }
  std::ranges::stable_sort(others, {}, [](const Worth& w) { return std::tuple(w.some - w.round, ~w.sums); });
  if (others.size() > kWorthTold) others.resize(kWorthTold);
  worth_notes_.insert(worth_notes_.end(), others.begin(), others.end());
}

void WaresOrder::gather_order() {
  const std::uint32_t at = *places_[kind_];
  notes_.push_back(look(at, true));
  const bool held = notes_.back().holds;
  if (held) {
    held_.push_back(static_cast<ItemKind>(kind_));
    ++kinds_;
    for (const Row& r : rows_) {
      if (r.order && r.tab) all_.push_back({*r.order, static_cast<std::uint32_t>(*r.tab), r.row});
    }
  }
  if (!search_ || rows_.empty()) return;
  std::size_t bytes = rows_.front().bytes.size();
  for (const Row& r : rows_) bytes = std::min(bytes, r.bytes.size());
  std::vector<Note> others;
  for (std::uint32_t place = 0; place + 4 <= bytes; place += 4) {
    if (place == at) continue;
    Note n = look(place, false);
    if (n.holds && n.back != 0) others.push_back(n);  // one that keeps the table's order says nothing
  }
  std::ranges::stable_sort(others, {}, [](const Note& n) { return std::tuple(n.runs - n.sorts, n.rows - n.held, n.held - n.numbers); });
  if (others.size() > kOrderTold) others.resize(kOrderTold);
  if (!held && others.empty()) others = pairs(bytes);
  if (held) {
    apart(at, bytes);
  } else if (!others.empty()) {
    apart(others.front().place, bytes);
  }
  notes_.insert(notes_.end(), others.begin(), others.end());
}

// Where no place fits the sorts that the layout tells, LIKELY it is the sorts that are wrong, and a right place shows
// nothing (the ashes of war in play, 2027-01-02: nothing stood at the layout's place, and no other held). So each place
// with numbers to sort by is held against each byte as the sort, and the best byte of each is told. A byte of the number
// itself, or one that only follows it, fits as well: whoever reads the log sees that by the places.
std::vector<WaresOrder::Note> WaresOrder::pairs(std::size_t bytes) const {
  std::vector<std::uint32_t> sorts;  // bytes that can tell some: neither a flag nor a number of each thing's own
  for (std::uint32_t at = 0; at < bytes; ++at) {
    std::array<bool, 256> seen{};
    for (const Row& r : rows_) seen[std::to_integer<std::size_t>(r.bytes[at])] = true;
    const auto different = static_cast<std::size_t>(std::ranges::count(seen, true));
    if (different >= kApartLeast && different * 3 <= rows_.size()) sorts.push_back(at);
  }
  const auto worse = [](const Note& n) { return std::tuple(n.runs - n.sorts, n.rows - n.held, n.held - n.numbers, ~n.sorts); };
  std::vector<Note> out;
  for (std::uint32_t place = 0; place + 4 <= bytes; place += 4) {
    std::vector<Numbered> numbers;
    std::vector<const Row*> rows;
    for (const Row& r : rows_) {
      if (const auto number = number_at(r.bytes, place)) {
        numbers.push_back({*number, 0, r.row});
        rows.push_back(&r);
      }
    }
    std::vector<Numbered> of = numbers;
    Note plain;
    (void)count(of, plain);
    if (plain.held * 2 < rows_.size() || plain.numbers * 2 < plain.held) continue;  // none to sort by, whatever the sorts
    std::optional<Note> best;
    for (const std::uint32_t by : sorts) {
      if (by - place < 4) continue;
      of = numbers;
      for (std::size_t i = 0; i < of.size(); ++i) of[i].sort = std::to_integer<std::uint32_t>(rows[i]->bytes[by]);
      Note n = note_of(of, place, false);
      n.by = by;
      if (n.holds && n.back != 0 && (!best || worse(n) < worse(*best))) best = n;
    }
    if (best) out.push_back(*best);
  }
  std::ranges::stable_sort(out, {}, worse);
  if (out.size() > kPairsTold) out.resize(kPairsTold);
  return out;
}

// The kind is put in order as its goods are, tab after tab and by the number; then each byte of the rows is looked at in turn.
// One that has nothing to do with it changes as often as chance has it, a flag has too few values to tell anything, and the
// low byte of a number that differs from thing to thing has too many.
void WaresOrder::apart(std::uint32_t by, std::size_t bytes) {
  struct Stands {
    std::uint32_t tab = 0, number = 0;
    const Row* row = nullptr;
    std::uint32_t at = 0;
  };
  std::vector<Stands> of;
  for (const Row& r : rows_) {
    const auto number = number_at(r.bytes, by);
    if (number && r.tab) of.push_back({static_cast<std::uint32_t>(*r.tab), *number, &r});
  }
  const auto where = [](const Stands& s) { return std::pair(s.tab, s.number); };
  std::ranges::sort(of, {}, where);
  for (std::size_t i = 1; i < of.size(); ++i) of[i].at = of[i - 1].at + (where(of[i]) != where(of[i - 1]) ? 1 : 0);
  std::vector<Apart> found;
  std::vector<Numbered> with;
  for (std::uint32_t place = 0; place < bytes; ++place) {
    if (place - by < 4) continue;  // the number itself
    with.clear();
    for (const Stands& s : of) with.push_back({s.at, std::to_integer<std::uint32_t>(s.row->bytes[place]), s.row->row});
    Note n;
    (void)count(with, n);
    if (n.sorts < kApartLeast || n.chance < n.sorts + 16 || (n.runs - n.sorts) * 8 > n.chance - n.sorts) continue;
    found.push_back({static_cast<ItemKind>(kind_), by, place, n.held, n.sorts, n.runs, n.chance});
  }
  std::ranges::stable_sort(found, {}, [](const Apart& a) { return std::tuple(a.runs - a.sorts, ~a.sorts); });
  if (found.size() > kApartTold) found.resize(kApartTold);
  aparts_.insert(aparts_.end(), found.begin(), found.end());
}

void WaresOrder::finish() {
  if (kinds_ == 0) return;
  Across a;
  Note n;
  (void)count(all_, n);
  a.kinds = kinds_;
  a.rows = n.held;
  a.runs = n.runs;
  a.chance = n.chance;
  // all_ is in order now: the middle one of each tab.
  std::array<std::vector<std::uint32_t>, proto::kWareTabs.size()> of;
  for (const Numbered& x : all_) of[x.sort].push_back(x.number);
  std::vector<std::pair<std::uint32_t, std::size_t>> middles;
  for (std::size_t t = 0; t < of.size(); ++t) {
    if (!of[t].empty()) middles.emplace_back(of[t][of[t].size() / 2], t);
  }
  std::ranges::sort(middles);
  for (const auto& [middle, tab] : middles) a.tabs.push_back(static_cast<proto::WareTab>(tab));
  across_ = std::move(a);
  all_.clear();
}

bool WaresOrder::step() {
  if (now_ != Now::Begin) return now_ == Now::Over;
  while (kind_ < places_.size() && !places_[kind_] && !worths_[kind_]) ++kind_;
  if (kind_ == places_.size()) {
    finish();
    now_ = Now::Over;
    return true;
  }
  WaresAsk ask;
  ask.ref = ++ref_;
  ask.kind = WaresAsk::Kind::Rows;
  ask.thing = static_cast<ItemKind>(kind_);
  ask.first = more_;  // the rows are some way apart: each question takes those beside the last one's
  ask.last = std::numeric_limits<std::uint32_t>::max();
  ask.number = kOrderRows;
  ask_ = ask;
  now_ = Now::Rows;
  return false;
}

}  // namespace en::shell
