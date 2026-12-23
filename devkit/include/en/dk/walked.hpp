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

}  // namespace en::dk
