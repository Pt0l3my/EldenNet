#include "en/ledger/rows.hpp"

#include <algorithm>

namespace en::ledger {

HeldRows::Row* HeldRows::row(std::int32_t id) noexcept {
  if (id < 0) return nullptr;
  Row& r = rows_[static_cast<std::size_t>(id) % kMost];
  return r.id == id && r.open ? &r : nullptr;
}

bool HeldRows::whole(const Row& r) const noexcept {
  return std::all_of(r.ids.begin(), r.ids.end(), [&](std::int32_t id) {
    if (id < 0) return true;  // a number that is none, or the very sound: left as it was
    const Told t = ledger_.told(id);
    return t.writes != 0 && t.end == End::Open;
  });
}

void HeldRows::put_back(Row& r, std::uint64_t now_us) noexcept {
  for (const std::int32_t id : r.ids) ledger_.close(id, now_us);
  r.open = false;
}

std::int32_t HeldRows::hold(const RowPlace& place, std::uint32_t sound, std::uint64_t now_us) noexcept {
  const auto free = std::find_if(rows_.begin(), rows_.end(), [](const Row& r) { return !r.open; });
  if (free == rows_.end()) return static_cast<std::int32_t>(ledger_.stopped() ? No::Stopped : No::Full);
  std::array<std::int32_t, 4> ids{};
  if (const std::int32_t got = ledger_.open_row(place, sound, ids, now_us); got < 0) return got;
  constexpr auto kAll = static_cast<std::int32_t>(kMost);
  const auto at = static_cast<std::int32_t>(free - rows_.begin());
  *free = {free->id < 0 || free->id > INT32_MAX - kAll ? at : free->id + kAll, true, sound, ids};
  ++taken_;
  return free->id;
}

std::int32_t HeldRows::exchange(std::int32_t id, std::uint32_t sound, std::uint64_t now_us) noexcept {
  if (ledger_.stopped()) return static_cast<std::int32_t>(No::Stopped);
  Row* const r = row(id);
  if (r == nullptr) return static_cast<std::int32_t>(No::Unknown);
  std::int32_t why = 0;
  for (const std::int32_t place : r->ids) {
    if (place < 0 || !is_voice(ledger_.told(place).place)) continue;
    if ((why = ledger_.exchange(place, sound, now_us)) < 0) break;
  }
  if (why == 0) {
    r->sound = sound;
    return 0;
  }
  for (const std::int32_t place : r->ids) {  // what was exchanged before the refusal
    if (place >= 0 && is_voice(ledger_.told(place).place)) (void)ledger_.exchange(place, r->sound, now_us);
  }
  if (!whole(*r)) put_back(*r, now_us);
  return why;
}

void HeldRows::let_go(std::int32_t id, std::uint64_t now_us) noexcept {
  if (Row* const r = row(id)) put_back(*r, now_us);
}

void HeldRows::let_go_all(std::uint64_t now_us) noexcept {
  ledger_.close_all(now_us);
  for (Row& r : rows_) r.open = false;
}

bool HeldRows::stands(std::int32_t id) const noexcept {
  if (id < 0) return false;
  const Row& r = rows_[static_cast<std::size_t>(id) % kMost];
  return r.id == id && r.open;  // a row that is no longer whole was let go in the very step that found it
}

void HeldRows::tick(std::uint64_t now_us) noexcept {
  ledger_.tick(now_us);
  for (Row& r : rows_) {
    if (r.open && !whole(r)) put_back(r, now_us);
  }
}

void HeldRows::stop(std::uint64_t now_us) noexcept {
  ledger_.stop(now_us);
  for (Row& r : rows_) r.open = false;
}

std::uint32_t HeldRows::held() const noexcept {
  return static_cast<std::uint32_t>(std::count_if(rows_.begin(), rows_.end(), [](const Row& r) { return r.open; }));
}

}  // namespace en::ledger
