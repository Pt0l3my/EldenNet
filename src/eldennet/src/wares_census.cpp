// Where a thing's picture's number stands (wares_census.hpp).
#include "en/shell/wares_census.hpp"

#include <algorithm>
#include <limits>

namespace en::shell {

using proto::WaresAsk;
using proto::WaresTold;

void WaresCensus::told(const WaresTold& told) {
  if (now_ != Now::Rows || told.ref != ref_) return;
  if (told.what == WaresTold::What::Raw && told.got == WaresTold::Got::Read) {
    rows_.emplace_back(told.raw.begin(), told.raw.begin() + static_cast<std::ptrdiff_t>(told.bytes));
  }
  if (told.what != WaresTold::What::End) return;
  gather();
  now_ = Now::Gathered;
}

void WaresCensus::gather() {
  looks_.clear();
  at_ = 0;
  read_ = static_cast<std::uint32_t>(rows_.size());
  std::size_t bytes = rows_.empty() ? 0 : rows_.front().size();
  for (const auto& row : rows_) bytes = std::min(bytes, row.size());
  const std::uint32_t own = *places_[kind_];
  for (std::uint32_t at = 0; at + 2 <= bytes; at += 2) {
    Place p{at, 0, {}, std::nullopt};
    for (const auto& row : rows_) {
      const std::uint32_t n = std::to_integer<std::uint32_t>(row[at]) | std::to_integer<std::uint32_t>(row[at + 1]) << 8;
      if (n == 0 || n == 0xFFFF) continue;
      ++p.held;
      p.numbers.push_back(n);
    }
    std::ranges::sort(p.numbers);
    const auto [from, to] = std::ranges::unique(p.numbers);
    p.numbers.erase(from, to);
    const bool likely = p.held * 4 >= rows_.size() * 3 && p.numbers.size() >= kCensusLeast;
    if (likely || (at == own && !p.numbers.empty())) looks_.push_back(std::move(p));
  }
  rows_.clear();
}

void WaresCensus::found(std::uint32_t ref, std::optional<std::uint32_t> how_many) {
  if (now_ != Now::Numbers || ref != ref_ || at_ >= looks_.size()) return;
  now_ = Now::Gathered;
  if (!how_many && ++tries_ < kCensusTries) return;  // asked again
  tries_ = 0;
  looks_[at_].pictured = how_many;
  ++at_;
}

void WaresCensus::tell() {
  std::vector<const Place*> best;
  for (const Place& p : looks_) {
    if (p.pictured) best.push_back(&p);
  }
  // By the share that has a picture, and then by how many different ones there are.
  std::ranges::sort(best, [](const Place* a, const Place* b) {
    const std::uint64_t left = std::uint64_t{*a->pictured} * b->numbers.size();
    const std::uint64_t right = std::uint64_t{*b->pictured} * a->numbers.size();
    return left != right ? left > right : a->numbers.size() > b->numbers.size();
  });
  const std::uint32_t own = *places_[kind_];
  for (std::size_t i = 0; i < best.size(); ++i) {
    const Place& p = *best[i];
    if (i >= kCensusTold && p.at != own) continue;
    notes_.push_back({static_cast<proto::ItemKind>(kind_), p.at, read_, p.held,
                      static_cast<std::uint32_t>(p.numbers.size()), *p.pictured,
                      static_cast<std::uint32_t>(looks_.size()), p.at == own});
  }
  if (best.empty()) {
    notes_.push_back({static_cast<proto::ItemKind>(kind_), own, read_, 0, 0, 0, static_cast<std::uint32_t>(looks_.size()), true});
  }
}

bool WaresCensus::step() {
  if (now_ == Now::Gathered) {
    if (at_ < looks_.size()) {
      pictured_ask_ = PicturedAsk{++ref_, looks_[at_].numbers};
      now_ = Now::Numbers;
      return false;
    }
    tell();
    ++kind_;
    now_ = Now::Begin;
  }
  if (now_ == Now::Begin) {
    while (kind_ < places_.size() && !places_[kind_]) ++kind_;
    if (kind_ == places_.size()) {
      now_ = Now::Over;
      return true;
    }
    WaresAsk ask;
    ask.ref = ++ref_;
    ask.kind = WaresAsk::Kind::Rows;
    ask.thing = static_cast<proto::ItemKind>(kind_);
    ask.last = std::numeric_limits<std::uint32_t>::max();
    ask.number = kCensusRows;
    ask_ = ask;
    now_ = Now::Rows;
  }
  return now_ == Now::Over;
}

}  // namespace en::shell
