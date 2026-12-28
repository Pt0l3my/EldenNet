#pragma once
// What next.cpp and choices.cpp share: a question about a talk, turned into what a run through its script goes by.
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "en/dk/talk_leads.hpp"

namespace en::dk::child {

template <class To>
std::optional<To> fits(std::int64_t n) noexcept {
  if (n < static_cast<std::int64_t>(std::numeric_limits<To>::min()) ||
      n > static_cast<std::int64_t>(std::numeric_limits<To>::max())) {
    return std::nullopt;
  }
  return static_cast<To>(n);
}

inline bool has(const std::vector<std::uint32_t>& rising, std::uint32_t n) {
  return std::binary_search(rising.begin(), rising.end(), n);
}

// The flags as the asker told them, and the two that never change. `q` has to live as long as what comes back.
template <class Asked>
auto flags_of(const Asked& q) {
  return [&q](std::uint32_t flag) -> std::optional<bool> {
    if (has(q.on, flag)) return true;
    if (has(q.off, flag)) return false;
    if (flag == kFlagAlwaysOff || flag == kFlagAlwaysOn) return flag == kFlagAlwaysOn;
    return std::nullopt;
  };
}

}  // namespace en::dk::child
