#include "en/dk/switches.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>

#include "event_follow.hpp"
#include "little.hpp"

namespace en::dk {
namespace {

// The game's numbers for the step that switches a body: a lead, as BodySwitches says.
constexpr std::uint32_t kBodies = 2004, kSwitch = 5;

class SwitchSearch {
 public:
  SwitchSearch(std::span<const std::uint32_t> bodies, const SwitchLimits& limits, const Hearing& hearing,
               BodySwitches& out)
      : bodies_(bodies.begin(), bodies.end()), limits_(limits), hearing_(hearing), out_(out) {
    bodies_.erase(0);
  }

  static bool takes(const Script::Step& s) noexcept { return s.bank == kBodies && s.kind == kSwitch; }
  static bool laid_out(const Script::Step& s) noexcept {
    return s.numbers.size() == 8 && little::u8(s.numbers, 4) <= 1;
  }
  void take(const Script::Step& s, std::uint32_t event, std::uint32_t, const EventFlow& flow) {
    const std::uint32_t body = little::u32(s.numbers, 0);
    if (!bodies_.contains(body)) return;
    Hearing::Told told = hearing_.tell(flow.ways(), flow.asked(), true);
    if (told.ways == 0) {
      for (FlagAsk& a : told.asks) a.set = a.clear = 0;
    }
    add({body, event, little::u8(s.numbers, 4) == 1, flow.after(), told.too_many, told.ways, std::move(told.asks)});
  }

 private:
  void add(BodySwitch s) {
    if (seen_.contains(s)) return;
    if (out_.switches.size() >= limits_.max_switches) {
      out_.cut_short = true;
      return;
    }
    seen_.insert(s);
    out_.switches.push_back(std::move(s));
  }

  std::set<std::uint32_t> bodies_;
  const SwitchLimits& limits_;
  const Hearing& hearing_;
  BodySwitches& out_;
  std::set<BodySwitch> seen_;
};

}  // namespace

BodySwitches find_switches(const Script& script, const Script* shared, std::span<const std::uint32_t> bodies,
                           const SwitchLimits& limits) {
  BodySwitches out;
  Work work(limits.max_work, out);
  const Hearing hearing(limits.max_asks);
  SwitchSearch search(bodies, limits, hearing, out);
  Follow follow(search, hearing, work, out);
  EventWalk(script, shared, limits.max_depth, work, follow, out).all();
  return out;
}

}  // namespace en::dk
