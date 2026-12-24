#include "event_flow.hpp"

#include <algorithm>
#include <utility>

#include "little.hpp"

namespace en::dk {
namespace {

using After = BodySwitch::After;
using little::u32;
using little::u8;

// Leads, all of them. The game's numbers for: the conditions, which stand below these; the steps that go by a group of
// conditions; those that let time pass; those that go by a flag; and the labels.
constexpr std::uint32_t kConditionsEnd = 1000, kByGroup = 1000, kTime = 1001, kByFlag = 1003, kLabels = 1014;
constexpr std::uint32_t kGroups = 0, kFlags = 3;  // conditions: of another group, of flags
// The kinds of the steps that go by something: 0 waits for it, an odd one leaves out the next steps, an even one ends the
// event, and from 101 on an odd one goes to a label.
constexpr std::uint32_t kGoTo = 101, kGoToEnd = 200;
// Every one of a range of flags set, every one clear, one clear, one set.
constexpr std::uint32_t kAllSet = 0, kAllClear = 1, kOneSet = 3;  // and 2: one is clear

bool leaves_out(std::uint32_t kind) noexcept { return kind < kGoTo && kind % 2 == 1; }
bool ends(std::uint32_t kind) noexcept { return kind != 0 && kind < kGoTo && kind % 2 == 0; }
bool goes(std::uint32_t kind) noexcept { return kind >= kGoTo && kind < kGoToEnd && kind % 2 == 1; }

template <class T>
void take_in(std::vector<T>& into, const T& what, std::size_t most) {
  const auto at = std::lower_bound(into.begin(), into.end(), what);
  if ((at == into.end() || *at != what) && into.size() <= most) into.insert(at, what);
}

}  // namespace

EventFlow::EventFlow(std::uint32_t event, std::uint32_t slot, std::uint32_t steps, After after, std::size_t most_flags)
    : event_(event), slot_(slot), steps_(steps), most_flags_(most_flags) {
  here_.ways = Ways::free();
  here_.after = after;
}

bool EventFlow::reads(const Script::Step& s) noexcept { return s.bank <= kLabels; }

After EventFlow::least_after() const noexcept {
  After least = After::Something;
  bool any = false;
  const auto look = [&](const State& s) {
    if (s.ways.any()) least = std::min(least, s.after), any = true;
  };
  look(here_);
  for (const auto& [i, s] : ahead_) look(s);
  for (const auto& [label, s] : labelled_) look(s);
  return any ? least : After::Nothing;
}

void EventFlow::meet(State& at, const State& with) {
  if (!with.ways.any()) return;
  if (!at.ways.any()) {
    at = with;
    return;
  }
  work += (at.ways.each().size() + 1) * (with.ways.each().size() + 1);
  at.ways.join(with.ways);
  at.after = std::min(at.after, with.after);
  for (const std::uint32_t flag : with.asked) take_in(at.asked, flag, most_flags_);
  // A group is what the one way has put in it, or the other. Of one that only one of them has filled nothing is known.
  const auto mix = [this](Groups& a, const Groups& b) {
    for (auto& [number, g] : a) {
      const auto other = b.find(number);
      g.meet(other != b.end() ? other->second : Condition{});
      work += g.size();
    }
    for (const auto& [number, g] : b) a.try_emplace(number);
  };
  mix(at.groups, with.groups);
  mix(at.waited_for, with.waited_for);
}

void EventFlow::come_to(std::size_t i) {
  while (!ahead_.empty() && ahead_.begin()->first <= i) {
    meet(here_, ahead_.begin()->second);
    ahead_.erase(ahead_.begin());
  }
}

void EventFlow::end() {
  for (const auto& [label, jumps_there] : looking_) lost_jumps += jumps_there;
}

Condition EventFlow::group(const Groups& in, int number, bool holds) {
  const auto at = in.find(number);
  if (at == in.end()) return {};  // nothing was put in it
  return holds ? at->second : at->second.turned();
}

void EventFlow::wait(const Condition& c) {
  work += here_.ways.each().size() * (c.yes.each().size() + 1);
  here_.ways.wait();
  here_.ways = here_.ways.both(c.yes);
  here_.after = After::Something;
  here_.waited_for = std::exchange(here_.groups, {});
}

void EventFlow::put(int number, const Condition& c) {
  if (number == 0) return wait(c);
  Condition& g = here_.groups.try_emplace(number, Condition::nothing(number > 0)).first->second;
  work += (g.size() + 1) * (c.size() + 1);
  g.add(c, number > 0);
}

void EventFlow::jump(const Jump& to, std::size_t i, const std::optional<Condition>& when) {
  ++jumps;
  State there = here_;
  if (when) {
    work += here_.ways.each().size() * (when->size() + 1);
    there.ways = here_.ways.both(when->yes);
    here_.ways = here_.ways.both(when->no);
  } else {
    here_.ways = Ways::none();
  }
  switch (to.to) {
    case Jump::To::End:
      return;
    case Jump::To::Ahead:
      if (to.where > steps_ - i - 1) {
        ++lost_jumps;
      } else {
        meet(ahead_[i + 1 + to.where], there);
      }
      return;
    case Jump::To::Label:
      ++looking_[to.where];
      meet(labelled_[to.where], there);
      return;
  }
}

// One flag: whether it has to be set, whose number it is, and the number, at these places in the step's numbers.
std::optional<Condition> EventFlow::flag_of(const Script::Step& s, std::size_t set, std::size_t of, std::size_t number) {
  if (s.numbers.size() < number + 4) return std::nullopt;
  const std::uint32_t want = u8(s.numbers, set), whose = u8(s.numbers, of);
  if (want > 2 || whose > 2) return std::nullopt;
  const std::uint32_t flag = whose == 0 ? u32(s.numbers, number) : whose == 1 ? event_ : event_ + slot_;
  if (flag == 0) return Condition{};
  take_in(here_.asked, flag, most_flags_);
  return want < 2 ? Condition::of(flag, want == 1) : Condition{};  // 2: whether it changes, so either way may be
}

// A range of flags: how they are asked, whose they are, and the first and the last one.
std::optional<Condition> EventFlow::flags_of(const Script::Step& s, std::size_t how, std::size_t of) {
  if (s.numbers.size() != 12) return std::nullopt;
  const std::uint32_t ask = u8(s.numbers, how), first = u32(s.numbers, 4), last = u32(s.numbers, 8);
  if (ask > kOneSet || u8(s.numbers, of) > 2 || first > last) return std::nullopt;
  if (u8(s.numbers, of) != 0 || first == 0) return Condition{};
  // More than are told anyway: enough of them are taken to say so.
  const bool all = ask == kAllSet || ask == kAllClear, set = ask == kAllSet || ask == kOneSet;
  const std::uint64_t count = std::uint64_t{last} - first + 1, most = most_flags_ + 1;
  Condition out = Condition::nothing(all);
  for (std::uint64_t k = 0; k < std::min(count, most); ++k) {
    const std::uint32_t flag = first + static_cast<std::uint32_t>(k);
    take_in(here_.asked, flag, most_flags_);
    out.add(Condition::of(flag, set), all);
  }
  if (count > most) out.add(Condition{}, all);
  return out;
}

void EventFlow::condition(const Script::Step& s) {
  if (s.numbers.empty()) {
    ++odd;
    return;
  }
  const int into = static_cast<std::int8_t>(u8(s.numbers, 0));
  if (s.bank == kGroups && s.kind == 0) {
    if (s.numbers.size() < 3 || u8(s.numbers, 1) > 1) {
      ++odd;
      return;
    }
    put(into, group(here_.groups, static_cast<std::int8_t>(u8(s.numbers, 2)), u8(s.numbers, 1) == 1));
    return;
  }
  std::optional<Condition> c = Condition{};
  if (s.bank == kFlags && s.kind == 0) c = flag_of(s, 1, 2, 4);
  if (s.bank == kFlags && s.kind == 1) c = flags_of(s, 1, 2);
  if (!c) ++odd;
  put(into, c.value_or(Condition{}));
}

void EventFlow::by_group(const Script::Step& s, std::size_t i) {
  // 3, 4 and 103 go by nothing; 5, 6 and 105 by a comparison of numbers; 7, 8 and 107 by what the event waited for last.
  const std::uint32_t kind = s.kind, sort = goes(kind) ? kind - 100 : kind;
  if (kind == 0) {
    if (s.numbers.size() < 2 || u8(s.numbers, 0) > 1) {
      ++odd;
      return;
    }
    wait(group(here_.groups, static_cast<std::int8_t>(u8(s.numbers, 1)), u8(s.numbers, 0) == 1));
    return;
  }
  if (sort > 8 || !(leaves_out(kind) || ends(kind) || goes(kind))) {
    ++passed_over;
    return;
  }
  if (s.numbers.empty()) {
    ++odd;
    return;
  }
  const std::uint32_t where = u8(s.numbers, 0);
  const Jump to{goes(kind) ? Jump::To::Label : leaves_out(kind) ? Jump::To::Ahead : Jump::To::End, where};
  if (to.to == Jump::To::End && where > 1) {
    ++odd;
    return;
  }
  if (sort == 3 || sort == 4) return jump(to, i, std::nullopt);
  if (sort == 5 || sort == 6) return jump(to, i, Condition{});
  if (s.numbers.size() < 3 || u8(s.numbers, 1) > 1) {
    ++odd;
    return;
  }
  const Groups& groups = sort > 6 ? here_.waited_for : here_.groups;
  jump(to, i, group(groups, static_cast<std::int8_t>(u8(s.numbers, 2)), u8(s.numbers, 1) == 1));
}

void EventFlow::by_flag(const Script::Step& s, std::size_t i) {
  const std::uint32_t kind = s.kind, sort = goes(kind) ? kind - 100 : kind;
  if (kind == 0) {
    const auto g = flag_of(s, 0, 1, 4);
    if (!g) {
      ++odd;
      return;
    }
    return wait(*g);
  }
  if (sort > 4 || !(leaves_out(kind) || ends(kind) || goes(kind))) return by_other(s, i);
  const auto g = sort <= 2 ? flag_of(s, 1, 2, 4) : flags_of(s, 1, 2);
  if (!g || (ends(kind) && u8(s.numbers, 0) > 1)) {
    ++odd;
    return;
  }
  jump({goes(kind) ? Jump::To::Label : leaves_out(kind) ? Jump::To::Ahead : Jump::To::End, u8(s.numbers, 0)}, i, g);
}

// A step that goes by something that isn't a flag.
void EventFlow::by_other(const Script::Step& s, std::size_t i) {
  if (s.kind == 0) return wait({});
  if (!(leaves_out(s.kind) || ends(s.kind) || goes(s.kind))) {
    ++passed_over;
    return;
  }
  if (s.numbers.empty() || (ends(s.kind) && u8(s.numbers, 0) > 1)) {
    ++odd;
    return;
  }
  jump({goes(s.kind) ? Jump::To::Label : leaves_out(s.kind) ? Jump::To::Ahead : Jump::To::End, u8(s.numbers, 0)}, i,
       Condition{});
}

void EventFlow::step(const Script::Step& s, std::size_t i) {
  ++work;
  if (s.bank == kLabels) {
    if (const auto at = labelled_.find(s.kind); at != labelled_.end()) {
      meet(here_, at->second);
      labelled_.erase(at);
      looking_.erase(s.kind);
    }
    return;
  }
  if (!reached()) return;
  if (s.bank < kConditionsEnd) return condition(s);
  if (s.bank == kByGroup) return by_group(s, i);
  if (s.bank == kByFlag) return by_flag(s, i);
  if (s.bank != kTime) return by_other(s, i);
  here_.ways.wait();
  here_.after = std::max(here_.after, After::Time);
}

}  // namespace en::dk
