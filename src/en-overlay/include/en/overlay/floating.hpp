#pragma once
// Floating Text (O257; NPC §10.3): what people say, over their heads: the pages of a reply, and the lines they say of
// their own accord. Portable and pure, on en-proto and surfaces.hpp, so it is tested in every build; chat.hpp's
// Surfaces gives it a panel of its own and GraceUI's callback for each frame (set_on_present, ABI 1.8).
//
// - Two threads. T6 lays the text out, at its ten submits a second, into a Sheet: blocks of glyphs, each with whose
//   head it stands over and how strong it is now and a moment later. The present thread puts each block over its head
//   in every frame (Follower), with the newest sheet and the newest render feed, so that the text stays there while the
//   player turns. It reads two triple buffers and writes its own arrays: no lock, no wait, no allocation (GraceUI's
//   invariant 10).
// - When: the frame on the screen shows the game as it stood a little before, and a frame that an upscaler makes shows a
//   moment between two of the game's. So the text is put where the head was one game frame ago (kBehindFrames of the
//   time between two readings), between the two readings on either side of that moment. With the newest reading alone
//   it would tremble wherever the game's step and the screen's fall out of time with each other.
// - Where: the speaker's place plus 2.0 m and the player's own height setting, in the world, then centred over that
//   point; kept whole inside the screen, 3% in; a block over another moves clear of it, by as much as the two share
//   from side to side, so that it slides and never jumps.
// - Its size: kTextPx at 1080 lines and GraceUI's default Menu size, times the player's size setting, the display's
//   content scale and, in every frame, barks.hpp's size_at for the distance. Never on whole pixels: the glyphs are
//   drawn from a larger face, so that would sharpen nothing and make the words twitch as they move.
// - A page is over its speaker's head while it can be read there (PagePlace): the render feed has their head and the
//   camera, it is on screen and within kPageFarM; else it is at the foot of the screen, as with Floating Text off. The
//   change is held for 150 ms first, and the two cross-fade.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/overlay/surfaces.hpp"
#include "en/proto/histogram.hpp"
#include "en/proto/latest.hpp"
#include "en/proto/render.hpp"
#include "en/proto/ui.hpp"

namespace en::overlay::barks {
struct Camera;
}

namespace en::overlay::floating {

using surfaces::Display;
using surfaces::Faces;
using surfaces::Painter;

// The player's settings (Settings › Interface › Floating Text): the size in per cent, the height in metres above or
// below the usual place, and whether the speaker's name stands over what they say.
struct Style {
  std::uint32_t size_pct = 100;
  float height_m = 0.0f;
  bool name = false;
  bool bold = false;
  friend bool operator==(const Style&, const Style&) = default;
};
inline constexpr std::uint32_t kSizeMin = 75;
inline constexpr std::uint32_t kSizeMax = 200;
inline constexpr float kHeightMin = -1.0f;
inline constexpr float kHeightMax = 2.0f;
[[nodiscard]] Style clamped(Style s) noexcept;  // within the bounds; a height that is no number is 0

inline constexpr float kTextPx = 26.0f;          // at 100 %, within 5 m
inline constexpr float kNameShare = 0.72f;       // the name line's size, of the text's
inline constexpr std::size_t kChars = 45;        // a line's length, at most
inline constexpr std::size_t kPageLines = 6;     // a page's 116 characters at the worst breaks: never cut
inline constexpr std::size_t kLineLines = 3;     // a line of their own accord
inline constexpr float kPageFarM = 25.0f;        // from the camera: past it a page is at the foot of the screen
inline constexpr float kPageNearM = 23.0f;       // ... until it is within this again
inline constexpr std::uint64_t kSwitchMs = 150;  // the change's persistence, and
inline constexpr std::uint64_t kCrossMs = 200;   // its cross-fade
inline constexpr std::uint64_t kHeadWaitMs = 250;    // a page waits this long for its speaker's head to be read
inline constexpr std::uint64_t kDrawnWaitMs = 300;   // a sheet the present thread has not drawn by then: it does not
inline constexpr std::uint64_t kStaleUs = 2'000'000;  // a sheet older than this is not drawn (T6 has stopped)
inline constexpr std::uint64_t kFeedFreshUs = 500'000;
inline constexpr float kBehindFrames = 1.0f;     // how far behind the newest reading the text stands, in game frames
inline constexpr std::uint64_t kGapMaxUs = 100'000;  // two readings further apart: a hitch, no measure of a frame
inline constexpr float kGapFirstUs = 16'667.0f;  // ... taken at most for the first, which a rest may have come before
inline constexpr float kCutNdc = 0.5f;           // a head that jumps this far from one reading to the next: a camera cut
inline constexpr float kEdge = 0.03f;            // of the screen, kept clear at its edges
inline constexpr float kHeadTauMs = 120.0f;           // how slowly the words follow what a head does over its body
inline constexpr std::uint64_t kJointKeptUs = 500'000;  // a head not read for so long: the body's height again
inline constexpr float kGapPx = 6.0f;            // between two blocks
inline constexpr float kRampPx = 48.0f;          // how far two blocks share a side before the later is wholly clear

// The size of a block's text in pixels at `scale` (a distance step's), and the anchor over a speaker's place.
[[nodiscard]] float text_px(const Display& d, const Style& s, float scale) noexcept;
// Metres over the speaker's place, the setting included. The words stand a gap over the head, and both grow with the body:
// barks.hpp's 2.0 for one who stands and is no taller than kMostM, whom the game's own table may have lower (a low number
// there is a beast's back or one who crouches, not where a head ends). Whoever sits, kneels or lies has their head at a
// share of their height. This stands in for the head's own place where that isn't read (another body than the common one).
struct Stature {
  float tall_m = 0;    // by the game's table; 0: not known
  float share = 1.0f;  // of it, where the head ends as they are: kGround, kSeat, kKneels, kLies
  friend bool operator==(const Stature&, const Stature&) = default;
};
[[nodiscard]] float lift(const Style& s, Stature of = {}) noexcept;
inline constexpr float kMostM = 1.75f;     // most people
inline constexpr float kGapM = 0.25f;      // over the head of one that tall
inline constexpr float kTallestM = 30.0f;  // past it a number is no height
inline constexpr float kGround = 0.53f, kSeat = 0.74f, kKneels = 0.70f, kLies = 0.30f;

// Those near whose words stand elsewhere than most people's: the very tall, and whoever does not stand.
struct Tall {
  proto::ChrHandle body;
  Stature is;
  friend bool operator==(const Tall&, const Tall&) = default;
};
[[nodiscard]] Stature tall_of(const std::vector<Tall>& all, proto::ChrHandle body) noexcept;  // most people's where not told

// The same from one snapshot to the next. How tall a body is never changes while it is loaded, so a height read once
// stays with it: where a later snapshot can't tell it, and for a while where one doesn't have the body at all. Without
// that the words over a giant fall into its lap and rise again (the owner's session of 2026-12-26, two pictures of one
// answer two seconds apart). One thread, T6.
class Statures {
 public:
  static constexpr std::uint64_t kKeptMs = 5000;  // for somebody no snapshot has
  static constexpr std::size_t kMost = 128;       // bodies at once; past them the one unseen longest goes

  void look(std::uint64_t at) noexcept;  // a snapshot came, also one with nobody in it
  void seen(proto::ChrHandle body, Stature now, std::uint64_t at) noexcept;  // height 0: not known now
  [[nodiscard]] std::vector<Tall> list(std::uint64_t now);  // those whose head isn't where most people's is
  [[nodiscard]] bool newest_has(proto::ChrHandle body) const noexcept;  // the newest snapshot told of them

 private:
  struct One {
    Tall is;
    std::uint64_t at = 0;
  };
  std::vector<One> all_;
  std::uint64_t newest_ = 0;
};

// Where the words over somebody hang: a place, and metres over it. Over the joint of their head where the feed tells it,
// so that the words come down with whoever sits, crouches or falls, and else over the place on the ground.
struct Hung {
  std::array<float, 3> from{};
  float lift_m = 0;
};
inline constexpr float kOverCrownM = 0.25f;  // the gap over the top of the head: 1.93 for one who stands
[[nodiscard]] float lift_over_crown(const Style& s) noexcept;
[[nodiscard]] Hung hung(const proto::Head& h, const Style& s, Stature of) noexcept;

// `text` in lines of at most `chars` code points and as even as its words allow, never more than `lines` (what does not
// fit ends in "…", barks.hpp's wrap_chars).
[[nodiscard]] std::vector<std::u32string> even_lines(std::u32string_view text, std::size_t chars, std::size_t lines);

// ---- The sheet: T6's, taken whole by the present thread ----

inline constexpr std::size_t kItemsMax = 4;  // a page and the one it cross-fades from, and two lines
inline constexpr std::size_t kVerticesMax = 8192;
inline constexpr std::size_t kIndicesMax = 12288;

struct Item {
  std::uint64_t id = 0;     // the block's own: the present thread keeps its last place by it
  std::uint32_t group = 0;  // blocks of one group are drawn over each other (a page's cross-fade)
  proto::ChrHandle body;
  float lift_m = 0;        // over their place on the ground
  float lift_joint_m = 0;  // over the top of their head, in the frames that know its joint
  float width = 0;  // of the text within 5 m, its shadow left out
  float height = 0;
  float alpha = 0;       // at the sheet's at_us, and
  float alpha_next = 0;  // span_us later: the frames between follow the line from one to the other
  std::uint32_t vertex_at = 0;
  std::uint32_t vertices = 0;
  std::uint32_t index_at = 0;
  std::uint32_t indices = 0;
};

struct Sheet {
  std::uint64_t seq = 0;    // from 1
  std::uint64_t at_us = 0;  // on the render feed's clock
  std::uint32_t span_us = 100'000;
  std::uint32_t generation = 0;  // the faces' atlas's
  std::uint64_t atlas = 0;
  float width = 0;  // the display's, in pixels
  float height = 0;
  float scale = 1;  // its content scale
  std::uint32_t count = 0;
  std::uint32_t vertices = 0;
  std::uint32_t indices = 0;
  std::array<Item, kItemsMax> items{};
  std::array<GraceUiDrawVert, kVerticesMax> vertex{};  // each block in its own pixels, from its top-left corner
  std::array<std::uint16_t, kIndicesMax> index{};      // relative to the block's own first vertex
};
static_assert(std::is_trivially_copyable_v<Sheet>);

// Lays blocks out into a sheet. One a T6: its painter's buffers are kept.
class Writer {
 public:
  // `sheet` emptied for a frame at `now` (T6's milliseconds) on `d`.
  void begin(Sheet& sheet, const Display& d, std::uint64_t now);
  // A block: `rows` centred under each other at `px`, in bold or not, `name` over them unless empty. False, and the sheet as it was,
  // where it does not fit or there is nothing to draw.
  bool add(Sheet& sheet, const Faces& f, const Item& item, const std::vector<std::u32string>& rows,
           std::u32string_view name, float px, bool bold);

 private:
  Painter painter_;
};

// ---- The present thread ----

struct Drawing {
  std::uint32_t vertices = 0;
  std::uint32_t indices = 0;
  std::array<GraceUiDrawVert, kVerticesMax> vertex{};
  std::array<std::uint16_t, kIndicesMax> index{};
};

// What the present thread did since it was last asked: the log's proof that the words follow (`moved`: the frames in
// which some block stood elsewhere than in the frame before), and what it cost at the most and in the mean (GraceUI's
// own measure, against its 500 us for a mod in each frame).
struct Drawn {
  std::uint32_t frames = 0;
  std::uint32_t moved = 0;
  std::uint32_t on_head = 0;  // the frames in which some block hung from a head's own joint
  std::uint32_t spent_us = 0;
  std::uint32_t mean_us = 0;
  std::uint32_t gap_us = 0;  // between two readings of the camera, as it is now
};

class Follower {
 public:
  Follower() = default;
  Follower(const Follower&) = delete;
  Follower& operator=(const Follower&) = delete;

  // The heads as the game thread reads them, one reader's: this. Set before the callback is.
  void heads(proto::Latest<proto::RenderFeed>* feed) noexcept { feed_ = feed; }

  // T6's: the sheet to fill, then its hand-over (its seq is given here, and returned).
  [[nodiscard]] Sheet& next() noexcept { return sheets_.next(); }
  std::uint64_t publish() noexcept;
  // The newest sheet a frame has been drawn with (its seq), whatever of it was in sight.
  [[nodiscard]] std::uint64_t drawn() const noexcept { return drawn_.load(std::memory_order_acquire); }
  [[nodiscard]] Drawn take_counts() noexcept;
  // What each frame that had words cost, this session (System › Performance).
  [[nodiscard]] const proto::Histogram& cost() const noexcept { return cost_; }

  // The present thread's: the frame at `now_us` into `list`; false when there is nothing to draw.
  bool frame(std::uint64_t now_us, GraceUiDrawList& list) noexcept;
  // GraceUI's callback, `user` a Follower.
  static std::uint32_t on_present(void* user, const GraceUiPresentFrame* frame, GraceUiDrawList* list) noexcept;

  // Where a block was in the last frame drawn, for the tests: its rectangle, or nothing.
  struct Spot {
    std::uint64_t id = 0;
    bool shown = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  };
  [[nodiscard]] const std::array<Spot, kItemsMax>& spots() const noexcept { return spots_; }

 private:
  // A block's speaker where they were last read, by the block's id: someone who goes leaves their line fading there.
  struct Place {
    std::uint64_t id = 0;
    bool known = false;
    std::array<float, 3> pos{};
    // Their head's joint as seen from there, followed with kHeadTauMs, so that a breath or a step doesn't shake the
    // words; and when it was last read. A frame without it keeps it for kJointKeptUs.
    std::array<float, 3> joint{};
    std::uint64_t joint_at = 0;
    bool joint_known = false;
    float crown = 0;
    bool placed = false;  // it was drawn in the frame before, and
    float x = 0;          // there
    float y = 0;
    float push = 0;       // how far up it stands, clear of another
  };
  // The two readings of the camera and the heads that `now` lies between, and how far on from the first to the second.
  struct Moment {
    const proto::RenderFeed* from = nullptr;
    const proto::RenderFeed* to = nullptr;
    float t = 1.0f;
  };
  [[nodiscard]] Moment moment(std::uint64_t now_us) noexcept;

  proto::Latest<Sheet> sheets_;
  std::uint64_t seq_ = 0;  // T6's
  std::atomic<std::uint64_t> drawn_{0};
  std::atomic<std::uint32_t> frames_{0};
  std::atomic<std::uint32_t> moved_{0}, on_head_{0};
  std::atomic<std::uint32_t> spent_us_{0};
  std::atomic<std::uint64_t> spent_all_us_{0};
  std::atomic<bool> drew_{false};  // in the frame before
  proto::Histogram cost_;
  proto::Latest<proto::RenderFeed>* feed_ = nullptr;
  std::array<proto::RenderFeed, 4> kept_{};  // the last readings, the newest at newest_
  std::size_t kept_count_ = 0;
  std::size_t newest_ = 0;
  float gap_us_ = 0;  // between two of them, smoothed
  bool moving_ = false;  // the newest differs from the one before it
  std::atomic<std::uint32_t> gap_told_{0};
  std::array<Place, kItemsMax> places_{};
  std::array<Spot, kItemsMax> spots_{};
  std::uint64_t last_us_ = 0;
  Drawing out_{};
  GraceUiDrawCommand command_{};
};

// ---- Where a page is ----

class PagePlace {
 public:
  // The page up at `now` (null: none), with the newest render feed; `works`: the present thread draws (else every page
  // is at the foot).
  void update(const proto::PageView* page, const barks::Camera& camera, const Display& d, const Style& style,
              bool works, std::uint64_t now, Stature of = {}) noexcept;
  // Its first frame waits for its speaker's head to be read: nothing is drawn yet.
  [[nodiscard]] bool waiting() const noexcept { return waiting_; }
  [[nodiscard]] bool over() const noexcept { return over_; }  // over the head, a change under way included
  // How much of it is over the head (0: at the foot of the screen alone).
  [[nodiscard]] float head(std::uint64_t now) const noexcept;
  [[nodiscard]] bool moving(std::uint64_t now) const noexcept { return (at_ != 0 && now < at_ + kCrossMs + surfaces::kSubmitEveryMs) || since_.has_value(); }

 private:
  bool up_ = false;
  bool waiting_ = false;
  std::uint64_t came_ = 0;  // when the page (or the first of a run of them) came
  bool over_ = false;       // over the head, as persisted
  std::optional<std::uint64_t> since_;
  float from_ = 0;
  std::uint64_t at_ = 0;
};

}  // namespace en::overlay::floating
