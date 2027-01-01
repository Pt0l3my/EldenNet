// What a talk would say next (en/dk/next_lines.hpp), over arbitrary bytes: every line it tells of is
// a call of the kind that speaks, the limits hold, and with fewer flags known it says no other line, only fewer. Behind
// each answer of a choice stands what was said before it.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"
#include "en/dk/talk_choices.hpp"

namespace {

using en::dk::TalkHalt;

void check(bool right) {
  if (!right) std::abort();
}

bool says(const en::dk::Talk::Call& c) { return (c.bank == 1 || c.bank == 5) && c.kind == 5; }

en::dk::TalkNow now_with(bool every_flag) {
  en::dk::TalkNow now;
  now.flag = [every_flag](std::uint32_t flag) {
    return every_flag || flag % 4 != 3 ? std::optional((flag & 1) != 0) : std::nullopt;
  };
  now.answers = {{1, 1}, {2, 1, true}, {5, 0}};
  now.says_bank = 1, now.says_kind = 5, now.if_bank = 5;
  now.choices = {{3, 1, 7, 8, {}}, {4, 1, 9, 0, {1, 2}}};
  now.clocks = {{6, 1}, {7, 30}};
  now.parts = {.begins = 12, .over = 13, .there = 8, .last = 9};
  now.passing = {9, 10}, now.opens = {14};
  return now;
}

// What a list offers, of the same script: every row belongs to a choice that is known, and what holds with some flags known
// holds with all of them.
en::dk::TalkChoices offered(const en::dk::Talk& talk, bool every_flag) {
  const en::dk::TalkChoiceLimits limits{.max_work = 200'000, .max_depth = 6, .max_lists = 32, .max_rows = 128, .unseen = true};
  auto out = en::dk::talk_choices(talk, now_with(every_flag), limits);
  check(out.lists.size() <= limits.max_lists && (!every_flag || out.needs.empty()));
  std::size_t rows = 0;
  for (std::size_t l = 0; l < out.lists.size(); ++l) {
    const auto& list = out.lists[l];
    check((list.question == 3 || list.question == 4) && !list.rows.empty() && (list.first || !list.under.empty()));
    check(std::is_sorted(list.under.begin(), list.under.end()));
    for (const auto& [under, answer] : list.under) check(under < out.lists.size());
    rows += list.rows.size();
  }
  check(rows <= limits.max_rows);
  return out;
}

en::dk::NextPassages run(const en::dk::Talk& talk, bool every_flag) {
  const en::dk::TalkNow now = now_with(every_flag);
  const en::dk::NextLineLimits limits{.max_steps = 256, .max_lines = 32, .max_depth = 6, .max_work = 200'000};
  const auto sound = [&](const en::dk::NextLines& out) {
    check(out.lines.size() <= limits.max_lines && out.steps <= limits.max_steps + 1 && out.passed.size() <= 256);
    check(out.state == en::dk::Talk::kNone ? out.why == TalkHalt::Over : out.state < talk.states().size());
    check(out.work <= limits.max_work && out.offered.size() <= 32);
    check(out.offered.empty() || out.why == TalkHalt::Choice);
    check(out.since <= out.lines.size() && (out.choices != 0 || out.since == 0));
    for (const auto& line : out.lines) check(line.call < talk.calls().size() && says(talk.calls()[line.call]));
  };
  auto out = en::dk::next_passages(talk, now, limits);
  sound(out.first);
  check(out.behind.size() == out.first.offered.size());
  std::uint64_t work = out.first.work;
  for (const auto& b : out.behind) {
    sound(b.then);
    work += b.then.work;
    const auto& before = out.first.lines;
    if (b.then.why == TalkHalt::TooLong || b.then.why == TalkHalt::Round) continue;
    check(b.then.lines.size() >= before.size());
    // What stood before the answer was asked for; a line whose number is reckoned from it stands behind it.
    check(b.then.choices == 1 && b.from == b.then.since && b.from <= before.size());
    // The same lines; a number that is reckoned from the answer is known only behind it.
    check(std::equal(before.begin(), before.end(), b.then.lines.begin(), [](const auto& then, const auto& now) {
      return then.call == now.call && (!then.number || then.number == now.number);
    }));
  }
  check(work <= limits.max_work);
  return out;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr en::dk::TalkLimits kLimits{.max_machines = 64, .max_states = 512, .max_branches = 1024, .max_calls = 1024};
  const auto talk = en::dk::Talk::open(std::as_bytes(std::span(data, size)), kLimits);
  if (!talk) return 0;
  const auto whole = run(*talk, true).first, part = run(*talk, false).first;
  offered(*talk, true), offered(*talk, false);
  // A run that comes round leaves out what it said twice, and one that hasn't come round yet doesn't.
  if (whole.why != TalkHalt::TooLong && whole.why != TalkHalt::Round) check(part.lines.size() <= whole.lines.size());
  for (std::size_t i = 0; i < std::min(whole.lines.size(), part.lines.size()); ++i) {
    // The same place in the script; its number too, unless it is reckoned from a flag that isn't known here.
    check(whole.lines[i].call == part.lines[i].call);
    check(!part.lines[i].number || part.lines[i].number == whole.lines[i].number);
  }
  return 0;
}
