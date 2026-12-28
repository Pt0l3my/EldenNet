#pragma once
// Where an event script has a body that a caller names play a movement (0013 §26; DataPiler DP66). Numbers alone, of the
// bodies asked about: the event, the movement and whom the body is to turn to.
//
// Two kinds of step are known, both as leads: one plays a movement, the other turns a body to another and may play one as
// it does. So that a wrong lead is seen, a step of any other kind that holds one of these bodies and one of the movements
// that the caller names is told too, by its bank and kind.
//
// Not seen: what the game's own program or a character's talk script has a body play.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/script.hpp"
#include "en/dk/walked.hpp"

namespace en::dk {

inline constexpr std::uint32_t kPlayBank = 2003, kPlayKind = 18;
inline constexpr std::uint32_t kTurnBank = 2004, kTurnKind = 14;

struct BodyPlay {
  std::uint32_t body = 0;      // as the step has it: a body's own number, or that of a group of bodies
  std::uint32_t event = 0;     // in which the step stands
  std::uint32_t bank = 0, kind = 0;
  std::int32_t movement = 0;   // -1 or 0 for a turn that names none
  std::uint32_t target = 0;    // whom it turns to; 0 for a step that has none
  friend auto operator<=>(const BodyPlay&, const BodyPlay&) = default;
};

struct BodyPlays : Walked {
  std::uint32_t played = 0;    // steps of the first kind, whoever's they are, and
  std::uint32_t turned = 0;    // of the second
  std::uint32_t named = 0;     // of both, those with one of the movements asked about
  std::vector<BodyPlay> plays;  // each once, in the order they were met
};

struct PlayLimits {
  std::uint32_t max_depth = 8;         // events started by one another
  std::uint64_t max_work = 4'000'000;  // steps gone through, and numbers held against those asked about
  std::uint32_t max_plays = 65'536;
};

// `shared` holds the events that every map's script may start; nullptr when it can't be read. The body 0 is none.
[[nodiscard]] BodyPlays find_plays(const Script& script, const Script* shared, std::span<const std::uint32_t> bodies,
                                   std::span<const std::uint32_t> movements, const PlayLimits& limits = {});

}  // namespace en::dk
