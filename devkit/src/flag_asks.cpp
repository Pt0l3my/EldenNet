#include "en/dk/flag_asks.hpp"

#include <set>
#include <utility>

#include "event_follow.hpp"
#include "flag_steps.hpp"

namespace en::dk {
namespace {

class SetSearch {
 public:
  SetSearch(const std::set<std::uint32_t>& flags, const FlagSetLimits& limits, const Hearing& hearing, Work& work,
            FlagSets& out)
      : flags_(flags), limits_(limits), hearing_(hearing), work_(work), out_(out) {}

  static bool takes(const Script::Step& s) noexcept { return known_to_set(s) || takes_range(s); }
  static bool laid_out(const Script::Step& s) noexcept { return flag_change(s, 0, 0).has_value(); }
  void take(const Script::Step& s, std::uint32_t event, std::uint32_t slot, const EventFlow& flow) {
    const FlagChange change = *flag_change(s, event, slot);
    auto flag = flags_.lower_bound(change.first);
    if (flag == flags_.end() || *flag > change.last) return;
    Hearing::Told told = hearing_.tell(flow.ways(), flow.asked(), true);
    if (told.too_many) told = hearing_.tell(flow.ways(), flow.asked(), false);
    for (; flag != flags_.end() && *flag <= change.last; ++flag) {
      if (!work_.spend(1 + told.asks.size())) return;
      add({*flag, event, change.on, change.how, flow.after(), told.too_many, told.ways, told.asks});
    }
  }

 private:
  void add(FlagSet s) {
    if (seen_.contains(s)) return;
    if (out_.sets.size() >= limits_.max_sets) {
      out_.cut_short = true;
      return;
    }
    seen_.insert(s);
    out_.sets.push_back(std::move(s));
  }

  const std::set<std::uint32_t>& flags_;
  const FlagSetLimits& limits_;
  const Hearing& hearing_;
  Work& work_;
  FlagSets& out_;
  std::set<FlagSet> seen_;
};

}  // namespace

FlagSets find_flag_sets(const Script& script, const Script* shared, std::span<const std::uint32_t> flags,
                        const FlagSetLimits& limits) {
  FlagSets out;
  std::set<std::uint32_t> named(flags.begin(), flags.end());
  named.erase(0);
  Work work(limits.max_work, out);
  const Hearing hearing(limits.max_asks, &named);
  SetSearch search(named, limits, hearing, work, out);
  Follow follow(search, hearing, work, out);
  EventWalk(script, shared, limits.max_depth, work, follow, out).all();
  return out;
}

}  // namespace en::dk
