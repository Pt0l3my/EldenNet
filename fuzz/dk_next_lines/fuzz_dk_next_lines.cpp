// The trial that says what a talk would say next (en/dk/next_lines.hpp), over arbitrary bytes: every line it tells of is
// a call of the kind that speaks, the limits hold, and with fewer flags known it says no other line, only fewer.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"

namespace {

using en::dk::TalkHalt;

void check(bool right) {
  if (!right) std::abort();
}

en::dk::NextLines run(const en::dk::Talk& talk, bool every_flag) {
  en::dk::TalkNow now;
  now.flag = [every_flag](std::uint32_t flag) {
    return every_flag || flag % 4 != 3 ? std::optional((flag & 1) != 0) : std::nullopt;
  };
  now.answers = {{1, 1}, {2, 1, true}, {5, 0}};
  now.says_bank = 1, now.says_kind = 5;
  const en::dk::NextLineLimits limits{.max_steps = 256, .max_lines = 32, .max_depth = 6, .max_work = 200'000};
  auto out = en::dk::next_lines(talk, now, limits);
  check(out.lines.size() <= limits.max_lines && out.steps <= limits.max_steps + 1 && out.passed.size() <= 256);
  check(out.state == en::dk::Talk::kNone ? out.why == TalkHalt::Over : out.state < talk.states().size());
  for (const auto& line : out.lines) {
    check(line.call < talk.calls().size());
    check(talk.calls()[line.call].bank == 1 && talk.calls()[line.call].kind == 5);
  }
  return out;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr en::dk::TalkLimits kLimits{.max_machines = 64, .max_states = 512, .max_branches = 1024, .max_calls = 1024};
  const auto talk = en::dk::Talk::open(std::as_bytes(std::span(data, size)), kLimits);
  if (!talk) return 0;
  const auto whole = run(*talk, true), part = run(*talk, false);
  // A run that comes round leaves out what it said twice, and one that hasn't come round yet doesn't.
  if (whole.why != TalkHalt::TooLong && whole.why != TalkHalt::Round) check(part.lines.size() <= whole.lines.size());
  for (std::size_t i = 0; i < std::min(whole.lines.size(), part.lines.size()); ++i) {
    check(whole.lines[i] == part.lines[i]);
  }
  return 0;
}
