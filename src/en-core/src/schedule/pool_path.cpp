#include "en/core/pool_path.hpp"

#include <type_traits>
#include <variant>

#include "en/core/cards.hpp"

namespace en::core {

namespace {

// "{card}@{hash}/{variant}/": the prefix of every key of a card variant.
std::string variant_prefix(std::string_view card, std::string_view hash, std::string_view variant) {
  std::string out;
  out.reserve(card.size() + hash.size() + variant.size() + 3);
  out.append(card).append("@").append(hash).append("/").append(variant).append("/");
  return out;
}

}  // namespace

void PoolCache::fill(const proto::db::PoolRows& rows) {
  const std::string prefix = variant_prefix(rows.card, rows.card_hash, rows.variant);
  for (auto it = by_key_.lower_bound(prefix); it != by_key_.end() && it->first.starts_with(prefix);) {
    lines_held_ -= it->second.size();
    it = by_key_.erase(it);
  }
  for (const proto::db::PoolLineRow& row : rows.lines) {
    if (!row.key.starts_with(prefix)) continue;  // the store's range is the prefix's; never another variant's
    auto& lines = by_key_[row.key];
    if (lines.size() >= proto::db::kPoolKeyLines) continue;
    lines.push_back(LineRef{pool_line_id(row.id), row.text, true});
    ++lines_held_;
  }
}

std::span<const LineRef> PoolCache::lines(std::string_view key) const {
  const auto it = by_key_.find(key);
  if (it == by_key_.end()) return {};
  return it->second;
}

std::pair<std::string, std::span<const LineRef>> PoolCache::idle(std::string_view key) const {
  // The ctx is the last part: "{r}:{t}:{w}". Region names hold no ':' or '/', so the last two ':' split it.
  const std::size_t slash = key.rfind('/');
  const std::size_t w = key.rfind(':');
  const std::size_t t = w == std::string_view::npos || w == 0 ? std::string_view::npos : key.rfind(':', w - 1);
  if (slash == std::string_view::npos || t == std::string_view::npos || t < slash) return {std::string(key), {}};
  const std::string_view head = key.substr(0, t + 1);  // "...{r}:"
  const std::string_view time = key.substr(t + 1, w - t - 1);
  const std::string tries[3] = {std::string(key), std::string(head).append(time).append(":-"),
                                std::string(head).append("-:-")};
  for (std::size_t i = 0; i < 3; ++i) {
    if (i > 0 && tries[i] == tries[i - 1]) continue;  // the key was already {r}:{t}:- or {r}:-:-
    if (const auto found = lines(tries[i]); !found.empty()) return {tries[i], found};
  }
  return {std::string(key), {}};
}

void PoolCache::clear() noexcept {
  by_key_.clear();
  lines_held_ = 0;
}

void PoolPath::attach(bool pools) noexcept {
  attached_ = pools;
  if (!pools) {
    drop_queue();
    return;
  }
  if (!retired_ && !cards_.empty()) retire_all();
}

void PoolPath::set_cards(std::span<const Card> cards) {
  cache_.clear();
  asked_.clear();
  cards_.clear();
  cards_.reserve(cards.size());
  for (const Card& c : cards) cards_.emplace_back(c.id, c.hash);
  retired_ = false;
  if (attached_ && !off_) retire_all();
}

void PoolPath::saw(const Card& card, std::string_view variant) {
  if (!attached_ || off_ || variant.empty()) return;
  std::string what = variant_prefix(card.id, card.hash, variant);
  what.pop_back();  // "{card}@{hash}/{variant}"
  if (asked_.contains(what)) return;
  asked_.insert(what);
  send(proto::db::PoolQuery{card.id, card.hash, std::string(variant)}, std::move(what));
}

bool PoolPath::on_result(const proto::DbResult& r) {
  const auto it = in_flight_.find(r.seq);
  if (it == in_flight_.end()) return false;
  in_flight_.erase(it);
  std::visit(
      [&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, proto::db::PoolRows>) {
          cache_.fill(v);
          ++answered_;
        } else if constexpr (std::is_same_v<T, proto::db::PoolsOff>) {
          off_ = v.cause;
          drop_queue();
        } else if constexpr (std::is_same_v<T, proto::db::Failed>) {
          // No pools file (NotOpen) is off for the session; a request's own fault (Invalid, Busy) is not, and the
          // variant it asked for serves its seeds until the next content load or session.
          if (v.fault == proto::db::Fault::NotOpen || v.fault == proto::db::Fault::TooNew) {
            off_ = v.fault;
            drop_queue();
          }
        }
      },
      r.result);
  return true;
}

void PoolPath::pump(std::vector<proto::DbRequest>& out) {
  if (queue_.empty()) return;
  if (!attached_ || off_) {
    drop_queue();
    return;
  }
  for (auto& req : queue_) out.push_back(std::move(req));
  queue_.clear();
}

void PoolPath::send(proto::DbRequest::Op op, std::string what) {
  proto::DbRequest req;
  req.seq = seq_++;
  req.op = std::move(op);
  in_flight_.emplace(req.seq, std::move(what));
  queue_.push_back(std::move(req));
}

void PoolPath::drop_queue() noexcept {
  for (const proto::DbRequest& req : queue_) in_flight_.erase(req.seq);
  queue_.clear();
}

void PoolPath::retire_all() {
  retired_ = true;
  for (const auto& [id, hash] : cards_) send(proto::db::PoolRetire{id, hash}, std::string());
}

}  // namespace en::core
