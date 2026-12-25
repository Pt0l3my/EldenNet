#pragma once
// The lines that a talk would say next (proposal 0013 §20; O256): one way through a talk script, with the flags as they
// stand, somebody near who opens the talk and hears it out. A TRIAL on invented scripts: no command, library or package
// holds it, and nothing of it has met a script of the game's.
//
// It says what comes next only while it knows: where a branch asks something that it has no answer to, or a step waits
// for what only the game or an event does, it halts there and says why. It never takes a way because that is the
// likely one. What it says is places in the script, and nothing is written: flags that the script sets on the way hold
// for the run alone.
//
// How a script runs is a lead, borne out by no game: every machine that is out looks at its branches once a step, the one
// that called before the one it called; the first branch that holds is taken; a machine that is called begins after the
// calls beside it; one whose caller goes on is dropped.
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "en/dk/talk.hpp"

namespace en::dk {

// Something a script asks the game that is no flag, by the question's number, and what it is answered with.
struct TalkAnswer {
  std::int64_t question = 0;
  std::int64_t with = 0;
  bool once = false;  // for what the player does, such as the talk's key: when it is asked again, the talk is over
};

struct TalkNow {
  std::function<std::optional<bool>(std::uint32_t)> flag;  // whether it is set; none: not known
  std::vector<TalkAnswer> answers;
  std::int32_t says_bank = 0, says_kind = 0;  // the call that speaks: its first number is the line's
};

struct NextLine {
  std::uint32_t call = 0;              // in talk.calls()
  std::optional<std::int64_t> number;  // for the caller alone, in memory: none where the script reckons it from
                                       // something that isn't known
  friend bool operator==(const NextLine&, const NextLine&) = default;
};

enum class TalkHalt : std::uint8_t {
  Over,     // the first machine came to its end
  Again,    // it asks for what the player does once more: the talk that would be held now is over
  Round,    // it came to where it was before, with nothing changed since
  Waits,    // no branch holds, and nothing that the script does by itself changes that
  Asks,     // a branch asks something that there is no answer to: `asks` is the question's number
  Flag,     // a branch asks a flag whose value isn't known: `asks` is the flag
  Unclear,  // the script does what isn't read here: what it does next isn't known
  Odd,      // words that don't come out
  TooLong,
};

struct NextLines {
  std::vector<NextLine> lines;  // in order, as far as they are known
  TalkHalt why = TalkHalt::Over;
  std::uint32_t state = Talk::kNone;  // in talk.states(): where it halts
  std::int64_t asks = 0;
  std::uint32_t steps = 0;                  // ways taken from one state to another
  std::map<std::uint32_t, bool> set;        // the flags that the script set or cleared on the way
  std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> passed;  // calls that aren't read, by bank and kind
};

struct NextLineLimits {
  std::uint32_t max_steps = 4'096;
  std::uint32_t max_lines = 256;
  std::uint32_t max_depth = 24;          // machines called by one another
  std::uint64_t max_work = 20'000'000;   // bytes of words worked out: well below a second
};

// Begins with the first machine that no other calls.
[[nodiscard]] NextLines next_lines(const Talk& talk, const TalkNow& now, const NextLineLimits& limits = {});

}  // namespace en::dk
