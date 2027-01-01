#pragma once
// What a talk script's calls do, as far as it is known, and which machine a call of another machine means. Leads, all of
// them (en/dk/talk_flags.hpp says what bears them out).
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

#include "en/dk/talk.hpp"

namespace en::dk {

// The calls that set a flag or clear it, with the flag and 1 or 0; that call another machine, with the numbers it is
// handed; and that say what the machine comes back with.
inline constexpr std::int32_t kTalkDoes = 1, kTalkSetFlag = 11, kTalkMachines = 6, kTalkReturns = 7, kTalkReturn = -1;

[[nodiscard]] inline bool sets_flag(const Talk::Call& c) noexcept {
  return c.bank == kTalkDoes && c.kind == kTalkSetFlag && c.numbers.count == 2;
}
[[nodiscard]] inline bool returns(const Talk::Call& c) noexcept {
  return c.bank == kTalkReturns && c.kind == kTalkReturn;
}

// How a call's kind tells which machine it calls isn't known for sure: the rule that finds the most machines counts.
class TalkMachines {
 public:
  explicit TalkMachines(const Talk& talk);

  [[nodiscard]] std::optional<std::uint32_t> of(const Talk::Call& c) const;  // in talk.machines()
  [[nodiscard]] std::optional<std::uint32_t> numbered(std::int64_t number) const;  // likewise, by its own number
  [[nodiscard]] std::uint32_t calls() const noexcept { return calls_; }      // of one machine by another
  [[nodiscard]] std::uint32_t lost() const noexcept { return lost_; }        // of them, those that find none

 private:
  std::map<std::int64_t, std::uint32_t> by_number_;
  std::size_t rule_ = 0;
  std::uint32_t calls_ = 0, lost_ = 0;
};

// The machine that a talk begins with: the first with a state that no other calls. Where all are called, by one another,
// the first.
[[nodiscard]] std::optional<std::uint32_t> first_machine(const Talk& talk, const TalkMachines& machines);

}  // namespace en::dk
