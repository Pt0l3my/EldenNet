#pragma once
// What the calls and questions of the game's own talk scripts are, for en/dk/next_lines.hpp. Which call speaks, which
// ones offer an answer and that a bank of calls asks first is borne out by a count over all scripts (0013 §20.9,
// DataPiler DP58); what the questions ask is a lead from other projects' notes (ER03 §2.2).
#include <cstdint>

#include "en/dk/next_lines.hpp"

namespace en::dk {

// The answers are those that somebody idle gets: near, and doing nothing. No flag is known in it.
[[nodiscard]] TalkNow talk_leads();
inline constexpr std::int64_t kTalkKeyAsked = 56;  // whether the player presses the key where the talk may begin: a lead
// Flags that LIKELY never change: the scripts' template names one for what is always off and one for what is always on.
inline constexpr std::uint32_t kFlagAlwaysOff = 6000, kFlagAlwaysOn = 6001;

}  // namespace en::dk
