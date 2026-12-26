#pragma once
// The counts that the library hands over as tallies: en_dk_count_talks, _voices, _models and _colours; and the steps of
// en_dk_named_steps and en_dk_talk_ways.
#include <cstdint>
#include <span>

#include "eldennet_devkit.h"
#include "en/dk/dcx.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/install.hpp"
#include "en/dk/paths.hpp"

namespace en::dk {

[[nodiscard]] constexpr std::int32_t number_of(FaultKind kind) noexcept {
  switch (kind) {
    case FaultKind::NotFound: return EN_DK_NOT_FOUND;
    case FaultKind::Busy: return EN_DK_BUSY;
    case FaultKind::Io: return EN_DK_IO;
    case FaultKind::Malformed: return EN_DK_MALFORMED;
    case FaultKind::Damaged: return EN_DK_DAMAGED;
    case FaultKind::TooLarge: return EN_DK_TOO_LARGE;
    case FaultKind::Unsupported: return EN_DK_UNSUPPORTED;
    case FaultKind::NoKey: return EN_DK_NO_KEY;
    case FaultKind::NoOodle: return EN_DK_NO_OODLE;
    case FaultKind::Stopped: return EN_DK_STOPPED;
  }
  return EN_DK_FAILED;
}

// A map's four numbers written as one.
[[nodiscard]] constexpr MapId map_of(std::uint32_t map) noexcept {
  return {static_cast<std::uint8_t>(map / 1'000'000 % 100), static_cast<std::uint8_t>(map / 10'000 % 100),
          static_cast<std::uint8_t>(map / 100 % 100), static_cast<std::uint8_t>(map % 100)};
}

// Whether every list is there, no longer than it may be and in its order.
[[nodiscard]] bool counts_ask_right(const en_dk_count_ask* ask) noexcept;

// Each answers an EN_DK_ number.
[[nodiscard]] std::int32_t count_talks_for(const GameFiles& files, const en_dk_count_ask& ask, en_dk_take_tally take,
                                           void* context);
[[nodiscard]] bool step_kinds_right(const en_dk_step_kind* kinds, std::uint32_t count);
[[nodiscard]] std::int32_t named_steps_for(const GameFiles& files, const en_dk_count_ask& ask,
                                           std::span<const en_dk_step_kind> kinds, en_dk_take_named_step take,
                                           void* context, en_dk_named_count& count);
[[nodiscard]] bool ways_ask_right(const en_dk_ways_ask* ways);
[[nodiscard]] std::int32_t talk_ways_for(const GameFiles& files, const en_dk_count_ask& ask, const en_dk_ways_ask& ways,
                                         en_dk_take_talk_way take, void* context, en_dk_way_count& count);
[[nodiscard]] std::int32_t count_voices_for(const Install& game, const GameFiles& files, const en_dk_count_ask& ask,
                                            en_dk_take_tally take, void* context);
[[nodiscard]] std::int32_t count_speakers_for(const Install& game, const GameFiles& files, const en_dk_count_ask& ask,
                                              en_dk_take_tally take, void* context);
[[nodiscard]] std::int32_t count_models_for(const Install& game, Unpacker* oodle, std::uint32_t most,
                                            en_dk_take_tally take, void* context);
[[nodiscard]] std::int32_t count_colours_for(const Install& game, Unpacker* oodle, std::uint32_t most,
                                             en_dk_take_tally take, void* context);

}  // namespace en::dk
