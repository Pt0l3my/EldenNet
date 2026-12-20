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
//
// Since the owner's O221 (Engine's K264) the round also says when a picture of the game's window is asked for:
// FoesMoments turns what a look or a reading of the flags brought (FoesWatch::happened) into the round's moments,
// each within an allowance of its own, and tallies the menus' open kinds and the three kept leads beside them. It
// takes no picture and knows nothing of one: the launcher does, outside the game.
#include <array>
#include <cstdint>
#include <optional>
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

  // What the last look brought, by the places' rows (episodes that hold a row alone): those it opened, those it
  // closed, and those still open whose character's health reads less than at its first look; and what the last
  // reading of the flags brought: the flags that changed, by their index in the round's list. kMost of each; the
  // rest are counted.
  struct Happened {
    static constexpr std::size_t kMost = 16;
    std::array<std::uint16_t, kMost> opened{}, closed{}, falling{}, flags{};
    std::uint8_t opened_n = 0, closed_n = 0, falling_n = 0, flags_n = 0;
    std::uint32_t more = 0;  // beyond kMost, of the last look and the last reading together
  };
  [[nodiscard]] const Happened& happened() const noexcept { return happened_; }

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
  Happened happened_;
};

// The round's moments (K264, 1c), and the menus beside the foes (K264, 4). Each kind has an allowance of its own,
// so that one busy place, flag or menu cannot use up the launcher's pictures: what is beyond it is counted
// (WorldFoes::moments_held) and not told. A look tells the launcher one moment at most, the first of this order:
// the main player's health at nothing, an episode's end, an episode's start, the menus' number, a lead, ten
// seconds on in an episode of falling health; the others of the same look are rows all the same.
//
// Since Engine's K279 (the owner's O222), two kinds more, each told only by a look that tells nothing else:
// - "after": two seconds on from a watched flag's change or an episode's end that was a moment, for what follows
//   it (the first of a run of them, and once more for the last where that came half a second or more later);
// - "steady": half a minute with no picture of any kind, while the launcher takes pictures, a save is loaded (the
//   main player's health reads) and the menus' number has not the system page's bit.
// And the look says whether the menus' number has that bit (system_page), for the launcher to take no picture by:
// that page shows the Tarnished's name. It says so for a second longer than the bit stands: a page may still be
// drawn, going, when its bit has gone.
class FoesMoments {
 public:
  static constexpr std::uint32_t kOpensAPlace = 6;    // an episode's start, for one place
  static constexpr std::uint32_t kClosesAPlace = 6;   // its end
  static constexpr std::uint32_t kEveryAPlace = 20;   // ten seconds on, charged to the first place with room
  static constexpr std::uint32_t kChangesAFlag = 16;  // a watched flag's changes
  static constexpr std::uint32_t kTimesAState = 3;    // a state of the menus coming
  static constexpr std::uint64_t kStoodMs = 500;      // a state of the menus counts once it stood this long
  static constexpr std::uint64_t kEveryMs = 10'000;
  static constexpr std::uint64_t kAfterMs = 2'000;     // "after": this long on from a flag's change or an end
  static constexpr std::uint64_t kAfterApartMs = 500;  // a second one, for a later moment this far from the first
  static constexpr std::uint32_t kAftersARun = 200;
  static constexpr std::uint64_t kSteadyMs = 30'000;   // "steady": this long with no picture
  static constexpr std::uint32_t kSteadiesARun = 240;
  static constexpr std::uint64_t kSystemGoneMs = 1'000;  // the system page counts as up this long after its bit

  // What the look's frame read of the menus, as read: the three kept leads in the catalogue's order, the open
  // kinds, and the open kinds' bits for a talk's subtitle and for the main menu's system page by the layout's own
  // table (0: the table names none).
  struct Menus {
    bool asked = false, failed = false;
    std::array<std::optional<std::uint64_t>, 3> leads{};
    std::optional<std::uint32_t> open_kinds;
    std::uint32_t subtitle_bit = 0;
    std::uint32_t system_bit = 0;
  };

  // The launcher's pictures as the shared block holds them: whether it takes any (its state says a copy), and
  // the last one (proto::watch::last_shot_cost): how many pictures' cost it has written, and the last one's moment
  // (the round's time and the kind) with its two times.
  struct Picture {
    bool on = false;
    std::uint32_t count = 0;
    std::uint64_t moment_ms = 0;
    std::uint32_t kind = 0;
    std::uint32_t copy_us = 0, encode_us = 0;
  };

  // Who is near in the look's frame, nearest first (WorldFoes::kMomentNear at most): a moment's reference.
  struct Scene {
    std::array<gal::WorldFoes::MomentNear, gal::WorldFoes::kMomentNear> nearest{};
    std::uint8_t near_n = 0;
  };

  // A near character as the frame's list read it: the game's two numbers for it (0: none read), the list's
  // distance in metres (negative: none) and its two bits.
  struct Near {
    std::uint32_t entity = 0;
    std::uint32_t param = 0;
    float distance = -1.0f;
    bool on_screen = false;
    bool dead = false;
  };
  // The scene of a frame's list: its nearest, nearest first, the ones with no distance after the others in the
  // list's order; a distance in tenths of a metre, rounded, and kNoDistance where none was read or it is past
  // what the row holds.
  [[nodiscard]] static Scene scene_of(std::span<const Near> list);

  // After FoesWatch::flags: the moments of that reading, each with the last look's reference (a reading of the
  // flags has no frame of its own). Returns the kind to tell the launcher (proto::watch::kMoment*), or kMomentNone.
  std::uint32_t flags(const FoesWatch::Happened& h, std::uint64_t ms, gal::WorldFoes& out);
  // After FoesWatch::look: the moments of that look, and the menus' tally.
  std::uint32_t look(const FoesWatch::Happened& h, const FoesWatch::Self& self, const Scene& scene,
                     const Menus& menus, std::uint64_t ms, gal::WorldFoes& out);
  // Before a look or a reading of the flags: the launcher's last picture. A new one (its count moved) puts its
  // cost in its moment's row (the last told row of that time and kind), and the steady pictures count from the
  // next look.
  void picture(const Picture& p, gal::WorldFoes& out);
  // Whether the system page is up, or was within the last second: by the last look that read the menus' number.
  [[nodiscard]] bool system_page() const noexcept { return system_; }

 private:
  struct State {
    std::uint32_t kinds = 0, menu_up = 0, npc_menu = 0, hud_state = 0;
    [[nodiscard]] bool operator==(const State&) const noexcept = default;
  };
  // Adds a moment; the first of a call is the one told. Returns its row (kNoRow: counted, not kept).
  std::uint16_t add(std::uint32_t kind, std::uint32_t what, std::uint64_t ms, gal::WorldFoes& out);
  // A flag's change or an episode's end that was a moment, at `ms`, in `row`: an "after" is due.
  void follow(std::uint16_t row, std::uint64_t ms);
  void menus(const Menus& menus, std::uint64_t ms, gal::WorldFoes& out);

  std::uint32_t tell_ = 0;  // the kind this call tells (kMomentNone: none yet)
  FoesWatch::Self self_;    // the last look's, for a moment's reference
  Scene scene_;
  std::array<std::uint8_t, gal::WorldFoes::kPlaces> opens_{}, closes_{}, every_{};
  std::array<std::uint8_t, gal::WorldFoes::kFlags> flag_times_{};
  bool alive_seen_ = false, was_zero_ = false;
  bool falling_ = false;
  std::uint64_t every_from_ = 0;
  State cur_, settled_;
  bool cur_valid_ = false, cur_done_ = false, settled_valid_ = false;
  std::uint64_t cur_since_ = 0;
  // "after": the one due, and one more for a later moment of the same run.
  bool after_due_ = false, again_due_ = false;
  std::uint64_t after_at_ = 0, again_at_ = 0;
  std::uint16_t after_of_ = gal::WorldFoes::kNoRow, again_of_ = gal::WorldFoes::kNoRow;
  std::uint32_t afters_ = 0;
  // "steady": counted from the last picture, the last one told, or the last look without a save.
  bool steady_started_ = false, pictured_ = false, pictures_on_ = false;
  std::uint64_t steady_from_ = 0;
  std::uint32_t steadies_ = 0;
  std::uint32_t pictures_seen_ = 0;
  bool system_ = false;
  std::uint64_t system_until_ = 0;
};

}  // namespace en::shell
