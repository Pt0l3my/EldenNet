#pragma once
// The steps of an event script that set one flag or take it back. That these kinds do is a lead that the player's own
// files bear out: 213 of 228 great foes' falls set the foe's own number by one of them (0013 §15.5).
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "en/dk/script.hpp"
#include "little.hpp"

namespace en::dk {

inline constexpr std::uint32_t kActs = 2003;  // the game's number for the steps that do something to the world's state
inline constexpr std::array<std::uint32_t, 3> kSetFlag = {2, 66, 69};

inline bool known_to_set(const Script::Step& s) noexcept {
  return s.bank == kActs && std::find(kSetFlag.begin(), kSetFlag.end(), s.kind) != kSetFlag.end();
}

struct FlagStep {
  enum class Of : std::uint8_t { Number, Event, Slot };  // the flag `number`; the event's own; the event's and its slot's
  Of of = Of::Number;
  std::uint32_t number = 0;
  bool on = false;
};

// nullopt for numbers that aren't laid out as such a step's.
inline std::optional<FlagStep> flag_step(const Script::Step& s) noexcept {
  std::uint32_t of = 0, on = 0;
  FlagStep out;
  if (s.numbers.size() == 12) {
    of = little::u8(s.numbers, 0), out.number = little::u32(s.numbers, 4), on = little::u8(s.numbers, 8);
  } else if (s.numbers.size() == 8) {
    out.number = little::u32(s.numbers, 0), on = little::u8(s.numbers, 4);
  } else {
    return std::nullopt;
  }
  if (of > 2 || on > 1) return std::nullopt;
  out.of = static_cast<FlagStep::Of>(of), out.on = on == 1;
  return out;
}

}  // namespace en::dk
