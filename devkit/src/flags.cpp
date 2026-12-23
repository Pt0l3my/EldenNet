#include "en/dk/flags.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>

#include "event_walk.hpp"
#include "flag_steps.hpp"

namespace en::dk {
namespace {

// Leads, as FlagPlaces says.
constexpr std::uint32_t kPickOne = 17, kRange = 22, kRangeForAll = 63;

bool takes_range(const Script::Step& s) noexcept {
  return s.bank == kActs && (s.kind == kPickOne || s.kind == kRange || s.kind == kRangeForAll);
}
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
      if (takes_range(s)) {
        range(s);
      } else {
        alone(s);
      }
    }
    void end() const noexcept {}

   private:
    void alone(const Script::Step& s) {
      const auto set = flag_step(s);
      if (!set) {
        to_.out_.odd += known_to_set(s) ? 1 : 0;
        return;
      }
      to_.out_.alone += known_to_set(s) ? 1 : 0;
      const std::uint32_t flag = set->of == FlagStep::Of::Number  ? set->number
                                 : set->of == FlagStep::Of::Event ? event_
                                                                  : event_ + slot_;
      if (to_.flags_.contains(flag)) to_.add({flag, event_, set->on, FlagPlace::How::Alone, s.kind, flag, flag});
    }
    void range(const Script::Step& s) {
      const bool whole = s.numbers.size() == 12;
      const std::uint32_t first = whole ? little::u32(s.numbers, 0) : 0, last = whole ? little::u32(s.numbers, 4) : 0;
      if (!whole || first > last || little::u8(s.numbers, 8) > 1) {
        ++to_.out_.odd_ranges;
        return;
      }
      ++to_.out_.ranges;
      const auto how = s.kind == kPickOne ? FlagPlace::How::OneOfRange : FlagPlace::How::Range;
      for (auto f = to_.flags_.lower_bound(first); f != to_.flags_.end() && *f <= last; ++f) {
        if (!to_.work_.spend(1)) return;
        to_.add({*f, event_, little::u8(s.numbers, 8) == 1, how, s.kind, first, last});
      }
    }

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
