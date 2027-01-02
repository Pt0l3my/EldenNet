#pragma once
// The first conversation's surfaces (WHY§364, part C; NPC §5.1, §5.5, §8.6, §8.7, §10.1, §10.2, §10.5): the lower
// third's page and the speaker card, the chat box, the talk hint and its marker, and the toasts as GraceUI notices,
// laid out from en-proto's UiModel. Portable and pure, on en-proto and graceui.h (plain C), so it is tested in every
// build: the model's draw lists in GraceUI's own form (D76: Dear ImGui's vertex layout, 16-bit indices, a command per
// texture and clip), the glyphs from a glyph table (GraceUI's, `glyph_table`), the fades, the toasts' notice keys and
// the box's input mapping. The Windows part (overlay.hpp) owns the panels, the box's own Dear ImGui context and the
// calls into GraceUI, all on T6 (GraceUI's G15: T6 alone calls GraceUI).
//
// The text is GraceUI's faces only (no font file of ours, NPC §10.1 as WHY§364 (2) settled it): a face's quads come
// from its glyph table, each emitted into the list on the shared atlas's texture id, scaled from the size GraceUI baked
// it at to the surface's size at the content scale (GraceUI eldennet-changes §33). Dear ImGui is not used here.
//
// Motion is fades only, stepped at T6's pace (at most ten submits a second, WHY§364 (3); what stands over a head is
// drawn in every frame, floating.hpp): 120 ms in (inside the hold), a 120 ms cross-fade to the next page, 350 ms out after the last. A Speech
// page's first frame drawn with a non-zero opacity is the one PageShown acknowledges (NPC §8.7 item 1).
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/ui.hpp"
#include "graceui.h"

namespace en::overlay::surfaces {

// ---- Colours: GraceUI's vertex colour, the bytes R, G, B, A (D76) ----

[[nodiscard]] constexpr std::uint32_t rgba(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) noexcept {
  return std::uint32_t{r} | (std::uint32_t{g} << 8) | (std::uint32_t{b} << 16) | (std::uint32_t{a} << 24);
}
// A colour's alpha multiplied by `alpha` (0 to 1).
[[nodiscard]] std::uint32_t faded(std::uint32_t colour, float alpha) noexcept;

// NPC §10.1's colours.
inline constexpr std::uint32_t kNameGold = rgba(0xC8, 0xB2, 0x7A, 0xFF);
inline constexpr std::uint32_t kTextInk = rgba(0xE8, 0xE2, 0xD0, 0xFF);
inline constexpr std::uint32_t kShadow = rgba(0x00, 0x00, 0x00, 0xB3);      // #000 at 0.7
inline constexpr std::uint32_t kSoftEdge = rgba(0x00, 0x00, 0x00, 0xCC);    // #000 at 0.8: the soft edge (D491)
inline constexpr std::uint32_t kBoxGround = rgba(0x00, 0x00, 0x00, 0xB3);   // #000 at 0.70
inline constexpr std::uint32_t kBoxEdge = rgba(0xC8, 0xB2, 0x7A, 0x80);     // #C8B27A at 0.5
inline constexpr std::uint32_t kPlayerLine = rgba(0xA8, 0xA3, 0x98, 0xFF);  // the Tarnished's lines, in italic
inline constexpr std::uint32_t kHintInk = rgba(0xE8, 0xE2, 0xD0, 0xD9);     // #E8E2D0 at 0.85
inline constexpr std::uint32_t kMarker = rgba(0xC8, 0xB2, 0x7A, 0xD9);      // #C8B27A at 0.85
inline constexpr std::uint32_t kSelection = rgba(0xC8, 0xB2, 0x7A, 0x59);
inline constexpr std::uint32_t kCaret = rgba(0xE8, 0xE2, 0xD0, 0xFF);

// ---- Sizes, at 1080 lines and the default Menu size (NPC §10.1, §10.7; GraceUI §32, §33) ----

inline constexpr float kNamePx = 20.0f;     // the page's name line, upper case, +0.08 em
inline constexpr float kPagePx = 30.0f;     // the page's text
inline constexpr float kHeaderPx = 18.0f;   // the box's header
inline constexpr float kHistoryPx = 20.0f;  // the box's history strip
inline constexpr float kInputPx = 24.0f;    // the box's input
inline constexpr float kHintPx = 18.0f;     // the hint
// The box (proposal 0012 §3.1, §3.2), at 1080 lines and scale 1.0: 0.46 W wide, its height following its rows.
inline constexpr float kBoxWidth = 0.46f;
inline constexpr std::size_t kBoxRows = 6;  // the history's rows at first (2 to 16 with the box's settings, §3.6)
inline constexpr float kRowPx = 28.0f;      // a history row
inline constexpr float kTimeColPx = 52.0f;  // a row's time column
inline constexpr float kTimePx = 14.0f;     // its time, Noto Sans
inline constexpr float kLabelPx = 17.0f;    // its names, Noto Sans SemiBold
inline constexpr float kHintsRowPx = 22.0f;
inline constexpr float kInputRowPx = 42.0f;
inline constexpr float kNamesRowPx = 24.0f;
inline constexpr float kFootPx = 15.0f;     // the names in hearing
inline constexpr float kSessionPx = 14.0f;  // "THIS SESSION"
inline constexpr float kBoxHintPx = 14.0f;  // the hints row
// The box's settings (proposal 0012 §3.6; PAGES §4.5's chat.*, settings.toml's [chat]), applied while it is open.
// Proposal 0012 §3.9: the edge of the screen the box is attached to on each axis, or its centre line (across), or none
// (free: placed by its centre's fraction of the screen), so that an attached box stays on its edge at another size.
enum class AttachX : std::uint8_t { Free, Left, Centre, Right };
enum class AttachY : std::uint8_t { Free, Top, Bottom };
struct BoxStyle {
  std::uint32_t size_pct = 100;  // chat.size: the whole box, its letters and its width (kBoxSizePct)
  std::uint32_t width_pct = 35;  // chat.width: of the screen's width at that size (kBoxWidthPct, kBoxMinWidthPx)
  std::uint32_t rows = 6;            // chat.rows: the history's rows (kBoxRowsRange)
  std::uint32_t text = 10;  // chat.text_size: the words, 10 at 20 px, the box's other sizes following (kBoxText)
  std::uint32_t opacity_pct = 80;    // chat.opacity: the ground (kBoxOpacityPct); 80 is 0.80 at the top to 0.86 below
  bool times = true;                 // chat.times: each line's time on the game's clock
  bool stay = false;                 // chat.stay: open after a line is sent, or gone with it until the talk key
  // Proposal 0012 §3.9, where the player left it (chat.x, chat.y, chat.attach_x, chat.attach_y; kept, not shown): its
  // centre's fractions of the screen, used on a free axis; at first centred on the bottom edge.
  float x = 0.5f;
  float y = 0.5f;
  AttachX attach_x = AttachX::Centre;
  AttachY attach_y = AttachY::Bottom;

  friend bool operator==(const BoxStyle&, const BoxStyle&) = default;
};
struct WholeRange {
  std::uint32_t lo = 0;
  std::uint32_t hi = 0;
};
inline constexpr WholeRange kBoxSizePct{50, 200};
inline constexpr float kBoxAtFirst = 0.75f;  // of the sizes above, what 100 is: they were too large (the owner)
inline constexpr WholeRange kBoxWidthPct{20, 70};
inline constexpr WholeRange kBoxRowsRange{2, 16};
inline constexpr WholeRange kBoxText{
    5, 20};  // in numbers (the owner, 2027-01-01): 9, 10 and 12 were small, medium and large
inline constexpr WholeRange kBoxOpacityPct{60, 95};
inline constexpr float kBoxMinWidthPx = 360.0f;  // at 1080 lines and scale 1.0, as the sizes above
// The style within its bounds: a value outside one is taken to its nearer end.
[[nodiscard]] BoxStyle clamped(BoxStyle s) noexcept;
// §3.2's ground: #0B0A08 in a vertical gradient from the box's opacity at the top to 0.06 deeper at the input and below
// it (0.80 to 0.86 at the default 80%). Its lightest point is the opacity itself, so that over a white frame the ground
// composes to #3C3B39 at 80%, where every text colour reads 4.5:1 or better (WHY§1297; the proposal's first figures
// started the gradient 0.06 lighter, below that).
struct GroundAlphas {
  float top = 0;
  float low = 0;
};
[[nodiscard]] GroundAlphas ground_alphas(const BoxStyle& st) noexcept;
// How the text size scales the box's sizes: 10 is 1.
[[nodiscard]] constexpr float text_scale(std::uint32_t text) noexcept { return static_cast<float>(text) / 10.0f; }
// 10, then at the text's scale `t` the rows, 6, the hints, 6, the input, 6 and the names, then 10: 294 px with the
// first 6 rows at 10.
[[nodiscard]] constexpr float box_height(std::size_t rows, float t = 1.0f) noexcept {
  return 10.0f +
         (static_cast<float>(rows) * kRowPx + 6.0f + kHintsRowPx + 6.0f + kInputRowPx + 6.0f + kNamesRowPx) * t +
         10.0f;
}
// The call-out box (NPC §9.7, §10.1), at the foot of the chat box's panel: 0.36 of the screen's width, and 10, the
// label's row, 6, the input, then 10: 92 px at Medium. Its edge and its caption are red, for a world that does not
// wait.
inline constexpr float kCalloutWidth = 0.36f;
inline constexpr float kCalloutCaptionPx = 16.0f;
[[nodiscard]] constexpr float callout_height(float t = 1.0f) noexcept {
  return 10.0f + (kNamesRowPx + 6.0f + kInputRowPx) * t + 10.0f;
}
inline constexpr std::uint32_t kCalloutEdge = rgba(0x9E, 0x3B, 0x32, 0xFF);
inline constexpr std::uint32_t kCalloutInk = rgba(0xC9, 0x8A, 0x80, 0xFF);
inline constexpr std::uint32_t kMuted = rgba(0xAD, 0xA7, 0x99, 0xFF);     // times, notes, the placeholder, hints
inline constexpr std::uint32_t kYouName = rgba(0x9D, 0xB4, 0xC7, 0xFF);   // "You"
inline constexpr std::uint32_t kYouWords = rgba(0xB4, 0xAE, 0x9F, 0xFF);  // the Tarnished's words, in italic
inline constexpr std::uint32_t kBoxShade = rgba(0x0B, 0x0A, 0x08, 0xFF);  // the ground's colour, its alpha by place
inline constexpr std::uint32_t kBoxRule = rgba(0xC8, 0xB2, 0x7A, 0x59);   // the edge and the hairlines, α 0.35
inline constexpr std::uint32_t kThumb = rgba(0xC8, 0xB2, 0x7A, 0x8C);     // α 0.55
inline constexpr float kNameTracking = 0.08f;
// The corners' radii, GraceUI's own (its tokens/grace.toml, [radius]), so that EldenNet's panels and GraceUI's menu
// round alike: a card's for the box (NPC §10.1's 4 px), a control's for the hint's key box. Scaled with the content.
inline constexpr float kCardRadius = 4.0f;
inline constexpr float kControlRadius = 2.0f;

// The fades and the pulse (NPC §8.6, §10.1), and T6's pace.
inline constexpr std::uint64_t kFadeInMs = 120;
inline constexpr std::uint64_t kCrossFadeMs = 120;
inline constexpr std::uint64_t kFadeOutMs = 350;
inline constexpr std::uint64_t kSubmitEveryMs = 100;  // at most ten submits a second, per panel
inline constexpr std::uint64_t kPulseMs = 1200;       // the speaker card's "…", one pulse
inline constexpr std::uint64_t kSwallowMs = 100;      // the opening key's character, within this of the open

// ---- The display (GraceUI's display event, D180) ----

struct Display {
  float width = 0;   // the back buffer's size
  float height = 0;
  float content_scale = 1.0f;  // (H / 1080) x ui.scale / its default: the sizes above are multiplied by it
  float faces_scale = 0.0f;    // what EldenNet's scaled faces were baked at (0: none)

  [[nodiscard]] bool known() const noexcept { return width >= 64.0f && height >= 64.0f; }
  friend bool operator==(const Display&, const Display&) = default;
};

// The display as the box's own sizes take it: everything of the box, its sheet and the picture beside it is laid out
// and drawn on this one, the other surfaces on the display as it is. Never so large that the box is taller than that.
[[nodiscard]] Display at_size(Display d, const BoxStyle& style) noexcept;

// The surfaces' panels, in the display's pixels from their anchors, for the display they are drawn on: given to a panel
// made once and moved in place at each display where GraceUI can (ABI 1.15, D350), or to a new panel where it cannot.
[[nodiscard]] GraceUiPanelDesc page_panel(const Display& d) noexcept;  // the lower third, hud layer, bottom centre
// The chat box, panel layer, takes input: `style`'s width (a share of the screen, at its size; at least 360 px at the
// scale and at most 70%) and its rows at its text's scale. `d` is at_size's, here and for all that follows of the box.
[[nodiscard]] GraceUiPanelDesc box_panel(const Display& d, const BoxStyle& style = {}) noexcept;
[[nodiscard]] GraceUiPanelDesc hint_panel(const Display& d) noexcept;  // the hint and its marker, hud layer
// The lower third clear of the box (proposal 0012 §3.1): where it is unless the box would cover it, then 16 px above
// the box, or 16 px below it where there is no room above. Both on the bottom anchor (the box moved anywhere by its
// offsets, §3.9); any other anchor, as given.
[[nodiscard]] GraceUiPanelDesc page_clear_of(const Display& d, GraceUiPanelDesc page,
                                             const GraceUiPanelDesc& box) noexcept;
// A portrait beside the box, for a persona without a body (O243): a square as high as the box within 240 to 360 px,
// 8 px beside it with its foot level with the box's, on the side with more room (the right where they are equal), 16 px
// free at the screen's edge. Narrower where that side has less room, down to 160 px; none under that, and none for a box
// off the bottom anchor. `side`, when given, keeps the portrait where it is while the player drags the box. Sizes at
// 1080, scaled with the content.
enum class PortraitSide : std::uint8_t { Left, Right };
inline constexpr float kPortraitMaxPx = 360.0f;
inline constexpr float kPortraitMinPx = 240.0f;
inline constexpr float kPortraitLeastPx = 160.0f;
inline constexpr float kPortraitGapPx = 8.0f;
inline constexpr float kPortraitEdgePx = 16.0f;
inline constexpr float kPortraitPadPx = 4.0f;    // the ground around the picture
inline constexpr float kPortraitFootPx = 48.0f;  // the picture's foot, darkened towards its edge
inline constexpr float kPortraitQuiet = 0.6f;    // its strength while the one it shows does not speak
inline constexpr std::uint64_t kPortraitInMs = 240;
[[nodiscard]] PortraitSide portrait_side(const Display& d, const GraceUiPanelDesc& box) noexcept;
[[nodiscard]] std::optional<GraceUiPanelDesc> portrait_panel(const Display& d, const GraceUiPanelDesc& box,
                                                             std::optional<PortraitSide> side = {}) noexcept;
// Where the words of the lower third stand: the block paint_page wraps them in, centred in page_panel. With the box gone
// (it leaves with the line sent, O253) the portrait stands beside this, as it does beside the box.
[[nodiscard]] GraceUiPanelDesc page_block(const Display& d) noexcept;
// The portrait's strength over a talk: whole while the words of the one it shows are up and `quiet` between them (none
// before the first of a talk, and none beside words alone), each change over kPortraitInMs; none at once when it has no
// place to be (the box closed with no words up, no picture), so danger, which closes the box, takes it away with it.
class PortraitFade {
 public:
  void update(bool here, bool speaking, float quiet, std::uint64_t now) noexcept;
  [[nodiscard]] float alpha(std::uint64_t now) const noexcept;
  [[nodiscard]] bool on(std::uint64_t now) const noexcept { return to_ > 0.0f || alpha(now) > 0.0f; }

 private:
  float from_ = 0.0f;
  float to_ = 0.0f;
  std::uint64_t since_ = 0;
};

// Proposal 0012 §3.9: the box on the screen, in the display's pixels from its top-left corner. box_rect places
// `style`'s size by its place: an attached edge flush, the centre line centred, a free axis by its centre's fraction,
// never past an edge. place_of answers the place of a box at `r` (moved or resized by the player): an edge within
// 16 px (scaled) of the screen's is attached and flush, the centre within 16 px of the screen's centre line is centred,
// and the box is kept inside the screen; `style`'s other settings kept. rows_for answers the rows (within their range)
// whose box at text scale `t` is nearest `height` px at the display's scale. at_home: the box's first place and size
// (46 %, 6 rows, centred on the bottom edge), where Reset puts it.
struct BoxRect {
  float left = 0;
  float top = 0;
  float width = 0;
  float height = 0;
  friend bool operator==(const BoxRect&, const BoxRect&) = default;
};
inline constexpr float kSnapPx = 16.0f;
inline constexpr float kCornerPx = 14.0f;
[[nodiscard]] BoxRect box_rect(const Display& d, const BoxStyle& style) noexcept;
[[nodiscard]] BoxStyle place_of(const Display& d, BoxStyle style, BoxRect r) noexcept;
[[nodiscard]] std::uint32_t rows_for(const Display& d, float height, std::uint32_t text) noexcept;
[[nodiscard]] bool at_home(const BoxStyle& style) noexcept;
[[nodiscard]] BoxStyle homed(BoxStyle style) noexcept;  // `style` with the first place and size

// ---- Faces: a glyph table, read-only (GraceUI's, valid while its generation is current) ----

struct Face {
  std::uint32_t id = 0;
  std::uint32_t generation = 0;
  std::uint64_t atlas = 0;  // the shared atlas's texture id
  float pixel_height = 0;   // the size GraceUI baked it at
  float ascent = 0;
  float descent = 0;
  std::span<const GraceUiGlyph> glyphs;  // sorted by code point
  // The same glyphs' soft dark edge (GraceUI's D491, ABI 1.25; for the words over people's heads: the owner,
  // 2026-12-26), in the same atlas with the same advances and pens. Empty where GraceUI has none for this face.
  std::span<const GraceUiGlyph> edges;
  // The pairs of characters whose ink would touch by their advances alone, with the room each needs, and the glyph a
  // font has for both (fi, fl); by GraceUI's measure (D493, ABI 1.26), sorted by first, then second. None with an older one.
  std::span<const GraceUiPair> pairs;
  // The same face baked smaller, where GraceUI has it so: drawn far below the size it was baked at, a letter loses
  // whole strokes between two of the display's lines. What is measured is this face's always, so that the layout is the
  // same with them and without; only the glyph drawn is of the one nearest to the size.
  struct Cut {
    float pixel_height = 0;
    std::span<const GraceUiGlyph> glyphs;  // the same code points, in proportion
  };
  static constexpr std::size_t kCuts = 3;
  std::array<Cut, kCuts> smaller{};

  [[nodiscard]] static Face of(const GraceUiGlyphTable& table) noexcept;
  // This face with `edge`'s glyphs as its edges, if they are of its size, atlas and generation.
  [[nodiscard]] Face edged(const GraceUiGlyphTable& edge) const noexcept;
  // This face with `table`'s glyphs as its `i`-th smaller cut, if they are of its atlas and generation, and smaller.
  [[nodiscard]] Face with_smaller(std::size_t i, const GraceUiGlyphTable& table) const noexcept;
  // The glyphs to draw `px` with: this face's own, or the cut's whose size is nearest to it (by ratio).
  [[nodiscard]] Cut nearest(float px) const noexcept;
  // What the edges are drawn with: this face, its glyphs the edges.
  [[nodiscard]] Face edge() const noexcept;
  [[nodiscard]] bool usable() const noexcept { return !glyphs.empty() && pixel_height > 0; }
  // The glyph for a code point; a missing one is U+FFFD's, else '?''s, else null (nothing drawn, no advance).
  [[nodiscard]] const GraceUiGlyph* find(char32_t cp) const noexcept;
  [[nodiscard]] const GraceUiPair* pair(char32_t first, char32_t second) const noexcept;  // null for the most
};

// The surfaces' faces, by role: the text's (the page, the history and the input) and the ui's (the box's header, the
// hint), either of which may be GraceUI's notices' face when EldenNet's own could not be registered; the italic, for
// the Tarnished's lines (NPC §10.1), where GraceUI's folder has it (GraceUI 0.2.36, D241): without it they are the
// text's, upright; and the name line's, with Plain text on at launch: without it the name line is the text's.
struct Faces {
  Face text;
  Face ui;
  Face italic;
  Face name;
  Face label;  // the box's names (proposal 0012 §3.2): Noto Sans SemiBold
  // What stands over people's heads (O257) is bold where `floating.bold` is on, easier to read over grass and snow (off
  // from the start: the owner, 2026-12-26). Each cut is baked twice: text over the first one's size is drawn from the
  // large one, smaller, never from the first, larger. Both are there from the start, since no face is registered after
  // warm-up.
  Face large;
  Face bold;
  Face bold_large;
  [[nodiscard]] bool usable() const noexcept { return text.usable() && ui.usable(); }
  [[nodiscard]] const Face& tarnished() const noexcept { return italic.usable() ? italic : text; }
  [[nodiscard]] const Face& name_line() const noexcept { return name.usable() ? name : text; }
  [[nodiscard]] const Face& names() const noexcept { return label.usable() ? label : ui; }
  [[nodiscard]] const Face& over_head(float px, bool heavy) const noexcept {
    const bool b = heavy && bold.usable();
    const Face& usual = b ? bold : text;
    const Face& big = b ? bold_large : large;
    return big.usable() && px > usual.pixel_height ? big : usual;
  }
};

// ---- The type: GraceUI's serif faces, or its Plain text (O134; GraceUI D267, D268) ----

// What the subtitles and the chat box are set in for the session: GraceUI's serif faces, or Plain text's sans faces
// when the player has GraceUI's Plain text on (GraceUI › Menu) and GraceUI says so at connect (ABI 1.9's plain_text,
// behind has_cap("plain-text"), GraceUI 0.2.61). Chosen once, at connect: a change in the session takes effect at the
// next launch, so that no face is registered after warm-up (GraceUI's invariant 11) and nobody carries both sets.
enum class Type : std::uint8_t { Serif, Plain };
[[nodiscard]] Type type_at_connect(bool plain_text_cap, std::uint32_t plain_text) noexcept;
[[nodiscard]] const char* to_string(Type t) noexcept;  // "serif", "plain"

// A face EldenNet registers: its role, its font file in GraceUI's folder, and the size it is baked at (at 1080 lines
// and the default Menu size; GRACEUI_FACE_SCALED scales it with the display). EldenNet ships no font file.
enum class Role : std::uint8_t { Text, Ui, Italic, Name, Label, Large, Bold, BoldLarge };
struct FaceFile {
  Role role;
  std::string_view file;  // relative to GraceUI's folder, as GraceUI names it (eldennet-changes §33, §69, §94)
  float px;
};
inline constexpr float kTextFacePx = 30.0f;  // the text's, the page's size (the history's and the input's scale down)
inline constexpr float kUiFacePx = 18.0f;    // the ui's: the box's header and the hint
inline constexpr float kNameFacePx = 20.0f;  // Plain text's name line, at its own size
inline constexpr float kLabelFacePx = 17.0f;  // the box's names, SemiBold (proposal 0012 §3.2)
inline constexpr float kLargeFacePx = 52.0f;  // Floating Text's at 200 % (floating.hpp's kTextPx, twice; O257)
// A type's faces, in their order of registration. The serif: EB Garamond Regular for the text, Noto Sans Regular for
// the ui, EB Garamond Italic for the Tarnished's lines. Plain text, as GraceUI's menu takes it (D267: SemiBold for
// its display and title roles, Regular for prose): Noto Sans Regular for the text and the ui, and Noto Sans SemiBold
// for the name line, the speaker's name over the page; the Tarnished's lines stay the text's, told by their colour
// alone, as with no italic (NPC §10.1), since GraceUI ships no sans italic and a heavier face would make them the
// louder voice.
[[nodiscard]] std::span<const FaceFile> faces_of(Type t) noexcept;
// A font file's name for the log, without its folder or extension ("NotoSans-SemiBold").
[[nodiscard]] std::string_view face_name(std::string_view file) noexcept;

// ---- Text ----

// The code points of `utf8`, an invalid sequence as U+FFFD.
[[nodiscard]] std::u32string decode(std::string_view utf8);
// `utf8` in upper case, for the name line: ASCII, Latin-1 and Latin Extended-A, the rest as it is.
[[nodiscard]] std::string upper(std::string_view utf8);
// How many code points `utf8` holds.
[[nodiscard]] std::size_t chars(std::string_view utf8) noexcept;
// How many of `utf8`'s bytes to keep, at most `max`, so that the cut falls on a character's start: GraceUI refuses a
// notice whose text is not UTF-8, which a cut inside a character would leave (Grace's ABI review, point 4).
[[nodiscard]] std::size_t utf8_fit(std::string_view utf8, std::size_t max) noexcept;

// The width of `text` in `face` at `px` pixels, with `tracking` em added to each glyph's advance, and the room between
// two characters that would touch without it (Face::pairs).
[[nodiscard]] float measure(const Face& face, float px, std::u32string_view text, float tracking = 0) noexcept;
// `text` broken into at most `max_lines` lines of at most `width`, at spaces; a word wider than a line is cut where it
// must be. What does not fit the last line is cut, ending in "…".
[[nodiscard]] std::vector<std::u32string> wrap(const Face& face, float px, std::u32string_view text, float width,
                                               std::size_t max_lines);
// The same with the first line `first_width` wide and the others `width` (the box's rows, proposal 0012 §3.2: a
// wrapped line continues under the name).
[[nodiscard]] std::vector<std::u32string> wrap_rows(const Face& face, float px, std::u32string_view text,
                                                    float first_width, float width, std::size_t max_lines);

// ---- Draw lists in GraceUI's form (D76) ----

class Painter {
 public:
  // A list for a panel of `width` by `height`; `white` is a texture of EldenNet's own whose texel at (u, v) is white,
  // for the solid shapes.
  void reset(float width, float height, std::uint64_t white, float u, float v);
  void rect(float x0, float y0, float x1, float y1, std::uint32_t colour);
  void edge(float x0, float y0, float x1, float y1, float thickness, std::uint32_t colour);  // a frame inside the rect
  // The same with rounded corners of `radius` (at most half the shorter side): each corner a fan of a few points (more
  // as the radius grows), the outline smoothed by a half-pixel fringe on each side whose alpha fades to nothing, as
  // Dear ImGui's anti-aliased shapes are, all on the white texel. Along a straight side on whole pixels they cover the
  // pixels rect() and edge() do. A radius under half a pixel draws rect() and edge().
  void round_rect(float x0, float y0, float x1, float y1, float radius, std::uint32_t colour);
  void round_edge(float x0, float y0, float x1, float y1, float radius, float thickness, std::uint32_t colour);
  void diamond(float cx, float cy, float radius, std::uint32_t colour);
  // A small triangle pointing down, centred on (cx, cy), 2 * half_width wide and half_width high: the "▾" of
  // "Latest ▾", which the faces we ship lack.
  void arrowhead(float cx, float cy, float half_width, std::uint32_t colour);
  // A line of text from the pen at (x, y), the line's top, as GraceUI's glyph quads are measured; answers the pen's x
  // after it. A glyph's quad is clipped by the current clip.
  float text(const Face& face, float px, float x, float y, std::u32string_view text, std::uint32_t colour,
             float tracking = 0);
  // The clip rectangle for what follows (in the panel's pixels, within it); clip_all() for the whole panel.
  void clip(float x0, float y0, float x1, float y1);
  void clip_all();
  // A whole texture in the rectangle, `tint` over it (white with an alpha: the picture as it is, that strong).
  void picture(std::uint64_t texture, float x0, float y0, float x1, float y1, std::uint32_t tint);
  // A rectangle shaded from `top` at its top edge to `bottom` at its bottom edge, on the white texel.
  void vgradient(float x0, float y0, float x1, float y1, std::uint32_t top, std::uint32_t bottom);

  [[nodiscard]] GraceUiDrawList view() const noexcept;
  [[nodiscard]] bool empty() const noexcept { return commands_.empty(); }
  [[nodiscard]] const std::vector<GraceUiDrawVert>& vertices() const noexcept { return vertices_; }
  [[nodiscard]] const std::vector<std::uint16_t>& indices() const noexcept { return indices_; }
  [[nodiscard]] const std::vector<GraceUiDrawCommand>& commands() const noexcept { return commands_; }
  [[nodiscard]] std::uint32_t glyphs() const noexcept { return glyphs_; }  // glyph quads emitted

 private:
  void quad(std::uint64_t texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1,
            std::uint32_t colour);
  void poly(std::uint64_t texture, const GraceUiDrawVert* v, std::size_t n);  // a convex fan
  // Triangles: `n` vertices and `m` indices into them (from 0), in one command, or none of them.
  void mesh(std::uint64_t texture, const GraceUiDrawVert* v, std::size_t n, const std::uint16_t* idx, std::size_t m);
  // The command the next `vertices` and `indices` go into, or null where GraceUI's bounds leave no room for them.
  GraceUiDrawCommand* room(std::uint64_t texture, std::size_t vertices, std::size_t indices);
  GraceUiDrawCommand& command_for(std::uint64_t texture, std::size_t vertices);
  // A rounded rectangle's outline moved `inset` pixels inwards (outwards when negative), clockwise from the top left's
  // first point, `per_corner` points a corner, appended to `out`.
  void outline(float x0, float y0, float x1, float y1, float radius, float inset, std::size_t per_corner,
               std::uint32_t colour, std::vector<GraceUiDrawVert>& out) const;

  float width_ = 0;
  float height_ = 0;
  std::uint64_t white_ = 0;
  float u_ = 0;
  float v_ = 0;
  std::array<float, 4> clip_{};
  std::uint32_t generation_ = 0;
  std::uint32_t glyphs_ = 0;
  std::vector<GraceUiDrawVert> vertices_;
  std::vector<std::uint16_t> indices_;
  std::vector<GraceUiDrawCommand> commands_;
  std::vector<GraceUiDrawVert> shape_;  // a rounded shape's vertices and indices, kept for their room
  std::vector<std::uint16_t> shape_indices_;
};

// ---- The surfaces, laid out ----

// The lower third: a name line (gold, upper case) and the page's text (two wrapped lines), with a shadow, centred, at
// `alpha`; a card is the name and "…" at the pulse's alpha. Drawn on the page panel, or into the box's strip.
void paint_page(Painter& p, const Faces& f, const Display& d, const proto::PageView& page, float alpha);

// The box's input as its editor holds it: the text, and the caret and the selection as byte offsets into it.
struct EditView {
  std::string_view text;
  std::size_t cursor = 0;
  std::size_t select_start = 0;
  std::size_t select_end = 0;
};
struct Caret {
  float x = 0;  // in the box panel's own pixels
  float y = 0;
  float height = 0;
};
// The box's history as the player scrolls it (proposal 0012 §3.4), kept between frames: how many rows back from the
// latest, and the rows it held and showed at the last paint (a new row keeps a view scrolled back still; a page is the
// rows shown less one).
// NPC §5.1, O218 (g) (proposal 0012 §3.5): the dots in the listener's place of a line whose listener is being picked,
// `ms` after the box first showed it: none before 150 ms (a pick known by then shows its name at once), then one, and
// one more every 300 ms, four at most, filled once and held (no looping, GraceUI's invariant 14).
inline constexpr std::uint8_t kPickingDots = 4;
[[nodiscard]] constexpr std::uint8_t picking_dots(std::uint64_t ms) noexcept {
  if (ms < 150) return 0;
  const std::uint64_t n = 1 + (ms - 150) / 300;
  return static_cast<std::uint8_t>(n < kPickingDots ? n : kPickingDots);
}

// At the pick, the name takes the dots' place, fading in over 120 ms (a pick known before the dots shows at once).
inline constexpr std::uint64_t kPickFadeMs = 120;

struct HistoryView {
  std::size_t back = 0;
  std::size_t total = 0;
  std::size_t shown = kBoxRows;
  std::uint8_t dots = kPickingDots;  // a picking line's dots shown now, of four (their room is kept from the start)
  // The line (its index in the history) whose picked listener fades in, and how far it has come (1: whole); none
  // while no pick fades.
  std::size_t fade_line = SIZE_MAX;
  float fade = 1.0f;
  // PgUp and PgDn by a page, the pad's D-pad by a row (positive: earlier), End to the latest.
  void by(long rows) noexcept;
  void page(int dir) noexcept { by(dir * static_cast<long>(shown > 1 ? shown - 1 : 1)); }
  void latest() noexcept { back = 0; }
};
// Proposal 0012 §3.5: the `@` list above the input, and the note in the hints row's place.
inline constexpr std::size_t kOffersMax = 5;
struct Addressing {
  std::vector<std::string_view> offers;  // the names in hearing that match the letters typed, five at most
  std::size_t chosen = 0;                // the one Tab or Enter completes, highlighted
  std::string_view note;                 // "Mirel the Weaver cannot hear you now.", until the line changes
};
// What the player's hands are on (NPC §5.6): the box opened by the pad's chord, or a pad's button pressed in it since.
// Its hints row and its empty line then name the pad's buttons, and what A does now: with an empty line it asks for
// Steam's floating keyboard, through GraceUI (D276), and with words in it, it sends them.
struct BoxHands {
  enum class Keyboard : std::uint8_t {
    Unasked,  // none asked for in this box
    Shown,    // Steam showed it, beside the line
    None,     // none to show here (Steam shows it on a Deck or in Big Picture alone): the empty line says how to type
  };
  bool pad = false;
  Keyboard keyboard = Keyboard::Unasked;
  bool looks = false;  // the right mouse button turns the camera meanwhile: the hints row says so, where it has room
};
// The `@` list for the line `text`, its caret at `cursor`: with '@' first and the caret past it, each of `names`
// (their indices, in their order, five at most) one of whose words starts with the letters between the two, case
// aside; none once the line starts with a whole name of `names`.
[[nodiscard]] std::vector<std::size_t> offers_for(std::string_view text, std::size_t cursor,
                                                  const std::vector<std::string>& names);
// A line that starts with '@' and a whole name of `names` (the longest, case aside), which ends at the line's end, a
// space or one of `, : ; . ! ?`: that name's index, and the rest of the line without that one mark and the spaces after
// it ("@Old Tam, a word" is "a word" to Old Tam). A letter, digit or apostrophe after it is not its end. Otherwise no
// index, and the line as it is.
struct Addressed {
  std::optional<std::size_t> who;
  std::string_view rest;
};
[[nodiscard]] Addressed addressed(std::string_view text, const std::vector<std::string>& names);
// What the game would let the player ask of the partner now (`box.offers`; proposal 0024 §3), in the game's own words:
// a button an entry, side by side over the hints, on at most half of the history's rows (one at least), which end above
// them. The history has the rest, and all of it where there is nothing to ask.
inline constexpr float kAskPx = 15.0f;
inline constexpr std::size_t kAskRowsShare = 2;
inline constexpr float kBoxButtonPx = 32.0f;     // the input row's buttons (§3.3): the gear, and Reset before it
// How such a button is drawn at a size of the box (`u`, its text's scale): its side, the size of the sign's unit (each
// is 16 units wide), and whether the frame stands round it. A small box's row has no room for a sign and a frame both:
// the sign has the button for itself there, and is made smaller only where the row itself is lower than the sign.
struct BoxButton {
  float side = 0;
  float unit = 1;
  bool framed = true;
};
[[nodiscard]] BoxButton box_button(float u) noexcept;
inline constexpr float kBoxButtonGapPx = 6.0f;   // between them, and between the input and the first
inline constexpr float kCornerMarkPx = 10.0f;    // a corner mark's arms
inline constexpr std::uint32_t kHoverGold = rgba(0xE6, 0xCF, 0x94, 0xFF);  // what the pointer is over (§3.3)
inline constexpr float kHoverTint = 0.12f;    // a button under the pointer: gold at this alpha over it (§3.3)
inline constexpr float kUnderlineAt = 0.86f;  // a hovered name's underline, down its line's height
// A tooltip, as GraceUI draws its own (its DESIGN §3.6): ground.4, an `edge` border, ui.sm, one soft shadow; after
// 400 ms of hover on the same thing.
inline constexpr std::uint32_t kTipGround = rgba(0x2F, 0x2A, 0x21, 0xFF);
inline constexpr std::uint32_t kTipEdge = rgba(0x7E, 0x74, 0x60, 0xFF);
inline constexpr std::uint32_t kTipInk = rgba(0xCF, 0xC6, 0xB1, 0xFF);  // ink.body
inline constexpr float kTipPx = 13.5f;
inline constexpr std::uint64_t kTipMs = 400;

// Proposal 0012 §3.8: what the pointer can click in the open box, as paint_box drew it, in the panel's own pixels. A
// row's name by its line in `box.history` (its speaker or its listener, and only one who hears the player now, §3.5),
// a name at the foot by its index in `box.heard_by`, "+N more", a hint by its place (0 Send, 1 Close, 2 Earlier;
// for the pad 3 Settings), "Latest ▾", the thumb and its track, a row of the `@` list by its index in `addressing.offers`, and the input, with
// where its text starts and its size, for caret_index; and §3.9's Reset while the box is away from its first place or
// size. Fixed in size: a paint allocates nothing for it.
enum class HitKind : std::uint8_t {
  None, Speaker, Listener, Foot, FootMore, Hint, Latest, Thumb, Track, Offer, Input, Reset,
  // §3.6: the gear, and on its sheet a row's step down and up (by its row), a row itself and the last line's link.
  Gear, SheetDown, SheetUp, SheetRow, SheetLink,
  // An entry of the partner's own list (O285), by its index in `box.offers`.
  Ask
};
[[nodiscard]] std::string_view to_string(HitKind k) noexcept;  // "gear", "sheet_up", … (the tests' probe build)
struct Hit {
  HitKind kind = HitKind::None;
  std::size_t index = 0;
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
inline constexpr std::size_t kHitsMax = 96;
struct HitMap {
  std::array<Hit, kHitsMax> hits{};
  std::size_t count = 0;
  float text_x = 0;   // the input's text's left edge, scrolled
  float text_px = 0;  // the input's text size
  float thumb_travel = 0;  // how far the thumb moves from the history's oldest row to its latest, for its drag
  float row_x1 = 0;        // the input row's right end, where the gear stands: the pointer's start (§3.7)
  void clear() noexcept {
    count = 0;
    text_x = text_px = thumb_travel = row_x1 = 0;
  }
  void add(HitKind kind, std::size_t index, float x0, float y0, float x1, float y1) noexcept;
  // What lies under (x, y): the one added last first, so the `@` list wins over the rows under it.
  [[nodiscard]] Hit at(float x, float y) const noexcept;
  // The first of `kind` (and `index`, if given), for the tests and the pointer's start.
  [[nodiscard]] std::optional<Hit> find(HitKind kind, std::optional<std::size_t> index = std::nullopt) const noexcept;
};
// Proposal 0012 §3.3, §3.9: what the pointer is over in the open box. Its four corners show short gold marks while it
// is over the box, the one under it (a corner's bits: 1 its right side, 2 its bottom) brighter; a name that can be
// clicked under it ("+N more" too) brightens and is underlined; a button (a hint, "Latest ▾", Reset, a row of the `@`
// list) takes a gold tint; and after kTipMs on the same name or Reset, its tooltip shows where the pointer was then.
struct BoxHover {
  bool over = false;
  std::optional<std::uint8_t> corner;
  HitKind kind = HitKind::None;
  std::size_t index = 0;
  bool tip = false;
  float tip_x = 0, tip_y = 0;
  friend bool operator==(const BoxHover&, const BoxHover&) = default;
};
// Whether a hover over `kind` gets a tooltip: a name ("Reply to …") and Reset.
[[nodiscard]] constexpr bool has_tip(HitKind kind) noexcept {
  return kind == HitKind::Speaker || kind == HitKind::Listener || kind == HitKind::Foot || kind == HitKind::Reset ||
         kind == HitKind::Gear;
}

// The portrait in a panel of `width` by `height`: the box's ground and edge, the texture inside them, its foot darkened
// so that it stands on the screen's edge as the box does. No name on it: the box's header has it.
void paint_portrait(Painter& out, const Display& d, float width, float height, std::uint64_t texture, float alpha);

// ---- Proposal 0012 §3.6: the gear's sheet, the box's settings as shortcuts ----
// Its rows, in order: Width, History rows, Text size, Ground opacity, Times, and Place and size (Reset); then a line
// naming their one home, Settings › Interface › Chat box (a link where GraceUI can open a page; plain words before).
inline constexpr std::size_t kSheetRows = 7;
inline constexpr std::size_t kSheetTimes = 5, kSheetReset = 6;  // the two that are buttons, the rest steppers
inline constexpr float kSheetWidthPx = 300.0f;
inline constexpr float kSheetRowPx = 34.0f;
inline constexpr float kSheetLinkPx = 30.0f;
inline constexpr float kSheetStepPx = 22.0f;  // a stepper's − and + buttons
// Where the sheet stands: above the box's right end, its right edge on the box's and 6 px clear of it; below the box
// when there is no room above; always inside the screen. Its sizes follow the box's text size.
[[nodiscard]] BoxRect sheet_rect(const Display& d, const BoxStyle& style) noexcept;
// A rectangle on the screen as a panel on the bottom anchor (the box's, §3.9), drawn on the panels' layer.
[[nodiscard]] GraceUiPanelDesc bottom_panel(const Display& d, const BoxRect& r) noexcept;
// A row's step, `dir` -1 or +1, within the setting's bounds and its page's step (width and rows by 1, opacity by 5,
// the text size by one size); Times turns over and Place and size goes home, whichever the direction.
[[nodiscard]] BoxStyle sheet_step(const BoxStyle& style, std::size_t row, int dir) noexcept;
struct SheetView {
  std::size_t focus = 0;              // the row the keys and the pad move (kSheetRows: the link, where it is one)
  bool focus_shown = false;           // its ring, once a key or the pad has moved it
  HitKind hover_kind = HitKind::None;  // what the pointer is over, tinted
  std::size_t hover_index = 0;
  bool link = false;                  // the last line a link (GraceUI's open-page), else plain words
};
// The sheet: its ground and edge as the box's, each row's label on the left and its value on the right, a stepper's
// − and + around it (dimmed at its bound), Times as On or Off, Place and size as a Reset button; the ring on the
// focused row; then the line naming its home. `hits` gets the steps, the rows and the link.
void paint_sheet(Painter& p, const Faces& f, const Display& d, const BoxStyle& style, const SheetView& v,
                 HitMap* hits = nullptr);

// The byte offset in `text` (at a character's start) whose caret lies nearest to `x`, measured from the text's left
// edge in `face` at `px`: where a click in the input puts the caret.
[[nodiscard]] std::size_t caret_index(const Face& face, float px, std::string_view text, float x);

// The box (proposal 0012 §3.1 to §3.4): its ground, the history's rows (each its time on the game's clock, "Speaker ›
// Listener" and the words, wrapped under the name; a waiting line greyed, "(waiting)"; the earlier sessions' lines
// above a "This session" hairline; the top faded and a thumb while older rows lie above; "Latest ▾" while scrolled
// back), a strip page if the page is the strip's, the hints row, the input with its placeholder ("Speak to …", or "No
// one hears you"), selection and caret, scrolled so the caret shows (`scroll` is the box's, kept between frames), and
// the names in hearing at its foot, the partner first ("+N more" past the row's room). Answers the caret's rectangle,
// for the IME (set_caret). With the view Strip, the history's rows alone: no hints, input, caret or names. `style` gives
// its size, its rows, its text's size, its ground's opacity and whether the times show (§3.6). `addressing` gives the
// `@` list, drawn over the rows above the input, and the note, drawn in the hints row's left (§3.5). `hits`, if given,
// gets what the pointer can click (§3.8). A call-out's box (ChatBox::callout; NPC §9.7) stands in the panel's foot
// instead: the label, the caption, the input and its caret. `hands` names the pad's buttons in place of the keys, and
// where Steam shows no keyboard, how to type, in the empty line's place (NPC §5.6).
Caret paint_box(Painter& p, const Faces& f, const Display& d, const BoxStyle& style, const proto::ChatBox& box,
                const EditView& edit, const proto::PageView* strip_page, float strip_alpha, float& scroll,
                HistoryView& view, const Addressing& addressing = {}, HitMap* hits = nullptr,
                const BoxHover& hover = {}, const BoxHands& hands = {});

// The hint, "[B] Speak — Kalé", "[B] Answer — Kalé", "[B] Call out — Godrick Soldier" or "Speak to Kalé next", its key
// boxed (`key`, the words GraceUI's describe_hotkey gives; empty, no key), under the marker's diamond.
// Beside it, for somebody with a menu of their own, its key: "[N] Show menu" (the owner, 2027-01-01), "Hide menu" while
// it is up. v0.2's surfaces read no render feed, so both sit where NPC §10.1 puts them without a camera.
struct MenuKey {
  std::string key;  // as `key`; empty: nothing of it is drawn
  bool up = false;
  friend bool operator==(const MenuKey&, const MenuKey&) = default;
};
// The whole line: whom the talk key speaks to, where there is somebody, and while the mouse is ours, that its right
// button, held, turns the camera (the owner, 2027-01-02). That goes where a long name leaves no room for it.
struct HintLine {
  std::optional<proto::TalkHint> talk;
  std::string key;
  MenuKey menu;
  bool looks = false;
  friend bool operator==(const HintLine&, const HintLine&) = default;
};
void paint_hint(Painter& p, const Faces& f, const Display& d, const HintLine& line);

// ---- The lower third over time: fades, the cross-fade, and the frame PageShown acknowledges ----

class LowerThird {
 public:
  struct Drawn {
    proto::PageView page;
    float alpha = 0;
  };
  // The model's page at `now`: a new id starts its fade-in at the next frame (cross-fading the page before it); none
  // fades the page up out (350 ms).
  void update(const std::optional<proto::PageView>& page, std::uint64_t now);
  // What a frame at `now` draws, oldest first.
  [[nodiscard]] std::vector<Drawn> frame(std::uint64_t now) const;
  // The frame at `now` was submitted: answers the PageShown of a Speech page whose first frame it was (once each).
  [[nodiscard]] std::optional<proto::UiEvent::PageShown> submitted(std::uint64_t now);
  // Whether a frame now would change what the last showed (a fade under way, a page to start).
  [[nodiscard]] bool moving(std::uint64_t now) const noexcept;
  [[nodiscard]] bool empty(std::uint64_t now) const noexcept;
  [[nodiscard]] const std::optional<proto::PageView>& current() const noexcept { return current_; }

 private:
  [[nodiscard]] float alpha_in(std::uint64_t now) const noexcept;
  std::optional<proto::PageView> current_;
  std::optional<std::uint64_t> first_;  // the current page's first submitted frame
  bool acked_ = false;
  std::optional<proto::PageView> leaving_;
  std::uint64_t leave_at_ = 0;
  std::uint64_t leave_ms_ = 0;
  float leave_from_ = 1.0f;
};

// ---- Toasts as GraceUI notices (NPC §10.5): each id posted once, let go when the model no longer lists it ----

inline constexpr std::array<std::uint32_t, 2> kToastKeys = {3, 4};  // EldenNet's notice keys for toasts (1 and 2 are
                                                                    // the banner's and the badge's; four in all, D134)
class ToastBook {
 public:
  struct Call {
    std::uint32_t key = 0;
    std::string text;  // empty: withdraw the notice under `key`
    std::uint32_t tone = GRACEUI_TONE_NORMAL;
  };
  // The notices to post and withdraw for the toasts the model lists now, withdrawals first. A listed toast that finds
  // no key free waits for one (the core lists two at most).
  [[nodiscard]] std::vector<Call> update(std::span<const proto::Toast> toasts);
  // GraceUI answered a post under `key` full (D329): the toast was not taken, so its key is free again and the next
  // update posts it again while the model still lists it (WHY§900). A withdrawal is never answered full.
  void not_taken(std::uint32_t key) noexcept;
  [[nodiscard]] std::size_t showing() const noexcept;

 private:
  std::array<std::uint32_t, kToastKeys.size()> on_{};  // the toast id under each key; 0 for none
  std::vector<std::uint32_t> done_;                     // ids posted and let go: never posted again
};

// ---- The box's input (GraceUI D176): a holder's events as the box takes them ----

class InputMap {
 public:
  enum class Action : std::uint8_t {
    None,    // passed over
    Edit,    // to the box's editor (its own Dear ImGui)
    Submit,  // Enter, or the pad's A
    Escape,  // Esc, or the pad's B
    Skip,    // Tab: the page up ends its hold
    Ended,   // the holder ended: `reason`, or none when the box released it itself
    Scroll,  // the history (proposal 0012 §3.4): `scroll`
    End,     // End: the latest line while the history is scrolled back, else the editor's
  };
  enum class Scroll : std::uint8_t { PageUp, PageDown, RowUp, RowDown };
  struct Mapped {
    Action action = Action::None;
    Scroll scroll = Scroll::PageUp;  // Scroll: which way
    std::optional<proto::CloseReason> reason;  // Ended: why; none for GraceUI's `released` (the box's own release)
    bool swallowed = false;                    // the opening key's character, dropped
  };
  // The box opened at `now` on a talk key of virtual key `vk` (0 for the pad's chord): the first character within
  // kSwallowMs that is the key's own is swallowed (NPC §5.1).
  void open(std::uint64_t now, std::uint32_t vk) noexcept;
  [[nodiscard]] Mapped map(const GraceUiEvent& e, std::uint64_t now) noexcept;

 private:
  char32_t swallow_ = 0;
  std::uint64_t until_ = 0;
};

// The character a talk key types, lower case: letters, digits and space; 0 for any other key.
[[nodiscard]] char32_t key_char(std::uint32_t vk) noexcept;

// ---- The rollback choice (MEM §9.1, O144; WHY§690; choice.cpp): EldenNet's own panel, centred on the modal layer ----
//
// Its title, its lead, the bullets in their tones' colours (each a small square of its colour and up to two lines of
// text), and the three answers at the bottom in a row, the focused one ringed and filled. EldenNet moves the focus
// itself: ← → ↑ ↓ (and Tab) on the keyboard, the D-pad on the pad; Enter or A answers; Esc and B do nothing, since
// there is no answer of EldenNet's own (the player's exit, GraceUI's, still closes it).

inline constexpr float kChoiceTitlePx = 26.0f;
inline constexpr float kChoiceTextPx = 20.0f;
inline constexpr float kChoiceAnswerPx = 20.0f;
inline constexpr std::uint32_t kChoiceGround = rgba(0x12, 0x14, 0x18, 0xF2);
inline constexpr std::uint32_t kChoiceFocus = rgba(0xC8, 0xB2, 0x7A, 0x40);
[[nodiscard]] std::uint32_t tone_colour(proto::ChoiceTone t) noexcept;

[[nodiscard]] GraceUiPanelDesc choice_panel(const Display& d) noexcept;  // the modal layer, centred, takes input
void paint_choice(Painter& p, const Faces& f, const Display& d, const proto::ChoicePanel& c, std::size_t focus);

class ChoiceInput {
 public:
  enum class Action : std::uint8_t { None, Previous, Next, Answer, Ended };
  struct Mapped {
    Action action = Action::None;
    std::optional<proto::CloseReason> reason;  // Ended: why; none for the panel's own release
  };
  [[nodiscard]] static Mapped map(const GraceUiEvent& e) noexcept;
};

}  // namespace en::overlay::surfaces
