#pragma once
// The great fights, out of an event script (0013 §15; DataPiler DP43): whose name stands on the health bar that an event
// shows, and which flags an event sets when it settles that a great foe is dead. Numbers alone, and of nothing else that
// a script does.
//
// A bar's step often stands in an event that others start with numbers of their own, now and then in one of the events
// that every map shares. So each event is gone through as it is started, with the numbers it is handed in their places.
#include <cstdint>
#include <vector>

#include "en/dk/script.hpp"

namespace en::dk {

struct Fight {
  enum class What : std::uint8_t {
    Bar,   // `number` is the name's on the bar
    Fall,  // `number` is a flag's that the event sets, or 0 when it sets none
  };
  What what = What::Bar;
  bool after = false;        // Fall: the flag is set after the step that settles the death, not before it
  // The game's number for what the step does. Which of them set a flag is a lead: a caller finds it borne out when a
  // great foe's own number is among the flags of most falls (0013 §15).
  std::uint32_t kind = 0;    // 0 when `number` is
  std::uint32_t event = 0;   // in which the step stands
  std::uint32_t entity = 0;  // the character's
  std::uint32_t number = 0;
  friend constexpr auto operator<=>(const Fight&, const Fight&) = default;
};

struct Fights {
  std::vector<Fight> fights;  // each once, in the order they were met
  std::uint32_t runs = 0;       // events gone through, one for each start
  std::uint32_t lost = 0;       // starts of an event that stands nowhere
  std::uint32_t short_of = 0;   // steps read here that want more numbers than the event was handed
  std::uint32_t odd = 0;        // steps of a kind known here whose numbers aren't laid out as that kind's
  std::uint32_t nameless = 0;   // bars without a character's number or a name's
  std::uint32_t hidden = 0;     // steps that take a bar away
  std::uint32_t falls = 0;      // steps that settle a death
  bool cut_short = false;       // events start each other without an end, or there are more steps than are gone through
};

struct FightLimits {
  std::uint32_t max_depth = 8;           // events started by one another
  std::uint64_t max_work = 4'000'000;    // steps gone through and what is handed to them, all starts together
  std::uint32_t max_fights = 65'536;
};

// `shared` holds the events that every map's script may start; nullptr when it can't be read.
[[nodiscard]] Fights read_fights(const Script& script, const Script* shared, const FightLimits& limits = {});

}  // namespace en::dk
