// The foes watch's pictures (plan 19; the owner's O221, Engine's K264 and K268): which moment of the round gets a
// picture of the game's window, how many a run takes, how large one is, what its file is called, and when another
// window covers the game's. Pure: the capture itself is the Windows launcher's, compiled only where the probe
// option is on (src/win/probe/shots.cpp); this is built and tested in every build.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace en::launcher {

struct ShotLimits {
  std::uint32_t most = 400;                             // pictures in a run
  std::uint64_t bytes_most = 100ull * 1024 * 1024;      // and their size together, whichever comes first
  std::uint32_t gap_ms = 1000;                          // at most one a second
  std::uint32_t side = 960;                             // the longer side, in pixels
  // Kept back for the moments that are rare and say most (a watched flag's change, the main player's health at
  // nothing): the other kinds stop this many pictures before the run's cap.
  std::uint32_t reserve = 60;
};

enum class ShotVerdict : std::uint8_t { Take, Rate, Cap, Away, Covered, Failed };

struct ShotCounts {
  std::uint32_t taken = 0;
  std::uint32_t rate = 0;     // moments with no picture: one was taken less than a second before, or the launcher
                              // saw only the last of several
  std::uint32_t cap = 0;      // the run's cap, in number or in size, or the kind's own
  std::uint32_t away = 0;     // the game's window was not in front, or minimised
  std::uint32_t failed = 0;   // the capture gave nothing
  std::uint32_t covered = 0;  // another window lay over the game's
  std::uint64_t bytes = 0;
};

class ShotPlan {
 public:
  explicit ShotPlan(ShotLimits limits = {}) noexcept : limits_(limits) {}

  // Whether the moment of `kind` (proto::watch::kMoment*) gets a picture now, by the launcher's clock; a moment
  // that gets none is counted here by its reason. The test picture keeps to the caps and not to the rate.
  [[nodiscard]] ShotVerdict ask(std::uint32_t kind, std::uint64_t now_ms, bool in_front) noexcept;
  // The picture asked for was written: its size.
  void took(std::uint64_t now_ms, std::uint64_t bytes) noexcept;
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

// A picture's file name: the round's time in milliseconds and our own label for the moment's kind, nothing else.
// "shot-000012345-flag.jpg".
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
struct ShotRect {
  std::int32_t left = 0, top = 0, right = 0, bottom = 0;
  [[nodiscard]] bool overlaps(const ShotRect& o) const noexcept {
    return left < right && top < bottom && o.left < o.right && o.top < o.bottom && left < o.right &&
           o.left < right && top < o.bottom && o.top < bottom;
  }
};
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
[[nodiscard]] std::string shot_test_text(bool layered);
[[nodiscard]] std::string shot_none_text();
[[nodiscard]] std::string shot_covered_text();

}  // namespace en::launcher
