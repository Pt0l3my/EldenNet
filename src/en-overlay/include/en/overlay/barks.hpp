#pragma once
// Own-initiative lines on screen (NPC §10.1, §10.3, §10.4, §10.7; DESIGN §9.5; ARCH §7.4; v0.4 slice 3): the
// bottom-left feed and the floating labels, laid out from en-proto's UiModel barks and the render feed. Portable and
// pure, on en-proto and surfaces.hpp, so it is tested in every build; chat.hpp's Surfaces draws it on a panel of its
// own, through GraceUI's panels alone, and sends what it raises (BarkShown, BarkDropped) back to the core.
//
// - The feed: at most 3 lines, "Name: line" (the name in gold, the line in ink; a line with no name stands alone), the
//   newest at the bottom, from 0.03 W, its bottom at 0.70 H, 0.30 W wide, each wrapped to two lines at most. Each holds
//   4 s from its first frame and fades over 350 ms; a fourth line takes the oldest's place at once. It needs no camera.
// - The labels: a line whose surface is Label gets one, with its feed line, while the render feed is fresh, has the
//   camera and has its speaker's head, at most 2 at once (another line has its feed line alone), none while a page is
//   up at the foot of the screen (a page there outranks every label). A label line whose head the feed has not brought yet waits
//   for it up to 250 ms, then takes its feed line alone. The anchor is the head plus 2.0 m up and the player's height
//   setting; on screen when it, or the speaker's own chest under it, has |ndc.x| <= 0.97 and |ndc.y| <= 0.95 in front
//   of the camera, a switch first held for 150 ms; scaled and faded by the distance steps, each with 0.75 m of
//   hysteresis, and sized by the player's size setting; its text laid out once (45 characters, 3 lines, as even as its
//   words allow); placed nearest first, a later one moved up past an overlap by 6 px. With GraceUI's callback for each
//   frame a label is a block of floating.hpp's, over its head in every frame (over_heads); without it, it is drawn here
//   at T6's pace, its place smoothed with τ = 60 ms and snapped to whole pixels. Off screen within 12 m it is an edge chevron with the speaker's name, 3% in from the edge; off
//   screen beyond 12 m at the line's first frame, the line is dropped (BarkDropped{Offscreen}), its feed line with it,
//   and later it is only hidden. No name on an on-screen label (ER03 §3.2). It holds the line's `hold_ms` from its
//   first frame and fades over 350 ms; a head that leaves the render feed, or the camera lost, fades it over 200 ms.
// - A line's first frame comes before its deadline or never: past it, BarkDropped{Late}. A line the model lets go of
//   while shown fades over 300 ms (an interrupt), unless its own fade has begun; one let go of unshown goes at once.
// - Motion is fades only (120 ms in, inside the hold), stepped at T6's pace: labels follow the camera at that pace too.
// - The camera (our reading until S1 confirms it): the render feed's `view` is the camera's own transform, rows of
//   row vectors, rows 0 to 2 its right, up and forward axes in the world and row 3 its place (en-gal's bearing reads
//   row 2 as forward); `fov_rad` is the picture's whole vertical angle in radians (confirmed in game, WHY§1159) and
//   the display's width over its height the aspect (ARCH §7.4: the overlay projects with the swap chain's size), the
//   feed's own aspect only where the display is not known. A clip w <= 0.1 is behind. Distances are the camera's.
// - Scale and HDR (NPC §10.7): every size is at 1080 lines and GraceUI's default Menu size, times the display's content
//   scale; the colours are sRGB, as every EldenNet panel's: GraceUI composites them, linearised and scaled to paper
//   white in HDR (GraceUI §3.14).
// - Allocation: none per frame after warm-up. A line's text is laid out when it arrives (and again for a new display);
//   frames move, scale and fade it into the painter's kept buffers (the allocation test).
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/overlay/floating.hpp"
#include "en/overlay/surfaces.hpp"
#include "en/proto/render.hpp"
#include "en/proto/ui.hpp"

namespace en::overlay::barks {

using surfaces::Display;
using surfaces::Faces;
using surfaces::Painter;

// ---- NPC §10.1, §10.3, §10.4's numbers ----

inline constexpr std::size_t kFeedLines = 3;
inline constexpr std::size_t kFeedWrap = 2;  // a feed line's own wrap (impl: 0.30 W holds a short line and its name)
inline constexpr std::size_t kLabelsMax = 2;
inline constexpr std::uint64_t kFeedHoldMs = 4000;
inline constexpr std::uint64_t kFadeOutMs = 350;       // the feed's and a label's own end
inline constexpr std::uint64_t kInterruptMs = 300;     // a shown line the model let go of
inline constexpr std::uint64_t kDespawnMs = 200;       // a head that left the render feed
inline constexpr std::uint64_t kSwitchMs = 150;        // on and off screen: the switch's persistence
inline constexpr std::uint64_t kHeadWaitMs = 250;      // impl: a label line waits this long for its head
inline constexpr std::uint64_t kFeedFreshMs = 500;     // impl: an older render feed counts as no camera
inline constexpr float kChevronM = 12.0f;
inline constexpr float kLabelHeightM = 2.0f;  // humanoid_models.toml's default (NPC §10.3)
inline constexpr float kBehindW = 0.1f;
inline constexpr float kOnScreenX = 0.97f;
inline constexpr float kOnScreenY = 0.95f;
inline constexpr float kHysteresisM = 0.75f;
inline constexpr float kSmoothTauMs = 60.0f;
inline constexpr float kOverlapGapPx = 6.0f;
inline constexpr float kEdgeInset = 0.03f;
inline constexpr float kChestM = 1.3f;    // a speaker close by is in sight though the place over them is above the screen
inline constexpr std::size_t kLabelChars = floating::kChars;
inline constexpr std::size_t kLabelLines = floating::kLineLines;
inline constexpr float kChevronPx = 20.0f;
inline constexpr float kFeedPx = 20.0f;
inline constexpr char32_t kChevronLeft = U'‹';   // ‹
inline constexpr char32_t kChevronRight = U'›';  // ›

struct DistanceStep {
  float within_m;
  float scale;
  float opacity;
};
// The words at full strength as far as 20 m (the owner's play of 2026-12-25: they looked faded).
inline constexpr std::array<DistanceStep, 6> kSteps = {{{5.0f, 1.00f, 1.00f},
                                                         {10.0f, 0.90f, 1.00f},
                                                         {15.0f, 0.80f, 1.00f},
                                                         {20.0f, 0.72f, 1.00f},
                                                         {30.0f, 0.65f, 0.90f},
                                                         {1e30f, 0.60f, 0.80f}}};
// The step for `dist_m`, coming from step `from` (none: the step it falls in): a step moves only once the distance is
// past its bound by the hysteresis.
[[nodiscard]] std::size_t distance_step(float dist_m, std::optional<std::size_t> from) noexcept;
// The steps' sizes as one line, each reached at its step's far end: what is placed in every frame grows and shrinks
// with the distance instead of by steps (floating.hpp).
[[nodiscard]] float size_at(float dist_m) noexcept;

// ---- The camera ----

struct Projection {
  bool behind = true;      // clip w <= 0.1 (or a camera that gives nothing)
  bool on_screen = false;  // in front, |ndc.x| <= 0.97 and |ndc.y| <= 0.95
  float ndc_x = 0;         // in front only
  float ndc_y = 0;
  float dir_x = 0;         // the direction from the screen's centre towards the point, in front or behind (ndc units)
  float dir_y = 0;
  float dist_m = 0;        // from the camera
};
// `point` through the feed's camera (the reading above), at the aspect `aspect` (width over height).
[[nodiscard]] Projection project(const proto::RenderFeed& feed, const std::array<float, 3>& point,
                                 float aspect) noexcept;
// The same through a view (the camera's transform, as the feed's) and the picture's whole vertical angle in radians: the
// journey's pictures project with the snapshot's camera (pictures.hpp's crop_of).
[[nodiscard]] Projection project(const std::array<float, 16>& view, float fov_rad, const std::array<float, 3>& point,
                                 float aspect) noexcept;
// The place `lift` metres over a speaker at `pos`, its on_screen also true where their chest is in sight.
[[nodiscard]] Projection in_sight(const proto::RenderFeed& feed, const std::array<float, 3>& pos, float lift,
                                  float aspect) noexcept;
// A tracked character's head in the feed, or null.
[[nodiscard]] const proto::Head* head_of(const proto::RenderFeed& feed, proto::ChrHandle h) noexcept;
// The point of the screen's edge, 3% in, along (dir_x, dir_y) from the centre, in the display's pixels.
[[nodiscard]] std::array<float, 2> edge_point(const Display& d, float dir_x, float dir_y) noexcept;
// Ndc to the display's pixels (y down).
[[nodiscard]] std::array<float, 2> to_pixels(const Display& d, float ndc_x, float ndc_y) noexcept;

// ---- Text ----

// `text` broken into at most `lines` lines of at most `chars` code points, at spaces; a word longer than a line is cut;
// what does not fit ends the last line in "…".
[[nodiscard]] std::vector<std::u32string> wrap_chars(std::u32string_view text, std::size_t chars, std::size_t lines);

// The panel the feed and the labels share: the whole display, on the hud layer, no input.
[[nodiscard]] GraceUiPanelDesc barks_panel(const Display& d) noexcept;

// The newest render feed, with its stamp on the mono clock (its qpc_us in ms), or none; and whether the camera group
// reads (the newest snapshot's health): the task stamps a render feed only while the core tracks someone, and the core
// tracks a speaker from its line's admission, so a label line waits up to 250 ms for a first feed while the group
// reads, and takes its feed line alone at once when it does not, or when a fresh feed says the camera is down.
struct Camera {
  const proto::RenderFeed* feed = nullptr;
  std::uint64_t at_ms = 0;
  bool expected = false;
  [[nodiscard]] bool fresh(std::uint64_t now) const noexcept {
    return feed != nullptr && now <= at_ms + kFeedFreshMs;
  }
  [[nodiscard]] bool usable(std::uint64_t now) const noexcept { return fresh(now) && feed->camera_ok; }
  [[nodiscard]] bool coming(std::uint64_t now) const noexcept { return expected && !(fresh(now) && !feed->camera_ok); }
};

// What a line came to at its first frame, for the log (no text).
struct ShownNote {
  std::uint32_t id = 0;
  bool label = false;    // it had a label on that frame
  bool chevron = false;  // ... an edge chevron
};

// ---- The feed and the labels over time ----

class Stage {
 public:
  Stage();
  // Floating Text's settings, from the next update.
  void style(const floating::Style& s) noexcept { style_ = floating::clamped(s); }
  // How tall those near are, from the next update.
  void tall(std::vector<floating::Tall> tall) noexcept { tall_ = std::move(tall); }
  // The model's lines and the newest render feed at `now`: new lines join (laid out once), lines no longer listed
  // leave, lines not yet shown are dropped past their deadline, and each label follows its head. `page_up`: a page is
  // up at the foot of the screen.
  void update(std::span<const proto::BarkView> barks, const Camera& camera, bool page_up, const Display& d,
              const Faces& f, std::uint64_t now);
  // The frame at `now`, in the barks panel's pixels (the display's); without its labels where over_heads has them.
  void paint(Painter& p, const Faces& f, const Display& d, std::uint64_t now, bool labels = true) const;
  // The labels on screen at `now` as blocks for the present thread, nearest first.
  void over_heads(floating::Writer& w, floating::Sheet& sheet, const Faces& f, const Display& d,
                  std::uint64_t now) const;
  // The frame painted at `now` was submitted: a BarkShown for each line it showed first (with its note).
  void submitted(std::uint64_t now, std::vector<proto::UiEvent>& out, std::vector<ShownNote>* notes = nullptr);
  // The lines update dropped since the last take (BarkDropped), appended to `out`.
  void take_dropped(std::vector<proto::UiEvent>& out);
  // Whether a frame now would change what the last showed (a line to show, a fade, a label following the camera).
  [[nodiscard]] bool moving(std::uint64_t now) const noexcept;
  [[nodiscard]] bool empty() const noexcept { return lines_.empty(); }
  void clear();

  struct Counts {
    std::uint64_t shown = 0;       // BarkShown raised
    std::uint64_t labelled = 0;    // ... of lines with a label at their first frame
    std::uint64_t chevrons = 0;    // ... with an edge chevron
    std::uint64_t late = 0;        // BarkDropped{Late}
    std::uint64_t offscreen = 0;   // BarkDropped{Offscreen}
  };
  [[nodiscard]] const Counts& counts() const noexcept { return counts_; }

  // What a frame at `now` draws of one line, for the tests: its feed line's alpha, and its label's place and look.
  struct Look {
    bool listed = false;   // the stage holds it
    bool waiting = false;  // its first frame has not been drawn and it waits (for its head, or a frame)
    float feed = 0;        // its feed line's alpha (0: not drawn)
    bool label = false;    // a label drawn on screen
    bool chevron = false;  // an edge chevron drawn
    float x = 0;           // the label's anchor (bottom centre), or the chevron's edge point, in whole pixels
    float y = 0;
    float scale = 0;       // the distance step's
    float alpha = 0;       // the label's or chevron's, the step's opacity in it
  };
  [[nodiscard]] Look look(std::uint32_t id, const Faces& f, const Display& d, std::uint64_t now) const;

 private:
  enum class Mode : std::uint8_t { Waiting, Label, Feed };
  struct Line {
    proto::BarkView view;
    Mode mode = Mode::Waiting;
    std::uint64_t arrived = 0;
    std::optional<std::uint64_t> first;  // its first submitted frame
    // The model let go of it: its fade from `leave_from` at `leave_at`, over `leave_ms`.
    bool leaving = false;
    std::uint64_t leave_at = 0;
    std::uint64_t leave_ms = 0;
    float leave_from = 1.0f;
    // The feed line, laid out for `laid_for`: its rows and how many code points of the first are the name's.
    std::vector<std::u32string> rows;
    std::size_t gold = 0;
    Display laid_for{};
    // The label, laid out once: its rows, and each row's width at 1 px; the chevron's two texts.
    std::vector<std::u32string> label_rows;
    std::array<float, kLabelLines> row_w1{};
    std::u32string chevron_left;
    std::u32string chevron_right;
    bool has_label = false;    // it was given a label
    bool label_gone = false;   // ... which left: hidden (beyond 12 m off screen), its head gone or the camera lost
    std::uint64_t gone_at = 0;
    float gone_from = 1.0f;
    bool on_screen = true;     // as persisted
    std::optional<std::uint64_t> switch_since;
    std::optional<std::size_t> step;
    bool placed = false;
    float x = 0;               // smoothed: the label's anchor, or the chevron's edge point
    float y = 0;
    float dist_m = 0;
    bool far_off = false;      // off screen beyond 12 m: no chevron
  };
  // A label as a frame draws it: its line, its block's rectangle (after the overlaps) and its look.
  struct Placed {
    const Line* line = nullptr;
    bool chevron = false;
    bool left = false;  // a chevron at the left half's edge
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float px = 0;
    float alpha = 0;
    float scale = 0;
  };
  static constexpr std::size_t kPlacedMax = 8;
  std::size_t place(const Faces& f, const Display& d, std::uint64_t now, std::array<Placed, kPlacedMax>& out) const;
  void arrive(const proto::BarkView& v, const Display& d, const Faces& f, std::uint64_t now);
  void lay_feed(Line& l, const Display& d, const Faces& f) const;
  void drop(std::size_t i, proto::BarkDrop why);
  void follow(Line& l, const Camera& camera, const Display& d, std::uint64_t now, float dt_ms);
  [[nodiscard]] bool done(const Line& l, std::uint64_t now) const noexcept;
  [[nodiscard]] float feed_alpha(const Line& l, std::uint64_t now) const noexcept;
  [[nodiscard]] float label_alpha(const Line& l, std::uint64_t now) const noexcept;
  [[nodiscard]] bool seen(std::uint32_t id) const noexcept;
  [[nodiscard]] std::size_t live_labels(std::uint64_t now) const noexcept;

  std::vector<Line> lines_;  // oldest first
  std::array<std::uint32_t, 32> done_{};  // ids let go of or dropped: never taken again
  std::size_t done_next_ = 0;
  std::vector<proto::UiEvent> dropped_;
  bool page_up_ = false;
  std::uint64_t last_update_ = 0;
  floating::Style style_;
  std::vector<floating::Tall> tall_;
  [[nodiscard]] floating::Hung hung_of(const proto::Head& h) const noexcept {
    return floating::hung(h, style_, floating::tall_of(tall_, h.handle));
  }
  Counts counts_;
};

}  // namespace en::overlay::barks
