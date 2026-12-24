#include "en/dk/switches.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>

#include "event_flow.hpp"
#include "event_walk.hpp"
#include "little.hpp"

namespace en::dk {
namespace {

// The game's numbers for the step that switches a body: a lead, as BodySwitches says.
constexpr std::uint32_t kBodies = 2004, kSwitch = 5;

bool is_switch(const Script::Step& s) noexcept { return s.bank == kBodies && s.kind == kSwitch; }

BodySwitch::Ask ask_of(const Ways& ways, std::uint32_t flag) {
  BodySwitch::Ask out{flag, 0, 0};
  for (std::size_t w = 0; w < ways.each().size(); ++w) {
    for (const Need& n : ways.each()[w]) {
      if (n.flag == flag) (n.set ? out.set : out.clear) |= 1u << w;
    }
  }
  return out;
}
static_assert(Ways::kMostWays <= 32);

class SwitchReader {
 public:
  SwitchReader(std::span<const std::uint32_t> bodies, const SwitchLimits& limits, Work& work, BodySwitches& out)
      : bodies_(bodies.begin(), bodies.end()), limits_(limits), work_(work), out_(out) {
    bodies_.erase(0);
  }

  [[nodiscard]] bool reads(const Script::Step& s) const noexcept { return is_switch(s) || EventFlow::reads(s); }

  class Run {
   public:
    Run(SwitchReader& to, const Script::Event& e, std::uint32_t slot)
        : to_(to), starter_(std::exchange(to.running_, this)), event_(e.number),
          flow_(e.number, slot, e.steps, starter_ != nullptr ? starter_->flow_.least_after() : BodySwitch::After::Nothing,
                to.limits_.max_asks) {}
    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;
    ~Run() { to_.running_ = starter_; }

    void step(const Script::Step& s, std::size_t i) {
      const std::uint64_t before = flow_.work;
      flow_.come_to(i);
      if (is_switch(s)) {
        body(s);
      } else {
        flow_.step(s, i);
      }
      to_.work_.spend(flow_.work - before);
    }
    void end() {
      flow_.end();
      to_.out_.jumps += flow_.jumps, to_.out_.lost_jumps += flow_.lost_jumps, to_.out_.odd += flow_.odd;
      to_.out_.passed_over += flow_.passed_over;
    }

   private:
    void body(const Script::Step& s) {
      if (s.numbers.size() != 8 || little::u8(s.numbers, 4) > 1) {
        ++to_.out_.odd;
        return;
      }
      ++to_.out_.steps;
      if (!flow_.reached()) {
        ++to_.out_.unreached;
        return;
      }
      BodySwitch out;
      out.body = little::u32(s.numbers, 0);
      if (!to_.bodies_.contains(out.body)) return;
      out.event = event_, out.on = little::u8(s.numbers, 4) == 1, out.after = flow_.after();
      out.too_many = flow_.asked().size() > to_.limits_.max_asks;
      if (!out.too_many) {
        out.ways = flow_.ways().vague() ? 0 : static_cast<std::uint32_t>(flow_.ways().each().size());
        for (const std::uint32_t flag : flow_.asked()) {
          out.asks.push_back(out.ways == 0 ? BodySwitch::Ask{flag, 0, 0} : ask_of(flow_.ways(), flag));
        }
      }
      to_.add(std::move(out));
    }

    SwitchReader& to_;
    Run* starter_;
    std::uint32_t event_;
    EventFlow flow_;
  };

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
  Work& work_;
  BodySwitches& out_;
  std::set<BodySwitch> seen_;
  Run* running_ = nullptr;
};

}  // namespace

BodySwitches find_switches(const Script& script, const Script* shared, std::span<const std::uint32_t> bodies,
                           const SwitchLimits& limits) {
  BodySwitches out;
  Work work(limits.max_work, out);
  SwitchReader reader(bodies, limits, work, out);
  EventWalk(script, shared, limits.max_depth, work, reader, out).all();
  return out;
}

}  // namespace en::dk
