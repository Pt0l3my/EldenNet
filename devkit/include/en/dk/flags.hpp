#pragma once
// Where an event script sets one of the flags that a caller names, or takes it back (0013 §15.6; DataPiler DP44, DP48).
// Numbers alone, of the flags asked about and the two ends of a range that holds one, and of no other step.
//
// Not seen: a flag that the game's own program sets, one that a character's talk script sets, and one that is changed as
// a bit of a counter.
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/script.hpp"
#include "en/dk/walked.hpp"

namespace en::dk {

struct FlagPlace {
  enum class How : std::uint8_t {
    Alone,
    Range,       // with every flag from one number to another
    OneOfRange,  // one flag of such a range, picked at random, so it may be this one
  };
  std::uint32_t flag = 0;
  std::uint32_t event = 0;  // in which the step stands
  bool sets = false;        // or takes it back
  How how = How::Alone;
  std::uint32_t kind = 0;   // the game's number for what the step does; see flag_steps.hpp and `ranges`
  std::uint32_t first = 0, last = 0;  // the range; the flag itself, twice, for a step that sets it alone
  friend constexpr auto operator<=>(const FlagPlace&, const FlagPlace&) = default;
};

struct FlagPlaces : Walked {
  std::vector<FlagPlace> places;  // each once, in the order they were met
  std::uint32_t alone = 0;        // steps gone through that set a single flag or take it back, whichever it is
  // Which kinds take a range is a lead: it is borne out when all of their steps, over all the scripts, are laid out as
  // two numbers, the lower one first, and an on or off.
  std::uint32_t ranges = 0;
  std::uint32_t odd_ranges = 0;   // steps of these kinds that are laid out otherwise
  std::uint32_t own = 0;          // events gone through whose own number, with their slot's, is that of a flag asked about
};

struct FlagLimits {
  std::uint32_t max_depth = 8;         // events started by one another
  std::uint64_t max_work = 4'000'000;  // steps gone through, what is handed to them and what is found, all starts together
  std::uint32_t max_places = 65'536;
};

// `shared` holds the events that every map's script may start; nullptr when it can't be read. The flag 0 is none.
[[nodiscard]] FlagPlaces find_flag_places(const Script& script, const Script* shared, std::span<const std::uint32_t> flags,
                                          const FlagLimits& limits = {});

}  // namespace en::dk
