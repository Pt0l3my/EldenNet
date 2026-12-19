#pragma once
// The foes watch's tally (the thirty-sixth read round, plan 19; en/gal/foes.hpp says what the round is). Portable,
// so that the same code is tested on Linux and under Wine. It turns the reader's looks into the round's rows:
// - a place is where a word of the HUD's object, or of an object one word behind it, named a character near by;
// - an episode is a place naming one character from one look to a later one, with the character's health on the
//   way, the main player's at its end, and the 32-bit words around the place that stood still throughout;
// - an episode's outcome is THE ROUND'S OWN RULE, never Augur's (Engine's K237): felled where the character's
//   health read nothing in the episode's last look or in the look that ended it, or its dead bit stood; else died
//   where the main player's health read nothing in a look of the episode or in the one that ended it; else left;
// - a change is a watched flag's answer turning, with the look's time and the game's clock.
// Nothing is allocated here: every row is in the caller's WorldFoes. The handles stay in this object and are
// never written.
#include <array>
#include <cstdint>
#include <span>

#include "en/gal/foes.hpp"

namespace en::shell {

class FoesWatch {
 public:
  // What the same frame read of the main player and the world, beside the look.
  struct Self {
    bool hp_read = false;
    std::uint32_t hp = 0;
    std::uint32_t block = 0;  // 0: not read
    bool clock = false;
    std::uint8_t hour = 0;
    std::uint8_t minute = 0;
  };

  // One look, at `ms` by the reader's clock. A look that did not read the head ends every episode, as a look that
  // read it and found the place empty does.
  void look(const gal::FoesLook& l, const Self& self, std::uint64_t ms, gal::WorldFoes& out);

  // The watched flags' answers, in the list's order (bit 0: answered; bit 1: set), with the time and the clock.
  void flags(std::span<const std::uint8_t> states, const Self& self, std::uint64_t ms, gal::WorldFoes& out);

  // The characters of the episodes that are open, for the next look to ask their health of (FoesLook::kWatched at
  // most); returns how many.
  [[nodiscard]] std::size_t open_handles(std::span<std::uint64_t> into) const noexcept;

 private:
  static constexpr std::size_t kOpen = 64;
  static constexpr std::uint32_t kNotKept = 0xFFFF'FFFFu;  // open, counted as dropped once, and holding no row
  struct Open {
    std::uint32_t place = 0;
    std::uint32_t episode = kNotKept;
    std::uint64_t handle = 0;
    bool seen = false;
  };
  void close(const Open& o, const gal::FoesLook& l, const Self& self, std::uint64_t ms, gal::WorldFoes& out);

  std::array<Open, kOpen> open_{};
  std::size_t open_n_ = 0;
};

}  // namespace en::shell
