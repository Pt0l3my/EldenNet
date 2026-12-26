#pragma once
// Which of many are looked at when all would take too long.
#include <algorithm>
#include <cstdint>
#include <vector>

namespace en::dk {

// `most` of `all`, spread evenly: their places, the lowest first.
[[nodiscard]] inline std::vector<std::uint32_t> spread(std::uint32_t all, std::uint32_t most) {
  std::vector<std::uint32_t> out(std::min(all, most));
  for (std::uint32_t i = 0; i < out.size(); ++i) {
    out[i] = static_cast<std::uint32_t>(std::uint64_t{i} * all / out.size());
  }
  return out;
}

}  // namespace en::dk
