#pragma once
// What a talk script asks last before each of its calls, on every way there, and whether it speaks a line in between: for
// the lists of a few steps (en/dk/talk_named.hpp, en/dk/talk_ways.hpp).
//
// The branches of a state are asked in their order, so a call behind the third was led to by what the first three ask.
// Where they ask nothing, it is what was asked to come to that state, on each way there, and before the machine was
// called. Only the last place that asks something on a way counts, not all that lies further back.
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"
#include "talk_calls.hpp"
#include "talk_words.hpp"

namespace en::dk {

class TalkBefore {
 public:
  struct Place {
    std::uint32_t state = Talk::kNone;
    std::uint32_t branch = Talk::kNone;  // in talk.branches(), for what is done as it is taken
    std::uint32_t end = 0;               // of all that the state asks, in its order: so much, up to here
    std::vector<Talk::Range> own;        // of that, what this branch asks and those that it lies in; the rest wasn't so
    bool said = false;                   // a line is spoken between those asks, or else the state's beginning, and here
  };

  // `left` is how much may still be gone through; this takes from it as it goes, and is cut short where it runs out.
  TalkBefore(const Talk& talk, const TalkMachines& machines, const TalkNow& leads, std::uint64_t& left);

  // The nearest places that ask something, on every way to a call by its place in talk.calls(), each with whether a line
  // is spoken between them.
  void each(std::uint32_t call, const std::function<void(const Place&, bool said)>& take);
  [[nodiscard]] std::span<const TalkHeld> asks(const Place& p) const;  // all of them; `own` is within these
  [[nodiscard]] std::span<const Place> branches() const noexcept { return taken_; }  // what is asked at each
  [[nodiscard]] bool cut_short() const noexcept { return cut_short_; }

 private:
  void find_who_speaks();
  void state(std::uint32_t s);
  void put(const Talk::Range& calls, Place at, bool said);
  [[nodiscard]] bool speaks(const Talk::Range& calls) const;
  [[nodiscard]] bool speaks(std::uint32_t call) const;

  const Talk& talk_;
  const TalkMachines& machines_;
  const TalkNow& leads_;
  std::uint64_t& left_;
  std::vector<std::vector<TalkHeld>> asks_;          // of a state
  std::vector<std::vector<Place>> into_;             // of a state: from where a branch leads to it
  std::vector<Place> of_;                            // of a call
  std::vector<Place> taken_;                         // of the branches, as they came
  std::vector<std::uint32_t> begun_;                 // of a state: the machine that begins with it
  std::vector<std::vector<std::uint32_t>> callers_;  // of a machine: the calls of it
  std::vector<bool> speaking_;                       // of a machine: it speaks, or calls one that does
  bool cut_short_ = false;
};

}  // namespace en::dk
