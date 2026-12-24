#include "en/dk/talk_flags.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include "hearing.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Given = TalkWords::Given;

// Leads: the calls that set a flag or clear it, with the flag and 1 or 0; that call another machine, with the numbers
// it is handed; and that say what the machine comes back with.
constexpr std::int32_t kAsks = 0, kDoes = 1, kSetFlag = 11, kMachines = 6, kReturns = 7, kReturn = -1;
constexpr std::size_t kMostTakers = 256;
constexpr std::size_t kMostApart =
    32;  // places in one machine that set the same flag; past it, those that ask most join

bool sets_flag(const Talk::Call& c) noexcept { return c.bank == kDoes && c.kind == kSetFlag && c.numbers.count == 2; }

// How a call's kind tells which machine it calls isn't known for sure: the rule that finds the most machines counts.
constexpr std::int64_t kTop = 0x7fff'ffff;
constexpr std::array<std::int64_t (*)(std::int64_t), 4> kRules = {
    [](std::int64_t kind) { return kind; }, [](std::int64_t kind) { return kTop - kind; },
    [](std::int64_t kind) { return kTop + 1 - kind; }, [](std::int64_t kind) { return -kind; }};

class Walk {
 public:
  Walk(const Talk& talk, std::span<const std::uint32_t> wanted, const TalkFlagLimits& limits)
      : talk_(talk), wanted_(wanted.begin(), wanted.end()), limits_(limits),
        hearing_(limits.max_asks, limits.wanted_besides ? &wanted_ : nullptr), left_(limits.max_work) {
    wanted_.erase(0);
    for (std::uint32_t m = 0; m < talk.machines().size(); ++m) by_number_.emplace(talk.machines()[m].number, m);
  }

  // `every`, when it is given, takes each flag that is set, cleared or asked.
  TalkSteps all(std::vector<TalkFlag>* every = nullptr) {
    every_ = every;
    find_rule();
    std::set<std::uint32_t> called;
    for (const Talk::Call& c : talk_.calls()) {
      if (const auto m = c.bank == kMachines ? machine_of(c) : std::nullopt) called.insert(*m);
    }
    order_.resize(talk_.machines().size());
    for (std::uint32_t m = 0; m < talk_.machines().size(); ++m) put_in_order(m);
    std::set<TalkStep> seen;
    for (std::uint32_t m = 0; m < talk_.machines().size(); ++m) {
      // Where all of them are called, by one another, the first begins.
      if (called.contains(m) && (m != 0 || called.size() < talk_.machines().size())) continue;
      ++out_.begun;
      for (const Found& f : go_through(m, {}, 0).found) tell(f, seen);
    }
    return std::move(out_);
  }

 private:
  struct Found {
    std::uint32_t flag = 0;
    bool on = false;
    Ways ways = Ways::none();
    Asked asked;
  };
  struct Gone {  // a machine gone through, seen from where it was called
    CameBack back;
    std::vector<Found> found;
    Asked asked;
  };
  struct Here {
    Ways ways = Ways::none();
    Asked asked;
    bool returned = false;  // the machine says here what it comes back with
  };
  struct Order {
    std::vector<std::uint32_t> states;            // each after all that lead to it, but for those that go back
    std::map<std::uint32_t, std::uint32_t> turn;  // of a state
  };
  using Key = std::pair<std::uint32_t, Given>;

  bool spend(std::uint64_t work) {
    if (work > left_) return out_.cut_short = true, left_ = 0, false;
    left_ -= work;
    return true;
  }
  static std::uint64_t size(const Ways& w) {
    std::uint64_t n = 1;
    for (const Ways::Way& way : w.each()) n += 1 + way.size();
    return n;
  }
  // The same as a.both(b), and paid for.
  Ways both(const Ways& a, const Ways& b) {
    if (!a.any() || !b.any()) return Ways::none();
    if (every_ != nullptr) return Ways::free();  // what is listed doesn't hang on what other flags there are
    return spend(size(a) * b.each().size() + size(b) * a.each().size()) ? a.both(b) : Ways::none();
  }
  void join(Ways& a, const Ways& b) {
    if (spend(size(a) + size(b))) a.join(b);
  }
  void take_in(Asked& into, std::span<const std::uint32_t> more) const { hearing_.take_in(into, more); }

  void find_rule() {
    std::map<std::int32_t, std::uint32_t> kinds;
    for (const Talk::Call& c : talk_.calls()) {
      if (c.bank == kMachines) ++kinds[c.kind];
    }
    std::uint32_t most = 0;
    for (std::size_t r = 0; r < kRules.size(); ++r) {
      std::uint32_t found = 0;
      for (const auto& [kind, times] : kinds) found += by_number_.contains(kRules[r](kind)) ? times : 0;
      if (found > most) most = found, rule_ = r;
    }
    for (const auto& [kind, times] : kinds) out_.calls += times;
    out_.lost = out_.calls - most;
  }
  [[nodiscard]] std::optional<std::uint32_t> machine_of(const Talk::Call& c) const {
    const auto at = by_number_.find(kRules[rule_](c.kind));
    return at == by_number_.end() ? std::nullopt : std::optional(at->second);
  }

  // The states that a branch leads to, and those within it.
  void leads_to(const Talk::Range& branches, std::uint32_t depth, std::vector<std::uint32_t>& to) {
    if (depth > limits_.max_depth || !spend(branches.count)) {
      out_.cut_short = true;
      return;
    }
    for (std::uint32_t i = 0; i < branches.count; ++i) {
      const Talk::Branch& b = talk_.branches()[talk_.ways_on()[branches.first + i]];
      if (b.within.count != 0) leads_to(b.within, depth + 1, to);
      if (b.to != Talk::kNone) to.push_back(b.to);
    }
  }

  void put_in_order(std::uint32_t machine) {
    const Talk::Machine& m = talk_.machines()[machine];
    out_.states += m.states.count;
    if (m.states.count == 0) return;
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
      leads_to(talk_.states()[state].branches, 0, at.to);
      path.push_back(std::move(at));
    };
    Order& order = order_[machine];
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
    out_.unreached += m.states.count - static_cast<std::uint32_t>(order.states.size());
  }

  struct Machine {  // one being gone through
    std::uint32_t which;
    const Given& given;
    std::uint32_t depth;
    Gone& gone;
    std::map<std::uint32_t, Here> at;
    std::map<std::pair<std::uint32_t, bool>, std::vector<std::size_t>> places;  // of a flag, in what is found
  };

  const Gone& go_through(std::uint32_t machine, const Given& given, std::uint32_t depth) {
    if (const auto done = done_.find({machine, given}); done != done_.end()) return done->second;
    if (depth > limits_.max_depth || !going_.insert({machine, given}).second) {
      out_.cut_short = true;
      return unknown_;
    }
    Gone gone;
    const Order& order = order_[machine];
    Machine m{machine, given, depth, gone, {}, {}};
    if (!order.states.empty()) m.at[order.states.front()].ways = Ways::free();
    for (const std::uint32_t state : order.states) {
      Here here = std::move(m.at[state]);
      if (here.ways.any() && spend(1)) go_on(m, state, std::move(here));
    }
    going_.erase({machine, given});
    return done_.emplace(Key{machine, given}, std::move(gone)).first->second;
  }

  static void worked(const TalkWords& words, bool out, TalkSteps& count) {
    ++count.words;
    if (!out) ++count.odd, ++count.odd_at[words.stopped];
  }
  void takes(std::int32_t bank, std::int64_t kind) {
    ++out_.elsewhere;
    if (out_.takers.size() < kMostTakers) ++out_.takers[{bank, static_cast<std::int32_t>(kind)}];
  }
  void list(std::int64_t flag, TalkFlag::Does does) {
    if (every_ == nullptr || flag <= 0 || flag > 0xffff'ffff) return;
    const TalkFlag f{static_cast<std::uint32_t>(flag), does};
    if (listed_.contains(f)) return;
    if (every_->size() >= limits_.max_steps) {
      out_.cut_short = true;
      return;
    }
    listed_.insert(f), every_->push_back(f);
  }
  void list_asked(const TalkWords& words) {
    if (every_ == nullptr) return;
    for (const std::uint32_t flag : words.asked) list(flag, TalkFlag::Does::Asks);
    for (const std::uint32_t flag : words.counted) list(flag, TalkFlag::Does::Counts);
  }
  void taken(const TalkWords& words) {
    list_asked(words);
    for (const auto& [what, number] : words.others) {
      if (wants(number)) takes(kAsks, what);
    }
  }

  // What a branch asks; `words` goes from one of a state's branches to the next.
  static Condition said(TalkWords& words, const Talk::Branch& b, TalkSteps* count) {
    const auto value = words.work_out(b.words);
    if (count != nullptr) worked(words, value.has_value(), *count);
    return value ? TalkWords::so(*value) : Condition{};
  }

  void go_on(Machine& m, std::uint32_t state, Here here) {
    const Talk::State& s = talk_.states()[state];
    std::optional<CameBack> back;
    for (const Talk::Range& calls : {s.begins, s.lasts, s.ends}) do_calls(m, calls, here, back);
    if (s.branches.count == 0) {
      if (!here.returned) join(m.gone.back.other, here.ways);
      return;
    }
    TalkWords words(m.given);
    if (back) words.came_back(*back);
    // Whether it can be that none of the branches is taken at once: then time passes before one is.
    TalkWords trial = words;
    Ways stays = here.ways;
    for (std::uint32_t i = 0; i < s.branches.count && stays.any(); ++i) {
      stays = both(stays, said(trial, branch(s.branches, i), nullptr).no);
    }
    if (back || stays.any()) here.ways.wait();
    take_branches(m, state, s.branches, here, words, 0);
    take_in(m.gone.asked, words.asked);
    taken(words);
  }

  [[nodiscard]] const Talk::Branch& branch(const Talk::Range& in, std::uint32_t i) const {
    return talk_.branches()[talk_.ways_on()[in.first + i]];
  }

  // Gives the ways on which none of them is taken.
  Ways take_branches(Machine& m, std::uint32_t state, const Talk::Range& branches, const Here& here, TalkWords& words,
                     std::uint32_t depth) {
    if (depth > limits_.max_depth) {
      out_.cut_short = true;
      return here.ways;
    }
    Ways rest = Ways::free();  // what the branches before said no to
    for (std::uint32_t i = 0; i < branches.count && rest.any(); ++i) {
      if (!spend(1)) break;
      const Talk::Branch& b = branch(branches, i);
      const Condition c = said(words, b, &out_);
      list_asked(words);  // before the calls that it leads to
      Here on{both(here.ways, both(rest, c.yes)), here.asked};
      rest = both(rest, c.no);
      if (!on.ways.any()) continue;
      take_in(on.asked, words.asked);
      std::optional<CameBack> back;
      do_calls(m, b.calls, on, back);
      if (b.within.count != 0) on.ways = take_branches(m, state, b.within, on, words, depth + 1);
      if (b.to != Talk::kNone) lead(m, state, b.to, on);
    }
    return both(here.ways, rest);
  }

  void lead(Machine& m, std::uint32_t from, std::uint32_t to, const Here& on) {
    const auto& turn = order_[m.which].turn;
    const auto its = turn.find(to);
    if (its == turn.end() || its->second <= turn.at(from)) return;  // of another machine, or round again
    Here& there = m.at[to];
    join(there.ways, on.ways);
    take_in(there.asked, on.asked);
  }

  void do_calls(Machine& m, const Talk::Range& calls, Here& here, std::optional<CameBack>& back) {
    for (std::uint32_t i = 0; i < calls.count; ++i) {
      const Talk::Call& c = talk_.calls()[calls.first + i];
      if (!spend(1)) return;
      const bool sets = sets_flag(c), returns = c.bank == kReturns && c.kind == kReturn;
      Given numbers;
      TalkWords words(m.given);
      for (std::uint32_t n = 0; n < c.numbers.count; ++n) {
        const auto value = words.work_out(talk_.numbers()[c.numbers.first + n]);
        worked(words, value.has_value(), out_);
        numbers.push_back(value ? TalkWords::number(*value) : std::nullopt);
      }
      taken(words);
      if (c.bank == kMachines) {
        call(m, c, numbers, here, back);
      } else if (sets) {
        set_flag(m, numbers, here);
      } else if (returns) {
        here.returned = true;
        const auto with = numbers.empty() ? std::nullopt : numbers.front();
        join(with ? m.gone.back.with.emplace(*with, Ways::none()).first->second : m.gone.back.other, here.ways);
      } else if (std::any_of(numbers.begin(), numbers.end(), [&](const auto& n) { return n && wants(*n); })) {
        takes(c.bank, c.kind);
      }
    }
  }

  [[nodiscard]] bool wants(std::int64_t flag) const {
    return flag > 0 && flag <= 0xffff'ffff && wanted_.contains(static_cast<std::uint32_t>(flag));
  }

  void set_flag(Machine& m, const Given& numbers, const Here& here) {
    ++out_.sets;
    if (!numbers[0] || !numbers[1] || (*numbers[1] != 0 && *numbers[1] != 1)) {
      ++out_.unsettled;
      return;
    }
    list(*numbers[0], *numbers[1] == 1 ? TalkFlag::Does::Sets : TalkFlag::Does::Clears);
    if (wants(*numbers[0])) {
      add(m, {static_cast<std::uint32_t>(*numbers[0]), *numbers[1] == 1, here.ways, here.asked});
    }
  }

  void call(Machine& m, const Talk::Call& c, const Given& numbers, Here& here, std::optional<CameBack>& back) {
    const auto machine = machine_of(c);
    if (!machine) {
      back = CameBack{{}, Ways::free()};
      return;
    }
    const Gone& gone = go_through(*machine, numbers, m.depth + 1);
    here.ways.wait();
    for (const Found& f : gone.found) {
      Found whole{f.flag, f.on, both(here.ways, f.ways), here.asked};
      take_in(whole.asked, f.asked);
      if (whole.ways.any()) add(m, std::move(whole));
    }
    take_in(here.asked, gone.asked), take_in(m.gone.asked, gone.asked);
    back = gone.back;
  }

  void add(Machine& m, Found f) {
    auto& found = m.gone.found;
    auto& places = m.places[{f.flag, f.on}];
    if (!spend(1 + places.size())) return;
    auto at = std::find_if(places.begin(), places.end(), [&](std::size_t i) { return found[i].ways == f.ways; });
    if (at == places.end() && places.size() >= kMostApart) {
      std::partial_sort(places.begin(), places.begin() + 2, places.end(),
                        [&](auto a, auto b) { return size(found[a].ways) > size(found[b].ways); });
      at = places.begin();
      if (size(f.ways) < size(found[places[1]].ways)) std::swap(f, found[places[1]]);
    }
    if (at != places.end()) {
      join(found[*at].ways, f.ways), take_in(found[*at].asked, f.asked);
    } else if (found.size() < limits_.max_steps) {
      places.push_back(found.size()), found.push_back(std::move(f));
    } else {
      out_.cut_short = true;
    }
  }

  void tell(const Found& f, std::set<TalkStep>& seen) {
    Hearing::Told told = hearing_.tell(f.ways, f.asked, false);
    TalkStep step{f.flag, f.on, told.too_many, told.ways, std::move(told.asks)};
    if (seen.contains(step)) return;
    if (out_.steps.size() >= limits_.max_steps) {
      out_.cut_short = true;
      return;
    }
    seen.insert(step);
    out_.steps.push_back(std::move(step));
  }

  const Talk& talk_;
  std::set<std::uint32_t> wanted_;
  const TalkFlagLimits& limits_;
  const Hearing hearing_;  // looks at `wanted_`
  std::uint64_t left_;
  std::vector<TalkFlag>* every_ = nullptr;
  std::set<TalkFlag> listed_;
  std::map<std::int64_t, std::uint32_t> by_number_;
  std::size_t rule_ = 0;
  std::vector<Order> order_;
  std::map<Key, Gone> done_;
  std::set<Key> going_;
  const Gone unknown_{{{}, Ways::free()}, {}, {}};
  TalkSteps out_;
};

}  // namespace

TalkSteps find_talk_steps(const Talk& talk, std::span<const std::uint32_t> wanted, const TalkFlagLimits& limits) {
  return Walk(talk, wanted, limits).all();
}

TalkFlags list_talk_flags(const Talk& talk, const TalkFlagLimits& limits) {
  TalkFlags out;
  out.read = Walk(talk, {}, limits).all(&out.flags);
  return out;
}

}  // namespace en::dk
