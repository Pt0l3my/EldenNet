#pragma once
// The states of each machine of a talk script in an order to go through them once: each after all that lead to it, but for
// those that lead back.
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

#include "en/dk/talk.hpp"

namespace en::dk {

struct TalkOrder {
  std::vector<std::uint32_t> states;            // in talk.states()
  std::map<std::uint32_t, std::uint32_t> turn;  // of a state, its place in `states`
};

// `spend` pays for looking at so many branches; when it says no, or branches lie deeper than `max_depth`, `cut_short` is
// set and what was found until then counts.
[[nodiscard]] TalkOrder order_of(const Talk& talk, std::uint32_t machine, std::uint32_t max_depth,
                                 const std::function<bool(std::uint64_t)>& spend, bool& cut_short);

}  // namespace en::dk
