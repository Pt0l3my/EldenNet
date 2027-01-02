#include "en/shell/sale.hpp"

#include <algorithm>
#include <tuple>

namespace en::shell {
namespace {

std::tuple<proto::ItemKind, std::uint32_t> key(const proto::WareThing& w) noexcept { return {w.kind, w.number}; }

}  // namespace

std::string_view to_string(SaleEnd e) noexcept {
  switch (e) {
    case SaleEnd::Sold: return "sold";
    case SaleEnd::Short: return "short";
    case SaleEnd::Wrong: return "wrong";
    case SaleEnd::Nothing: return "nothing";
    case SaleEnd::Untold: return "untold";
  }
  return "unknown";
}

std::vector<SaleProof::Many> SaleProof::counted(std::span<const Carried> all) {
  std::vector<Many> out;
  out.reserve(all.size());
  for (const Carried& c : all) out.push_back(Many{c.ware, c.many});
  std::ranges::sort(out, {}, [](const Many& m) { return key(m.ware); });
  std::size_t kept = 0;
  for (std::size_t i = 0; i < out.size(); ++i) {
    if (kept != 0 && out[kept - 1].ware == out[i].ware) {
      out[kept - 1].many += out[i].many;
    } else {
      out[kept++] = out[i];
    }
  }
  out.resize(kept);
  return out;
}

bool SaleProof::begin(std::span<const Carried> before, const proto::WareThing& ware, std::uint32_t sum,
                      std::uint32_t runes) {
  if (busy() || spoiled_ || sum == 0) return false;
  const auto stands = std::ranges::count_if(before, [&](const Carried& c) { return c.ware == ware && c.many != 0; });
  const auto it = std::ranges::find_if(before, [&](const Carried& c) { return c.ware == ware && c.many != 0; });
  if (stands != 1 || it->many < 2) return false;
  before_ = counted(before);
  ware_ = ware;
  sum_ = sum;
  runes_ = runes;
  chosen_ms_.reset();
  says_ = Says::Nothing;
  return true;
}

void SaleProof::chosen(std::uint64_t now_ms) {
  if (busy() && !chosen_ms_) chosen_ms_ = now_ms;
}

SaleProof::Says SaleProof::against_before(std::span<const Carried> now) const {
  const std::vector<Many> all = counted(now);
  Says says = Says::AsBefore;
  for (const Many& was : before_) {
    const auto at = std::ranges::lower_bound(all, key(was.ware), {}, [](const Many& m) { return key(m.ware); });
    const std::uint64_t is = at != all.end() && at->ware == was.ware ? at->many : 0;
    if (is >= was.many) continue;
    if (was.ware != *ware_ || was.many - is != 1) return Says::Wrong;
    says = Says::OneFewer;
  }
  return says;
}

std::optional<SaleEnd> SaleProof::ended(SaleEnd e) {
  spoiled_ = spoiled_ || e == SaleEnd::Short || e == SaleEnd::Wrong;
  stop();
  return e;
}

std::optional<SaleEnd> SaleProof::list(std::span<const Carried> now, std::uint64_t begun_ms,
                                       std::optional<std::uint32_t> runes, std::uint64_t now_ms) {
  if (busy() && chosen_ms_ && begun_ms >= *chosen_ms_) {
    const Says says = against_before(now);
    if (says == Says::Wrong && says_ == Says::Wrong) return ended(SaleEnd::Wrong);
    // As it was, and so soon after the choice, it may still change.
    says_ = says == Says::AsBefore && begun_ms < *chosen_ms_ + kSaleSettledMs ? Says::Nothing : says;
  }
  return tick(runes, now_ms);
}

std::optional<SaleEnd> SaleProof::tick(std::optional<std::uint32_t> runes, std::uint64_t now_ms) {
  if (!busy() || !chosen_ms_) return std::nullopt;
  const bool paid = runes && *runes >= runes_ && *runes - runes_ >= sum_;
  if (says_ == Says::OneFewer && paid) return ended(SaleEnd::Sold);
  if (now_ms < *chosen_ms_ + kSaleMs) return std::nullopt;
  switch (says_) {
    case Says::OneFewer: return ended(runes ? SaleEnd::Short : SaleEnd::Sold);  // the list has said it
    case Says::Wrong: return ended(SaleEnd::Wrong);
    case Says::AsBefore: return ended(SaleEnd::Nothing);
    case Says::Nothing: break;
  }
  return ended(SaleEnd::Untold);
}

PagePlaces page_places(std::span<const std::uint32_t> numbers, std::span<const std::uint32_t> sorts,
                       std::uint32_t across) {
  PagePlaces out;
  if (across == 0 || numbers.size() != sorts.size()) return out;
  out.of.reserve(numbers.size());
  for (std::size_t i = 0; i < numbers.size(); ++i) {
    if (i != 0 && sorts[i] != sorts[i - 1]) {
      while (out.numbers.size() % across != 0) out.numbers.push_back(0);
    }
    out.of.push_back(static_cast<std::uint32_t>(out.numbers.size()));
    out.numbers.push_back(numbers[i]);
  }
  return out;
}

}  // namespace en::shell
