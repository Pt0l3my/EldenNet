// The devkit's talk scripts (en/dk/talk.hpp), and where they set a flag and what they ask before
// (en/dk/talk_flags.hpp), over arbitrary bytes: every record's own parts are there, only the flags asked about are
// found, and the limits hold.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/talk.hpp"
#include "en/dk/talk_flags.hpp"

namespace {

void check(bool right) {
  if (!right) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const auto bytes = std::as_bytes(std::span(data, size));
  constexpr en::dk::TalkLimits kLimits{.max_machines = 64, .max_states = 512, .max_branches = 1024, .max_calls = 1024};
  const auto talk = en::dk::Talk::open(bytes, kLimits);
  if (!talk) return 0;
  check(en::dk::looks_like_talk(bytes) && en::dk::talk_head(bytes).size() == 27);
  const auto within = [](const en::dk::Talk::Range& r, std::size_t all) {
    check(r.first <= all && r.count <= all - r.first);
  };
  check(talk->machines().size() <= kLimits.max_machines && talk->states().size() <= kLimits.max_states);
  check(talk->branches().size() <= kLimits.max_branches && talk->ways_on().size() <= kLimits.max_branches);
  check(talk->calls().size() <= kLimits.max_calls && talk->numbers().size() <= kLimits.max_calls);
  for (const auto& m : talk->machines()) {
    within(m.states, talk->states().size());
    check(m.states.count == 0 || (m.begins >= m.states.first && m.begins < talk->states().size()));
  }
  for (const auto& s : talk->states()) {
    within(s.branches, talk->ways_on().size());
    for (const auto& calls : {s.begins, s.ends, s.lasts}) within(calls, talk->calls().size());
  }
  for (const std::uint32_t b : talk->ways_on()) check(b < talk->branches().size());
  for (const auto& b : talk->branches()) {
    check(b.to == en::dk::Talk::kNone || b.to < talk->states().size());
    within(b.calls, talk->calls().size()), within(b.within, talk->ways_on().size());
  }
  for (const auto& c : talk->calls()) within(c.numbers, talk->numbers().size());

  constexpr std::array<std::uint32_t, 5> kWanted = {0, 1, 7, 800, 1'034'509'413};
  for (const bool besides : {false, true}) {
    const en::dk::TalkFlagLimits limits{
        .max_depth = 6, .max_work = 200'000, .max_steps = 16, .max_asks = 3, .wanted_besides = besides};
    const auto found = en::dk::find_talk_steps(*talk, kWanted, limits);
    check(found.steps.size() <= limits.max_steps && found.lost <= found.calls && found.odd <= found.words);
    check(found.unsettled <= found.sets && found.unreached <= found.states && found.begun <= talk->machines().size());
    for (const auto& s : found.steps) {
      check(s.flag != 0 && std::find(kWanted.begin(), kWanted.end(), s.flag) != kWanted.end());
      check(s.ways <= 16 && (!s.too_many || (s.ways == 0 && s.asks.empty())));
      std::size_t others = 0;
      for (std::size_t i = 0; i < s.asks.size(); ++i) {
        const std::uint32_t set = s.asks[i].set, clear = s.asks[i].clear, flag = s.asks[i].flag;
        check(((set | clear) >> std::max(s.ways, 1u)) == 0 && (set & clear) == 0);
        check(flag != 0 && (i == 0 || s.asks[i - 1].flag < flag));
        others += besides && std::find(kWanted.begin(), kWanted.end(), flag) != kWanted.end() ? 0 : 1;
      }
      check(others <= limits.max_asks);
    }
  }
  const en::dk::TalkFlagLimits limits{.max_depth = 6, .max_work = 200'000, .max_steps = 16};
  const auto every = en::dk::list_talk_flags(*talk, limits);
  check(every.flags.size() <= limits.max_steps && every.read.steps.empty() && every.read.odd <= every.read.words);
  for (std::size_t i = 0; i < every.flags.size(); ++i) {
    check(every.flags[i].flag != 0 && std::count(every.flags.begin(), every.flags.end(), every.flags[i]) == 1);
  }
  return 0;
}
