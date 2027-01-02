#pragma once
// The answer the Tarnished gave in words, chosen in the game's own list or question for them (O286; proposal 0024 §7):
// the light is moved to its line, one line at a time, and the line is chosen, by single taps that GraceUI gives the
// game's read of the keyboard (its `tap_list`). This is the order of it, and every way it stops. Pure: the shell's
// overlay side brings what the game's window shows and makes the taps.
//
// - **Looked at before each tap and after it.** A tap is asked for on a look at the game's window that is newer than
//   the end of the tap before, and the light must have gone where it was sent. The choice is asked for only on a look
//   that shows the right line lit, and while our own box holds the player's keys, mouse and pad: it is open as long as
//   the question stands, so no key of theirs answers instead.
// - **Shown to work before the first choice.** Until the light has once been seen where a tap sent it, nothing is
//   chosen in this run of the game: where the wanted line is lit already, the light goes one line away and back first.
//   So it is known that the game hears the taps, and that the lit line read is the one on the screen. A window with one
//   line has nothing to choose wrongly, and nowhere to go.
// - **A light that may have moved unseen is given a moment.** The game shows it a frame or two later than it moved. So
//   after the camera was turned, and after a tap that is said never to have arrived, only a look from `kPickSettleMs`
//   later tells where it is. Else the line would be chosen that the light is just leaving.
// - **Straight there, never round.** A list goes round at its ends and a question doesn't, so neither is asked to.
// - **Chosen once.** After the choice's tap was taken nothing more is pressed, whatever comes. The number that the
//   game gives for what was chosen must be the wanted one; another one means that what is known of this window is
//   wrong, and nothing is chosen for the player any more until the next start (`spoiled`).
// - **Where the choice opens a page of the game's at once**, as a shop's does, its number is first seen with that page up
//   already (the owner's round with prealpha.25: four of four). There it can only say yes: whether it may be another
//   number for a good reason nobody has seen yet, so another is told in the log and spoils nothing.
// - **Whatever isn't as it was ends it**: another window, another number of lines, something chosen by hand, the player
//   pressing, the time up. Then the player chooses by hand, as without EldenNet.
#include <cstdint>
#include <optional>
#include <string_view>

#include "en/core/game_question.hpp"

namespace en::shell {

inline constexpr std::uint64_t kPickMs = 5'000;       // from the first step to the choice's tap
inline constexpr std::uint64_t kPickLookMs = 1'200;   // for the light to stand where a tap sent it: two slow snapshots
inline constexpr std::uint64_t kPickFreshMs = 150;    // how old the look may be on which a tap is asked for
inline constexpr std::uint64_t kPickSettleMs = 100;   // the light may show where it is so much later than it moved
inline constexpr std::uint64_t kPickChosenMs = 2'000; // for the game to say what was chosen
inline constexpr std::uint32_t kPickSpareTaps = 2;    // beyond the lines there are to go, for taps that never arrived
inline constexpr std::uint32_t kPickLines = 16;       // no list of the game's is longer

// The game's window at one look.
struct WindowSeen {
  std::uint32_t id = 0;     // core::GameQuestion's
  std::uint32_t lines = 0;  // that it shows, and which is lit, from 0
  std::uint32_t lit = 0;
  std::optional<std::int64_t> chosen;  // the chosen one's own number, once something was
  std::uint64_t at = 0;                // when it was looked at
  // Or the number that stood there once the window had given way to a page of the game's.
  std::optional<std::int64_t> after{};

  friend bool operator==(const WindowSeen&, const WindowSeen&) = default;
};

enum class Tap : std::uint8_t { None, Up, Down, Choose };
// What became of the one asked for last.
enum class Tapped : std::uint8_t {
  Nothing,  // no news
  Taken,    // under way
  Given,    // the game read it
  Unread,   // it never arrived
  Player,   // the player pressed something, or GraceUI let go of it for a reason of its own
  Later,    // not just now: ask again
  Refused,  // not at all: the player hasn't allowed it, or too many
};

// For the log, and what the core is told.
enum class PickEnd : std::uint8_t {
  Done,     // chosen, and the game says so
  Gone,     // the window went, or somebody chose by hand: nothing left to do
  Changed,  // it isn't the window that was read
  Lost,     // the light didn't go where it was sent
  Player,   // the player pressed something
  Refused,  // GraceUI takes no taps of ours
  Late,     // out of time
  Wrong,    // the game chose another line than the wanted one
};
[[nodiscard]] std::string_view to_string(PickEnd e) noexcept;
// The number that the game gave after the choice: none seen, the wanted line's, or another.
enum class PickSaid : std::uint8_t { None, Wanted, Other };
[[nodiscard]] std::string_view to_string(PickSaid s) noexcept;
// What the core hears of it; empty: nothing, for the window's going tells it.
[[nodiscard]] std::optional<core::ChoiceEnd> told(PickEnd e) noexcept;

class LinePick {
 public:
  // Nothing while one is under way, or after one that went wrong.
  // `moving`: the light may have been moved until now, so only a look from a moment later tells where it is.
  bool begin(const core::ChosenAnswer& wanted, std::uint32_t lines, std::uint64_t now, bool moving = false);

  struct In {
    std::uint64_t now = 0;
    std::optional<WindowSeen> seen;  // the newest look; empty: no window of the game's is up
    bool ours = false;               // our own box holds the keyboard, the mouse and the pad
    Tapped tapped = Tapped::Nothing;
  };
  struct Out {
    Tap tap = Tap::None;
    std::optional<PickEnd> end;
  };
  Out step(const In& in);
  void stop() noexcept { want_.reset(); }  // the feature is turned off, the world is left

  [[nodiscard]] bool busy() const noexcept { return want_.has_value(); }
  [[nodiscard]] bool spoiled() const noexcept { return spoiled_; }
  [[nodiscard]] bool proven() const noexcept { return proven_; }  // the light has gone where it was sent
  // Of the last one, for the log: the moves, whether the choice's tap was taken, and the number that was there after it.
  [[nodiscard]] std::uint32_t taps() const noexcept { return taps_; }
  [[nodiscard]] bool chose() const noexcept { return chose_; }
  [[nodiscard]] PickSaid said() const noexcept { return said_; }

 private:
  Out ended(PickEnd e);

  std::optional<core::ChosenAnswer> want_;
  std::uint32_t lines_ = 0;
  std::uint64_t since_ = 0;
  Tap asked_ = Tap::None;       // the tap that was asked for and isn't over
  bool chose_ = false;          // the choice's tap was taken: nothing is pressed any more
  std::uint64_t over_at_ = 0;   // the end of the last tap: only a look after it counts
  std::uint32_t to_ = 0;        // where the last move leads
  bool moved_ = false;          // it was read, and the light hasn't been seen there yet
  std::uint32_t taps_ = 0, most_ = 0;
  PickSaid said_ = PickSaid::None;
  bool spoiled_ = false, proven_ = false;
};

}  // namespace en::shell
