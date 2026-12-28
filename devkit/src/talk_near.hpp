#pragma once
// How near a run of a talk script comes to a line, and what keeps it from going on (0013 §20.9): the run of
// en/dk/next_lines.hpp is held against a map of all ways through the script. On the map a branch is open unless its words
// can't come out for somebody who stands near and is well; what a flag, the player or time decides is always open there.
//
// So where the run, whatever the flags and answers are, never goes on from its nearest place to a line by a branch that is
// open on the map, one of the two reads that branch wrongly, or the one that it takes instead.
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"
#include "talk_calls.hpp"
#include "talk_words.hpp"

namespace en::dk {

class TalkMap {
 public:
  // What isn't open: branches that the flags that never change rule out, and those for somebody gone off, dead or struck;
  // the latter alone; those whose words never come out; and none at all.
  enum class Shut : std::uint8_t { Both, Fares, Never, None };
  static constexpr std::uint32_t kNone = 0xffff'ffff;

  TalkMap(const Talk& talk, const TalkNow& leads, std::span<const std::pair<std::uint32_t, bool>> fixed, Shut shut);

  // Steps from a place to a line: branches, calls of machines, and parts begun. 0: it says one itself. kNone: no way leads to one.
  [[nodiscard]] std::uint32_t steps(const TalkPlace& at) const;
  // The branches by which it is nearer, each by the one of its state that it lies within, the outer ones first.
  [[nodiscard]] std::vector<std::vector<std::uint32_t>> nearer(const TalkPlace& at) const;
  [[nodiscard]] bool cut_short() const noexcept { return cut_short_; }

 private:
  using Given = TalkWords::Given;
  struct Way {
    std::uint32_t to = kNone;               // a node; none: a line is said on the way itself
    std::vector<std::uint32_t> branches;    // none: a call
  };
  struct Node {
    std::uint32_t steps = kNone;
    std::vector<Way> ways;
  };
  struct Handed {  // a machine with the numbers that it is handed
    std::uint32_t machine = 0, first = 0;  // of its nodes, one for each of its states
    Given given;
  };

  std::uint32_t with(std::uint32_t machine, const Given& given);
  void read(const Handed& of);
  void branches(const Handed& of, const Talk::Range& list, TalkWords& words, std::vector<std::uint32_t>& within, Node& into);
  [[nodiscard]] bool says(const Talk::Range& calls) const;
  // The ways into the parts that these calls begin, by `within`.
  void parts(const Talk::Range& calls, TalkWords& words, const std::vector<std::uint32_t>& within, Node& into);
  void measure();
  [[nodiscard]] const Node* find(const TalkPlace& at) const;

  [[nodiscard]] bool spend(std::size_t bytes);

  static constexpr std::size_t kMostNodes = 200'000, kMostWays = 1'000'000, kMostWithin = 16, kMostFits = 4'096;
  static constexpr std::uint64_t kMostWork = 20'000'000;  // bytes of words
  const Talk& talk_;
  const TalkNow& leads_;
  const TalkMachines machines_;
  const Shut shut_;
  TalkKnown known_;
  std::vector<std::uint32_t> machine_of_;                         // by the state
  std::map<std::pair<std::uint32_t, Given>, std::uint32_t> all_;  // in handed_
  std::vector<Handed> handed_;
  std::vector<Node> nodes_;
  std::size_t ways_ = 0;
  std::uint64_t left_ = kMostWork;
  bool cut_short_ = false;
};

// What a branch asks, as it was looked at in a place: with the numbers that were handed there, and TalkWords::kAsksCalled
// for how the machine called stands.
[[nodiscard]] std::vector<TalkHeld> asked_by(const Talk& talk, const TalkPlace& at, std::uint32_t branch);

}  // namespace en::dk
