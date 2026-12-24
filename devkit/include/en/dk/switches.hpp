#pragma once
// Where an event script switches a body that a caller names on or off, and which flags the same event asks before it does
// (0013 §15.11; DataPiler DP50). Numbers alone, of the bodies asked about, and nothing else that a script asks.
//
// How the steps are laid out is a lead. It is borne out when nearly all jumps lead somewhere (`jumps`, `lost_jumps`), when
// next to nothing is `odd`, and when the bodies asked about are found at all.
//
// Not seen: a body that the game's own program or a character's talk script switches, and what the event asks that isn't
// a flag.
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/flag_ask.hpp"
#include "en/dk/script.hpp"
#include "en/dk/walked.hpp"

namespace en::dk {

struct BodySwitch {
  using Ask = FlagAsk;
  using After = dk::After;

  std::uint32_t body = 0;   // as the step has it: a body's own number, or that of a group of bodies
  std::uint32_t event = 0;  // in which the step stands
  bool on = false;
  After after = After::Nothing;
  bool too_many = false;    // more flags are asked than a caller wants to hear of: then none is told
  std::uint32_t ways = 0;   // through the event that lead there; 0 when there are more than are followed, or too_many
  std::vector<Ask> asks;    // the lowest number first
  friend auto operator<=>(const BodySwitch&, const BodySwitch&) = default;
};

struct BodySwitches : Followed {     // `steps` are those that switch a body, whoever it is
  std::vector<BodySwitch> switches;  // each once, in the order they were met
};

struct SwitchLimits {
  std::uint32_t max_depth = 8;         // events started by one another
  std::uint64_t max_work = 4'000'000;  // steps gone through, and the ways followed at each
  std::uint32_t max_switches = 65'536;
  std::uint32_t max_asks = 8;          // flags told of one step
};

// `shared` holds the events that every map's script may start; nullptr when it can't be read. The body 0 is none.
[[nodiscard]] BodySwitches find_switches(const Script& script, const Script* shared, std::span<const std::uint32_t> bodies,
                                         const SwitchLimits& limits = {});

}  // namespace en::dk
