#pragma once
// Goes through all of a talk script once, whatever it asks: each machine with every set of numbers that it is handed.
// For counting what is there (en/dk/talk_count.hpp); what leads where isn't looked at.
#include <cstdint>
#include <cstddef>
#include <set>
#include <utility>
#include <vector>

#include "en/dk/talk.hpp"
#include "talk_calls.hpp"
#include "talk_words.hpp"

namespace en::dk {

inline constexpr std::size_t kMostHanded = 20'000;  // machines with their numbers, of one script

// call(which, its numbers) for every call but those of a machine, and words(what was worked out) for every branch and call.
template <class OnCall, class OnWords>
void go_through_talk(const Talk& talk, const TalkMachines& machines, OnCall&& call, OnWords&& worked) {
  using Given = TalkWords::Given;
  std::set<std::pair<std::uint32_t, Given>> been;
  std::vector<std::pair<std::uint32_t, Given>> next;
  const auto enter = [&](std::uint32_t machine, Given given) {
    if (been.size() < kMostHanded && been.emplace(machine, given).second) next.emplace_back(machine, std::move(given));
  };
  const auto do_calls = [&](const Talk::Range& calls, const Given& given) {
    for (std::uint32_t i = 0; i < calls.count; ++i) {
      const std::uint32_t which = calls.first + i;
      const Talk::Call& c = talk.calls()[which];
      Given numbers;
      TalkWords words(given);
      for (std::uint32_t n = 0; n < c.numbers.count; ++n) {
        const auto value = words.work_out(talk.numbers()[c.numbers.first + n]);
        numbers.push_back(value ? TalkWords::number(*value) : std::nullopt);
      }
      worked(words);
      if (const auto machine = machines.of(c)) {
        enter(*machine, std::move(numbers));
      } else {
        call(which, numbers);
      }
    }
  };
  const auto through = [&] {
    while (!next.empty()) {
      const auto [machine, given] = std::move(next.back());
      next.pop_back();
      const Talk::Range& its = talk.machines()[machine].states;
      for (std::uint32_t s = its.first; s < its.first + its.count; ++s) {
        const Talk::State& state = talk.states()[s];
        for (const Talk::Range& calls : {state.begins, state.lasts, state.ends}) do_calls(calls, given);
        TalkWords words(given);
        // A branch may hold others, and those lie in a list of their own: no deeper than the script has branches.
        std::vector<std::pair<Talk::Range, std::uint32_t>> lists{{state.branches, 0}};
        std::set<std::uint32_t> seen;
        while (!lists.empty()) {
          auto& [list, at] = lists.back();
          if (at == list.count) {
            lists.pop_back();
            continue;
          }
          const std::uint32_t b = talk.ways_on()[list.first + at++];
          if (!seen.insert(b).second) continue;
          const Talk::Branch& branch = talk.branches()[b];
          static_cast<void>(words.work_out(branch.words));
          do_calls(branch.calls, given);
          if (branch.within.count != 0) lists.emplace_back(branch.within, 0);
        }
        worked(words);
      }
    }
  };
  std::set<std::uint32_t> called;
  for (const Talk::Call& c : talk.calls()) {
    if (const auto m = machines.of(c)) called.insert(*m);
  }
  for (std::uint32_t m = 0; m < talk.machines().size(); ++m) {
    if (!called.contains(m)) enter(m, {});
  }
  through();
  std::set<std::uint32_t> met;
  for (const auto& [machine, given] : been) met.insert(machine);
  for (std::uint32_t m = 0; m < talk.machines().size(); ++m) {
    if (!met.contains(m)) enter(m, {});
  }
  through();
}

}  // namespace en::dk
