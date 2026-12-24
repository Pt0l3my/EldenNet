#include "en/dk/flags.hpp"

#include <algorithm>
#include <cstddef>
#include <set>

#include "event_walk.hpp"
#include "flag_steps.hpp"

namespace en::dk {
namespace {

// Any other act on three numbers may be one that sets a flag: a caller sees its kind.
bool may_set(const Script::Step& s) noexcept {
  return known_to_set(s) || (s.bank == kActs && s.numbers.size() == 12 && !takes_range(s));
}

class FlagReader {
 public:
  FlagReader(std::span<const std::uint32_t> flags, const FlagLimits& limits, Work& work, FlagPlaces& out)
      : flags_(flags.begin(), flags.end()), limits_(limits), work_(work), out_(out) {
    flags_.erase(0);
  }

  [[nodiscard]] bool reads(const Script::Step& s) const noexcept { return takes_range(s) || may_set(s); }

  class Run {
   public:
    Run(FlagReader& to, const Script::Event& e, std::uint32_t slot) : to_(to), event_(e.number), slot_(slot) {
      to_.out_.own += to_.flags_.contains(event_ + slot_) ? 1 : 0;
    }
    void step(const Script::Step& s, std::size_t) {
      const bool range = takes_range(s), alone = known_to_set(s);
      const auto change = flag_change(s, event_, slot_);
      if (!change) {
        to_.out_.odd_ranges += range ? 1 : 0, to_.out_.odd += alone ? 1 : 0;
        return;
      }
      to_.out_.ranges += range ? 1 : 0, to_.out_.alone += alone ? 1 : 0;
      for (auto f = to_.flags_.lower_bound(change->first); f != to_.flags_.end() && *f <= change->last; ++f) {
        if (range && !to_.work_.spend(1)) return;
        to_.add({*f, event_, change->on, change->how, s.kind, change->first, change->last});
      }
    }
    void end() const noexcept {}

   private:
    FlagReader& to_;
    std::uint32_t event_, slot_;
  };

 private:
  void add(const FlagPlace& p) {
    if (seen_.contains(p)) return;
    if (out_.places.size() >= limits_.max_places) {
      out_.cut_short = true;
      return;
    }
    seen_.insert(p);
    out_.places.push_back(p);
  }

  std::set<std::uint32_t> flags_;
  const FlagLimits& limits_;
  Work& work_;
  FlagPlaces& out_;
  std::set<FlagPlace> seen_;
};

}  // namespace

FlagPlaces find_flag_places(const Script& script, const Script* shared, std::span<const std::uint32_t> flags,
                            const FlagLimits& limits) {
  FlagPlaces out;
  Work work(limits.max_work, out);
  FlagReader reader(flags, limits, work, out);
  EventWalk(script, shared, limits.max_depth, work, reader, out).all();
  return out;
}

}  // namespace en::dk
