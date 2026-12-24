#pragma once
// Which flags an event script asks before it sets one of the flags that a caller names, or takes it back (0013 §17;
// DataPiler DP53). Numbers alone, of the flags asked about and of those that the same event asks on the way there, and
// nothing else that a script does or asks.
//
// Both halves are leads that the player's own files bear out: which steps set a flag (en/dk/flags.hpp), and how an
// event asks, waits and jumps (en/dk/switches.hpp). Not seen: what neither of the two sees.
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/flag_ask.hpp"
#include "en/dk/flags.hpp"
#include "en/dk/script.hpp"
#include "en/dk/walked.hpp"

namespace en::dk {

struct FlagSet {
  std::uint32_t flag = 0;
  std::uint32_t event = 0;  // in which the step stands
  bool on = false;          // or taken back
  FlagPlace::How how = FlagPlace::How::Alone;
  After after = After::Nothing;
  bool too_many = false;   // more flags are asked than a caller wants to hear of: then none is told, and ways is 0
  std::uint32_t ways = 0;  // through the event that lead there; 0 when there are more than are followed
  // The lowest number first; with `ways` at 0 the first bit speaks for all of them. The flags that no way needs are
  // told too, as long as that doesn't make them too many.
  std::vector<FlagAsk> asks;
  friend auto operator<=>(const FlagSet&, const FlagSet&) = default;
};

struct FlagSets : Followed {  // `steps` are those that set flags or take them back, whichever
  std::vector<FlagSet> sets;  // each once, in the order they were met
};

struct FlagSetLimits {
  std::uint32_t max_depth = 8;         // events started by one another
  std::uint64_t max_work = 4'000'000;  // steps gone through, and the ways followed at each
  std::uint32_t max_sets = 65'536;
  std::uint32_t max_asks = 8;  // flags told of one step besides those asked about, which don't count
};

// `shared` holds the events that every map's script may start; nullptr when it can't be read. The flag 0 is none.
[[nodiscard]] FlagSets find_flag_sets(const Script& script, const Script* shared, std::span<const std::uint32_t> flags,
                                      const FlagSetLimits& limits = {});

}  // namespace en::dk
