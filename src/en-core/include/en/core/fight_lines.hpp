#pragma once
// A fighter's line as the fight goes (NPC §9.5; O262, the owner, 2026-12-25: "those should be limited to a line or two per
// NPC, every few seconds at least"): one call for one line, sent when the pacer admits a fighter's moment and never
// before it, in place of batches written while nothing happens. Held by the bark scheduler (barks.hpp), whose triggers,
// gates and pacing choose who speaks and how often: the line's slot is taken as its call is sent. Pure.
//
// - **Who and when**: a combat trigger whose lines are the pools' (`pool`, `pool_then_seed`), for a common fighter or a
//   named one who fights (its card, cards.hpp's persona_bark_card), while `features.fight_lines` is on and a call may go.
//   One at a time: a moment admitted while a call runs is said from the written lines.
// - **The call** goes on the `bark_fight` slot, Combat's: the pools' frame and moment (prompts/pool/, so a provider's
//   cache serves both), how the speaker fares, who of its own is near, what was just said in this fight, and one shape
//   for the line, chosen by the program so that a fight's lines differ: a cry, a short sentence, a threat, a call to its
//   own, or a question, which stays rare.
// - **The answer** is held to a pool line's rules (validate_pool_batch) and shown at once. No answer in 1.5 s, a failure
//   or a refused line: one of its written lines instead (or one written ahead), which `foe_fled` and `foe_healed` lack.
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/live_lines.hpp"
#include "en/core/struck_first.hpp"
#include "en/core/serving.hpp"
#include "en/core/triggers.hpp"

namespace en::core {

// Its calls' ids: within the own lines' range, above a live line's and below a call-out's (live_lines.hpp, callout.hpp).
inline constexpr proto::RequestId kFightRequests = kLiveLineRequests + (proto::RequestId{1} << 46);
inline constexpr Mono kFightWaitMs = 1500;       // then a written line stands in
inline constexpr Mono kFightSaidMs = 60000;      // what was said in this fight: the last minute
inline constexpr std::size_t kFightSaid = 6;     // and at most six lines of it

// What the one line is to be.
enum class FightShape : std::uint8_t {
  Cry,    // a bare cry or a single word
  Short,  // a short sentence about the moment
  Threat, // a threat or a taunt
  Call,   // a warning or an order to its own
  Ask,    // a short question
};
[[nodiscard]] const char* to_string(FightShape v) noexcept;  // "cry", "short", "threat", "call", "ask"

// The shape for a moment: by its trigger, with `call` only where one of its own is near.
[[nodiscard]] FightShape fight_shape(Reaction moment, std::size_t mates, LineRng& rng) noexcept;

struct FightAsk {
  const Card* card = nullptr;        // the speaker's (a named one's own)
  std::uint8_t variant = 0;          // by index: a named one's stage's
  const Persona* persona = nullptr;  // a named one
  PoolKey key;                       // the moment's, as its written-ahead lines have it
  FightShape shape = FightShape::Short;
  bool may_name = false;             // the line may call the foe "Tarnished"
  StruckFirst::When struck_first = StruckFirst::When::No;  // the Tarnished struck them first (struck_first.hpp)
  LiveMoment moment;                 // its state, who is near, what one of its own just said, its own last lines
  std::span<const std::string> said; // what was said in this fight, oldest first
};
// The call's messages, from prompts/pool/.
[[nodiscard]] proto::Expected<std::vector<proto::Message>, std::string> fight_messages(
    std::span<const ContentFile> files, const FightAsk& ask);

}  // namespace en::core
