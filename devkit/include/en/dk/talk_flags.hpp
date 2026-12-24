#pragma once
// Where a talk script sets one of the flags that a caller names, or clears it, and which flags it asks on the way there
// (0013 §16; DataPiler DP52). Numbers alone, of the flags asked about, and nothing else that the script does. For a
// talk that a caller names itself, every flag that it sets, clears or asks can be listed too (§17; DP54).
//
// A script is gone through from each machine that nothing calls. A machine that is called is gone through with the
// numbers it is handed, since a flag to set is often one of them. The way to a step is that of the first arrival: a
// talk goes round in circles, and going round once more isn't followed.
//
// Which calls set a flag, which words ask for one, and how machines call each other and come back, are leads. They are
// borne out when nearly every call finds its machine (`calls`, `lost`), nearly all words come out (`words`, `odd`), and
// the flags asked about are found at all.
//
// Not seen: a flag that is set as a bit of a counter, and what a script asks that isn't a flag.
#include <cstdint>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/flag_ask.hpp"
#include "en/dk/talk.hpp"

namespace en::dk {

struct TalkStep {
  using Ask = FlagAsk;  // with `ways` at 0 the first bit speaks for all of them
  std::uint32_t flag = 0;
  bool on = false;
  bool too_many = false;   // more flags are asked than a caller wants to hear of: then none is told, and ways is 0
  std::uint32_t ways = 0;  // that lead there; 0 when there are more than are followed
  std::vector<Ask> asks;   // the lowest number first
  friend auto operator<=>(const TalkStep&, const TalkStep&) = default;
};

struct TalkSteps {
  std::vector<TalkStep> steps;  // each once, in the order they were met
  std::uint32_t begun = 0;      // machines that nothing calls
  std::uint32_t states = 0;     // of all machines
  std::uint32_t unreached = 0;  // of them, those that nothing leads to: next to none speaks for the reading
  std::uint32_t calls = 0;      // of one machine by another
  std::uint32_t lost = 0;       // of them, those of a machine that isn't there
  std::uint32_t words = 0;      // worked out
  std::uint32_t odd = 0;        // of them, those that don't come out
  std::uint32_t sets = 0;       // calls that set or clear a flag, whichever, each time a machine is gone through
  std::uint32_t unsettled = 0;  // of them, those whose flag isn't known
  std::uint32_t elsewhere = 0;  // calls of another kind, and what asks the game, that name one of the flags asked about
  // To find out how a flag is set or asked for, should it be otherwise than is read here: what else takes one of the
  // flags asked about as a number, and how often. Bank 0 is what asks the game something, a lead of this file's own.
  std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> takers;  // by bank and kind
  std::map<std::uint8_t, std::uint32_t> odd_at;  // the bytes at which words stop that don't come out
  bool cut_short = false;  // machines call each other without an end, or there is more than is gone through
};

struct TalkFlagLimits {
  std::uint32_t max_depth = 24;        // machines called by one another
  std::uint64_t max_work = 100'000'000;  // states gone through, and the ways followed at each: a few seconds
  std::uint32_t max_steps = 16'384;
  std::uint32_t max_asks = 8;   // flags told of one step
  bool wanted_besides = false;  // the flags asked about don't count towards max_asks
};

// The flag 0 is none.
[[nodiscard]] TalkSteps find_talk_steps(const Talk& talk, std::span<const std::uint32_t> wanted,
                                        const TalkFlagLimits& limits = {});

// A flag that a talk sets, clears or asks, whichever it is (DataPiler DP54).
struct TalkFlag {
  enum class Does : std::uint8_t {
    Sets,
    Clears,
    Asks,
    Counts,  // it asks for the number that begins at this flag, so many flags read as its bits: a lead
  };
  std::uint32_t flag = 0;
  Does does = Does::Sets;
  friend constexpr auto operator<=>(const TalkFlag&, const TalkFlag&) = default;
};

struct TalkFlags {
  std::vector<TalkFlag> flags;  // each once, in the order in which the script is gone through
  TalkSteps read;               // what going through it came to, and no step
};

// Of `limits`, max_steps holds for the flags too.
[[nodiscard]] TalkFlags list_talk_flags(const Talk& talk, const TalkFlagLimits& limits = {});

}  // namespace en::dk
