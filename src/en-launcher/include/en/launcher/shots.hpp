// The foes watch's pictures (plan 19; the owner's O221 and O222, Engine's K264, K268 and K279): which moment of the
// round gets a picture of the game's window, how many a run takes, how large one is, which part of the window it
// shows, what its file is called, when another window covers the game's, and when a picture is kept back for what
// it would show of the tester's. Pure: the capture itself is the Windows launcher's, compiled only where the probe
// option is on (src/win/probe/shots.cpp); this is built and tested in every build.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace en::launcher {

// K279, as the owner widened K264's (O222): no limit by the second, only a floor between two pictures as a guard
// against a fault of ours.
struct ShotLimits {
  std::uint32_t most = 1200;                            // pictures in a run
  std::uint64_t bytes_most = 300ull * 1024 * 1024;      // and their size together, whichever comes first
  std::uint32_t gap_ms = 100;                           // the floor between two pictures
  std::uint32_t side = 1920;                            // the longer side, in pixels
  // Kept back for the moments that are rare and say most (a watched flag's change, the main player's health at
  // nothing): the other kinds stop this many pictures before the run's cap.
  std::uint32_t reserve = 60;
};

enum class ShotVerdict : std::uint8_t { Take, Rate, Cap, Away, Covered, Failed, Private };

struct ShotCounts {
  std::uint32_t taken = 0;
  std::uint32_t rate = 0;     // moments with no picture: one was taken within the floor before, or the launcher
                              // saw only the last of several
  std::uint32_t cap = 0;      // the run's cap, in number or in size, or the kind's own
  std::uint32_t away = 0;     // the game's window was not in front, or minimised
  std::uint32_t failed = 0;   // the capture gave nothing
  std::uint32_t covered = 0;  // another window lay over the game's
  std::uint32_t kept_back = 0;  // the round read the main menu's system page, which shows the Tarnished's name:
                                // not taken, or taken and deleted again when the next look read it
  std::uint64_t bytes = 0;
};

class ShotPlan {
 public:
  explicit ShotPlan(ShotLimits limits = {}) noexcept : limits_(limits) {}

  // Whether the moment of `kind` (proto::watch::kMoment*) gets a picture now, by the launcher's clock; a moment
  // that gets none is counted here by its reason. The test picture keeps to the caps and not to the floor.
  // `system_page`: the round's last look read the main menu's system page (proto::watch::kLookSystem).
  [[nodiscard]] ShotVerdict ask(std::uint32_t kind, std::uint64_t now_ms, bool in_front,
                                bool system_page = false) noexcept;
  // The picture asked for was written: its size.
  void took(std::uint64_t now_ms, std::uint64_t bytes) noexcept;
  // A picture that was written is deleted again (ShotHold): it no longer counts as taken.
  void untook(std::uint64_t bytes) noexcept;
  // It was not.
  void failed() noexcept { ++counts_.failed; }
  // It was not taken: another window lay over the game's (shot_cover).
  void covered() noexcept { ++counts_.covered; }
  // Moments before the test picture: none of them is pictured, each counted by what the test picture waits for.
  void waited(std::uint32_t n, ShotVerdict why) noexcept;
  // Moments the launcher never saw singly: the round's count rose by `n` more than the one it was told of.
  void missed(std::uint32_t n) noexcept { counts_.rate += n; }

  [[nodiscard]] const ShotCounts& counts() const noexcept { return counts_; }
  [[nodiscard]] const ShotLimits& limits() const noexcept { return limits_; }

 private:
  ShotLimits limits_;
  ShotCounts counts_;
  std::uint64_t last_ms_ = 0;
  bool any_ = false;
};

// Pictures written since the round's last look, until the next look says whether they may stay (K279): the round
// looks five times a second, so the system page can come up between the look a picture went by and the picture.
// A picture taken while the look count stood at L is settled by the first count above L: deleted if that look
// reads the system page, let go otherwise.
struct ShotHeld {
  std::uint32_t id = 0;  // the caller's own number for the file
  std::uint32_t look = 0;
  std::uint64_t bytes = 0;
};
class ShotHold {
 public:
  static constexpr std::size_t kMost = 16;
  // False: no room, and the picture stays as it is.
  bool add(std::uint32_t id, std::uint32_t look, std::uint64_t bytes) noexcept;
  // The round's look count and whether that look read the system page: the pictures to delete, into `out` (as
  // many as it holds; kMost is always enough). Every picture of an earlier look leaves the hold.
  [[nodiscard]] std::size_t settle(std::uint32_t looks, bool system_page, std::span<ShotHeld> out) noexcept;
  [[nodiscard]] std::size_t size() const noexcept { return n_; }

 private:
  std::array<ShotHeld, kMost> held_{};
  std::size_t n_ = 0;
};

// A picture's file name: the round's time in milliseconds and our own label for the moment's kind, nothing else.
// "shot-000012345-flag.jpg".
// The rule itself is en-proto's (watch.hpp), which the command-line tool's contact sheet shares (K289).
[[nodiscard]] std::string shot_name(std::uint64_t round_ms, std::uint32_t kind);
// Whether a file name is one of ours (so that a new run clears only its own pictures).
[[nodiscard]] bool is_shot_name(std::string_view name) noexcept;

// The size a window of `width` by `height` is kept at: the longer side at most `side`, the shape kept, never
// enlarged, never less than one pixel a side. A window of no size gives no size.
struct ShotSize {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};
[[nodiscard]] ShotSize shot_size(std::uint32_t width, std::uint32_t height, std::uint32_t side) noexcept;

struct ShotRect {
  std::int32_t left = 0, top = 0, right = 0, bottom = 0;
  [[nodiscard]] bool overlaps(const ShotRect& o) const noexcept {
    return left < right && top < bottom && o.left < o.right && o.top < o.bottom && left < o.right &&
           o.left < right && top < o.bottom && o.top < bottom;
  }
};

// The part of the game's window a picture shows (K279): the game's own drawn image. The game draws at sixteen to
// nine; in a window wider than that it leaves both sides empty (seen in the thirty-sixth round's pictures), and
// those are cut away, so that nothing the system or another program draws there is in a picture. A window that is
// not wider is kept whole: what the game does there has not been seen. In the window's own coordinates.
[[nodiscard]] ShotRect shot_image(std::uint32_t width, std::uint32_t height) noexcept;

// Whether a picture is of one colour throughout (the first way's answer for a window it cannot read): rows of
// `stride` bytes, three bytes a pixel, looked at on a grid of at most 64 by 64 pixels, each channel within eight
// steps of itself. A picture of no size is blank.
[[nodiscard]] bool shot_blank(std::span<const std::uint8_t> pixels, std::uint32_t width, std::uint32_t height,
                              std::size_t stride) noexcept;

// Whether another window covers the game's (K268): a picture is a copy of the screen where the inside of the game's
// window lies, so it is the game's own only while nothing else is drawn there. Every top-level window above the
// game's in the system's order is looked at: one that is shown, not cloaked, not minimised and not the game's own
// or one the system leaves out of copies, and that overlaps the inside of the game's window, covers it. A plain
// window that does so means no picture (Covered). A layered one (an overlay, which may draw nothing or little)
// does not stop the picture and is told apart (Layered), so that the tester can be told that what it draws may
// be in the pictures.
struct ShotAbove {
  ShotRect rect;
  bool shown = false;      // the system's visible bit
  bool cloaked = false;    // the system's cloak: there, and not drawn
  bool minimised = false;
  bool layered = false;
  bool games_own = false;  // of the game's own process
  bool left_out = false;   // a window of ours that the system leaves out of copies of the screen
};
enum class ShotCover : std::uint8_t { Clear, Layered, Covered };
[[nodiscard]] ShotCover shot_cover(const ShotRect& inside, std::span<const ShotAbove> above) noexcept;

// What the launcher tells the tester about the pictures, in plain words, on the console alone. The test picture's
// place is written with the system's own name for the folder, so that no path of the tester's is in any line.
[[nodiscard]] std::string shot_test_text(bool layered, std::string_view folder);
// Beside a package's list of steps the test picture is deleted at once: that folder goes out with the tester's logs.
[[nodiscard]] std::string shot_ready_text(std::string_view folder);
[[nodiscard]] std::string shot_none_text();
[[nodiscard]] std::string shot_covered_text();
// What the list says for a moment once the tester has asked for a picture: the key does nothing else that is seen.
[[nodiscard]] std::string shot_said_text(ShotVerdict v);
[[nodiscard]] std::string shot_kept_back_text();
// The same verdict where the layout names no bit for the system page (proto::watch::kLookBlind): no picture at all.
[[nodiscard]] std::string shot_blind_text();
// Both of them beside a package's list of steps, where EldenNet itself says when a page with that name may be up.
[[nodiscard]] std::string shot_list_none_text(bool blind);

}  // namespace en::launcher
