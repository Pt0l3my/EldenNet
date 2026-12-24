#pragma once
// Follows an event of a script from its first step to its last: what it has waited for, and what has to be so for a step
// to be reached. Steps are given one after the other; a jump only leads onwards, so what it carries waits for its place.
//
// Which kinds of step ask, wait and jump, and how their numbers are laid out, is a lead (en/dk/switches.hpp). A condition
// may be put in a group first, and a later step goes by the group: one with a number above 0 holds when all in it does,
// one below 0 when anything in it does, and the group 0 is what the event waits for at once.
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "en/dk/script.hpp"
#include "en/dk/switches.hpp"
#include "ways.hpp"

namespace en::dk {

class EventFlow {
 public:
  // `steps` is how many the event has. `after` is what whoever starts it has waited for. No more than `most_flags` flags
  // are kept as asked, and one more that says so.
  EventFlow(std::uint32_t event, std::uint32_t slot, std::uint32_t steps, BodySwitch::After after, std::size_t most_flags);

  // Whether a step has a say in this.
  [[nodiscard]] static bool reads(const Script::Step& s) noexcept;

  void come_to(std::size_t i);        // the event's i-th step is next
  void step(const Script::Step& s, std::size_t i);
  void end();

  [[nodiscard]] bool reached() const noexcept { return here_.ways.any(); }
  [[nodiscard]] const Ways& ways() const noexcept { return here_.ways; }
  [[nodiscard]] const std::vector<std::uint32_t>& asked() const noexcept { return here_.asked; }  // the lowest first
  [[nodiscard]] BodySwitch::After after() const noexcept { return here_.after; }
  // The same for an event that is started here: the least, when it isn't sure which way leads here.
  [[nodiscard]] BodySwitch::After least_after() const noexcept;

  std::uint32_t jumps = 0, lost_jumps = 0, odd = 0;
  std::uint32_t passed_over = 0;  // steps that may have a say, of a kind this reader doesn't know
  std::uint64_t work = 0;  // what following the ways has cost so far

 private:
  using Groups = std::map<int, Condition>;
  struct State {
    Ways ways = Ways::none();
    BodySwitch::After after = BodySwitch::After::Nothing;
    std::vector<std::uint32_t> asked;
    Groups groups, waited_for;  // what the event waited for last keeps its groups
  };
  struct Jump {
    enum class To : std::uint8_t { Ahead, End, Label } to = To::End;
    std::uint32_t where = 0;
  };

  [[nodiscard]] static Condition group(const Groups& in, int number, bool holds);
  void put(int number, const Condition& c);
  void wait(const Condition& c);
  void jump(const Jump& to, std::size_t i, const std::optional<Condition>& when);
  void meet(State& at, const State& with);
  void condition(const Script::Step& s);
  void by_group(const Script::Step& s, std::size_t i);
  void by_flag(const Script::Step& s, std::size_t i);
  void by_other(const Script::Step& s, std::size_t i);
  [[nodiscard]] std::optional<Condition> flag_of(const Script::Step& s, std::size_t set, std::size_t of, std::size_t number);
  [[nodiscard]] std::optional<Condition> flags_of(const Script::Step& s, std::size_t how, std::size_t of);

  std::uint32_t event_, slot_, steps_;
  std::size_t most_flags_;
  State here_;
  std::map<std::size_t, State> ahead_;       // by the place of the step that they come to
  std::map<std::uint32_t, State> labelled_;  // by the label
  std::map<std::uint32_t, std::uint32_t> looking_;  // how many jumps look for a label
};

}  // namespace en::dk
