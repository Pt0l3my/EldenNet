#pragma once
// The game's talk scripts (0013 §16): machines of states. A state does its calls, then asks its branches one after the
// other; the first whose words come out true leads on to the next state. What a call or a branch works out is a string
// of bytes, read by en/dk/talk_flags.hpp.
//
// The form is a lead, known from other projects' notes alone. A file bears it out when what is reached from its
// machines comes to exactly the counts that its head states: then amiss() is 0.
//
//   head     "fsSL", 1, the version twice, 0x54, the bytes from 0x6c on, and 6 pairs of a record's length and a count:
//            the inner head, machines, states, branches, calls, numbers; where the branches' places lie, how many
//   0x6c     the inner head; every place in the file counts from here. At 24: where the machines lie, and how many
//   machine  its number; where its states lie, how many; where its first state lies
//   state    its number, then where and how many: places of branches, calls as it begins, as it ends, while it lasts.
//            Behind each machine's states stands its first one again, with the same calls and a list of places of its own
//   branch   where the next state lies, then where and how many: calls, places of branches within it, its words' bytes
//   call     two numbers of four bytes, which say what it does; where and how many: numbers
//   number   where and how many: its words' bytes
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct TalkLimits {
  std::uint32_t max_machines = 4'096;
  std::uint32_t max_states = 262'144;
  std::uint32_t max_branches = 1'000'000;  // and as many places of branches
  std::uint32_t max_calls = 1'000'000;     // and as many numbers
};

// Holds views into the file's bytes, which have to outlive it.
class Talk {
 public:
  static constexpr std::uint32_t kNone = 0xffff'ffff;
  struct Range {
    std::uint32_t first = 0, count = 0;
  };
  struct Machine {
    std::int64_t number = 0;
    Range states;              // in states()
    std::uint32_t begins = 0;  // the state it begins with, in states()
  };
  struct State {
    Range branches;             // in ways_on(), in the order they are asked
    Range begins, ends, lasts;  // in calls()
  };
  struct Branch {
    std::uint32_t to = kNone;  // in states(); none: it leads to none, or to one that isn't there
    Range calls;               // in calls()
    Range within;              // in ways_on()
    std::span<const std::byte> words;
  };
  struct Call {
    std::int32_t bank = 0, kind = 0;
    Range numbers;  // in numbers()
  };

  // Faults: Malformed; Unsupported, for a file that isn't of the 64-bit form; TooLarge.
  [[nodiscard]] static proto::Expected<Talk, Fault> open(std::span<const std::byte> file,
                                                         const TalkLimits& limits = {});

  [[nodiscard]] std::uint32_t version() const noexcept { return version_; }
  [[nodiscard]] const std::vector<Machine>& machines() const noexcept { return machines_; }
  [[nodiscard]] const std::vector<State>& states() const noexcept { return states_; }
  [[nodiscard]] const std::vector<Branch>& branches() const noexcept { return branches_; }
  [[nodiscard]] const std::vector<std::uint32_t>& ways_on() const noexcept { return ways_on_; }  // each in branches()
  [[nodiscard]] const std::vector<Call>& calls() const noexcept { return calls_; }
  [[nodiscard]] const std::vector<std::span<const std::byte>>& numbers() const noexcept { return numbers_; }

  // Counts of the head that what was reached doesn't come to, branches that lead to a state that isn't there, and
  // numbers of the head that aren't as every known file has them.
  [[nodiscard]] std::uint32_t amiss() const noexcept { return amiss_; }
  // Which of the head's numbers, a bit each: bit 0 those that every known file has alike, then the counts of bytes,
  // inner heads, machines, states, branches, calls, numbers and places of branches, and bit 9 for a branch to no state.
  [[nodiscard]] std::uint32_t differs() const noexcept { return differs_; }
  static constexpr std::size_t kMayDiffer = 10;
  // Machines with a copy of their first state behind their states, as every known file has them. The copies aren't among
  // the states.
  [[nodiscard]] std::uint32_t copies() const noexcept { return copies_; }

 private:
  friend struct TalkReader;

  std::uint32_t version_ = 0, amiss_ = 0, differs_ = 0, copies_ = 0;
  std::vector<Machine> machines_;
  std::vector<State> states_;
  std::vector<Branch> branches_;
  std::vector<std::uint32_t> ways_on_;
  std::vector<Call> calls_;
  std::vector<std::span<const std::byte>> numbers_;
};

[[nodiscard]] bool looks_like_talk(std::span<const std::byte> file) noexcept;
// The head's 27 numbers, for finding out how a file differs whose form isn't known; none of a file that is no talk
// script.
[[nodiscard]] std::vector<std::uint32_t> talk_head(std::span<const std::byte> file);

}  // namespace en::dk
