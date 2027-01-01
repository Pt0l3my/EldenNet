// What is kept of a focused job's readings through the build's table (layout_look.hpp): each field's values as stands,
// by the marks passed. The readings themselves are ErBackend::layout_look's.
#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <utility>

#include "backend_slots.hpp"
#include "en/gal/layout_look.hpp"

namespace en::gal::lodestar {

void StoresWatch::want(const Row& row) noexcept {
  const std::lock_guard lock(mutex_);
  for (std::size_t i = 0; i < n_; ++i) {
    if (rows_[i].bar == row.bar && rows_[i].item == row.item && rows_[i].kind == row.kind &&
        ((!row.bar && !row.item) || rows_[i].name.number == row.name.number)) {
      return;
    }
  }
  if (n_ == rows_.size()) {
    ++more_;
    return;
  }
  rows_[n_++] = row;
}

void StoresWatch::want_kind(std::uint32_t kind) noexcept {
  if (kind != 0 && kind != 0xFFFF'FFFFu) want(Row{false, kind, {}, 0});
}

void StoresWatch::want_bar(std::int32_t number, std::uint32_t kind) noexcept {
  Row row{true, kind, {}, 0};
  row.name.number = number;
  want(row);
}

void StoresWatch::want_item(proto::ItemKind kind, std::uint32_t number) noexcept {
  if (number == 0 || number > 0x7FFF'FFFFu) return;
  Row row{false, static_cast<std::uint32_t>(kind), {}, 0, true};
  // (By the name's number: a weapon at two levels has one name.)
  row.name.number = static_cast<std::int32_t>(proto::item_name_id(kind, number));
  want(row);
}

void StoresWatch::gear(std::uint32_t presses, const GearSeen& seen) {
  if (seen.sheet == 0) return;
  for (std::size_t i = 0; i < seen.n; ++i) want_item(seen.ones[i].kind, seen.ones[i].number);
  const std::lock_guard lock(mutex_);
  ++gear_looks_;
  const auto same = [](const GearSeen::One& a, const GearSeen::One& b) { return a.held == b.held && a.number == b.number; };
  if (gear_looks_ != 1 && presses == gear_presses_ && gear_last_.n == seen.n &&
      std::equal(seen.ones.begin(), seen.ones.begin() + seen.n, gear_last_.ones.begin(), same)) {
    return;
  }
  gear_last_ = seen;
  gear_presses_ = presses;
  for (std::size_t i = 0; i < seen.n; ++i) {
    if (gear_.size() >= kMaxGearRows * 5) {
      ++items_more_;
      continue;
    }
    const GearSeen::One& one = seen.ones[i];
    gear_.insert(gear_.end(), {presses, one.place, static_cast<std::uint32_t>(one.kind), one.held ? 1u : 0u, one.number});
  }
}

namespace {

// What two looks at a list have differently, both in the order of their entries: `tell` is given each such entry's
// number, what it held and what it holds, a null one for nothing.
template <class Tell>
void list_changes(std::span<const GoodsSeen> was, std::span<const GoodsSeen> is, Tell&& tell) {
  for (std::size_t a = 0, b = 0; a < was.size() || b < is.size();) {
    if (b == is.size() || (a < was.size() && was[a].entry < is[b].entry)) {
      tell(was[a].entry, &was[a], nullptr);
      ++a;
    } else if (a == was.size() || is[b].entry < was[a].entry) {
      tell(is[b].entry, nullptr, &is[b]);
      ++b;
    } else {
      if (!(was[a] == is[b])) tell(is[b].entry, &was[a], &is[b]);
      ++a;
      ++b;
    }
  }
}

}  // namespace

bool StoresWatch::goods(std::uint32_t presses, std::span<const GoodsSeen> seen) {
  std::vector<GoodsSeen> now;
  for (const GoodsSeen& one : seen) {
    if (one.bits != GoodsList::kKindGoods) continue;
    want_item(proto::ItemKind::Goods, one.number);
    now.push_back(one);
  }
  const std::lock_guard lock(mutex_);
  ++goods_looks_;
  goods_entries_ = {static_cast<std::uint32_t>(seen.size()), static_cast<std::uint32_t>(now.size()),
                    seen.empty() ? 0 : seen.back().entry};
  bool fewer = false;
  if (goods_looks_ != 1) {
    list_changes(goods_last_, now, [&](std::uint32_t, const GoodsSeen* was, const GoodsSeen* is) {
      fewer = fewer || (was != nullptr && (is == nullptr || (is->number == was->number && is->count < was->count)));
    });
  }
  if (goods_looks_ == 1 || presses != goods_presses_) {
    goods_presses_ = presses;
    list_changes(goods_kept_, now, [&](std::uint32_t entry, const GoodsSeen*, const GoodsSeen* is) {
      if (goods_.size() >= kMaxGoodsRows * 5) {
        ++items_more_;
        return;
      }
      const GoodsSeen one = is != nullptr ? *is : GoodsSeen{entry};
      goods_.insert(goods_.end(), {presses, one.entry, one.bits, one.number, one.count});
    });
    goods_kept_ = now;
  }
  goods_last_ = std::move(now);
  return fewer;
}

std::optional<StoresWatch::Ask> StoresWatch::next() const noexcept {
  if (proofs_.text.state != StoreProofs::kPassed) return std::nullopt;
  for (std::size_t i = 0; i < n_; ++i) {
    const Row& r = rows_[i];
    if (r.name.state != StoreName::kLater || (!r.bar && !r.item && proofs_.params.state != StoreProofs::kPassed)) continue;
    return Ask{i, r.bar, r.item, r.kind, r.name.number};
  }
  return std::nullopt;
}

bool StoresWatch::due(std::uint64_t now_us) const noexcept {
  if (now_us < due_us_) return false;
  return proofs_.text.state == StoreProofs::kLater || proofs_.params.state == StoreProofs::kLater || next().has_value();
}

void StoresWatch::ticked(std::uint64_t now_us, const StoreProofs& proofs) noexcept {
  const std::lock_guard lock(mutex_);
  due_us_ = now_us + kEveryUs;
  ++ticks_;
  proofs_ = proofs;
}

void StoresWatch::answer(std::size_t row, const StoreName& name) noexcept {
  const std::lock_guard lock(mutex_);
  if (row >= n_) return;
  ++rows_[row].ticks;
  if (name.state != StoreName::kLater) rows_[row].name = name;
}

bool StoresWatch::place_due(std::uint64_t now_us, std::uint32_t presses) const noexcept {
  return now_us >= place_due_us_ || presses != place_presses_;
}

void StoresWatch::place(std::uint64_t now_us, std::uint32_t presses, const PlaceSeen& seen) noexcept {
  const std::lock_guard lock(mutex_);
  if (place_began_us_ == 0) place_began_us_ = now_us;
  place_due_us_ = now_us + kPlaceEveryUs;
  place_presses_ = presses;
  const auto ms = static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - place_began_us_) / 1000, 0xFFFF'FFFFu));
  if (places_n_ != 0) {
    Stand& last = places_[places_n_ - 1];
    const PlaceSeen& was = last.seen;
    if (places_more_ == 0 && last.presses == presses && was.state == seen.state && was.grace == seen.grace &&
        was.name.number == seen.name.number && was.area == seen.area) {
      last.to_ms = ms;
      ++last.looks;
      if (was.name.state == StoreName::kLater) last.seen.name = seen.name;
      return;
    }
  }
  if (places_n_ == places_.size()) {
    ++places_more_;
    return;
  }
  places_[places_n_++] = Stand{ms, ms, presses, 1, seen};
}

StoresFound StoresWatch::found() const {
  const std::lock_guard lock(mutex_);
  StoresFound f;
  f.ticks = ticks_;
  for (const StoreProofs::One& p : {proofs_.text, proofs_.params}) f.proofs.insert(f.proofs.end(), {p.state, p.miss, p.table});
  for (std::size_t i = 0; i < n_; ++i) {
    const Row& r = rows_[i];
    f.names.insert(f.names.end(), {r.item ? 3u : r.bar ? 2u : 1u, r.kind, r.name.state, static_cast<std::uint32_t>(r.name.number),
                                   r.name.table, r.name.units, r.ticks});
  }
  f.names_more = more_;
  for (std::size_t i = 0; i < places_n_; ++i) {
    const Stand& s = places_[i];
    const bool is = s.seen.state == PlaceSeen::kFound;
    f.places.insert(f.places.end(), {s.from_ms, s.to_ms, s.presses, s.looks, s.seen.state, !is ? 0u : s.seen.grace ? 2u : 1u,
                                     static_cast<std::uint32_t>(s.seen.name.number), s.seen.name.state, s.seen.name.table,
                                     s.seen.name.units, s.seen.decimetres, static_cast<std::uint32_t>(s.seen.area),
                                     s.seen.area_decimetres});
  }
  f.places_more = places_more_;
  f.gear = gear_;
  f.goods = goods_;
  f.goods_entries = goods_entries_;
  f.gear_looks = gear_looks_;
  f.goods_looks = goods_looks_;
  f.items_more = items_more_;
  return f;
}

struct LayoutWatch::Impl {
  struct Stand {
    std::uint32_t field = 0, span = 0, from_ms = 0, to_ms = 0, looks = 0;
    LayoutValue value;
  };
  struct Row {
    std::uint32_t read = 0, away = 0, failed = 0, unbound = 0, changes = 0, more = 0, kept = 0, moved = 0;
    std::int32_t stand = -1;   // the stand that goes on; -1: none is kept of it
    LayoutValue last, before;  // the last look's, and what was last read as a number of a kind
    bool any = false, any_read = false;
  };
  struct Felled {
    LayoutFelled of;
    std::uint32_t character = 0, looks = 0, from_ms = 0, to_ms = 0;
  };
  struct Lead {
    std::uint64_t handle = 0;
    std::uint32_t kind = 0, entity = 0, dead = 0, rests = 0, noticed = 0, on = 0;
    std::uint32_t character = 0, looks = 0, from_ms = 0, to_ms = 0;
  };
  std::vector<LayoutAsk> asks;
  std::vector<Row> rows;
  std::vector<Stand> stands;
  std::vector<Felled> felled;
  std::uint32_t characters = 0, felled_looks = 0, felled_more = 0;
  bool wants_felled = false;
  std::vector<Lead> leads;
  std::uint32_t leads_characters = 0, leads_looks = 0, leads_more = 0;
  bool wants_leads = false;
  struct Body {
    std::uint64_t handle = 0;
    std::array<std::uint32_t, 10> is{};  // how, the state, near too, kind, entity, type, team, dead bit, health, on
    std::uint32_t character = 0, looks = 0, from_ms = 0, to_ms = 0;
  };
  std::vector<Body> bodies;
  std::vector<std::uint32_t> bodies_sets;  // by character
  std::array<std::array<std::uint32_t, 5>, 2> bodies_near{};
  std::uint32_t bodies_characters = 0, bodies_looks = 0, bodies_more = 0, bodies_odd = 0;
  std::uint64_t bodies_most_us = 0;
  bool wants_bodies = false;
  std::atomic<std::uint32_t> marks{0};
  std::uint64_t began_us = 0, due_us = 0, took_us = 0, most_us = 0;
  std::uint32_t looks = 0;
  std::array<std::uint32_t, kSpans> looks_by{}, late_ms{};
  std::uint32_t span = 0, span_since_ms = 0;  // the last look's span, and its first look
  mutable std::mutex mutex;
};

LayoutWatch::LayoutWatch(std::vector<LayoutAsk> asks, const std::array<std::uint32_t, kSpans>& late_ms, bool bodies)
    : impl_(std::make_unique<Impl>()) {
  impl_->late_ms = late_ms;
  if (asks.size() > kMaxFields) asks.resize(kMaxFields);
  impl_->rows.resize(asks.size());
  impl_->asks = std::move(asks);
  impl_->stands.reserve(kMaxStands);
  impl_->wants_felled = std::any_of(impl_->asks.begin(), impl_->asks.end(),
                                    [](const LayoutAsk& a) { return a.field == roles::Fld::ChrFelledBy; });
  if (impl_->wants_felled) impl_->felled.reserve(kMaxFelled);
  impl_->wants_leads = std::any_of(impl_->asks.begin(), impl_->asks.end(), [](const LayoutAsk& a) {
    return a.field == roles::Fld::AnimationNumber || a.field == roles::Fld::Noticed ||
           a.field == roles::Fld::ChrSwitchedOn;
  });
  if (impl_->wants_leads) impl_->leads.reserve(kMaxLeads);
  impl_->wants_bodies = bodies;
  if (bodies) impl_->bodies.reserve(kMaxBodies);
}
LayoutWatch::~LayoutWatch() = default;

void LayoutWatch::mark() noexcept { impl_->marks.fetch_add(1, std::memory_order_release); }

std::span<const LayoutAsk> LayoutWatch::asks() const noexcept { return impl_->asks; }

bool LayoutWatch::due(std::uint64_t now_us) const noexcept { return now_us >= impl_->due_us; }

void LayoutWatch::look(std::uint64_t now_us, std::span<const LayoutValue> values, std::uint64_t took_us) noexcept {
  Impl& m = *impl_;
  if (m.began_us == 0) m.began_us = now_us;
  m.due_us = now_us + kEveryUs;
  const std::uint32_t span = std::min(m.marks.load(std::memory_order_acquire), kSpans - 1);
  const auto ms = static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - m.began_us) / 1000, 0xFFFF'FFFFu));
  if (span != m.span) {
    m.span = span;
    m.span_since_ms = ms;
  }
  const bool late = span != 0 && ms - m.span_since_ms <= m.late_ms[span - 1];
  const std::uint32_t counts_for = (1u << span) | (late ? 1u << (span - 1) : 0u);
  const std::lock_guard lock(m.mutex);
  ++m.looks;
  ++m.looks_by[span];
  m.took_us += took_us;
  m.most_us = std::max(m.most_us, took_us);
  for (std::size_t i = 0; i < m.rows.size() && i < values.size(); ++i) {
    Impl::Row& row = m.rows[i];
    const LayoutValue& v = values[i];
    if (v.state == LayoutValue::kRead) {
      ++row.read;
      // A change: another value than the last one read, or the first one where nothing stood before (a talk's record
      // with the first talk). The same value come back after nothing is none: a save loaded again changes no sheet.
      if (row.any_read ? row.before != v : row.away != 0) {
        ++row.changes;
        row.moved |= counts_for;
      }
      row.any_read = true;
      row.before = v;
    } else if (v.state == LayoutValue::kAway) {
      ++row.away;
    } else if (v.state == LayoutValue::kFailed) {
      ++row.failed;
    } else {
      ++row.unbound;
    }
    if (row.any && row.last == v) {
      if (row.stand >= 0) {
        Impl::Stand& s = m.stands[static_cast<std::size_t>(row.stand)];
        s.to_ms = ms;
        ++s.looks;
      }
      continue;
    }
    row.any = true;
    row.last = v;
    if (row.kept >= kStandsEach || m.stands.size() >= kMaxStands) {
      ++row.more;
      row.stand = -1;
      continue;
    }
    ++row.kept;
    row.stand = static_cast<std::int32_t>(m.stands.size());
    m.stands.push_back({static_cast<std::uint32_t>(i), span, ms, ms, 1, v});
  }
}

bool LayoutWatch::wants_felled() const noexcept { return impl_->wants_felled; }

void LayoutWatch::felled(std::uint64_t now_us, std::span<const LayoutFelled> ones) noexcept {
  Impl& m = *impl_;
  if (!m.wants_felled) return;
  if (m.began_us == 0) m.began_us = now_us;
  const auto ms = static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - m.began_us) / 1000, 0xFFFF'FFFFu));
  const std::lock_guard lock(m.mutex);
  ++m.felled_looks;
  for (const LayoutFelled& one : ones) {
    if (one.handle == 0) continue;
    // A character is told by its handle and its kind (the game may give a handle again), and its last row goes on
    // while it says the same: a state that comes back after another has a row of its own, so that a character that
    // lives again reads as one.
    const auto last = std::find_if(m.felled.rbegin(), m.felled.rend(), [&](const Impl::Felled& row) {
      return row.of.handle == one.handle && row.of.kind == one.kind;
    });
    const std::uint32_t character = last != m.felled.rend() ? last->character : 0;
    if (character != 0 && last->of.dead == one.dead && last->of.who == one.who && last->of.who_kind == one.who_kind) {
      ++last->looks;
      last->to_ms = ms;
      continue;
    }
    if (m.felled.size() >= kMaxFelled) {
      ++m.felled_more;
      continue;
    }
    m.felled.push_back({one, character != 0 ? character : ++m.characters, 1, ms, ms});
  }
}

bool LayoutWatch::wants_bodies() const noexcept { return impl_->wants_bodies; }

// Of the two tallies: whether the game has a body switched on, as LayoutFound tells it.
static std::uint32_t on_word(const std::optional<bool>& on) noexcept { return on ? (*on ? 1u : 0u) : 0xFFFF'FFFFu; }

void LayoutWatch::bodies(std::uint64_t now_us, const BodiesSeen& seen, std::uint64_t odd, std::uint64_t took_us) noexcept {
  Impl& m = *impl_;
  if (!m.wants_bodies) return;
  if (m.began_us == 0) m.began_us = now_us;
  const auto ms = static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - m.began_us) / 1000, 0xFFFF'FFFFu));
  const std::lock_guard lock(m.mutex);
  ++m.bodies_looks;
  m.bodies_odd = static_cast<std::uint32_t>(std::min<std::uint64_t>(odd, 0xFFFF'FFFFu));
  m.bodies_most_us = std::max(m.bodies_most_us, took_us);
  for (std::size_t f = 0; f < seen.of_near.size(); ++f) {
    for (std::size_t s = 0; s < seen.of_near[f].size(); ++s) m.bodies_near[f][s] += seen.of_near[f][s];
  }
  for (std::size_t i = 0; i < seen.n; ++i) {
    const BodySeen& one = seen.ones[i];
    if (one.handle == 0) continue;
    Impl::Body now;
    now.handle = one.handle;
    now.is = {one.how, one.state, one.near_too ? 1u : 0u, one.kind, one.entity, one.type, one.team,
              one.dead ? 1u : 0u, one.health, on_word(one.switched_on)};
    // Its last row of the same way of being asked for; and the number it has by any.
    const Impl::Body* any = nullptr;
    Impl::Body* last = nullptr;
    for (auto row = m.bodies.rbegin(); row != m.bodies.rend() && last == nullptr; ++row) {
      if (row->handle != now.handle) continue;
      if (any == nullptr) any = &*row;
      if (row->is[0] == now.is[0]) last = &*row;
    }
    if (last != nullptr && last->is == now.is) {
      ++last->looks;
      last->to_ms = ms;
      continue;
    }
    if (m.bodies.size() >= kMaxBodies) {
      ++m.bodies_more;
      continue;
    }
    now.character = any != nullptr ? any->character : ++m.bodies_characters;
    if (any == nullptr) m.bodies_sets.push_back(set_of(one.handle));
    now.looks = 1;
    now.from_ms = now.to_ms = ms;
    m.bodies.push_back(now);
  }
}

bool LayoutWatch::wants_leads() const noexcept { return impl_->wants_leads; }

void LayoutWatch::leads(std::uint64_t now_us, std::span<const LayoutNearLead> ones) noexcept {
  Impl& m = *impl_;
  if (!m.wants_leads) return;
  if (m.began_us == 0) m.began_us = now_us;
  const auto ms = static_cast<std::uint32_t>(std::min<std::uint64_t>((now_us - m.began_us) / 1000, 0xFFFF'FFFFu));
  const auto word = [](const std::optional<std::int64_t>& v) {
    return v && *v >= 0 && *v < 0xFFFF'FFFFLL ? static_cast<std::uint32_t>(*v) : 0xFFFF'FFFFu;
  };
  const std::lock_guard lock(m.mutex);
  ++m.leads_looks;
  for (const LayoutNearLead& one : ones) {
    if (one.handle == 0) continue;
    // An animation is told by its number only while it is one of rest: a fight has a new one every second.
    Impl::Lead now{one.handle, one.kind, one.entity, one.dead ? 1u : 0u,
                   one.animation && !rests_in_a_pose(*one.animation) ? 0u : word(one.animation), word(one.noticed),
                   on_word(one.switched_on)};
    const auto last = std::find_if(m.leads.rbegin(), m.leads.rend(), [&](const Impl::Lead& row) {
      return row.handle == now.handle && row.kind == now.kind;
    });
    if (last != m.leads.rend()) {
      if (last->dead == now.dead && last->rests == now.rests && last->noticed == now.noticed && last->on == now.on) {
        ++last->looks;
        last->to_ms = ms;
        continue;
      }
      now.character = last->character;
    }
    if (m.leads.size() >= kMaxLeads) {
      ++m.leads_more;
      continue;
    }
    if (now.character == 0) now.character = ++m.leads_characters;
    now.looks = 1;
    now.from_ms = now.to_ms = ms;
    m.leads.push_back(now);
  }
}

std::uint32_t LayoutWatch::moved(std::size_t field) const noexcept {
  const std::lock_guard lock(impl_->mutex);
  return field < impl_->rows.size() ? impl_->rows[field].moved : 0;
}

LayoutFound LayoutWatch::found() const {
  const Impl& m = *impl_;
  const std::lock_guard lock(m.mutex);
  LayoutFound f;
  f.looks = m.looks;
  f.took_us = m.took_us;
  f.most_us = m.most_us;
  const std::uint32_t spans = std::min(m.marks.load(std::memory_order_acquire), kSpans - 1) + 1;
  f.looks_by.assign(m.looks_by.begin(), m.looks_by.begin() + spans);
  for (std::size_t i = 0; i < m.rows.size(); ++i) {
    const Impl::Row& r = m.rows[i];
    f.rows.insert(f.rows.end(), {static_cast<std::uint32_t>(roles::index(m.asks[i].field)), m.asks[i].element,
                                 r.last.state, r.read, r.away, r.failed, r.unbound, r.changes, r.more});
  }
  for (const Impl::Stand& s : m.stands) {
    f.stands.insert(f.stands.end(),
                    {s.field, s.span, s.from_ms, s.to_ms, s.looks, s.value.state, s.value.what,
                     static_cast<std::uint32_t>(s.value.value), static_cast<std::uint32_t>(s.value.value >> 32)});
  }
  for (const Impl::Felled& r : m.felled) {
    f.felled.insert(f.felled.end(), {r.character, r.of.kind, r.of.entity, r.of.dead ? 1u : 0u, r.of.who, r.of.who_kind,
                                     r.looks, r.from_ms, r.to_ms});
  }
  f.felled_looks = m.felled_looks;
  f.felled_more = m.felled_more;
  for (const Impl::Lead& r : m.leads) {
    f.leads.insert(f.leads.end(), {r.character, r.kind, r.entity, r.dead, r.rests, r.noticed, r.on, r.looks, r.from_ms,
                                    r.to_ms});
  }
  f.leads_looks = m.leads_looks;
  f.leads_more = m.leads_more;
  for (const Impl::Body& r : m.bodies) {
    f.bodies.push_back(r.character);
    f.bodies.insert(f.bodies.end(), r.is.begin(), r.is.end());
    f.bodies.insert(f.bodies.end(), {r.looks, r.from_ms, r.to_ms});
  }
  for (const auto& family : m.bodies_near) f.bodies_near.insert(f.bodies_near.end(), family.begin(), family.end());
  f.bodies_sets = m.bodies_sets;
  f.bodies_looks = m.bodies_looks;
  f.bodies_more = m.bodies_more;
  f.bodies_odd = m.bodies_odd;
  f.bodies_most_us = m.bodies_most_us;
  return f;
}

}  // namespace en::gal::lodestar
