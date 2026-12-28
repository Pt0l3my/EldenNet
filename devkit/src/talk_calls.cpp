#include "talk_calls.hpp"

#include <array>
#include <set>

namespace en::dk {
namespace {

constexpr std::int64_t kTop = 0x7fff'ffff;
constexpr std::array<std::int64_t (*)(std::int64_t), 4> kRules = {
    [](std::int64_t kind) { return kind; }, [](std::int64_t kind) { return kTop - kind; },
    [](std::int64_t kind) { return kTop + 1 - kind; }, [](std::int64_t kind) { return -kind; }};

}  // namespace

TalkMachines::TalkMachines(const Talk& talk) {
  for (std::uint32_t m = 0; m < talk.machines().size(); ++m) by_number_.emplace(talk.machines()[m].number, m);
  std::map<std::int32_t, std::uint32_t> kinds;
  for (const Talk::Call& c : talk.calls()) {
    if (c.bank == kTalkMachines) ++kinds[c.kind];
  }
  std::uint32_t most = 0;
  for (std::size_t r = 0; r < kRules.size(); ++r) {
    std::uint32_t found = 0;
    for (const auto& [kind, times] : kinds) found += by_number_.contains(kRules[r](kind)) ? times : 0;
    if (found > most) most = found, rule_ = r;
  }
  for (const auto& [kind, times] : kinds) calls_ += times;
  lost_ = calls_ - most;
}

std::optional<std::uint32_t> TalkMachines::of(const Talk::Call& c) const {
  if (c.bank != kTalkMachines) return std::nullopt;
  const auto at = by_number_.find(kRules[rule_](c.kind));
  return at == by_number_.end() ? std::nullopt : std::optional(at->second);
}

std::optional<std::uint32_t> TalkMachines::numbered(std::int64_t number) const {
  const auto at = by_number_.find(number);
  return at == by_number_.end() ? std::nullopt : std::optional(at->second);
}

std::optional<std::uint32_t> first_machine(const Talk& talk, const TalkMachines& machines) {
  const auto& all = talk.machines();
  std::set<std::uint32_t> called;
  for (const Talk::Call& c : talk.calls()) {
    if (const auto m = machines.of(c)) called.insert(*m);
  }
  for (std::uint32_t m = 0; m < all.size(); ++m) {
    if (!called.contains(m) && all[m].states.count != 0) return m;
  }
  return all.empty() || all[0].states.count == 0 ? std::nullopt : std::optional<std::uint32_t>(0);
}

}  // namespace en::dk
