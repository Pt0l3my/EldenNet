#pragma once
// The steps of a few kinds that a caller names, over many talk scripts: in whose script each is, the numbers it is given,
// and which kinds of question are asked before it (0013 §20.10; DataPiler DP60). For finding out who turns to face
// somebody, and with which animation.
//
// Never a kind that speaks a line, offers an answer or sets a flag, and no number that is a row of the talk sheet or the
// text of an answer: those are held back, and told as held back.
//
// What is asked before a step: the branches of a state are asked in their order, so a step behind the third was led to by
// what the first three ask. Where they ask nothing, it is what was asked to come to that state, on every way there, and
// before the machine was called. Only the last that was asked on a way counts, not all that lies further back.
#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk_count.hpp"

namespace en::dk {

struct StepKind {
  std::int32_t bank = 0, kind = 0;
  friend constexpr auto operator<=>(const StepKind&, const StepKind&) = default;
};

// Whether steps of this kind may be told at all; `leads` as talk_leads() gives them.
[[nodiscard]] bool may_be_named(const StepKind& kind, const TalkNow& leads) noexcept;

struct NamedStep {
  static constexpr std::size_t kNumbers = 4;
  std::uint32_t turn = 0;    // of its kind, among those asked for
  bool another = true;       // the script is none of the people's
  std::uint32_t person = 0;  // else whose it is
  std::uint32_t takes = 0;   // how many numbers it is given
  std::array<std::optional<std::int64_t>, kNumbers> numbers;  // none: reckoned from what isn't known, or held back
  std::uint32_t held = 0;                                     // a bit each, for those held back
  std::vector<std::int64_t> own;   // the questions that it asks itself, as it is done only when they hold; the lowest first
  std::vector<std::int64_t> asks;  // those before it, likewise
  friend auto operator<=>(const NamedStep&, const NamedStep&) = default;
};

struct NamedSteps {
  struct Some {
    NamedStep step;
    std::uint32_t scripts = 0, times = 0;  // calls, over all of them
  };
  std::vector<Some> steps;    // in the order of the kinds, and in each the people's first
  std::uint32_t scripts = 0;  // that have such a step
  bool cut_short = false;     // more was to be gone through than is: some questions may be missing
};

struct NamedStepsAsk {
  std::span<const StepKind> kinds;      // each may_be_named; others are left out
  std::span<const std::int32_t> rows;   // the talk sheet's, the lowest first and each once
  std::span<const std::int32_t> texts;  // the texts that a talk's answers may have, likewise
  std::span<const PersonsTalk> people;
  TalkNow leads;
};

[[nodiscard]] NamedSteps find_named_steps(std::span<const TalkToCount> talks, const NamedStepsAsk& ask,
                                          std::uint64_t max_work = 200'000'000);

}  // namespace en::dk
