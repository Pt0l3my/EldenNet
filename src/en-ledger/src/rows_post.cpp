#include "en/ledger/rows_post.hpp"

#include <algorithm>

namespace en::ledger {

bool RowsPost::give(const Mutes& mutes) noexcept {
  if (orders_.stop || any_ || orders_.mutes.longest != 0) return false;
  if (mutes.longest == 0 || mutes.longest > kMostSound || mutes.shorter > kMostSound) return false;
  orders_.mutes = mutes;
  return true;
}

bool RowsPost::given(std::uint32_t sound) const noexcept {
  return sound != 0 && (sound == orders_.mutes.longest || sound == orders_.mutes.shorter);
}

// Let go by the caller, or known to be over. What the thread still has of it, it puts back before it takes the next.
bool RowsPost::free(std::size_t k) const noexcept {
  const Order& o = orders_.rows[k];
  return o.id < 0 || o.out || (outcome_.rows[k].id == o.id && !outcome_.rows[k].held);
}

// A number is the row's place here and how often the place was taken before.
std::int32_t RowsPost::hold(const RowPlace& row, std::uint32_t sound) noexcept {
  if (orders_.stop) return static_cast<std::int32_t>(No::Stopped);
  if (!given(sound)) return static_cast<std::int32_t>(No::Unknown);
  for (std::size_t k = 0; k < kMost; ++k) {
    if (!free(k)) continue;
    Order& o = orders_.rows[k];
    constexpr auto kAll = static_cast<std::int32_t>(kMost);
    const std::int32_t id = o.id < 0 || o.id > INT32_MAX - kAll ? static_cast<std::int32_t>(k) : o.id + kAll;
    o = {id, sound, 0, false, row};
    any_ = true;
    return id;
  }
  return static_cast<std::int32_t>(No::Full);
}

std::int32_t RowsPost::change(std::int32_t id, std::uint32_t sound) noexcept {
  if (orders_.stop) return static_cast<std::int32_t>(No::Stopped);
  if (row(id).at == RowNow::At::Gone || !given(sound)) return static_cast<std::int32_t>(No::Unknown);
  Order& o = orders_.rows[static_cast<std::size_t>(id) % kMost];
  o.sound = sound;
  ++o.turn;
  return 0;
}

void RowsPost::let_go(std::int32_t id) noexcept {
  if (id < 0) return;
  Order& o = orders_.rows[static_cast<std::size_t>(id) % kMost];
  if (o.id == id) o.out = true;
}

void RowsPost::let_go_all() noexcept {
  for (Order& o : orders_.rows) o.out = true;
}

void RowsPost::stop() noexcept {
  orders_.stop = true;
  let_go_all();
}

RowNow RowsPost::row(std::int32_t id) const noexcept {
  if (id < 0) return {};
  const Order& o = orders_.rows[static_cast<std::size_t>(id) % kMost];
  if (o.id != id || o.out) return {};
  const Outcome::Row& is = outcome_.rows[static_cast<std::size_t>(id) % kMost];
  if (is.id != id) return {RowNow::At::Asked, 0, 1};
  if (!is.held) return {};
  return {RowNow::At::Held, is.sound, is.turn != o.turn ? 1u : 0u};
}

// Whether there was an order to carry out.
bool RowsWork::one(const RowsPost::Orders& orders, std::uint64_t now_us) noexcept {
  for (std::size_t k = 0; k < mine_.size(); ++k) {
    Row& is = mine_[k];
    if (is.in_rows < 0 || (orders.rows[k].id == is.id && !orders.rows[k].out)) continue;
    rows_.let_go(is.in_rows, now_us);
    is.in_rows = -1;
    return true;
  }
  for (std::size_t k = 0; k < mine_.size(); ++k) {
    Row& is = mine_[k];
    const RowsPost::Order& o = orders.rows[k];
    if (o.id < 0 || o.out) continue;
    if (o.id != is.id) {
      is = {o.id, rows_.hold(o.row, o.sound, now_us), o.sound, o.turn};
      return true;
    }
    if (is.in_rows >= 0 && o.turn != is.turn) {
      if (rows_.exchange(is.in_rows, o.sound, now_us) == 0) is.sound = o.sound;
      is.turn = o.turn;
      return true;
    }
  }
  return false;
}

RowsPost::Outcome RowsWork::step(const RowsPost::Orders& orders, std::uint64_t now_us) noexcept {
  if (orders.mutes.longest != 0) (void)rows_.give(orders.mutes);  // taken the first time alone
  if (orders.heard_us != 0) rows_.heard(orders.heard_us);
  if (orders.stop && !rows_.stopped()) rows_.stop(now_us);
  RowsPost::Outcome out;
  out.more = one(orders, now_us);
  rows_.tick(now_us);
  for (std::size_t k = 0; k < mine_.size(); ++k) {
    Row& is = mine_[k];
    if (is.in_rows >= 0 && !rows_.stands(is.in_rows)) is.in_rows = -1;
    out.rows[k] = {is.id, is.in_rows >= 0, is.in_rows >= 0 ? is.sound : 0, is.turn};
  }
  out.held = rows_.held();
  out.count = rows_.count();
  out.ended = rows_.places().ended();
  return out;
}

}  // namespace en::ledger
