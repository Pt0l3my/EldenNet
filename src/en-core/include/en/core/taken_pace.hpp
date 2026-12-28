// How long the game's hidden lines stand (O267, O279; proposal 0018 §3). A line of the game's stands as long as its
// voice, and a hidden one has one of the game's own silent sounds for a voice. So the length of each is chosen here:
// the hidden lines of a passage together last at least as long as the person's own version, and not much longer. Then
// the game's talk isn't over long before ours, and nobody stands waiting after it.
//
// - The game reads a line's row once, as the line begins: what has begun keeps its length.
// - A passage begins with the short sound and ends with the long ones, so what isn't known yet can still be mended: a
//   voice whose sound isn't made, a page that takes longer.
// - A hidden line that ends well before its sound was hurried on by the player, with the game's own key for it.
//
// Pure; it knows the lines by the game's numbers alone.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/core/schedule.hpp"

namespace en::core {

// A line of the game's to be hidden, with the silence that stands in for its voice.
struct Hush {
  std::uint32_t line = 0;
  std::uint32_t ms = 0;

  friend bool operator==(const Hush&, const Hush&) = default;
};

// What the one who writes tells: how long the silent sounds are that it found, and which lines are hidden in truth.
// None found, or nobody who writes: nothing can be hidden.
struct HushNow {
  std::vector<std::uint32_t> lengths_ms;
  std::vector<std::uint32_t> held;

  friend bool operator==(const HushNow&, const HushNow&) = default;
};

class TakenPace {
 public:
  // So much sooner than its sound a hidden line ends when the player goes on: more than a look or two at the game.
  static constexpr Mono kSoonerMs = 300;

  // The hidden lines of one passage, in order, none once the game is beyond them; and how long ours still takes for it,
  // 0 where that isn't known.
  struct Passage {
    std::span<const std::uint32_t> lines;
    Mono ours_ms = 0;
  };

  // The line the game says now, 0 for none. True once when the one before it was hurried on.
  [[nodiscard]] bool look(std::uint32_t line, Mono now);
  // The passages in the talk's order. Without a silent sound, nothing.
  [[nodiscard]] std::vector<Hush> plan(std::span<const Passage> passages, std::span<const std::uint32_t> lengths_ms,
                                       Mono now);
  void clear();

 private:
  [[nodiscard]] std::optional<std::uint32_t> given(std::uint32_t line) const;

  std::vector<Hush> given_;           // as last planned
  std::vector<std::uint32_t> begun_;  // of this talk
  std::uint32_t line_ = 0;
  Mono since_ = 0;
  std::optional<std::uint32_t> stands_;  // how long the line that is said now stands, where it is hidden
};

}  // namespace en::core
