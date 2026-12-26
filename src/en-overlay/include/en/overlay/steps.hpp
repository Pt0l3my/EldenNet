#pragma once
// A package's test steps in the game's own picture (O265; WHY§1958, §1984): what the launcher's panel says, drawn
// through GraceUI on its modal layer, over its menu and its windows and under its notices, taking no input: the keys
// are the launcher's, and they work under the menu too. Two forms: beside the game the list with the step under way,
// at the top right; with GraceUI's menu open that step alone, as a strip on the right part of the menu's foot, the one
// place of a page that holds nothing (its key hints stand at the left; every control of a page at its right edge, just
// above). Portable and pure but for the callback, which runs on the game's present thread and touches the shared
// section's numbers alone.
#include <array>
#include <atomic>
#include <cstdint>

#include "en/overlay/surfaces.hpp"
#include "en/proto/steps_view.hpp"

namespace en::overlay::steps {

inline constexpr float kWidthPx = 430.0f;     // the list's, at 1080 lines and scale 1.0, as every size here
inline constexpr float kWidthShare = 0.42f;   // of the screen's width at most
inline constexpr float kTopPx = 146.0f;       // clear of two of GraceUI's notices at the top right (WHY§517)
inline constexpr float kEdgePx = 16.0f;
inline constexpr float kPadPx = 12.0f;
inline constexpr float kHeadingPx = 17.0f;
inline constexpr float kTitlePx = 16.0f;
inline constexpr float kWordsPx = 16.0f;
inline constexpr float kNotePx = 14.0f;
// The strip on the menu's foot: as high as that at least, clear of the key hints at its left, and up from there for
// words that need more lines.
inline constexpr float kFootPx = 45.0f;
inline constexpr float kFootEdgePx = 30.0f;
inline constexpr float kHintsPx = 990.0f;     // what the menu's hints take from the left, at most, with a gap
inline constexpr float kFootShare = 0.48f;    // of the screen's width at most
inline constexpr float kStripPx = 15.0f;
inline constexpr std::size_t kStripLines = 4;  // of the step's words
inline constexpr std::size_t kRowsWhole = 7;   // a list no longer than this is shown whole
inline constexpr std::size_t kRowsBefore = 1;  // a longer one: so many before the step under way, and after it
inline constexpr std::size_t kRowsAfter = 2;
inline constexpr std::uint32_t kGround = surfaces::rgba(0x0B, 0x0A, 0x08, 0xE0);
inline constexpr std::uint32_t kStripGround = surfaces::rgba(0x0B, 0x0A, 0x08, 0xFF);  // whole: a row of a page under it
inline constexpr std::uint32_t kNowGround = surfaces::rgba(0xC8, 0xB2, 0x7A, 0x24);

// The rows drawn beside the game: from the first to one past the last. The whole list while it is short; else those
// about the step under way, or about the end where none is.
struct Span {
  std::size_t from = 0;
  std::size_t to = 0;
};
[[nodiscard]] Span rows_shown(const proto::steps::View& v) noexcept;

// The panel: the right part of the screen from under the notices to its foot; both forms are drawn in it.
[[nodiscard]] GraceUiPanelDesc steps_panel(const surfaces::Display& d) noexcept;
// Draws the view into `p`, which was reset for steps_panel's size. `menu`: GraceUI's menu is open. Answers the place of
// what it drew, in the panel.
surfaces::BoxRect paint_steps(surfaces::Painter& p, const surfaces::Faces& f, const surfaces::Display& d,
                              const proto::steps::View& v, bool menu);

// GraceUI's callback for the panel, once a frame on the game's present thread while the panel is shown: it keeps the
// list submitted last, notes in the section that a frame had it, and whether the menu is open. While the launcher
// takes a picture it draws nothing that is seen in its place, and counts such frames.
class Teller {
 public:
  Teller(proto::steps::Share& share, std::uint64_t white) noexcept;
  static std::uint32_t on_present(void* user, const GraceUiPresentFrame* frame, GraceUiDrawList* list) noexcept;
  [[nodiscard]] bool menu() const noexcept { return menu_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t frames() const noexcept { return frames_.load(std::memory_order_relaxed); }

 private:
  proto::steps::Share& share_;
  std::atomic<bool> menu_{false};
  std::atomic<std::uint64_t> frames_{0};
  // One triangle without colour: a list with nothing in it would be refused, and the list before drawn.
  std::array<GraceUiDrawVert, 3> vertex_{};
  std::array<std::uint16_t, 3> index_{0, 1, 2};
  GraceUiDrawCommand command_{};
};

}  // namespace en::overlay::steps
