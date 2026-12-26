// Where a package's list of steps stands: in the game's own picture, drawn by EldenNet through GraceUI, or in the
// launcher's window (O265; en-proto's steps_view.hpp is the way between the two). Never in both: the owner's report of
// 2026-12-26 was the window coming back over the picture's list, again and again, because it did so whenever another
// program's window stood in front for a moment, one that takes a picture of the screen for instance.
#pragma once
#include <cstdint>

namespace en::launcher {

class StepsPlace {
 public:
  // The picture has been without the list for so long, with the game in front: it won't draw it again (another mod's
  // picture took its place, for instance). Longer than a stutter, or than a loading that holds the game's frames up.
  static constexpr std::uint64_t kLostMs = 20000;

  struct Seen {
    bool in_picture = false;  // a frame of the last second had the list in it
    bool minimised = false;   // the game's window is: nothing of its picture can be read
    bool in_front = true;     // the game's window is the one in front, or one of the launcher's own
  };

  // Whether the launcher's window shows the list now. Until the picture has had it once, the window stands in for it.
  // From then on the window shows only while the game is minimised, or once the picture has given the list up.
  [[nodiscard]] bool window(const Seen& s, std::uint64_t now_ms) noexcept {
    if (given_up_) return true;
    if (s.in_picture) drawn_ = true;
    if (!drawn_) return true;
    if (s.in_picture || s.minimised || !s.in_front) {
      without_ = false;
      return s.minimised;
    }
    if (!without_) {
      without_ = true;
      since_ = now_ms;
    }
    given_up_ = now_ms >= since_ && now_ms - since_ >= kLostMs;
    return given_up_;
  }

  // The picture is to have the list no more in this run: the window has it, and there is never a second one.
  [[nodiscard]] bool given_up() const noexcept { return given_up_; }

 private:
  bool drawn_ = false;       // the picture has had the list in this run
  bool without_ = false;     // it is without it now, the game in front ...
  std::uint64_t since_ = 0;  // ... since then
  bool given_up_ = false;
};

}  // namespace en::launcher
