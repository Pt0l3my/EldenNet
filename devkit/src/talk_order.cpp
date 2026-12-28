#include "talk_order.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>

namespace en::dk {
namespace {

struct Look {
  const Talk& talk;
  std::uint32_t max_depth;
  const std::function<bool(std::uint64_t)>& spend;
  bool& cut_short;

  // The states that a branch leads to, and those within it.
  void leads_to(const Talk::Range& branches, std::uint32_t depth, std::vector<std::uint32_t>& to) const {
    if (depth > max_depth || !spend(branches.count)) {
      cut_short = true;
      return;
    }
    for (std::uint32_t i = 0; i < branches.count; ++i) {
      const Talk::Branch& b = talk.branches()[talk.ways_on()[branches.first + i]];
      if (b.within.count != 0) leads_to(b.within, depth + 1, to);
      if (b.to != Talk::kNone) to.push_back(b.to);
    }
  }
};

}  // namespace

TalkOrder order_of(const Talk& talk, std::uint32_t machine, std::uint32_t max_depth,
                   const std::function<bool(std::uint64_t)>& spend, bool& cut_short) {
  const Talk::Machine& m = talk.machines()[machine];
  TalkOrder order;
  if (m.states.count == 0) return order;
  const Look look{talk, max_depth, spend, cut_short};
  struct At {
    std::uint32_t state;
    std::vector<std::uint32_t> to;
    std::size_t next = 0;
  };
  std::vector<At> path;
  std::set<std::uint32_t> been;
  const auto enter = [&](std::uint32_t state) {
    if (state < m.states.first || state - m.states.first >= m.states.count || !been.insert(state).second) return;
    At at{state, {}, 0};
    look.leads_to(talk.states()[state].branches, 0, at.to);
    path.push_back(std::move(at));
  };
  enter(m.begins);
  while (!path.empty()) {
    At& at = path.back();
    if (at.next < at.to.size()) {
      enter(at.to[at.next++]);  // and `at` may have moved
    } else {
      order.states.push_back(at.state);
      path.pop_back();
    }
  }
  std::reverse(order.states.begin(), order.states.end());
  for (const std::uint32_t s : order.states) order.turn.emplace(s, static_cast<std::uint32_t>(order.turn.size()));
  return order;
}

}  // namespace en::dk
