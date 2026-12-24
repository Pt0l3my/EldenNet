#include <doctest.h>

#include <algorithm>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "en/dk/flag_asks.hpp"
#include "en/dk/script.hpp"
#include "en/dk/switches.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;
using invented::numbers;
using invented::ScriptEvent;
using invented::ScriptStep;

namespace {

using After = BodySwitch::After;
constexpr std::uint32_t kBody = 1'042'360'700;

std::uint32_t byte(int n) { return static_cast<std::uint8_t>(n); }

// The steps this reader knows, with invented numbers.
ScriptStep body(std::uint32_t on, std::uint32_t whose = kBody) { return {2004, 5, numbers({{whose, 4}, {on, 1}})}; }
ScriptStep wait_time(std::uint32_t kind = 1) { return {1001, kind, numbers({{1, 4}})}; }
ScriptStep label(std::uint32_t n) { return {1014, n, {}}; }
ScriptStep skip(std::uint32_t steps) { return {1000, 3, numbers({{steps, 1}})}; }
ScriptStep stop(std::uint32_t how = 0) { return {1000, 4, numbers({{how, 1}})}; }
ScriptStep go(std::uint32_t to) { return {1000, 103, numbers({{to, 1}})}; }
ScriptStep start(std::uint32_t event, std::initializer_list<std::uint32_t> given = {}) {
  ScriptStep s{2000, 0, numbers({{0, 4}, {event, 4}})};
  for (const std::uint32_t n : given) {
    const Bytes more = numbers({{n, 4}});
    s.numbers.insert(s.numbers.end(), more.begin(), more.end());
  }
  return s;
}
// By one flag: `kind` 1 leaves out `where` steps, 2 ends the event, 101 goes to the label.
ScriptStep if_flag(std::uint32_t kind, std::uint32_t where, std::uint32_t flag, std::uint32_t on = 1, std::uint32_t of = 0) {
  return {1003, kind, numbers({{where, 1}, {on, 1}, {of, 1}, {flag, 4}})};
}
ScriptStep if_flags(std::uint32_t kind, std::uint32_t where, std::uint32_t how, std::uint32_t first, std::uint32_t last) {
  return {1003, kind, numbers({{where, 1}, {how, 1}, {0, 1}, {first, 4}, {last, 4}})};
}
ScriptStep wait_flag(std::uint32_t flag, std::uint32_t on = 1) {
  return {1003, 0, numbers({{on, 1}, {0, 1}, {flag, 4}})};
}
// A condition put into a group.
ScriptStep put_flag(int group, std::uint32_t flag, std::uint32_t on = 1) {
  return {3, 0, numbers({{byte(group), 1}, {on, 1}, {0, 1}, {flag, 4}})};
}
ScriptStep put_other(int group, std::uint32_t bank = 4) { return {bank, 2, numbers({{byte(group), 1}, {800, 4}})}; }
ScriptStep put_group(int into, int group, std::uint32_t on = 1) {
  return {0, 0, numbers({{byte(into), 1}, {on, 1}, {byte(group), 1}})};
}
// By a group: 1, 2 and 101 as they are now, 7, 8 and 107 as they were when the event last waited.
ScriptStep if_group(std::uint32_t kind, std::uint32_t where, int group, std::uint32_t on = 1) {
  return {1000, kind, numbers({{where, 1}, {on, 1}, {byte(group), 1}})};
}

BodySwitches find(const std::vector<ScriptEvent>& events, const std::vector<std::uint32_t>& bodies = {kBody},
                  const SwitchLimits& limits = {}, const std::vector<ScriptEvent>& shared = {}) {
  const Bytes file = invented::script(events), other_file = invented::script(shared);
  const auto s = Script::open(file), common = Script::open(other_file);
  REQUIRE(s);
  REQUIRE(common);
  return find_switches(*s, &*common, bodies, limits);
}
// What the ways that lead to a switch say of a flag, in one word.
enum class Must { Nothing, BeSet, BeClear, BeSetOnOne, BeClearOnOne, Differ, Unknown };
struct Told {
  std::uint32_t flag;
  Must must;
  friend bool operator==(const Told&, const Told&) = default;
};
using Asks = std::vector<Told>;
struct Read {
  std::uint32_t body, event;
  bool on;
  After after;
  bool too_many;
  Asks asks;
  friend bool operator==(const Read&, const Read&) = default;
};
Read read(const BodySwitch& s) {
  Read out{s.body, s.event, s.on, s.after, s.too_many, {}};
  CHECK(s.ways <= 16);
  const std::uint32_t every = (1u << s.ways) - 1;
  for (const auto& [flag, set, clear] : s.asks) {
    CHECK(((set | clear) & ~every) == 0);
    CHECK((set & clear) == 0);
    out.asks.push_back({flag, s.ways == 0                 ? Must::Unknown
                              : set == 0 && clear == 0    ? Must::Nothing
                              : set != 0 && clear != 0    ? Must::Differ
                              : set != 0                  ? (set == every ? Must::BeSet : Must::BeSetOnOne)
                              : clear == every            ? Must::BeClear
                                                          : Must::BeClearOnOne});
  }
  return out;
}
// What is asked before the one switch of an event with these steps.
BodySwitch one(const std::vector<ScriptStep>& steps) {
  const BodySwitches found = find({{0, steps, {}}});
  CHECK(found.odd == 0);
  CHECK(found.lost_jumps == 0);
  CHECK(found.passed_over == 0);
  REQUIRE(found.switches.size() == 1);
  return found.switches.front();
}
Read only(const std::vector<ScriptStep>& steps) { return read(one(steps)); }

}  // namespace

TEST_CASE("switches: a body asked about, and no other") {
  const BodySwitches f = find({{0, {start(10)}, {}},
                               {10, {if_flag(2, 0, 3445, 0), body(1), body(1, 77), body(0, 0), body(1), wait_flag(9), body(0)}, {}}},
                              {kBody, 0, 5});
  REQUIRE(f.switches.size() == 2);
  CHECK(read(f.switches[0]) == Read{kBody, 10, true, After::Nothing, false, {{3445, Must::BeSet}}});
  CHECK(read(f.switches[1]) == Read{kBody, 10, false, After::Something, false, {{9, Must::BeSet}, {3445, Must::BeSet}}});
  CHECK(f.steps == 5);
  CHECK(f.jumps == 1);
  CHECK((f.unreached == 0 && f.lost_jumps == 0 && f.odd == 0 && f.passed_over == 0 && f.runs == 2 && !f.cut_short));
}

TEST_CASE("switches: one step for each stage, as a character's own event has it") {
  const BodySwitches f = find({{0, {start(20)}, {}},
                               {20, {wait_time(), if_flag(101, 1, 3451), if_flag(101, 2, 3450), if_flag(101, 2, 3449), body(0),
                                     go(20), label(1), body(0), go(20), label(2), body(1), label(20), wait_flag(3443), body(0)}, {}}});
  REQUIRE(f.switches.size() == 4);
  CHECK(read(f.switches[0]) == Read{kBody, 20, false, After::Time, false,
                                    {{3449, Must::BeClear}, {3450, Must::BeClear}, {3451, Must::BeClear}}});
  CHECK(read(f.switches[1]) == Read{kBody, 20, false, After::Time, false, {{3451, Must::BeSet}}});
  CHECK(read(f.switches[2]) == Read{kBody, 20, true, After::Time, false,
                                    {{3449, Must::BeSetOnOne}, {3450, Must::BeSetOnOne}, {3451, Must::BeClear}}});
  // Every way leads to the last one, whatever those three were.
  CHECK(read(f.switches[3]) == Read{kBody, 20, false, After::Something, false,
                                    {{3443, Must::BeSet}, {3449, Must::Nothing}, {3450, Must::Nothing}, {3451, Must::Nothing}}});
  CHECK(f.jumps == 5);
  CHECK((f.unreached == 0 && f.lost_jumps == 0));
}

TEST_CASE("switches: steps left out, and ways that meet again") {
  CHECK(only({if_flag(1, 1, 7), stop(), body(1)}).asks == Asks{{7, Must::BeSet}});
  CHECK(only({if_flag(1, 1, 7), wait_time(), body(1)}).asks == Asks{{7, Must::Nothing}});
  CHECK(only({if_flag(1, 1, 7), wait_time(), body(1)}).after == After::Nothing);  // on the way that leaves the wait out
  CHECK(only({if_flag(1, 2, 7), if_flag(2, 0, 8), wait_time(), body(1)}).asks ==
        Asks{{7, Must::BeSetOnOne}, {8, Must::BeClearOnOne}});
  CHECK(only({if_flag(1, 2, 7), if_flag(2, 0, 7), skip(0), body(1)}).asks == Asks{{7, Must::Nothing}});
  CHECK(only({if_flag(1, 3, 7), if_flag(2, 0, 8, 0), body(1, 1), skip(2), if_flag(2, 0, 8), wait_time(), body(1)}).asks ==
        Asks{{7, Must::Differ}, {8, Must::Differ}});
  // A flag of the event's own, and one of its slot's.
  CHECK(only({if_flag(2, 0, 5, 1, 1), if_flag(2, 0, 5), body(1)}).asks == Asks{{5, Must::BeClear}});
}

TEST_CASE("switches: each way that leads to a step, with the flags it needs") {
  // 7 and not 8, or 9: the group -2 holds when the group 1 does, or 9 is set.
  const BodySwitch s = one({put_flag(1, 7), put_flag(1, 8, 0), put_group(-2, 1), put_flag(-2, 9), if_group(2, 0, -2, 0), body(1)});
  CHECK(s.ways == 2);
  CHECK(s.asks == std::vector<BodySwitch::Ask>{{7, 1, 0}, {8, 0, 1}, {9, 2, 0}});
  // Two ways that meet: with 7, or without 7 and with 8. The second needs only 8.
  const BodySwitch met = one({if_flag(101, 1, 7), if_flag(2, 0, 8, 0), label(1), body(1)});
  CHECK(met.ways == 2);
  CHECK(read(met).asks == Asks{{7, Must::BeSetOnOne}, {8, Must::BeSetOnOne}});
  CHECK(one({body(1)}).ways == 1);
}

TEST_CASE("switches: conditions in groups") {
  CHECK(only({put_flag(1, 7), put_flag(1, 8, 0), if_group(2, 0, 1, 0), body(1)}).asks ==
        Asks{{7, Must::BeSet}, {8, Must::BeClear}});
  CHECK(only({put_flag(1, 7), put_flag(1, 8, 0), if_group(2, 0, 1), body(1)}).asks ==
        Asks{{7, Must::BeClearOnOne}, {8, Must::BeSetOnOne}});
  CHECK(only({put_flag(-1, 7), put_flag(-1, 8), if_group(2, 0, -1, 0), body(1)}).asks ==
        Asks{{7, Must::BeSetOnOne}, {8, Must::BeSetOnOne}});
  CHECK(only({put_flag(-1, 7), put_flag(-1, 8), if_group(2, 0, -1), body(1)}).asks ==
        Asks{{7, Must::BeClear}, {8, Must::BeClear}});
  // Something that isn't a flag may do instead of it, or has to be so as well.
  CHECK(only({put_flag(-1, 7), put_other(-1), if_group(2, 0, -1, 0), body(1)}).asks == Asks{{7, Must::Nothing}});
  CHECK(only({put_flag(1, 7), put_other(1), if_group(2, 0, 1, 0), body(1)}).asks == Asks{{7, Must::BeSet}});
  CHECK(only({put_flag(1, 7), put_other(1), if_group(2, 0, 1), body(1)}).asks == Asks{{7, Must::Nothing}});
  // Groups in groups. The event waits for the group 0 at once, and keeps what the others were then.
  const auto waited = only({put_flag(1, 7), put_flag(2, 8), put_flag(2, 9), put_group(-1, 1), put_group(-1, 2),
                            put_group(0, -1), if_group(8, 0, 1, 0), body(1)});
  CHECK(waited.after == After::Something);
  CHECK(waited.asks == Asks{{7, Must::BeSet}, {8, Must::Nothing}, {9, Must::Nothing}});
  CHECK(only({put_flag(-1, 7), put_flag(-1, 8), put_group(1, -1, 0), put_flag(1, 9), if_group(2, 0, 1, 0), body(1)}).asks ==
        Asks{{7, Must::BeClear}, {8, Must::BeClear}, {9, Must::BeSet}});
  CHECK(only({put_flag(0, 7), body(1)}).asks == Asks{{7, Must::BeSet}});
  CHECK(only({put_other(0), body(1)}).after == After::Something);
  CHECK(only({if_group(2, 0, 5), body(1)}).asks.empty());  // a group that nothing was put in
  // One way puts 8 in the group and the other one doesn't, so that 9 is clear isn't all that can end it.
  CHECK(only({if_flag(101, 1, 7), put_flag(1, 8), go(1), label(1), put_flag(1, 9), if_group(1, 1, 1, 0), stop(), body(1)}).asks ==
        Asks{{7, Must::Nothing}, {8, Must::Nothing}, {9, Must::Nothing}});
}

TEST_CASE("switches: a flag may be otherwise after a wait") {
  CHECK(only({if_flag(2, 0, 7), wait_flag(7), body(1)}).asks == Asks{{7, Must::BeSet}});
  CHECK(only({if_flag(2, 0, 7), wait_time(), if_flag(2, 0, 7, 0), body(1)}).asks == Asks{{7, Must::BeSet}});
  const BodySwitches f = find({{0, {if_flag(2, 0, 7), if_flag(2, 0, 7, 0), body(1)}, {}}});
  CHECK(f.switches.empty());
  CHECK((f.steps == 1 && f.unreached == 1));
}

TEST_CASE("switches: a range of flags") {
  CHECK(only({if_flags(4, 0, 0, 10, 12), body(1)}).asks ==
        Asks{{10, Must::BeClearOnOne}, {11, Must::BeClearOnOne}, {12, Must::BeClearOnOne}});
  CHECK(only({if_flags(4, 0, 2, 10, 11), body(1)}).asks == Asks{{10, Must::BeClear}, {11, Must::BeClear}});
  CHECK(only({if_flags(3, 1, 2, 10, 11), stop(), body(1)}).asks == Asks{{10, Must::BeSetOnOne}, {11, Must::BeSetOnOne}});
  CHECK(only({if_flags(3, 1, 3, 10, 11), stop(), body(1)}).asks ==
        Asks{{10, Must::BeClearOnOne}, {11, Must::BeClearOnOne}});
  CHECK(only({if_flags(103, 4, 1, 10, 11), stop(1), label(4), body(1)}).asks ==
        Asks{{10, Must::BeClear}, {11, Must::BeClear}});
  CHECK(only({{3, 1, numbers({{0, 1}, {0, 1}, {0, 1}, {10, 4}, {11, 4}})}, body(1)}).asks ==
        Asks{{10, Must::BeSet}, {11, Must::BeSet}});
}

TEST_CASE("switches: of more flags than a caller wants, none is told") {
  std::vector<ScriptStep> steps;
  for (std::uint32_t i = 1; i <= 8; ++i) steps.push_back(if_flag(2, 0, i));
  steps.push_back(body(1));
  CHECK(only(steps).asks.size() == 8);
  steps.insert(steps.begin(), if_flag(2, 0, 9));
  const Read many = only(steps);
  CHECK(one(steps).ways == 0);
  CHECK((many.too_many && many.asks.empty() && many.on));
  CHECK(only({if_flags(4, 0, 0, 1'000, 4'000'000'000), body(1)}).too_many);
  CHECK(find({{0, steps, {}}}, {kBody}, {.max_asks = 9}).switches.front().asks.size() == 9);
}

TEST_CASE("switches: more ways than are followed claim nothing") {
  // One of 5, and one of another 5: 25 ways.
  std::vector<ScriptStep> steps;
  for (std::uint32_t i = 0; i < 5; ++i) steps.push_back(put_flag(-1, 10 + i));
  for (std::uint32_t i = 0; i < 5; ++i) steps.push_back(put_flag(-2, 20 + i));
  steps.insert(steps.end(), {if_group(2, 0, -1, 0), if_group(2, 0, -2, 0), body(1)});
  const BodySwitches f = find({{0, steps, {}}}, {kBody}, {.max_asks = 20});
  REQUIRE(f.switches.size() == 1);
  REQUIRE(f.switches[0].asks.size() == 10);
  CHECK(f.switches[0].ways == 0);
  for (const auto& [flag, set, clear] : f.switches[0].asks) CHECK((flag != 0 && set == 0 && clear == 0));
}

TEST_CASE("switches: numbers handed over, and what the one who starts the event has waited for") {
  const std::vector<ScriptEvent> shared = {{90'000'100, {if_flag(2, 0, 1, 0), body(1, 1)}, {{0, 4, 4, 4}, {1, 0, 0, 4}}}};
  ScriptStep shared_start = start(90'000'100, {kBody, 3446});
  shared_start.kind = 6;
  const BodySwitches f = find({{0, {shared_start, wait_time(), start(5), wait_flag(3), start(6)}, {}},
                               {5, {body(1)}, {}}, {6, {body(0)}, {}}}, {kBody}, {}, shared);
  CHECK(f.switches == std::vector<BodySwitch>{{kBody, 90'000'100, true, After::Nothing, false, 1, {{3446, 1, 0}}},
                                              {kBody, 5, true, After::Time, false, 1, {}},
                                              {kBody, 6, false, After::Something, false, 1, {}}});
}

TEST_CASE("switches: what isn't laid out as it should be is told, and passed over") {
  const BodySwitches f = find({{0, {{2004, 5, numbers({{kBody, 4}})},                    // no on or off
                                    {2004, 5, numbers({{kBody, 4}, {2, 1}})},
                                    if_flag(2, 7, 8),                                    // ends the event in no known way
                                    if_flag(2, 0, 8, 3),
                                    if_flag(1, 0, 8, 1, 9),
                                    if_flags(4, 0, 9, 10, 11), if_flags(4, 0, 0, 11, 10),
                                    {3, 0, numbers({{1, 1}, {1, 1}})}, {3, 0, {}}, {0, 0, numbers({{1, 1}, {5, 1}, {1, 1}})},
                                    {1000, 1, numbers({{1, 1}, {5, 1}, {1, 1}})},
                                    if_flag(101, 9, 8), skip(200), {1000, 55, numbers({{0, 4}})}, {1007, 212, numbers({{0, 4}})},
                                    body(1)}, {}}});
  CHECK(f.odd == 11);
  CHECK(f.lost_jumps == 2);
  CHECK(f.unreached == 1);  // no way goes on after a jump that leads nowhere
  CHECK(f.switches.empty());
  const BodySwitches g = find({{0, {{1000, 55, numbers({{0, 4}})}, {1007, 212, numbers({{0, 4}})}, {1005, 2, numbers({{0, 1}})}, body(1)}, {}}});
  CHECK((g.passed_over == 2 && g.jumps == 1 && g.switches.size() == 1 && g.odd == 0));
}

TEST_CASE("switches: a file can't ask for work without an end") {
  const std::vector<ScriptEvent> round = {{0, {start(1)}, {}}, {1, {body(1), start(1), start(2)}, {}}, {2, {start(1), start(1)}, {}}};
  CHECK(find(round).switches.size() == 1);
  CHECK(find(round).cut_short);
  std::vector<ScriptStep> steps;
  for (std::uint32_t i = 0; i < 1'000; ++i) steps.push_back(if_flag(101, i % 200, i)), steps.push_back(body(i % 2));
  CHECK(find({{0, steps, {}}}, {kBody}, {.max_work = 1'500}).cut_short);
  const BodySwitches few = find({{0, {body(1), body(0)}, {}}}, {kBody}, {.max_switches = 1});
  CHECK((few.cut_short && few.switches.size() == 1));
}

namespace {

// Another way to the same answer: the steps are gone through as the game would, for every setting of the flags.
struct Play {
  const std::vector<ScriptStep>& steps;
  unsigned flags;  // the flag n is set when the n-th bit is

  [[nodiscard]] bool is(std::uint32_t flag, std::uint32_t on) const { return (flags >> flag & 1) == on; }
  static std::uint32_t at(const ScriptStep& s, std::size_t i) { return std::to_integer<std::uint32_t>(s.numbers[i]); }
  [[nodiscard]] bool reaches() const {
    std::map<int, std::vector<bool>> groups;
    const auto holds = [&](int g) {
      const auto& in = groups[g];
      return g > 0 ? std::ranges::all_of(in, [](bool b) { return b; }) : std::ranges::any_of(in, [](bool b) { return b; });
    };
    for (std::size_t i = 0; i < steps.size(); ++i) {
      const ScriptStep& s = steps[i];
      if (s.bank == 2004) return true;
      const int group = s.numbers.empty() ? 0 : static_cast<std::int8_t>(at(s, 0));
      if (s.bank == 3) groups[group].push_back(is(at(s, 4), at(s, 1)));
      if (s.bank == 0) groups[group].push_back(holds(static_cast<std::int8_t>(at(s, 2))) == (at(s, 1) == 1));
      if (s.bank != 1000 && s.bank != 1003) continue;
      const bool yes = s.kind == 3 || s.kind == 4 || s.kind == 103 ? true
                       : s.bank == 1003 ? is(at(s, 4), at(s, 1))
                                        : holds(static_cast<std::int8_t>(at(s, 2))) == (at(s, 1) == 1);
      if (!yes) continue;
      if (s.kind == 2 || s.kind == 4) return false;
      if (s.kind == 1 || s.kind == 3) {
        i += at(s, 0);
        continue;
      }
      do ++i;
      while (i < steps.size() && !(steps[i].bank == 1014 && steps[i].kind == at(s, 0)));
    }
    return false;
  }
};

}  // namespace

TEST_CASE("switches: the flags told are those that decide, for events of every shape") {
  invented::Rng rng(50);
  constexpr std::uint32_t kFlagCount = 5;
  int reached = 0, needed = 0, several = 0;
  for (int round = 0; round < 3'000; ++round) {
    std::vector<ScriptStep> steps;
    const auto one_of = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
    const std::size_t length = 3 + one_of(12);
    std::set<int> filled;
    for (std::size_t i = 0; i < length; ++i) {
      const std::uint32_t flag = 1 + one_of(kFlagCount), on = one_of(2);
      const std::uint32_t left = static_cast<std::uint32_t>(length - i), ahead = one_of(std::min(left, 4u));
      const int groups[] = {1, 2, -1, -2};
      const int group = groups[one_of(4)];
      const int other = groups[one_of(4)];
      switch (one_of(10)) {
        case 0: steps.push_back(if_flag(1, ahead, flag, on)); break;
        case 1: steps.push_back(if_flag(2, 0, flag, on)); break;
        case 2: steps.push_back(if_flag(101, one_of(3), flag, on)); break;
        case 3: steps.push_back(put_flag(group, flag, on)), filled.insert(group); break;
        case 4: steps.push_back(filled.contains(group) ? if_group(1, ahead, group, on) : skip(ahead)); break;
        case 5: steps.push_back(filled.contains(group) ? if_group(101, one_of(3), group, on) : label(one_of(3))); break;
        case 6: steps.push_back(filled.contains(group) ? if_group(2, 0, group, on) : if_flag(2, 0, flag, on)); break;
        case 8:
          if (other == group || !filled.contains(other)) continue;
          steps.push_back(put_group(group, other, on)), filled.insert(group);
          break;
        case 7: steps.push_back(one_of(4) == 0 ? go(one_of(3)) : label(one_of(3))); break;
        default: steps.push_back(label(one_of(3))); break;
      }
    }
    steps.insert(steps.end(), {label(0), label(1), label(2), body(1)});
    // Of a group that one way has put more in than another nothing is known. So only for an event whose groups are whole
    // wherever they are gone by is all told; for the others what is told still has to be true.
    const bool jumps_over = [&] {
      std::size_t first_jump = steps.size(), last_put = 0;
      for (std::size_t i = 0; i < steps.size(); ++i) {
        if (steps[i].bank == 3 || steps[i].bank == 0) last_put = i;
        if (steps[i].bank == 1000 || steps[i].bank == 1003) first_jump = std::min(first_jump, i);
      }
      return first_jump < last_put;
    }();
    unsigned always = ~0u, never = ~0u;
    std::set<unsigned> there;
    for (unsigned flags = 0; flags < 1u << (kFlagCount + 1); flags += 2) {
      if (Play{steps, flags}.reaches()) always &= flags, never &= ~flags, there.insert(flags);
    }
    const BodySwitches f = find({{0, steps, {}}});
    CAPTURE(round);
    REQUIRE(f.lost_jumps == 0);
    CHECK((f.unreached == 1 ? there.empty() : jumps_over || !there.empty()));
    if (there.empty()) continue;
    ++reached;
    REQUIRE(f.switches.size() == 1);
    const BodySwitch& s = f.switches[0];
    // The ways together: whoever gets there has gone one of them, and with all known, each of them gets there.
    for (unsigned flags = 0; s.ways != 0 && flags < 1u << (kFlagCount + 1); flags += 2) {
      bool some = false;
      for (std::uint32_t way = 0; way < s.ways; ++way) {
        some |= std::ranges::all_of(s.asks, [&](const BodySwitch::Ask& a) {
          return ((a.set >> way & 1) == 0 || (flags >> a.flag & 1) == 1) && ((a.clear >> way & 1) == 0 || (flags >> a.flag & 1) == 0);
        });
      }
      CHECK((jumps_over ? some || !there.contains(flags) : some == there.contains(flags)));
    }
    several += s.ways > 1 ? 1 : 0;
    for (const Told& a : read(s).asks) {
      CAPTURE(a.flag);
      const bool set = (always >> a.flag & 1) == 1, clear = (never >> a.flag & 1) == 1;
      CHECK((a.must == Must::BeSet ? set : jumps_over || !set));
      CHECK((a.must == Must::BeClear ? clear : jumps_over || !clear));
      if (a.must == Must::Nothing && !jumps_over) {
        CHECK(std::ranges::all_of(there, [&](unsigned flags) { return there.contains(flags ^ 1u << a.flag); }));
      }
      needed += a.must == Must::BeSet || a.must == Must::BeClear ? 1 : 0;
    }
  }
  CHECK(reached > 2'000);
  CHECK(needed > 1'000);
  CHECK(several > 500);
}

namespace {

using How = FlagPlace::How;

ScriptStep set_flag(std::uint32_t flag, std::uint32_t on = 1, std::uint32_t of = 0) {
  return {2003, 66, numbers({{of, 4}, {flag, 4}, {on, 1}})};
}
ScriptStep set_range(std::uint32_t first, std::uint32_t last, std::uint32_t on, std::uint32_t kind = 22) {
  return {2003, kind, numbers({{first, 4}, {last, 4}, {on, 1}})};
}
FlagSets sets(const std::vector<ScriptEvent>& events, const std::vector<std::uint32_t>& flags,
              const FlagSetLimits& limits = {}, const std::vector<ScriptEvent>& shared = {}) {
  const Bytes file = invented::script(events), other_file = invented::script(shared);
  const auto s = Script::open(file), common = Script::open(other_file);
  REQUIRE(s);
  REQUIRE(common);
  return find_flag_sets(*s, &*common, flags, limits);
}

}  // namespace

TEST_CASE("flag sets: a stage and what its event asks before, and no other flag") {
  // As a character's own event has it: it waits for a talk's flag, takes the block's flags back and sets the one.
  const FlagSets f = sets({{0, {start(10)}, {}},
                           {10, {if_flag(2, 0, 3745, 0), set_flag(77), wait_flag(1'034'509'410), set_range(3740, 3759, 0),
                                 set_flag(3747)}, {}}},
                          {3747, 3745, 0});
  const std::vector<FlagAsk> asks{{3745, 1, 0}, {1'034'509'410, 1, 0}};
  CHECK(f.sets == std::vector<FlagSet>{{3745, 10, false, How::Range, After::Something, false, 1, asks},
                                       {3747, 10, false, How::Range, After::Something, false, 1, asks},
                                       {3747, 10, true, How::Alone, After::Something, false, 1, asks}});
  CHECK((f.steps == 3 && f.unreached == 0 && f.jumps == 1 && f.runs == 2));
  CHECK((f.odd == 0 && f.lost_jumps == 0 && f.passed_over == 0 && !f.cut_short));
}

TEST_CASE("flag sets: the event's own flag, its slot's, and one of a range") {
  ScriptStep in_slot = start(600);
  in_slot.numbers[0] = std::byte{12};
  const FlagSets f = sets({{0, {in_slot}, {}}, {600, {set_flag(5, 1, 1), set_flag(5, 0, 2), set_range(700, 702, 1, 17)}, {}}},
                          {600, 612, 701});
  CHECK(f.sets == std::vector<FlagSet>{{600, 600, true, How::Alone, After::Nothing, false, 1, {}},
                                       {612, 600, false, How::Alone, After::Nothing, false, 1, {}},
                                       {701, 600, true, How::OneOfRange, After::Nothing, false, 1, {}}});
}

TEST_CASE("flag sets: numbers handed to an event that every map shares") {
  const std::vector<ScriptEvent> shared = {{90'000'100, {wait_flag(1), set_flag(1)}, {{0, 4, 0, 4}, {1, 4, 4, 4}}}};
  ScriptStep go_on = start(90'000'100, {1'050'389'265, 4188});
  go_on.kind = 6;
  const FlagSets f = sets({{0, {go_on}, {}}}, {4188}, {}, shared);
  CHECK(f.sets == std::vector<FlagSet>{{4188, 90'000'100, true, How::Alone, After::Something, false, 1, {{1'050'389'265, 1, 0}}}});
}

TEST_CASE("flag sets: eight flags are told besides those asked about") {
  std::vector<ScriptStep> steps;
  std::vector<std::uint32_t> named = {50};
  for (std::uint32_t i = 1; i <= 20; ++i) steps.push_back(if_flag(2, 0, i, i % 2));
  for (std::uint32_t i = 9; i <= 20; ++i) named.push_back(i);
  steps.push_back(set_flag(50));
  const auto only_one = [&](const std::vector<ScriptStep>& all) {
    const FlagSets f = sets({{0, all, {}}}, named);
    REQUIRE(f.sets.size() == 1);
    return f.sets.front();
  };
  CHECK(only_one(steps).asks.size() == 20);
  steps.insert(steps.begin(), if_flag(2, 0, 30));
  const FlagSet many = only_one(steps);
  CHECK((many.too_many && many.ways == 0 && many.asks.empty()));
  // A range that is asked: 9 to 20 are named, and 21 to 29 are nine others.
  CHECK(only_one({if_flags(4, 0, 0, 9, 28), set_flag(50)}).asks.size() == 20);
  CHECK(only_one({if_flags(4, 0, 0, 9, 29), set_flag(50)}).too_many);
  CHECK(only_one({if_flags(4, 0, 0, 9, 4'000'000'000), set_flag(50)}).too_many);
  // One that is asked and that no way needs is told while there is room, and left out when there isn't.
  CHECK(only_one({if_flag(1, 0, 1), if_flag(2, 0, 2), set_flag(50)}).asks == std::vector<FlagAsk>{{1, 0, 0}, {2, 0, 1}});
  steps.clear();
  for (std::uint32_t i = 1; i <= 8; ++i) steps.push_back(if_flag(1, 0, i));
  steps.insert(steps.end(), {if_flag(2, 0, 40), set_flag(50)});
  CHECK(only_one(steps).asks == std::vector<FlagAsk>{{40, 0, 1}});
}

TEST_CASE("flag sets: what isn't laid out as it should be, isn't reached, or has no end") {
  const FlagSets f = sets({{0, {set_flag(7, 2), {2003, 66, numbers({{7, 4}})}, set_range(9, 7, 1), set_range(1, 9, 2), stop(),
                                set_flag(7)}, {}}}, {7});
  CHECK((f.odd == 4 && f.steps == 1 && f.unreached == 1 && f.sets.empty()));
  const std::vector<ScriptEvent> round = {{0, {start(1)}, {}}, {1, {set_flag(7), start(1), start(2)}, {}}, {2, {start(1), start(1)}, {}}};
  CHECK((sets(round, {7}).sets.size() == 1 && sets(round, {7}).cut_short));
  std::vector<std::uint32_t> flags(1000);
  for (std::uint32_t i = 0; i < 1000; ++i) flags[i] = i + 1;
  const std::vector<ScriptEvent> wide = {{0, std::vector<ScriptStep>(1000, set_range(1, 1000, 1)), {}}};
  CHECK((sets(wide, flags).sets.size() == 1000 && !sets(wide, flags).cut_short));
  CHECK(sets(wide, flags, {.max_work = 100'000}).cut_short);
  CHECK((sets(wide, flags, {.max_sets = 10}).sets.size() == 10 && sets(wide, flags, {.max_sets = 10}).cut_short));
}

// The two searches share how an event is followed: a flag set where a body is switched has the same ways.
TEST_CASE("flag sets: the same ways lead to a flag's step as to a body's") {
  invented::Rng rng(53);
  const auto one_of = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  int told = 0;
  for (int round = 0; round < 500; ++round) {
    std::vector<ScriptStep> steps;
    const std::uint32_t length = 2 + one_of(10);
    for (std::uint32_t i = 0; i < length; ++i) {
      const std::uint32_t flag = 1 + one_of(6), on = one_of(2);
      switch (one_of(6)) {
        case 0: steps.push_back(if_flag(1, one_of(std::min(length - i, 3u)), flag, on)); break;
        case 1: steps.push_back(if_flag(101, one_of(2), flag, on)); break;
        case 2: steps.push_back(put_flag(one_of(2) == 0 ? 1 : -1, flag, on)); break;
        case 3: steps.push_back(if_group(2, 0, one_of(2) == 0 ? 1 : -1, on)); break;
        case 4: steps.push_back(wait_flag(flag, on)); break;
        default: steps.push_back(label(one_of(2))); break;
      }
    }
    steps.insert(steps.end(), {label(0), label(1)});
    std::vector<ScriptStep> other = steps;
    steps.push_back(body(1)), other.push_back(set_flag(50));
    const BodySwitches b = find({{0, steps, {}}});
    const FlagSets f = sets({{0, other, {}}}, {50});
    CAPTURE(round);
    REQUIRE(f.sets.size() == b.switches.size());
    CHECK((f.unreached == b.unreached && f.jumps == b.jumps && f.odd == b.odd));
    if (f.sets.empty()) continue;
    const FlagSet& s = f.sets[0];
    CHECK((s.ways == b.switches[0].ways && s.after == b.switches[0].after && s.asks.size() == b.switches[0].asks.size()));
    if (s.ways != 0) CHECK(s.asks == b.switches[0].asks);
    told += s.asks.empty() ? 0 : 1;
  }
  CHECK(told > 200);
}
