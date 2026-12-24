#pragma once
// Goes through a script's events (event_walk.hpp) and follows each from step to step (event_flow.hpp). What is looked
// for is the Search's:
//   bool takes(const Script::Step&)                    whether a step is one of those looked for
//   void take(step, event, slot, const EventFlow&)     one of them, that some way leads to, with what leads there
//   bool laid_out(const Script::Step&)                 whether its numbers are as they should be; if not, it is odd
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "en/dk/script.hpp"
#include "en/dk/walked.hpp"
#include "event_flow.hpp"
#include "event_walk.hpp"

namespace en::dk {

template <class Search>
class Follow {
 public:
  Follow(Search& search, const Hearing& hearing, Work& work, Followed& out)
      : search_(search), hearing_(hearing), work_(work), out_(out) {}

  [[nodiscard]] bool reads(const Script::Step& s) const noexcept { return search_.takes(s) || EventFlow::reads(s); }

  class Run {
   public:
    Run(Follow& to, const Script::Event& e, std::uint32_t slot)
        : to_(to),
          starter_(std::exchange(to.running_, this)),
          event_(e.number),
          slot_(slot),
          flow_(e.number, slot, e.steps, starter_ != nullptr ? starter_->flow_.least_after() : After::Nothing,
                to.hearing_) {}
    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;
    ~Run() { to_.running_ = starter_; }

    void step(const Script::Step& s, std::size_t i) {
      const std::uint64_t before = flow_.work;
      flow_.come_to(i);
      if (!to_.search_.takes(s)) {
        flow_.step(s, i);
      } else if (!to_.search_.laid_out(s)) {
        ++to_.out_.odd;
      } else {
        ++to_.out_.steps;
        if (flow_.reached()) {
          to_.search_.take(s, event_, slot_, flow_);
        } else {
          ++to_.out_.unreached;
        }
      }
      to_.work_.spend(flow_.work - before);
    }
    void end() {
      flow_.end();
      to_.out_.jumps += flow_.jumps, to_.out_.lost_jumps += flow_.lost_jumps, to_.out_.odd += flow_.odd;
      to_.out_.passed_over += flow_.passed_over;
    }

   private:
    Follow& to_;
    Run* starter_;
    std::uint32_t event_, slot_;
    EventFlow flow_;
  };

 private:
  Search& search_;
  const Hearing& hearing_;
  Work& work_;
  Followed& out_;
  Run* running_ = nullptr;
};

}  // namespace en::dk
