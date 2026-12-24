#pragma once
// The steps of an event script that set a flag or take it back, one alone or a range of them. That these kinds do is a
// lead that the player's own files bear out: 213 of 228 great foes' falls set the foe's own number by one of the first
// (0013 §15.5), and all steps of the second are laid out alike (§15.10).
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "en/dk/flags.hpp"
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

// A step that sets flags or takes them back, in an event of this number that was started in this slot.
struct FlagChange {
  FlagPlace::How how = FlagPlace::How::Alone;
  std::uint32_t first = 0, last = 0;  // the one flag twice, when it is alone
  bool on = false;
};

inline constexpr std::uint32_t kPickOne = 17, kRange = 22, kRangeForAll = 63;

inline bool takes_range(const Script::Step& s) noexcept {
  return s.bank == kActs && (s.kind == kPickOne || s.kind == kRange || s.kind == kRangeForAll);
}

// nullopt for numbers that aren't laid out as such a step's.
inline std::optional<FlagChange> flag_change(const Script::Step& s, std::uint32_t event, std::uint32_t slot) noexcept {
  if (!takes_range(s)) {
    const auto set = flag_step(s);
    if (!set) return std::nullopt;
    const std::uint32_t flag = set->of == FlagStep::Of::Number  ? set->number
                               : set->of == FlagStep::Of::Event ? event
                                                                : event + slot;
    return FlagChange{FlagPlace::How::Alone, flag, flag, set->on};
  }
  if (s.numbers.size() != 12) return std::nullopt;
  const std::uint32_t first = little::u32(s.numbers, 0), last = little::u32(s.numbers, 4);
  if (first > last || little::u8(s.numbers, 8) > 1) return std::nullopt;
  const auto how = s.kind == kPickOne ? FlagPlace::How::OneOfRange : FlagPlace::How::Range;
  return FlagChange{how, first, last, little::u8(s.numbers, 8) == 1};
}

}  // namespace en::dk
