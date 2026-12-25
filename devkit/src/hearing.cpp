#include "hearing.hpp"

#include <algorithm>
#include <map>

namespace en::dk {

void Hearing::take_in(Asked& into, std::span<const std::uint32_t> more) const {
  auto others = static_cast<std::size_t>(std::count_if(into.begin(), into.end(), [&](auto f) { return counts(f); }));
  for (const std::uint32_t flag : more) {
    const auto at = std::lower_bound(into.begin(), into.end(), flag);
    if ((at != into.end() && *at == flag) || (counts(flag) && others > most_)) continue;
    others += counts(flag) ? 1 : 0;
    into.insert(at, flag);
  }
}

Hearing::Told Hearing::tell(const Ways& ways, const Asked& asked, bool whole) const {
  std::map<std::uint32_t, FlagAsk> asks;
  if (whole || ways.vague()) {
    for (const std::uint32_t flag : asked) asks.emplace(flag, FlagAsk{flag, 0, 0});
  }
  for (std::size_t w = 0; w < ways.each().size(); ++w) {
    for (const Need& n : ways.each()[w]) {
      FlagAsk& ask = asks.emplace(n.flag, FlagAsk{n.flag, 0, 0}).first->second;
      (n.set ? ask.set : ask.clear) |= 1u << w;
    }
  }
  static_assert(Ways::kMostWays <= 32);
  Told out;
  std::size_t count = 0;
  for (const auto& [flag, ask] : asks) count += counts(flag) ? 1 : 0;
  out.too_many = count > most_;
  if (out.too_many) return out;
  out.ways = ways.vague() ? 0 : static_cast<std::uint32_t>(ways.each().size());
  for (const auto& [flag, ask] : asks) out.asks.push_back(ask);
  return out;
}

}  // namespace en::dk
