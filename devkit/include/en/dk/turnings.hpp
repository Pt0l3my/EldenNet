#pragma once
// Which of a character's movements turn its body on the spot, whatever their numbers are (0013 §27; DataPiler DP67).
// Of each movement the way of the body as a whole alone, from its first moment to its last, and never how its limbs move.
//
// Beside the curves of the limbs a movement's file has a list with where the whole body stands and how far it is turned
// at each moment. How that is laid out is a lead, and the counts beside the answer bear it out or not.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct MovementWay {
  enum class Says : std::uint8_t {
    None,     // there is no such movement
    Still,    // its file has no way of the whole body: nothing but the limbs moves
    Read,
    Unclear,  // something like a way is there, and it doesn't hold together, or two that differ
    Other,    // the file isn't laid out as is known here
  };
  Says says = Says::None;
  double turned = 0;        // degrees about the upright, those past a whole turn as well; the sign is the side
  double moved = 0;         // metres from where it begins to where it ends
  std::uint32_t lasts = 0;  // milliseconds
  bool agrees = false;      // which is as long as the curves of the limbs say
};
[[nodiscard]] MovementWay read_movement_way(std::span<const std::byte> file) noexcept;

inline constexpr double kTurnsFrom = 20.0;    // degrees: from here on a movement counts as one that turns the body,
inline constexpr double kOnTheSpot = 1.0;     // and on the spot when it ends less than so many metres away
inline constexpr std::array<double, 3> kTurnSteps = {67.5, 112.5, 157.5};  // an eighth, a quarter, three eighths, more

struct Turning {
  std::uint32_t number = 0;
  bool named = false;  // asked for, so it is told whatever it does
  MovementWay way;
};

struct Turnings {
  std::uint32_t binders = 0;  // of the character's movements, that are there
  std::uint32_t unread = 0;   // of them, those that can't be read
  std::optional<Fault> why;   // the first of them
  std::uint32_t files = 0;    // movements that have a file, each once
  std::uint32_t again = 0;    // further files of the same ones
  std::uint32_t other = 0, still = 0, unclear = 0, read = 0;  // the movements by what their files say; `files` in all
  std::uint32_t agree = 0;    // of those read, as long as their curves say
  std::uint32_t turned = 0;   // of those read, that turn the body, wherever it ends
  std::array<std::array<std::uint32_t, 4>, 2> steps{};  // of these, on the spot: by the side (first above zero) and how far
  std::vector<Turning> found;  // one for each asked for, in that order; then all others on the spot, by their numbers
};

// NotFound when none of the character's binders is there; or a fault of looking them up.
[[nodiscard]] proto::Expected<Turnings, Fault> find_turnings(const GameFiles& files, std::uint16_t character,
                                                             std::span<const std::uint32_t> wanted);

}  // namespace en::dk
