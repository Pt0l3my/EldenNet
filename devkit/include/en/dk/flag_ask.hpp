#pragma once
// A flag that a script asks on the way to a step (0013 §15.11, §16): on which of the ways that lead there it has to be
// set, and on which clear, the bit n for the way n. Neither on any: it is asked, and the step can be reached either
// way.
#include <compare>
#include <cstdint>

namespace en::dk {

struct FlagAsk {
  std::uint32_t flag = 0;
  std::uint32_t set = 0, clear = 0;
  friend constexpr auto operator<=>(const FlagAsk&, const FlagAsk&) = default;
};

}  // namespace en::dk
