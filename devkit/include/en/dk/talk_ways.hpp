#pragma once
// What talk scripts ask just before a step, in full: for each way to it, what the last questions on it are held against,
// which flags they ask, and whether a line is spoken in between (0013 §20.12; DataPiler DP61). For finding out when
// somebody turns to face the player, and which of two animations is for which side.
//
// It tells the steps of a few kinds that a caller names, in the scripts of named people alone; and for a few kinds of
// question, in whoever's script, every step of some other kinds that comes right behind one, and the places behind which
// none does. Never a step that speaks, offers an answer or sets a flag (may_be_named), and no number that is a row of the
// talk sheet or the text of an answer: those are held back, and told as held back (but for the 0 and 1 of a no and a yes).
#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk_count.hpp"
#include "en/dk/talk_named.hpp"

namespace en::dk {

struct WayAsk {
  enum class Part : std::uint8_t {
    Taken = 1,  // the change of state that leads there asks it: all of these are so, but see `either`
    Before,     // an earlier one of the same state does, and that wasn't taken
    Step,       // the step itself, which is done only when it is so
  };
  enum class How : std::uint8_t {
    Otherwise,  // reckoned with, or held against something that isn't a number
    Same,
    NotSame,
    Above,
    AtLeast,
    Below,
    AtMost,
    TooMany,  // more flags than may be told: this stands for all of them, and `with` is how many
  };
  enum class Number : std::uint8_t {
    NotKnown,  // such as one that the script's part is handed
    Whole,
    Thousandths,  // it has a part behind the point: `with` is a thousand times as large
    HeldBack,
  };
  Part part = Part::Taken;
  How how = How::Otherwise;
  Number number = Number::NotKnown;
  bool either = false;        // the words have an "or", and another that stands with this may be so instead
  std::int64_t question = 0;  // its kind
  std::int64_t with = 0;      // what the answer is held against
  std::uint32_t flag = 0;     // of the question for one, where its number is known
  friend auto operator<=>(const WayAsk&, const WayAsk&) = default;
};

struct TalkWay {
  static constexpr std::size_t kMostAsks = 24, kMostFlags = 8;
  StepKind step;             // the kind 0 of bank 0: a named question is asked, and no step comes right behind it
  bool another = true;       // the script is none of the people's
  std::uint32_t person = 0;  // else whose it is
  std::uint32_t takes = 0;   // how many numbers the step is given
  std::array<std::optional<std::int64_t>, NamedStep::kNumbers> numbers;  // as in NamedStep
  std::uint32_t held = 0;
  bool said = false;            // a line is spoken between the questions and the step
  std::vector<WayAsk> asks;     // in the order they are asked, each once; none: nothing at all is asked on this way
  std::uint32_t left_out = 0;   // more of them than kMostAsks
  friend auto operator<=>(const TalkWay&, const TalkWay&) = default;
};

struct TalkWaysFound {
  struct Some {
    TalkWay way;
    std::uint32_t scripts = 0, times = 0;
  };
  std::vector<Some> ways;     // the people's first
  std::uint32_t scripts = 0;  // that have any of it
  std::uint32_t others = 0;   // steps of the named kinds in scripts that are none of the people's: they aren't told
  bool cut_short = false;     // more was to be gone through than is: some ways may be missing
};

struct TalkWaysAsk {
  std::span<const StepKind> steps;           // each may_be_named; others are left out
  std::span<const std::int64_t> questions;   // never the one for a flag: it is left out
  std::span<const StepKind> behind;          // the kinds that are told where they come right behind a named question
  std::span<const std::int32_t> rows, texts;  // as in NamedStepsAsk
  std::span<const PersonsTalk> people;
  TalkNow leads;
};

[[nodiscard]] TalkWaysFound find_talk_ways(std::span<const TalkToCount> talks, const TalkWaysAsk& ask,
                                           std::uint64_t max_work = 200'000'000);

}  // namespace en::dk
