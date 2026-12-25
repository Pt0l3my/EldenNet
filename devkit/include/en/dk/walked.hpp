#pragma once
// What going through a script's events came to (0013 §15). An event is gone through as it is started, once for each
// start, with the numbers it is handed in their places; the events that nobody starts the game starts itself.
#include <cstdint>

namespace en::dk {

struct Walked {
  std::uint32_t runs = 0;      // events gone through, one for each start
  std::uint32_t lost = 0;      // starts of an event that stands nowhere
  std::uint32_t short_of = 0;  // steps looked at that want more numbers than the event was handed
  std::uint32_t odd = 0;       // steps of a kind known here whose numbers aren't laid out as that kind's
  bool cut_short = false;      // events start each other without an end, or there is more than is gone through
};

// The same, where each event was followed from step to step.
struct Followed : Walked {
  std::uint32_t steps = 0;        // of the kind that was looked for, whatever they do it to
  std::uint32_t unreached = 0;    // of them, those that no way leads to: 0 speaks for the reading
  std::uint32_t jumps = 0;        // steps that may leave out what follows them, or end the event
  std::uint32_t lost_jumps = 0;   // those that lead nowhere: a label that isn't there, or beyond the event's end
  std::uint32_t passed_over = 0;  // steps that may be jumps or waits, of a kind that isn't known here
};

// What an event has waited for before a step, on the way there that waits least.
enum class After : std::uint8_t { Nothing, Time, Something };

}  // namespace en::dk
