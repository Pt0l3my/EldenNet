#pragma once
// Tools › Event monitor's Decisions (PAGES §4.6.8; roadmap S13.3.a): what became of each line somebody had a mind to
// say, in plain data the core fills (Core::fates) and en-overlay's page words. Ids and words of ours alone: never a
// line's text, a stage, or a speaker's name (the page names whom the Tarnished has met; SP5).
#include <cstdint>
#include <string>
#include <vector>

#include "en/proto/seen.hpp"

namespace en::proto {

struct LineFate {
  enum class Result : std::uint8_t {
    Waiting,  // asked for, or chosen and not drawn yet
    Played,
    Dropped,  // chosen, then let go before it showed: `why`
    Refused,  // a rule held it before it was chosen: `why`
  };
  enum class Source : std::uint8_t { None, Written, Prepared, Live };  // a seed, a pool's line, a model's own
  std::string trigger;  // the reaction's or the motive's id
  SeenActor who;
  bool own = false;  // a persona's own line (a motive), not a reaction
  Result result = Result::Waiting;
  Source source = Source::None;
  std::string why;                // "gate:<held>", "pace:<hold>", "late", "another", or a dropped line's word
  std::uint64_t until_play_ms = 0;  // when a pacing rule lets go by itself; 0: not known
  std::uint32_t times = 1;        // the same refusal again while it stood counts here, not as a row
  std::uint16_t journey = 0;  // from 1, as the store and the pages number them
  std::uint64_t t_play_ms = 0;  // the last time, for a refusal

  friend bool operator==(const LineFate&, const LineFate&) = default;
};

}  // namespace en::proto
