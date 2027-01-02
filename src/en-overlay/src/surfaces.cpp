// The conversation's surfaces, laid out (surfaces.hpp): portable and pure.
#include "en/overlay/surfaces.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace en::overlay::surfaces {

namespace {

constexpr std::uint32_t kVkTab = 0x09;
constexpr std::uint32_t kVkReturn = 0x0D;
constexpr std::uint32_t kVkEscape = 0x1B;
constexpr std::uint32_t kVkSpace = 0x20;
constexpr std::uint32_t kPadA = 0x1000;  // XINPUT_GAMEPAD_A: send
constexpr std::uint32_t kPadB = 0x2000;  // XINPUT_GAMEPAD_B: cancel, as Esc (GraceUI §31 item 3)
// The history's keys and buttons (proposal 0012 §3.4).
constexpr std::uint32_t kVkPrior = 0x21;
constexpr std::uint32_t kVkNext = 0x22;
constexpr std::uint32_t kVkEnd = 0x23;
constexpr std::uint32_t kPadUp = 0x0001;     // XINPUT_GAMEPAD_DPAD_UP: a row
constexpr std::uint32_t kPadDown = 0x0002;   // XINPUT_GAMEPAD_DPAD_DOWN
constexpr std::uint32_t kPadLb = 0x0100;     // XINPUT_GAMEPAD_LEFT_SHOULDER: a page
constexpr std::uint32_t kPadRb = 0x0200;     // XINPUT_GAMEPAD_RIGHT_SHOULDER
constexpr char32_t kEllipsis = U'…';
constexpr char32_t kDash = U'—';
constexpr std::size_t kDoneKept = 64;

std::uint32_t tone_of(proto::ToastLevel l) noexcept {
  switch (l) {
    case proto::ToastLevel::Info: return GRACEUI_TONE_NORMAL;
    case proto::ToastLevel::Warning: return GRACEUI_TONE_WARNING;
    case proto::ToastLevel::Error: return GRACEUI_TONE_DANGER;
  }
  return GRACEUI_TONE_NORMAL;
}

void append(std::u32string& out, std::string_view utf8) { out += decode(utf8); }

std::u32string u32(std::string_view utf8) { return decode(utf8); }

void put_utf8(std::string& out, char32_t c) {
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xC0 | (c >> 6));
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += static_cast<char>(0xE0 | (c >> 12));
    out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (c >> 18));
    out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  }
}

char32_t upper_of(char32_t c) noexcept {
  if (c >= U'a' && c <= U'z') return c - 0x20;
  if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 0x20;  // Latin-1's small letters
  if (c == 0xFF) return 0x178;
  // Latin Extended-A: pairs of capital and small, the small one odd from U+0100 to U+0137 and from U+014A to U+0177,
  // even from U+0139 to U+0148 and from U+0179 to U+017E. U+0131 (dotless i) and U+0138 (kra) have no capital here.
  if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) return (c & 1u) != 0 && c != 0x131 ? c - 1 : c;
  if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1u) == 0 ? c - 1 : c;
  return c;
}

float lh(float px) noexcept { return px * 1.15f; }  // a line's height: the face's size, and a little air

}  // namespace

std::uint32_t faded(std::uint32_t colour, float alpha) noexcept {
  const float a = std::clamp(alpha, 0.0f, 1.0f) * static_cast<float>(colour >> 24);
  return (colour & 0x00FFFFFFu) | (static_cast<std::uint32_t>(std::lround(a)) << 24);
}

// ---- The panels ----

GraceUiPanelDesc page_panel(const Display& d) noexcept {
  const float s = d.content_scale;
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_HUD;
  p.anchor = GRACEUI_ANCHOR_BOTTOM;
  p.width = std::max(1.0f, std::floor(0.70f * d.width));
  p.height = std::max(1.0f, std::ceil(s * (lh(kNamePx) + 3.0f * lh(kPagePx) + 12.0f)));
  p.x = 0;
  p.y = std::floor(0.20f * d.height);  // the block's bottom at 0.80 H, above the native subtitle band
  return p;
}

GraceUiPanelDesc page_block(const Display& d) noexcept {
  GraceUiPanelDesc p = page_panel(d);
  p.width = std::min(p.width, std::floor((d.content_scale > 1.1f ? 0.70f : 0.46f) * d.width));
  return p;
}

BoxStyle clamped(BoxStyle s) noexcept {
  s.size_pct = std::clamp(s.size_pct, kBoxSizePct.lo, kBoxSizePct.hi);
  s.width_pct = std::clamp(s.width_pct, kBoxWidthPct.lo, kBoxWidthPct.hi);
  s.rows = std::clamp(s.rows, kBoxRowsRange.lo, kBoxRowsRange.hi);
  s.opacity_pct = std::clamp(s.opacity_pct, kBoxOpacityPct.lo, kBoxOpacityPct.hi);
  s.text = std::clamp(s.text, kBoxText.lo, kBoxText.hi);
  s.x = std::isfinite(s.x) ? std::clamp(s.x, 0.0f, 1.0f) : 0.5f;
  s.y = std::isfinite(s.y) ? std::clamp(s.y, 0.0f, 1.0f) : 0.5f;
  if (s.attach_x > AttachX::Right) s.attach_x = AttachX::Centre;
  if (s.attach_y > AttachY::Bottom) s.attach_y = AttachY::Bottom;
  return s;
}

Display at_size(Display d, const BoxStyle& style) noexcept {
  const BoxStyle st = clamped(style);
  d.content_scale *= kBoxAtFirst * static_cast<float>(st.size_pct) / 100.0f;
  // Large letters, many rows and a large box together would be taller than the screen, the line to type on below it.
  const float tall = box_height(st.rows, text_scale(st.text));
  if (d.known() && tall * d.content_scale > d.height) d.content_scale = d.height / tall;
  return d;
}

GraceUiPanelDesc box_panel(const Display& d, const BoxStyle& style) noexcept {
  const BoxStyle st = clamped(style);
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_PANEL;
  p.anchor = GRACEUI_ANCHOR_BOTTOM;
  p.flags = GRACEUI_PANEL_TAKES_INPUT;
  // Proposal 0012 §3.1, §3.6, §3.9: box_rect's, its place as the bottom anchor's offsets, rightwards from centred and
  // upwards from the bottom edge (0, 0 at first).
  const BoxRect r = box_rect(d, st);
  p.width = r.width;
  p.height = r.height;
  p.x = r.left - std::floor((d.width - p.width) * 0.5f);
  p.y = std::max(0.0f, d.height - p.height - r.top);
  return p;
}

BoxRect box_rect(const Display& d, const BoxStyle& style) noexcept {
  const BoxStyle st = clamped(style);
  BoxRect r;
  // Centred and attached to the bottom edge at first; its width a share of the screen's, never under 360 px at the
  // scale nor over 0.70 W; its height follows its rows at its text's scale.
  const float share = static_cast<float>(st.width_pct) / 100.0f * static_cast<float>(st.size_pct) / 100.0f * d.width;
  const float least = std::min(kBoxMinWidthPx * d.content_scale, d.width);
  r.width = std::max(1.0f, std::floor(std::max(std::min(share, 0.70f * d.width), least)));
  r.height = std::max(1.0f, std::ceil(box_height(st.rows, text_scale(st.text)) * d.content_scale));
  const float room_x = std::max(0.0f, d.width - r.width);
  const float room_y = std::max(0.0f, d.height - r.height);
  switch (st.attach_x) {
    case AttachX::Left: r.left = 0; break;
    case AttachX::Right: r.left = room_x; break;
    case AttachX::Centre: r.left = std::floor(room_x * 0.5f); break;
    case AttachX::Free: r.left = std::clamp(std::round(st.x * d.width - r.width * 0.5f), 0.0f, room_x); break;
  }
  switch (st.attach_y) {
    case AttachY::Top: r.top = 0; break;
    case AttachY::Bottom: r.top = room_y; break;
    case AttachY::Free: r.top = std::clamp(std::round(st.y * d.height - r.height * 0.5f), 0.0f, room_y); break;
  }
  return r;
}

BoxStyle place_of(const Display& d, BoxStyle style, BoxRect r) noexcept {
  const float snap = kSnapPx * d.content_scale;
  const float room_x = std::max(0.0f, d.width - r.width);
  const float room_y = std::max(0.0f, d.height - r.height);
  r.left = std::clamp(r.left, 0.0f, room_x);
  r.top = std::clamp(r.top, 0.0f, room_y);
  if (r.left <= snap) {
    style.attach_x = AttachX::Left;
  } else if (room_x - r.left <= snap) {
    style.attach_x = AttachX::Right;
  } else if (std::abs(r.left + r.width * 0.5f - d.width * 0.5f) <= snap) {
    style.attach_x = AttachX::Centre;
  } else {
    style.attach_x = AttachX::Free;
  }
  if (r.top <= snap) {
    style.attach_y = AttachY::Top;
  } else if (room_y - r.top <= snap) {
    style.attach_y = AttachY::Bottom;
  } else {
    style.attach_y = AttachY::Free;
  }
  style.x = d.width > 0 ? std::clamp((r.left + r.width * 0.5f) / d.width, 0.0f, 1.0f) : 0.5f;
  style.y = d.height > 0 ? std::clamp((r.top + r.height * 0.5f) / d.height, 0.0f, 1.0f) : 0.5f;
  return style;
}

std::uint32_t rows_for(const Display& d, float height, std::uint32_t text) noexcept {
  std::uint32_t best = kBoxRowsRange.lo;
  float best_d = -1.0f;
  for (std::uint32_t n = kBoxRowsRange.lo; n <= kBoxRowsRange.hi; ++n) {
    const float diff = std::abs(box_height(n, text_scale(text)) * d.content_scale - height);
    if (best_d < 0 || diff < best_d) {
      best_d = diff;
      best = n;
    }
  }
  return best;
}

BoxStyle homed(BoxStyle style) noexcept {
  const BoxStyle home;
  style.size_pct = home.size_pct;
  style.width_pct = home.width_pct;
  style.rows = home.rows;
  style.x = home.x;
  style.y = home.y;
  style.attach_x = home.attach_x;
  style.attach_y = home.attach_y;
  return style;
}

bool at_home(const BoxStyle& style) noexcept {
  const BoxStyle st = clamped(style);
  return st.size_pct == BoxStyle{}.size_pct && st.width_pct == BoxStyle{}.width_pct && st.rows == BoxStyle{}.rows &&
         st.attach_x == AttachX::Centre && st.attach_y == AttachY::Bottom;
}

GraceUiPanelDesc page_clear_of(const Display& d, GraceUiPanelDesc page, const GraceUiPanelDesc& box) noexcept {
  if (page.anchor != GRACEUI_ANCHOR_BOTTOM || box.anchor != GRACEUI_ANCHOR_BOTTOM) return page;
  // Across: each centred, then moved by its offset (§3.9); apart, the page stays where it is.
  const float page_left = std::floor((d.width - page.width) * 0.5f) + page.x;
  const float box_left = std::floor((d.width - box.width) * 0.5f) + box.x;
  if (page_left >= box_left + box.width || page_left + page.width <= box_left) return page;
  if (page.y >= box.y + box.height || page.y + page.height <= box.y) return page;  // clear of it already
  const float gap = std::round(16.0f * d.content_scale);
  if (box.y + box.height + gap + page.height <= d.height) {
    page.y = box.y + box.height + gap;
  } else if (box.y - gap - page.height >= 0.0f) {
    page.y = box.y - gap - page.height;
  }
  return page;
}

PortraitSide portrait_side(const Display& d, const GraceUiPanelDesc& box) noexcept {
  const float left = std::floor((d.width - box.width) * 0.5f) + box.x;
  return left > d.width - left - box.width ? PortraitSide::Left : PortraitSide::Right;
}

std::optional<GraceUiPanelDesc> portrait_panel(const Display& d, const GraceUiPanelDesc& box,
                                               std::optional<PortraitSide> side) noexcept {
  if (!d.known() || box.anchor != GRACEUI_ANCHOR_BOTTOM) return std::nullopt;
  const float s = d.content_scale;
  const float gap = std::round(kPortraitGapPx * s);
  const float left = std::floor((d.width - box.width) * 0.5f) + box.x;
  const PortraitSide at = side.value_or(portrait_side(d, box));
  const float beside = at == PortraitSide::Left ? left : d.width - left - box.width;
  // As high as the box within its bounds, never wider than its side, nor higher than the screen over the box's foot.
  const float want = std::clamp(box.height, std::round(kPortraitMinPx * s), std::round(kPortraitMaxPx * s));
  const float room = std::min(beside - gap - std::round(kPortraitEdgePx * s), d.height - box.y);
  const float side_px = std::floor(std::min(want, room));
  if (side_px < std::round(kPortraitLeastPx * s)) return std::nullopt;
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_PANEL;
  p.anchor = GRACEUI_ANCHOR_BOTTOM;
  p.width = side_px;
  p.height = side_px;
  const float x = at == PortraitSide::Left ? left - gap - side_px : left + box.width + gap;
  p.x = x - std::floor((d.width - side_px) * 0.5f);
  p.y = box.y;
  return p;
}

void PortraitFade::update(bool here, bool speaking, float quiet, std::uint64_t now) noexcept {
  const float want = !here ? 0.0f : speaking ? 1.0f : quiet;
  if (!here) since_ = 0;  // at once, a fade under way too
  if (want == to_) return;
  from_ = here ? alpha(now) : 0.0f;
  to_ = want;
  since_ = now;
}

float PortraitFade::alpha(std::uint64_t now) const noexcept {
  if (now >= since_ + kPortraitInMs) return to_;
  const float t = now <= since_ ? 0.0f : static_cast<float>(now - since_) / static_cast<float>(kPortraitInMs);
  return from_ + (to_ - from_) * t;
}

GraceUiPanelDesc hint_panel(const Display& d) noexcept {
  const float s = d.content_scale;
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_HUD;
  p.anchor = GRACEUI_ANCHOR_TOP;
  p.width = std::max(1.0f, std::floor(0.40f * d.width));
  p.height = std::max(1.0f, std::ceil(s * (26.0f + lh(kHintPx) + 8.0f)));
  p.x = 0;
  p.y = std::max(0.0f, std::floor(0.68f * d.height - 26.0f * s));  // the hint's line at 0.68 H, the marker above it
  return p;
}

// ---- Faces ----

Face Face::of(const GraceUiGlyphTable& t) noexcept {
  Face f;
  f.id = t.face_id;
  f.generation = t.generation;
  f.atlas = t.atlas;
  f.pixel_height = t.pixel_height;
  f.ascent = t.ascent;
  f.descent = t.descent;
  if (t.glyphs != nullptr && t.glyph_count != 0) f.glyphs = std::span<const GraceUiGlyph>(t.glyphs, t.glyph_count);
  if (t.pairs != nullptr && t.pair_count != 0) f.pairs = std::span<const GraceUiPair>(t.pairs, t.pair_count);
  return f;
}

Face Face::edged(const GraceUiGlyphTable& edge) const noexcept {
  Face f = *this;
  const Face e = of(edge);
  f.edges = e.usable() && e.atlas == atlas && e.generation == generation && e.pixel_height == pixel_height
                ? e.glyphs
                : std::span<const GraceUiGlyph>();
  return f;
}

Face Face::edge() const noexcept {
  Face f = *this;
  f.glyphs = edges;
  f.edges = {};
  f.smaller = {};  // they are soft, and lose nothing when they are drawn small
  return f;
}

Face Face::with_smaller(std::size_t i, const GraceUiGlyphTable& table) const noexcept {
  Face f = *this;
  const Face small = of(table);
  if (i < kCuts && small.usable() && small.atlas == atlas && small.generation == generation &&
      small.pixel_height < pixel_height) {
    f.smaller[i] = Cut{small.pixel_height, small.glyphs};
  }
  return f;
}

Face::Cut Face::nearest(float px) const noexcept {
  Cut best{pixel_height, glyphs};
  const auto off = [px](float baked) { return px > baked ? px / baked : baked / px; };
  if (!(px > 0)) return best;
  for (const Cut& c : smaller) {
    if (!c.glyphs.empty() && c.pixel_height > 0 && off(c.pixel_height) < off(best.pixel_height)) best = c;
  }
  return best;
}

namespace {

const GraceUiGlyph* glyph_of(std::span<const GraceUiGlyph> glyphs, char32_t c) noexcept {
  const auto it = std::lower_bound(glyphs.begin(), glyphs.end(), c,
                                   [](const GraceUiGlyph& g, char32_t v) { return g.code_point < v; });
  return it != glyphs.end() && it->code_point == c ? &*it : nullptr;
}

}  // namespace

const GraceUiGlyph* Face::find(char32_t cp) const noexcept {
  if (const GraceUiGlyph* g = glyph_of(glyphs, cp)) return g;
  if (const GraceUiGlyph* g = glyph_of(glyphs, 0xFFFD)) return g;
  return glyph_of(glyphs, U'?');
}

const GraceUiPair* Face::pair(char32_t first, char32_t second) const noexcept {
  const auto before = [](const GraceUiPair& p, std::pair<char32_t, char32_t> v) {
    return p.first < v.first || (p.first == v.first && p.second < v.second);
  };
  const auto it = std::lower_bound(pairs.begin(), pairs.end(), std::pair(first, second), before);
  return it != pairs.end() && it->first == first && it->second == second ? &*it : nullptr;
}

namespace {

// Each glyph of `text` with its pen, in pixels from the text's start; answers the whole advance. The one walk for what
// is measured and what is drawn, so that a caret, a wrapped line and a centred one stand where the letters do. Two
// characters whose ink would touch stand apart (Face::pairs), or are drawn as the font's own glyph for both where the
// text has no tracking.
template <class Glyph>
float walk(const Face& face, float px, float tracking, std::u32string_view text, Glyph&& glyph) {
  const float scale = px / face.pixel_height;
  const float track = tracking * px;
  float pen = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const GraceUiGlyph* g = face.find(text[i]);
    if (g == nullptr) continue;
    char32_t last = text[i];
    const auto beside = [&]() -> const GraceUiPair* {
      return i + 1 < text.size() ? face.pair(last, text[i + 1]) : nullptr;
    };
    const GraceUiPair* pair = beside();
    while (pair != nullptr && pair->joined != 0 && track == 0.0f) {
      const GraceUiGlyph* both = face.find(pair->joined);
      if (both == nullptr || both->code_point != pair->joined) break;
      g = both;
      last = pair->joined;
      ++i;
      pair = beside();
    }
    glyph(*g, pen);
    pen += g->advance * scale + track;
    if (pair != nullptr) pen += std::max(0.0f, pair->room * scale - track);
  }
  return pen;
}

}  // namespace

// ---- The type ----

Type type_at_connect(bool plain_text_cap, std::uint32_t plain_text) noexcept {
  // Without the cap the field is as EldenNet zeroed it (graceui-sys's connect zeroes the whole answer): the serif.
  return plain_text_cap && plain_text == 1 ? Type::Plain : Type::Serif;
}

const char* to_string(Type t) noexcept { return t == Type::Plain ? "plain" : "serif"; }

namespace {

constexpr std::array<FaceFile, 7> kSerifFaces = {{
    {Role::Text, "fonts\\EBGaramond-Regular.ttf", kTextFacePx},
    {Role::Large, "fonts\\EBGaramond-Regular.ttf", kLargeFacePx},
    {Role::Ui, "fonts\\NotoSans-Regular.ttf", kUiFacePx},
    {Role::Italic, "fonts\\EBGaramond-Italic.ttf", kTextFacePx},
    {Role::Label, "fonts\\NotoSans-SemiBold.ttf", kLabelFacePx},
    {Role::Bold, "fonts\\EBGaramond-SemiBold.ttf", kTextFacePx},
    {Role::BoldLarge, "fonts\\EBGaramond-SemiBold.ttf", kLargeFacePx},
}};
constexpr std::array<FaceFile, 7> kPlainFaces = {{
    {Role::Text, "fonts\\NotoSans-Regular.ttf", kTextFacePx},
    {Role::Large, "fonts\\NotoSans-Regular.ttf", kLargeFacePx},
    {Role::Ui, "fonts\\NotoSans-Regular.ttf", kUiFacePx},
    {Role::Name, "fonts\\NotoSans-SemiBold.ttf", kNameFacePx},
    {Role::Label, "fonts\\NotoSans-SemiBold.ttf", kLabelFacePx},
    {Role::Bold, "fonts\\NotoSans-SemiBold.ttf", kTextFacePx},
    {Role::BoldLarge, "fonts\\NotoSans-SemiBold.ttf", kLargeFacePx},
}};

}  // namespace

std::span<const FaceFile> faces_of(Type t) noexcept {
  return t == Type::Plain ? std::span<const FaceFile>(kPlainFaces) : std::span<const FaceFile>(kSerifFaces);
}

std::string_view face_name(std::string_view file) noexcept {
  const std::size_t slash = file.find_last_of("\\/");
  if (slash != std::string_view::npos) file.remove_prefix(slash + 1);
  const std::size_t dot = file.rfind('.');
  return dot == std::string_view::npos ? file : file.substr(0, dot);
}

// ---- Text ----

std::u32string decode(std::string_view s) {
  std::u32string out;
  out.reserve(s.size());
  std::size_t i = 0;
  while (i < s.size()) {
    const auto b = static_cast<unsigned char>(s[i]);
    std::size_t n = 0;
    char32_t c = 0;
    if (b < 0x80) {
      c = b;
      n = 1;
    } else if ((b & 0xE0) == 0xC0) {
      c = b & 0x1Fu;
      n = 2;
    } else if ((b & 0xF0) == 0xE0) {
      c = b & 0x0Fu;
      n = 3;
    } else if ((b & 0xF8) == 0xF0) {
      c = b & 0x07u;
      n = 4;
    }
    bool ok = n != 0 && i + n <= s.size();
    for (std::size_t k = 1; ok && k < n; ++k) {
      const auto cb = static_cast<unsigned char>(s[i + k]);
      ok = (cb & 0xC0) == 0x80;
      c = (c << 6) | (cb & 0x3Fu);
    }
    // Overlong forms, surrogates and values past U+10FFFF are refused like any other bad sequence.
    ok = ok && !(n == 2 && c < 0x80) && !(n == 3 && c < 0x800) && !(n == 4 && c < 0x10000) &&
         !(c >= 0xD800 && c <= 0xDFFF) && c <= 0x10FFFF;
    if (!ok) {
      out += U'�';
      ++i;
      continue;
    }
    out += c;
    i += n;
  }
  return out;
}

std::string upper(std::string_view utf8) {
  std::string out;
  out.reserve(utf8.size());
  for (const char32_t c : decode(utf8)) put_utf8(out, upper_of(c));
  return out;
}

std::size_t chars(std::string_view utf8) noexcept {
  std::size_t n = 0;
  for (const char c : utf8) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
  return n;
}

std::size_t utf8_fit(std::string_view utf8, std::size_t max) noexcept {
  if (utf8.size() <= max) return utf8.size();
  std::size_t n = max;
  while (n > 0 && (static_cast<unsigned char>(utf8[n]) & 0xC0) == 0x80) --n;  // inside a character: before it
  return n;
}

float measure(const Face& face, float px, std::u32string_view text, float tracking) noexcept {
  if (!face.usable()) return 0;
  return walk(face, px, tracking, text, [](const GraceUiGlyph&, float) {});
}

std::vector<std::u32string> wrap(const Face& face, float px, std::u32string_view text, float width,
                                 std::size_t max_lines) {
  return wrap_rows(face, px, text, width, width, max_lines);
}

std::vector<std::u32string> wrap_rows(const Face& face, float px, std::u32string_view text, float first_width,
                                      float width, std::size_t max_lines) {
  std::vector<std::u32string> lines;
  if (max_lines == 0) return lines;
  std::u32string line;
  std::size_t i = 0;
  const auto fits = [&](std::u32string_view s) {
    return measure(face, px, s) <= (lines.empty() ? first_width : width);
  };
  while (i < text.size()) {
    // The next word and the spaces before it.
    std::size_t j = i;
    while (j < text.size() && text[j] == U' ') ++j;
    std::size_t k = j;
    while (k < text.size() && text[k] != U' ') ++k;
    const std::u32string_view spaces = text.substr(i, j - i);
    const std::u32string_view word = text.substr(j, k - j);
    std::u32string trial = line;
    if (!line.empty()) trial += spaces;
    trial += word;
    if (fits(trial)) {
      line = std::move(trial);
      i = k;
      continue;
    }
    if (!line.empty()) {
      lines.push_back(std::move(line));
      line.clear();
      if (lines.size() == max_lines) break;
      i = j;  // the word starts the next line, its spaces dropped
      continue;
    }
    // A word wider than a whole line: as much of it as fits.
    std::size_t cut = 1;
    while (j + cut < k && fits(word.substr(0, cut + 1))) ++cut;
    lines.emplace_back(word.substr(0, cut));
    if (lines.size() == max_lines) {
      i = j + cut;
      break;
    }
    i = j + cut;
  }
  if (!line.empty() && lines.size() < max_lines) {
    lines.push_back(std::move(line));
    line.clear();
  }
  // Text left over: the last line ends in "…".
  bool rest = !line.empty();
  for (std::size_t r = i; !rest && r < text.size(); ++r) rest = text[r] != U' ';
  if (rest && !lines.empty()) {
    std::u32string& last = lines.back();
    while (!last.empty() && !fits(last + kEllipsis)) last.pop_back();
    while (!last.empty() && last.back() == U' ') last.pop_back();
    last += kEllipsis;
  }
  return lines;
}

// ---- The painter ----

void Painter::reset(float width, float height, std::uint64_t white, float u, float v) {
  width_ = width;
  height_ = height;
  white_ = white;
  u_ = u;
  v_ = v;
  clip_ = {0, 0, width, height};
  generation_ = 0;
  glyphs_ = 0;
  vertices_.clear();
  indices_.clear();
  commands_.clear();
}

void Painter::clip(float x0, float y0, float x1, float y1) {
  x0 = std::clamp(x0, 0.0f, width_);
  y0 = std::clamp(y0, 0.0f, height_);
  clip_ = {x0, y0, std::clamp(x1, x0, width_), std::clamp(y1, y0, height_)};
}

void Painter::clip_all() { clip_ = {0, 0, width_, height_}; }

GraceUiDrawCommand& Painter::command_for(std::uint64_t texture, std::size_t vertices) {
  if (!commands_.empty()) {
    GraceUiDrawCommand& c = commands_.back();
    if (c.texture == texture && c.clip_x0 == clip_[0] && c.clip_y0 == clip_[1] && c.clip_x1 == clip_[2] &&
        c.clip_y1 == clip_[3] && c.vertex_count + vertices <= 65535u) {
      return c;
    }
  }
  GraceUiDrawCommand c{};
  c.clip_x0 = clip_[0];
  c.clip_y0 = clip_[1];
  c.clip_x1 = clip_[2];
  c.clip_y1 = clip_[3];
  c.texture = texture;
  c.vertex_offset = static_cast<std::uint32_t>(vertices_.size());
  c.index_offset = static_cast<std::uint32_t>(indices_.size());
  commands_.push_back(c);
  return commands_.back();
}

GraceUiDrawCommand* Painter::room(std::uint64_t texture, std::size_t vertices, std::size_t indices) {
  // GraceUI's bounds (D76): within them, or nothing more is drawn; a command never starts that would pass the count.
  const bool new_command = commands_.empty() || commands_.back().texture != texture;
  if ((vertices_.size() + vertices) * sizeof(GraceUiDrawVert) > GRACEUI_DRAW_VERTEX_BYTES_MAX ||
      (indices_.size() + indices) * sizeof(std::uint16_t) > GRACEUI_DRAW_INDEX_BYTES_MAX ||
      (new_command && commands_.size() >= GRACEUI_DRAW_COMMANDS_MAX)) {
    return nullptr;
  }
  GraceUiDrawCommand& c = command_for(texture, vertices);
  if (commands_.size() > GRACEUI_DRAW_COMMANDS_MAX) {
    commands_.pop_back();
    return nullptr;
  }
  return &c;
}

void Painter::poly(std::uint64_t texture, const GraceUiDrawVert* v, std::size_t n) {
  GraceUiDrawCommand* c = room(texture, n, 3 * (n - 2));
  if (c == nullptr) return;
  const auto base = static_cast<std::uint16_t>(c->vertex_count);
  for (std::size_t i = 0; i < n; ++i) vertices_.push_back(v[i]);
  for (std::size_t i = 1; i + 1 < n; ++i) {
    indices_.push_back(base);
    indices_.push_back(static_cast<std::uint16_t>(base + i));
    indices_.push_back(static_cast<std::uint16_t>(base + i + 1));
  }
  c->vertex_count += static_cast<std::uint32_t>(n);
  c->index_count += static_cast<std::uint32_t>(3 * (n - 2));
}

void Painter::mesh(std::uint64_t texture, const GraceUiDrawVert* v, std::size_t n, const std::uint16_t* idx,
                   std::size_t m) {
  GraceUiDrawCommand* c = room(texture, n, m);
  if (c == nullptr) return;
  const auto base = static_cast<std::uint16_t>(c->vertex_count);
  for (std::size_t i = 0; i < n; ++i) vertices_.push_back(v[i]);
  for (std::size_t i = 0; i < m; ++i) indices_.push_back(static_cast<std::uint16_t>(base + idx[i]));
  c->vertex_count += static_cast<std::uint32_t>(n);
  c->index_count += static_cast<std::uint32_t>(m);
}

void Painter::quad(std::uint64_t texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1,
                   float v1, std::uint32_t colour) {
  if (x1 <= clip_[0] || y1 <= clip_[1] || x0 >= clip_[2] || y0 >= clip_[3] || (colour >> 24) == 0) return;
  const GraceUiDrawVert v[4] = {{x0, y0, u0, v0, colour}, {x1, y0, u1, v0, colour}, {x1, y1, u1, v1, colour},
                                {x0, y1, u0, v1, colour}};
  poly(texture, v, 4);
}

void Painter::rect(float x0, float y0, float x1, float y1, std::uint32_t colour) {
  if (x1 <= x0 || y1 <= y0) return;
  quad(white_, x0, y0, x1, y1, u_, v_, u_, v_, colour);
}

void Painter::edge(float x0, float y0, float x1, float y1, float t, std::uint32_t colour) {
  rect(x0, y0, x1, y0 + t, colour);
  rect(x0, y1 - t, x1, y1, colour);
  rect(x0, y0 + t, x0 + t, y1 - t, colour);
  rect(x1 - t, y0 + t, x1, y1 - t, colour);
}

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kFringe = 0.5f;  // each side of an outline: a pixel's width in all, as Dear ImGui's AA fringe

// A corner's points: enough segments that the arc strays at most a quarter of a pixel from the circle, 1 to 16.
std::size_t corner_points(float radius) noexcept {
  const float step = std::acos(std::clamp(1.0f - 0.25f / std::max(radius, 0.25f), -1.0f, 1.0f));
  const float segments = step > 0 ? std::ceil(0.5f * kPi / step) : 16.0f;
  return static_cast<std::size_t>(std::clamp(segments, 1.0f, 16.0f)) + 1;
}

// Strips joining ring `a` to ring `b` (each `n` points, closed), appended as triangles' indices.
void join(std::vector<std::uint16_t>& idx, std::size_t a, std::size_t b, std::size_t n) {
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    for (const std::size_t k : {a + i, a + j, b + j, a + i, b + j, b + i}) idx.push_back(static_cast<std::uint16_t>(k));
  }
}

}  // namespace

void Painter::outline(float x0, float y0, float x1, float y1, float radius, float inset, std::size_t per_corner,
                      std::uint32_t colour, std::vector<GraceUiDrawVert>& out) const {
  // Moved in by `inset`, a corner keeps its centre while the radius lasts, then becomes the inset rectangle's corner.
  const float at = std::max(radius, inset);
  const float r = std::max(radius - inset, 0.0f);
  const float cx[4] = {x0 + at, x1 - at, x1 - at, x0 + at};
  const float cy[4] = {y0 + at, y0 + at, y1 - at, y1 - at};
  for (std::size_t k = 0; k < 4; ++k) {
    const float from = kPi * (1.0f + 0.5f * static_cast<float>(k));  // top left: from the left, clockwise on screen
    for (std::size_t i = 0; i < per_corner; ++i) {
      const float a = from + 0.5f * kPi * static_cast<float>(i) / static_cast<float>(per_corner - 1);
      out.push_back(GraceUiDrawVert{cx[k] + r * std::cos(a), cy[k] + r * std::sin(a), u_, v_, colour});
    }
  }
}

void Painter::round_rect(float x0, float y0, float x1, float y1, float radius, std::uint32_t colour) {
  if (x1 <= x0 || y1 <= y0 || (colour >> 24) == 0) return;
  radius = std::min({radius, (x1 - x0) / 2.0f, (y1 - y0) / 2.0f});
  if (radius < kFringe) {
    rect(x0, y0, x1, y1, colour);
    return;
  }
  const std::size_t per = corner_points(radius);
  const std::size_t n = 4 * per;
  shape_.clear();
  shape_indices_.clear();
  outline(x0, y0, x1, y1, radius, kFringe, per, colour, shape_);              // the ground, its colour whole
  outline(x0, y0, x1, y1, radius, -kFringe, per, faded(colour, 0), shape_);  // the fringe's outer side, clear
  for (std::size_t i = 1; i + 1 < n; ++i) {
    for (const std::size_t k : {std::size_t{0}, i, i + 1}) shape_indices_.push_back(static_cast<std::uint16_t>(k));
  }
  join(shape_indices_, 0, n, n);
  mesh(white_, shape_.data(), shape_.size(), shape_indices_.data(), shape_indices_.size());
}

void Painter::round_edge(float x0, float y0, float x1, float y1, float radius, float t, std::uint32_t colour) {
  if (x1 <= x0 || y1 <= y0 || t <= 0 || (colour >> 24) == 0) return;
  radius = std::min({radius, (x1 - x0) / 2.0f, (y1 - y0) / 2.0f});
  if (radius < kFringe) {
    edge(x0, y0, x1, y1, t, colour);
    return;
  }
  const std::size_t per = corner_points(radius);
  const std::size_t n = 4 * per;
  shape_.clear();
  shape_indices_.clear();
  // Four rings, from the outline outwards by half a pixel to `t` inwards and half a pixel more: clear, whole, whole,
  // clear. A frame inside the rect, as edge() draws it.
  outline(x0, y0, x1, y1, radius, -kFringe, per, faded(colour, 0), shape_);
  outline(x0, y0, x1, y1, radius, kFringe, per, colour, shape_);
  outline(x0, y0, x1, y1, radius, std::max(kFringe, t - kFringe), per, colour, shape_);
  outline(x0, y0, x1, y1, radius, t + kFringe, per, faded(colour, 0), shape_);
  join(shape_indices_, 0, n, n);
  join(shape_indices_, n, 2 * n, n);
  join(shape_indices_, 2 * n, 3 * n, n);
  mesh(white_, shape_.data(), shape_.size(), shape_indices_.data(), shape_indices_.size());
}

GroundAlphas ground_alphas(const BoxStyle& st) noexcept {
  const float a = static_cast<float>(std::clamp(st.opacity_pct, kBoxOpacityPct.lo, kBoxOpacityPct.hi)) / 100.0f;
  return GroundAlphas{a, std::min(1.0f, a + 0.06f)};
}

void Painter::arrowhead(float cx, float cy, float r, std::uint32_t colour) {
  if ((colour >> 24) == 0) return;
  const GraceUiDrawVert v[3] = {{cx - r, cy - 0.5f * r, u_, v_, colour}, {cx + r, cy - 0.5f * r, u_, v_, colour},
                                {cx, cy + 0.5f * r, u_, v_, colour}};
  poly(white_, v, 3);
}

void Painter::diamond(float cx, float cy, float r, std::uint32_t colour) {
  if ((colour >> 24) == 0) return;
  const GraceUiDrawVert v[4] = {{cx, cy - r, u_, v_, colour}, {cx + r, cy, u_, v_, colour},
                                {cx, cy + r, u_, v_, colour}, {cx - r, cy, u_, v_, colour}};
  poly(white_, v, 4);
}

float Painter::text(const Face& face, float px, float x, float y, std::u32string_view s, std::uint32_t colour,
                    float tracking) {
  if (!face.usable()) return x;
  const Face::Cut cut = face.nearest(px);
  return x + walk(face, px, tracking, s, [&](const GraceUiGlyph& whole, float pen) {
           // The cut's own glyph, or the face's where the cut hasn't it.
           const GraceUiGlyph* small =
               cut.glyphs.data() != face.glyphs.data() ? glyph_of(cut.glyphs, whole.code_point) : nullptr;
           const GraceUiGlyph& g = small != nullptr ? *small : whole;
           const float scale = px / (small != nullptr ? cut.pixel_height : face.pixel_height);
           if (!(g.x1 > g.x0) || !(g.y1 > g.y0)) return;
           const std::size_t before = vertices_.size();
           const float at = x + pen;
           quad(face.atlas, at + g.x0 * scale, y + g.y0 * scale, at + g.x1 * scale, y + g.y1 * scale, g.u0, g.v0, g.u1,
                g.v1, colour);
           if (vertices_.size() == before) return;
           ++glyphs_;
           generation_ = face.generation;
         });
}

GraceUiDrawList Painter::view() const noexcept {
  GraceUiDrawList l{};
  l.size = sizeof l;
  l.atlas_generation = generation_;
  l.vertex_count = static_cast<std::uint32_t>(vertices_.size());
  l.index_count = static_cast<std::uint32_t>(indices_.size());
  l.command_count = static_cast<std::uint32_t>(commands_.size());
  l.command_size = sizeof(GraceUiDrawCommand);
  l.vertices = vertices_.data();
  l.indices = indices_.data();
  l.commands = commands_.data();
  return l;
}

BoxButton box_button(float u) noexcept {
  constexpr float kUnits = 16.0f;   // a sign's side
  constexpr float kFramed = 22.0f;  // the least side on which a frame leaves two pixels round the sign
  constexpr float kBare = 18.0f;    // without one: the sign, and a pixel on each side to point at
  BoxButton b;
  b.side = std::round(kBoxButtonPx * u);
  b.unit = std::max(1.0f, std::round(u));
  if (b.side >= kFramed) return b;
  b.framed = false;
  b.side = std::max(1.0f, std::min(kBare, std::floor(kInputRowPx * u)));  // never higher than its row
  b.unit = std::min(1.0f, b.side / kUnits);
  return b;
}

// ---- The surfaces ----

void paint_page(Painter& p, const Faces& f, const Display& d, const proto::PageView& page, float alpha) {
  const float s = d.content_scale;
  const GraceUiPanelDesc panel = page_panel(d);
  const float block = page_block(d).width;
  const std::u32string name = u32(upper(page.speaker));
  std::vector<std::u32string> lines;
  if (page.kind == proto::PageKind::Speech) {
    lines = wrap(f.text, kPagePx * s, u32(page.text), block, 3);
  } else {
    lines.emplace_back(1, kEllipsis);  // the card, and the "…" page after no answer
  }
  const float total = lh(kNamePx * s) + static_cast<float>(lines.size()) * lh(kPagePx * s);
  float y = std::max(0.0f, panel.height - 6.0f * s - total);
  const float shadow = std::max(1.0f, 1.5f * s);
  const auto centred = [&](const Face& face, float px, const std::u32string& t, std::uint32_t colour, float tracking) {
    const float w = measure(face, px, t, tracking);
    const float x = std::floor((panel.width - w) / 2.0f);
    p.text(face, px, x + shadow, y + shadow, t, faded(kShadow, alpha), tracking);
    p.text(face, px, x, y, t, faded(colour, alpha), tracking);
  };
  if (!name.empty()) centred(f.name_line(), kNamePx * s, name, kNameGold, kNameTracking);
  y += lh(kNamePx * s);
  for (const std::u32string& l : lines) {
    centred(f.text, kPagePx * s, l, kTextInk, 0);
    y += lh(kPagePx * s);
  }
}

void Painter::picture(std::uint64_t texture, float x0, float y0, float x1, float y1, std::uint32_t tint) {
  if (x1 <= x0 || y1 <= y0) return;
  quad(texture, x0, y0, x1, y1, 0.0f, 0.0f, 1.0f, 1.0f, tint);
}

void Painter::vgradient(float x0, float y0, float x1, float y1, std::uint32_t top, std::uint32_t bottom) {
  if (x1 <= x0 || y1 <= y0) return;
  const std::array<GraceUiDrawVert, 4> v = {{{x0, y0, u_, v_, top},
                                              {x1, y0, u_, v_, top},
                                              {x1, y1, u_, v_, bottom},
                                              {x0, y1, u_, v_, bottom}}};
  poly(white_, v.data(), v.size());
}

void paint_portrait(Painter& out, const Display& d, float width, float height, std::uint64_t texture, float alpha) {
  const float s = d.content_scale;
  const float radius = kCardRadius * s;
  const float pad = std::round(kPortraitPadPx * s);
  out.round_rect(0, 0, width, height, radius, faded(kBoxShade, alpha));
  const float x1 = width - pad;
  const float y1 = height - pad;
  out.picture(texture, pad, pad, x1, y1, faded(rgba(0xFF, 0xFF, 0xFF, 0xFF), alpha));
  const std::uint32_t dark = rgba(0x00, 0x00, 0x00, 0x73);  // #000 at 0.45
  out.vgradient(pad, std::max(pad, y1 - std::round(kPortraitFootPx * s)), x1, y1, faded(dark, 0.0f), faded(dark, alpha));
  out.round_edge(0, 0, width, height, radius, std::max(1.0f, std::round(s)), faded(kBoxRule, alpha));
}

void HistoryView::by(long rows) noexcept {
  const long most = total > shown ? static_cast<long>(total - shown) : 0;
  back = static_cast<std::size_t>(std::clamp(static_cast<long>(back) + rows, 0L, most));
}

namespace {

// One row of the box's history (proposal 0012 §3.2): its time, its names (a line's first row), its words, or the
// "This session" hairline.
struct BoxRow {
  std::u32string time;
  std::u32string speaker, listener;
  std::uint32_t speaker_colour = kNameGold, listener_colour = kNameGold;
  std::u32string words;
  const Face* face = nullptr;
  std::uint32_t colour = kTextInk;
  float words_x = 0;
  bool rule = false;
  std::size_t line = SIZE_MAX;  // the history line a first row shows (§3.8's names), none for the strip and the rule
  std::size_t listener_shown = SIZE_MAX;  // of the listener's characters, those drawn: the picking dots (O218 (g))
};

std::u32string clock_text(const proto::Clock& c) {
  std::u32string t(5, U':');
  t[0] = static_cast<char32_t>(U'0' + c.h / 10 % 10);
  t[1] = static_cast<char32_t>(U'0' + c.h % 10);
  t[3] = static_cast<char32_t>(U'0' + c.m / 10 % 10);
  t[4] = static_cast<char32_t>(U'0' + c.m % 10);
  return t;
}

constexpr std::size_t kRowsPerLine = 8;  // a line's rows at most (the vertex budget, §3.1)
constexpr char32_t kArrow = U'›';

}  // namespace

namespace {

char folded(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 0x20) : c; }

// What may follow a whole name after '@': a space, or a mark that closes a call ("@Old Tam, a word").
bool ends_name(char c) noexcept { return c == ' ' || std::string_view(",:;.!?").find(c) != std::string_view::npos; }

// `a` starts with `b`, ASCII letters' case aside.
bool starts_folded(std::string_view a, std::string_view b) noexcept {
  if (b.size() > a.size()) return false;
  for (std::size_t i = 0; i < b.size(); ++i) {
    if (folded(a[i]) != folded(b[i])) return false;
  }
  return true;
}

}  // namespace

Addressed addressed(std::string_view text, const std::vector<std::string>& names) {
  Addressed out{std::nullopt, text};
  if (text.empty() || text[0] != '@') return out;
  const std::string_view after = text.substr(1);
  std::size_t best = 0;
  for (std::size_t i = 0; i < names.size(); ++i) {
    const std::string& n = names[i];
    if (n.empty() || n.size() < best || !starts_folded(after, n)) continue;
    if (after.size() > n.size() && !ends_name(after[n.size()])) continue;
    if (out.who && n.size() == best) continue;  // the first of two the same length
    out.who = i;
    best = n.size();
  }
  if (out.who) {
    std::string_view rest = after.substr(best);
    if (!rest.empty() && rest.front() != ' ') rest.remove_prefix(1);  // the one mark that ended the name
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    out.rest = rest;
  }
  return out;
}

std::vector<std::size_t> offers_for(std::string_view text, std::size_t cursor, const std::vector<std::string>& names) {
  std::vector<std::size_t> out;
  if (text.empty() || text[0] != '@' || cursor == 0 || cursor > text.size()) return out;
  if (addressed(text, names).who) return out;  // a whole name already: nothing left to complete
  const std::string_view typed = text.substr(1, cursor - 1);
  for (std::size_t i = 0; i < names.size() && out.size() < kOffersMax; ++i) {
    const std::string_view n = names[i];
    bool match = starts_folded(n, typed);
    for (std::size_t sp = n.find(' '); !match && sp != std::string_view::npos; sp = n.find(' ', sp + 1)) {
      match = starts_folded(n.substr(sp + 1), typed);
    }
    if (match) out.push_back(i);
  }
  return out;
}

void HitMap::add(HitKind kind, std::size_t index, float x0, float y0, float x1, float y1) noexcept {
  if (count >= hits.size() || x1 <= x0 || y1 <= y0) return;
  hits[count++] = Hit{kind, index, x0, y0, x1, y1};
}

Hit HitMap::at(float x, float y) const noexcept {
  for (std::size_t i = count; i-- > 0;) {
    const Hit& h = hits[i];
    if (x >= h.x0 && x < h.x1 && y >= h.y0 && y < h.y1) return h;
  }
  return Hit{};
}

std::optional<Hit> HitMap::find(HitKind kind, std::optional<std::size_t> index) const noexcept {
  for (std::size_t i = 0; i < count; ++i) {
    if (hits[i].kind == kind && (!index || hits[i].index == *index)) return hits[i];
  }
  return std::nullopt;
}

std::size_t caret_index(const Face& face, float px, std::string_view text, float x) {
  std::size_t best = 0;
  float best_d = std::abs(x);
  for (std::size_t b = 1; b <= text.size(); ++b) {
    if (b < text.size() && (static_cast<unsigned char>(text[b]) & 0xC0) == 0x80) continue;  // inside a character
    const float d = std::abs(measure(face, px, u32(text.substr(0, b)), 0.0f) - x);
    if (d < best_d) {
      best_d = d;
      best = b;
    }
  }
  return best;
}

// The input row's text in `x0`, `y0`, `x1`, `y1`, with its selection and caret, scrolled so the caret shows; `prompt` in
// its place while it is empty.
static Caret paint_input(Painter& p, const Faces& f, float s, float px, float inner, float hair, float x0, float y0,
                         float x1, float y1, const EditView& edit, const std::u32string& prompt, float& scroll,
                         HitMap& hit) {
  const float room_x = std::max(1.0f, x1 - x0 - 2 * inner);
  const std::size_t cursor = std::min(edit.cursor, edit.text.size());
  // The caret stands a pixel clear of the glyph before it (the preview shots showed it touching the last letter).
  const float gap = cursor > 0 ? hair : 0.0f;
  const float caret_at = measure(f.text, px, u32(edit.text.substr(0, cursor))) + gap;
  const float total_w = measure(f.text, px, u32(edit.text)) + (cursor == edit.text.size() ? gap : 0.0f);
  if (caret_at - scroll > room_x - 2.0f * s) scroll = caret_at - room_x + 2.0f * s;
  if (caret_at - scroll < 0) scroll = caret_at;
  scroll = std::clamp(scroll, 0.0f, std::max(0.0f, total_w - room_x + 2.0f * s));
  const float tx = x0 + inner - scroll;
  const float ty = y0 + (y1 - y0 - lh(px)) * 0.5f;
  hit.add(HitKind::Input, 0, x0, y0, x1, y1);
  hit.text_x = tx;
  hit.text_px = px;
  p.clip(x0 + 1.0f, y0, x1 - 1.0f, y1);
  const std::size_t a = std::min({edit.select_start, edit.select_end, edit.text.size()});
  const std::size_t b = std::min(std::max(edit.select_start, edit.select_end), edit.text.size());
  if (b > a) {
    const float sx0 = tx + measure(f.text, px, u32(edit.text.substr(0, a)));
    const float sx1 = tx + measure(f.text, px, u32(edit.text.substr(0, b)));
    p.rect(sx0, ty, sx1, ty + lh(px), kSelection);
  }
  if (edit.text.empty()) {
    p.text(f.tarnished(), px, x0 + inner + gap + 2.0f * s, ty, prompt, kMuted);
  } else {
    p.text(f.text, px, tx, ty, u32(edit.text), kTextInk);
  }
  const float cx = std::floor(tx + caret_at);
  p.rect(cx, ty + 1.0f * s, cx + std::max(1.0f, std::round(2.0f * s)), ty + lh(px) - 1.0f * s, kCaret);
  p.clip_all();
  return Caret{cx, ty, lh(px)};
}

// In the empty line's place where the player holds a pad and Steam shows no keyboard (NPC §5.6).
constexpr std::u32string_view kNoPadKeyboard = U"Type on a keyboard, or play in Steam's Big Picture";

// NPC §10.1's call-out box at the foot of the chat box's panel, centred: whom it calls to and the caption on one row, the
// input below, a red edge. Nothing in it is clicked but the input.
static Caret paint_callout(Painter& p, const Faces& f, const Display& d, const BoxStyle& st, const proto::ChatBox& box,
                           const EditView& edit, float& scroll, HitMap& hit, const BoxHands& hands) {
  const float s = d.content_scale;
  const float u = s * text_scale(st.text);
  const GraceUiPanelDesc panel = box_panel(d, st);
  const float pad = std::round(10.0f * s);
  const float w = std::min(static_cast<float>(panel.width), std::round(kCalloutWidth * d.width));
  const float h = std::min(static_cast<float>(panel.height), std::round(callout_height(text_scale(st.text)) * s));
  const float x0 = std::floor((panel.width - w) * 0.5f);
  const float y0 = panel.height - h;
  const float x1 = x0 + w;
  const float y1 = panel.height;
  const float radius = std::round(kCardRadius * s);
  const float hair = std::max(1.0f, std::round(s));
  p.round_rect(x0, y0, x1, y1, radius, faded(kBoxShade, ground_alphas(st).low));
  p.round_edge(x0, y0, x1, y1, radius, std::max(2.0f, std::round(2.0f * s)), kCalloutEdge);
  // The caption keeps its place at the right; a label too long for the room is cut short of it.
  const float row1 = y0 + pad + kNamesRowPx * u;
  const float cpx = kCalloutCaptionPx * u;
  const std::u32string_view caption = U"The world does not wait";
  const float cap_x = x1 - pad - measure(f.ui, cpx, caption);
  p.text(f.ui, cpx, cap_x, y0 + pad + (kNamesRowPx * u - lh(cpx)) * 0.5f, caption, kCalloutInk);
  const float npx = kLabelPx * u;
  std::u32string to = U"Call out to ";
  append(to, box.partner);
  p.clip(x0 + pad, y0, std::max(x0 + pad, cap_x - 12.0f * s), row1);
  p.text(f.names(), npx, x0 + pad, y0 + pad + (kNamesRowPx * u - lh(npx)) * 0.5f, to, kNameGold);
  p.clip_all();
  const float iy0 = row1 + 6.0f * u;
  p.rect(x0 + pad, iy0, x1 - pad, iy0 + hair, faded(kCalloutEdge, 0.6f));
  hit.row_x1 = x1 - pad;
  const std::u32string_view how = !hands.pad                                          ? U"One line, then Enter"
                                  : hands.keyboard == BoxHands::Keyboard::None ? kNoPadKeyboard
                                                                               : U"One line, then A";
  return paint_input(p, f, s, kInputPx * u, 6.0f * s, hair, x0 + pad, iy0, x1 - pad, iy0 + kInputRowPx * u, edit,
                     std::u32string(how), scroll, hit);
}

namespace {
// Where the entries of the partner's own list go (`box.offers`): side by side, as they came, on `rows` rows at most.
struct AskButton {
  std::u32string words;
  std::optional<std::size_t> index;  // none: "+3", those that have no room
  std::size_t row = 0;
  float x0 = 0;
  float x1 = 0;
};

std::vector<AskButton> ask_buttons(const Face& face, const std::vector<std::string>& offers, float px, float left,
                                   float right, float s, std::size_t rows) {
  const float inner = 8.0f * s;
  const float gap = 6.0f * s;
  const float more = measure(face, px, U"+00") + gap;
  std::vector<AskButton> out;
  std::size_t row = 0;
  float x = left;
  for (std::size_t i = 0; i < offers.size(); ++i) {
    std::u32string words;
    append(words, offers[i]);
    const bool last = i + 1 == offers.size();
    const float most = right - left - (last ? 0.0f : more);  // a whole row's room
    if (measure(face, px, words) + 2.0f * inner > most) {
      while (!words.empty() && measure(face, px, words + kEllipsis) + 2.0f * inner > most) words.pop_back();
      words += kEllipsis;
    }
    const float width = std::round(measure(face, px, words) + 2.0f * inner);
    if (x > left && x + width > right - (row + 1 == rows && !last ? more : 0.0f)) {
      if (row + 1 == rows) {
        std::u32string left_out = U"+";
        append(left_out, std::to_string(offers.size() - i));
        out.push_back({std::move(left_out), std::nullopt, row, x, right});
        return out;
      }
      ++row;
      x = left;
    }
    out.push_back({std::move(words), i, row, x, x + width});
    x += width + gap;
  }
  return out;
}
}  // namespace

Caret paint_box(Painter& p, const Faces& f, const Display& d, const BoxStyle& style, const proto::ChatBox& box,
                const EditView& edit, const proto::PageView* strip_page, float strip_alpha, float& scroll,
                HistoryView& view, const Addressing& addressing, HitMap* hits, const BoxHover& hover,
                const BoxHands& hands) {
  HitMap none;
  HitMap& hit = hits != nullptr ? *hits : none;
  hit.clear();
  if (box.callout) return paint_callout(p, f, d, clamped(style), box, edit, scroll, hit, hands);
  // §3.3: the thing under the pointer, and the name its tooltip gives.
  const auto hot = [&](HitKind k, std::size_t i) { return hover.over && hover.kind == k && hover.index == i; };
  std::u32string tip_name;
  using Who = proto::HistoryLine::Who;
  const BoxStyle st = clamped(style);
  const float s = d.content_scale;
  const float u = s * text_scale(st.text);  // the text's sizes and the rows they set (§3.6's text size)
  const GraceUiPanelDesc panel = box_panel(d, st);
  const float w = panel.width;
  const float h = panel.height;
  const float pad = std::round(10.0f * s);
  const bool input = box.view == proto::BoxView::Open;
  const float radius = std::round(kCardRadius * s);
  const float hair = std::max(1.0f, std::round(s));
  const float row_h = kRowPx * u;
  // The rows' room: in the open box its rows above the hints, the input and the names; in the strip, all.
  const float rows_top = pad;
  const float rows_end = input ? rows_top + static_cast<float>(st.rows) * row_h : h - pad;
  const std::vector<AskButton> asks =
      input ? ask_buttons(f.ui, box.offers, kAskPx * u, pad, w - pad - 6.0f * s, s,
                          std::max<std::size_t>(1, st.rows / kAskRowsShare))
            : std::vector<AskButton>{};
  const std::size_t ask_rows = asks.empty() ? 0 : asks.back().row + 1;
  const float rows_bottom = rows_end - static_cast<float>(ask_rows) * row_h;
  const float hints_top = rows_end + 6.0f * u;
  const float input_top = hints_top + (kHintsRowPx + 6.0f) * u;
  const float names_top = input_top + (kInputRowPx + 6.0f) * u;
  // The ground (ground_alphas): #0B0A08 at its opacity at the top, 0.06 deeper at the input and below it; the gold edge.
  const GroundAlphas ga = ground_alphas(st);
  const float top_a = ga.top;
  const float low_a = ga.low;
  p.round_rect(0, 0, w, h, radius, faded(kBoxShade, top_a));
  const float deeper = (low_a - top_a) / (1.0f - top_a);
  const float shade_to = input ? input_top : h - radius;
  p.vgradient(0, radius, w, shade_to, faded(kBoxShade, 0.0f), faded(kBoxShade, deeper));
  if (input) p.rect(0, input_top, w, h - radius, faded(kBoxShade, deeper));
  p.round_edge(0, 0, w, h, radius, hair, kBoxRule);

  // ---- The history's rows.
  const float x0 = pad;
  const float right = w - pad - 6.0f * s;  // the thumb's room at the right edge
  const float text_x = x0 + (st.times ? kTimeColPx * u : 0.0f);
  const Face& names = f.names();
  const float label_px = kLabelPx * u;
  const float words_px = kHistoryPx * u;
  std::vector<BoxRow> rows;
  const auto add_line = [&](const std::u32string& time, std::u32string speaker, std::uint32_t speaker_colour,
                            std::u32string listener, std::uint32_t listener_colour, const std::u32string& words,
                            const Face& face, std::uint32_t colour, std::size_t line, std::size_t listener_shown) {
    BoxRow first;
    first.line = line;
    first.listener_shown = listener_shown;
    first.time = time;
    first.speaker = std::move(speaker);
    first.speaker_colour = speaker_colour;
    first.listener = std::move(listener);
    first.listener_colour = listener_colour;
    first.face = &face;
    first.colour = colour;
    float label = measure(names, label_px, first.speaker);
    if (!first.listener.empty()) {
      label += 10.0f * s + measure(f.ui, label_px, std::u32string(1, kArrow)) +
               measure(names, label_px, first.listener);
    }
    first.words_x = text_x + label + 10.0f * s;
    float first_room = right - first.words_x;
    // O218 (g): while the picked name fades in, the words already stand at their settled place, past the name's whole
    // width and its space. The name is laid out whole from the first list, so words sliding over from the dots' place
    // touched it for a list (GraceUI's GR60, which ended GR54's slide): the row moves once and only the name's alpha
    // finishes; the rows keep the settled wrap, so nothing re-wraps mid-fade.
    std::vector<std::u32string> lines;
    if (first_room < 80.0f * s) {  // names too long to share their row: the words start under them
      lines = wrap_rows(face, words_px, words, right - text_x, right - text_x, kRowsPerLine - 1);
      lines.insert(lines.begin(), std::u32string());
    } else {
      lines = wrap_rows(face, words_px, words, first_room, right - text_x, kRowsPerLine);
    }
    if (lines.empty()) lines.emplace_back();
    first.words = std::move(lines[0]);
    rows.push_back(std::move(first));
    for (std::size_t i = 1; i < lines.size(); ++i) {
      BoxRow more;
      more.words = std::move(lines[i]);
      more.face = &face;
      more.colour = colour;
      more.words_x = text_x;
      rows.push_back(std::move(more));
    }
  };
  const auto name_of = [](std::string_view n) {
    std::u32string t;
    append(t, n);
    return t;
  };
  bool earlier_seen = false, rule_done = false;
  const auto rule = [&] {
    BoxRow r;
    r.rule = true;
    rows.push_back(std::move(r));
    rule_done = true;
  };
  for (std::size_t li = 0; li < box.history.size(); ++li) {
    const proto::HistoryLine& l = box.history[li];
    if (l.earlier) earlier_seen = true;
    if (!l.earlier && earlier_seen && !rule_done) rule();
    const bool npc = l.who == Who::Npc;
    std::u32string words = name_of(l.text);
    if (l.waiting) words += U" (waiting)";
    std::u32string listener;
    std::uint32_t listener_colour = kNameGold;
    std::size_t listener_shown = SIZE_MAX;
    if (l.picking) {  // O218 (g): "You › " and the dots in the listener's place, the four's room kept from the start
      listener = std::u32string(kPickingDots, U'.');
      listener_colour = kMuted;
      listener_shown = view.dots;
    } else if (l.to == Who::Tarnished) {
      listener = U"You";
      listener_colour = kYouName;
    } else if (l.to == Who::Npc) {
      listener = name_of(l.listener);
    }
    const float a = l.waiting ? 0.6f : 1.0f;
    const float listener_a = li == view.fade_line ? a * std::clamp(view.fade, 0.0f, 1.0f) : a;  // O218 (g): the pick
    add_line(l.time && st.times ? clock_text(*l.time) : std::u32string(), npc ? name_of(l.speaker) : std::u32string(U"You"),
             faded(npc ? kNameGold : kYouName, a), std::move(listener), faded(listener_colour, listener_a), words,
             npc ? f.text : f.tarnished(), faded(npc ? kTextInk : kYouWords, a), li, listener_shown);
  }
  if (earlier_seen && !rule_done) rule();
  if (strip_page != nullptr && strip_page->surface == proto::Surface::HistoryStrip) {
    std::u32string t;
    if (strip_page->kind == proto::PageKind::Speech) {
      append(t, strip_page->text);
    } else {
      t += kEllipsis;
    }
    add_line({}, name_of(strip_page->speaker), faded(kNameGold, strip_alpha), U"You", faded(kYouName, strip_alpha), t,
             f.text, faded(kTextInk, strip_alpha), SIZE_MAX, SIZE_MAX);
  }
  // §3.4: the view scrolled back stays where it is as rows come; a page is the rows shown less one.
  const std::size_t room = std::max<std::size_t>(1, static_cast<std::size_t>((rows_bottom - rows_top) / row_h + 0.01f));
  const std::size_t total = rows.size();
  if (view.back > 0 && total > view.total) view.back += total - view.total;
  view.total = total;
  view.shown = room;
  view.by(0);
  const std::size_t count = std::min(total, room);
  const std::size_t first = total > room ? total - room - view.back : 0;
  p.clip(0, rows_top, w, rows_bottom);
  for (std::size_t i = 0; i < count; ++i) {
    const BoxRow& r = rows[first + i];
    const float y = rows_bottom - static_cast<float>(count - i) * row_h;
    // The top 44 px fade while older rows lie above.
    float a = 1.0f;
    if (first > 0) a = std::clamp((y + row_h * 0.5f - rows_top) / (44.0f * s), 0.2f, 1.0f);
    if (r.rule) {
      const std::u32string label = U"THIS SESSION";
      const float tw = measure(f.ui, kSessionPx * u, label, 0.08f);
      const float cx = (x0 + right) * 0.5f;
      const float my = std::round(y + row_h * 0.5f);
      p.rect(x0, my, cx - tw * 0.5f - 8.0f * s, my + hair, faded(kBoxRule, a));
      p.rect(cx + tw * 0.5f + 8.0f * s, my, right, my + hair, faded(kBoxRule, a));
      p.text(f.ui, kSessionPx * u, cx - tw * 0.5f, y + (row_h - lh(kSessionPx * u)) * 0.5f, label, faded(kMuted, a),
             0.08f);
      continue;
    }
    if (!r.time.empty()) {
      p.text(f.ui, kTimePx * u, x0, y + (row_h - lh(kTimePx * u)) * 0.5f, r.time, faded(kMuted, a));
    }
    if (!r.speaker.empty()) {
      const float ly = y + (row_h - lh(label_px)) * 0.5f;
      const float hy0 = std::max(y, rows_top);
      const float hy1 = std::min(y + row_h, rows_bottom);
      // A name can be clicked only if it is an NPC's who hears the player now (§3.5): "You" and the others cannot.
      const proto::HistoryLine* line = r.line < box.history.size() ? &box.history[r.line] : nullptr;
      const auto hears = [&](const std::string& n) {
        return std::find(box.heard_by.begin(), box.heard_by.end(), n) != box.heard_by.end();
      };
      const bool speaker_can = line != nullptr && line->who == Who::Npc && hears(line->speaker);
      const bool speaker_hot = speaker_can && hot(HitKind::Speaker, r.line);
      float x = p.text(names, label_px, text_x, ly, r.speaker,
                       faded(speaker_hot ? kHoverGold : r.speaker_colour, a));
      if (speaker_can) hit.add(HitKind::Speaker, r.line, text_x, hy0, x, hy1);
      if (speaker_hot) {
        p.rect(text_x, ly + lh(label_px) * kUnderlineAt, x, ly + lh(label_px) * kUnderlineAt + hair, kHoverGold);
        tip_name = r.speaker;
      }
      if (!r.listener.empty()) {
        x = p.text(f.ui, label_px, x + 5.0f * s, ly, std::u32string(1, kArrow), faded(kMuted, a));
        const float lx = x + 5.0f * s;
        const bool listener_can = line != nullptr && line->to == Who::Npc && hears(line->listener);
        const bool listener_hot = listener_can && hot(HitKind::Listener, r.line);
        const std::u32string drawn = r.listener.substr(0, r.listener_shown);
        x = drawn.empty() ? lx : p.text(names, label_px, lx, ly, drawn, faded(listener_hot ? kHoverGold : r.listener_colour, a));
        if (listener_can) hit.add(HitKind::Listener, r.line, lx, hy0, x, hy1);
        if (listener_hot) {
          p.rect(lx, ly + lh(label_px) * kUnderlineAt, x, ly + lh(label_px) * kUnderlineAt + hair, kHoverGold);
          tip_name = r.listener;
        }
      }
    }
    if (!r.words.empty() && r.face != nullptr) {
      p.text(*r.face, words_px, r.words_x, y + (row_h - lh(words_px)) * 0.5f, r.words, faded(r.colour, a));
    }
  }
  p.clip_all();
  // The thumb while the history holds more than it shows; "Latest ▾" while scrolled back.
  if (total > room) {
    const float track = rows_bottom - rows_top;
    const float th = std::max(12.0f * s, track * static_cast<float>(room) / static_cast<float>(total));
    const float at = static_cast<float>(first) / static_cast<float>(total - room);
    const float ty = rows_top + at * (track - th);
    p.rect(w - pad - 3.0f * s, ty, w - pad, ty + th, kThumb);
    hit.add(HitKind::Track, 0, w - pad - 9.0f * s, rows_top, w, rows_bottom);  // wider than drawn, for the hand
    hit.add(HitKind::Thumb, 0, w - pad - 9.0f * s, ty, w, ty + th);
    hit.thumb_travel = track - th;
  }
  if (view.back > 0) {
    // "Latest" and a small triangle pointing down, drawn: neither face we ship has "▾" (U+25BE).
    const std::u32string mark = U"Latest";
    const float em = kBoxHintPx * u;
    const float tw = measure(f.ui, em, mark);
    const float r = 0.22f * em;  // the triangle's half width; its height is r
    const float mw = tw + 0.3f * em + 2.0f * r;
    const float mx = right - mw - 8.0f * s;
    const float my = rows_bottom - lh(em) - 6.0f * s;
    p.round_rect(mx - 6.0f * s, my - 2.0f * s, right, my + lh(em) + 2.0f * s, radius, faded(kBoxShade, 0.9f));
    p.text(f.ui, em, mx, my, mark, kNameGold);
    p.arrowhead(mx + tw + 0.3f * em + r, my + 0.55f * lh(em), r, kNameGold);
    hit.add(HitKind::Latest, 0, mx - 6.0f * s, my - 2.0f * s, right, my + lh(kBoxHintPx * u) + 2.0f * s);
  }
  if (!input) return Caret{};

  // ---- What can be asked of the partner (O285): a button an entry, a hairline between them and the history.
  if (!asks.empty()) {
    p.rect(x0, rows_bottom, right, rows_bottom + hair, faded(kBoxRule, 0.6f));
    const float px = kAskPx * u;
    const float bh = std::round(row_h - 6.0f * s);
    for (std::size_t i = 0; i < asks.size(); ++i) {
      const AskButton& b = asks[i];
      const float y0 = std::round(rows_bottom + static_cast<float>(b.row) * row_h + (row_h - bh) * 0.5f + hair);
      const float ty = y0 + (bh - lh(px)) * 0.5f;
      if (!b.index) {  // how many more there are
        p.text(f.ui, px, b.x0, ty, b.words, kMuted);
        continue;
      }
      p.round_edge(b.x0, y0, b.x1, y0 + bh, radius, hair, kBoxRule);
      p.text(f.ui, px, b.x0 + 8.0f * s, ty, b.words, hot(HitKind::Ask, *b.index) ? kHoverGold : kNameGold);
      hit.add(HitKind::Ask, *b.index, b.x0, y0, b.x1, y0 + bh);
    }
  }

  // ---- The hints row, on its right: the box's keys, or the pad's buttons, each in a ring, as GraceUI draws them (its
  // D57). Y's sheet has no other sign on the pad: the gear is the pointer's.
  {
    using Row = std::pair<std::u32string_view, std::u32string_view>;
    static constexpr std::array<Row, 3> kKeys = {{{U"Enter", U"Send"}, {U"Esc", U"Close"}, {U"PgUp", U"Earlier"}}};
    static constexpr std::array<Row, 4> kPad = {
        {{U"A", U"Send"}, {U"B", U"Close"}, {U"LB", U"Earlier"}, {U"Y", U"Settings"}}};
    static constexpr std::array<Row, 4> kPadEmpty = {
        {{U"A", U"Type"}, {U"B", U"Close"}, {U"LB", U"Earlier"}, {U"Y", U"Settings"}}};
    const bool types = edit.text.empty() && hands.keyboard != BoxHands::Keyboard::None;
    const std::span<const Row> keys = !hands.pad ? std::span<const Row>(kKeys)
                                      : types    ? std::span<const Row>(kPadEmpty)
                                                 : std::span<const Row>(kPad);
    const float px = kBoxHintPx * u;
    const float gap = 6.0f * s;
    const float ring = std::round(lh(px) + 1.0f * s);  // a button's ring, round for one letter, longer for two
    const auto key_width = [&](std::u32string_view k) {
      const float w = measure(f.ui, px, k);
      return hands.pad ? std::max(ring, std::round(w + 0.6f * ring)) : w;
    };
    float width = 0;
    for (const auto& [k, a] : keys) width += key_width(k) + gap + measure(f.ui, px, a) + 16.0f * s;
    float x = right - width + 16.0f * s;
    const float y = hints_top + (kHintsRowPx * u - lh(px)) * 0.5f;
    // Left of the keys, and no button itself: what the mouse does (the owner, 2027-01-02). The note goes before it.
    if (hands.looks && !hands.pad && addressing.note.empty()) {
      static constexpr Row kLook = {U"Hold right mouse", U"Turn the camera"};
      const float more = measure(f.ui, px, kLook.first) + gap + measure(f.ui, px, kLook.second) + 16.0f * s;
      if (x - more >= x0) {
        const float at = p.text(f.ui, px, x - more, y, kLook.first, kHintInk) + gap;
        p.text(f.ui, px, at, y, kLook.second, kMuted);
      }
    }
    for (std::size_t i = 0; i < keys.size(); ++i) {
      const float kx = x;
      if (hands.pad) {
        const float kw = key_width(keys[i].first);
        const float rx = std::floor(x);
        const float ry = std::floor(hints_top + (kHintsRowPx * u - ring) * 0.5f);
        p.round_edge(rx, ry, rx + kw, ry + ring, ring * 0.5f, hair, kHintInk);
        p.text(f.ui, px, rx + (kw - measure(f.ui, px, keys[i].first)) * 0.5f, y, keys[i].first, kHintInk);
        x += kw + gap;
      } else {
        x = p.text(f.ui, px, x, y, keys[i].first, kHintInk) + gap;
      }
      x = p.text(f.ui, px, x, y, keys[i].second, kMuted);
      hit.add(HitKind::Hint, i, kx - 4.0f * s, hints_top, x + 4.0f * s, hints_top + kHintsRowPx * u);
      x += 16.0f * s;
    }
    // §3.5's note on the left, clipped short of the keys.
    if (!addressing.note.empty()) {
      p.clip(x0, hints_top, std::max(x0, right - width), hints_top + kHintsRowPx * u);
      p.text(f.ui, px, x0, y, u32(addressing.note), kNameGold);
      p.clip_all();
    }
  }

  // ---- The input: a hairline above it, the text with its selection and caret, scrolled so the caret shows; the
  // placeholder while it is empty.
  const float fx0 = pad;
  const float fx1 = w - pad;
  const float fy0 = input_top;
  const float fy1 = input_top + kInputRowPx * u;
  p.rect(fx0, fy0, fx1, fy0 + hair, kBoxRule);
  const float px = kInputPx * u;
  const float inner = 6.0f * s;
  // The input row's buttons (§3.3), each 32 px with a 1 px gold edge at its right end: the gear's place at the end
  // (part 3c), and §3.9's Reset before it while the box is away from its first place or size: a frame with a bar at
  // its foot and an arrow down to it. The text's room ends before the first.
  hit.row_x1 = fx1;
  float text_x1 = fx1;
  if (input) {
    // The gear (§3.6): a disc with eight teeth and a hole, of a round rectangle, rectangles and diamonds.
    const BoxButton button = box_button(u);
    const float bw = button.side;
    const float gx0 = fx1 - bw;
    const float gy0 = std::round(fy0 + (fy1 - fy0 - bw) * 0.5f);
    if (button.framed) p.edge(gx0, gy0, fx1, gy0 + bw, hair, kNameGold);
    const float q = button.unit;
    const float cx = std::round((gx0 + fx1) * 0.5f);
    const float cy = std::round(gy0 + bw * 0.5f);
    p.rect(cx - 1.5f * q, cy - 7.0f * q, cx + 1.5f * q, cy + 7.0f * q, kNameGold);
    p.rect(cx - 7.0f * q, cy - 1.5f * q, cx + 7.0f * q, cy + 1.5f * q, kNameGold);
    for (const float dx : {-3.8f, 3.8f}) {
      for (const float dy : {-3.8f, 3.8f}) p.diamond(cx + dx * q, cy + dy * q, 2.1f * q, kNameGold);
    }
    p.round_rect(cx - 5.0f * q, cy - 5.0f * q, cx + 5.0f * q, cy + 5.0f * q, 5.0f * q, kNameGold);
    p.round_rect(cx - 2.0f * q, cy - 2.0f * q, cx + 2.0f * q, cy + 2.0f * q, 2.0f * q, faded(kBoxShade, 0.9f));
    hit.add(HitKind::Gear, 0, gx0, gy0, fx1, gy0 + bw);
    text_x1 = gx0 - std::round(kBoxButtonGapPx * s);
  }
  if (input && !at_home(st)) {
    const BoxButton button = box_button(u);
    const float bw = button.side;
    const float gap_b = std::round(kBoxButtonGapPx * s);
    const float bx1 = fx1 - bw - gap_b;
    const float bx0 = bx1 - bw;
    const float by0 = std::round(fy0 + (fy1 - fy0 - bw) * 0.5f);
    const float by1 = by0 + bw;
    if (button.framed) p.edge(bx0, by0, bx1, by1, hair, kNameGold);
    // The mark, 16 units on a side: the frame, the bar at its foot, the arrow's stem and its head in three steps. Each
    // edge on a whole pixel, and none thinner than one.
    const float q = button.unit;
    const float mx = std::round((bx0 + bx1) * 0.5f - 8.0f * q);
    const float my = std::round((by0 + by1) * 0.5f - 8.0f * q);
    const auto at = [&](float a0, float b0, float a1, float b1) {
      const float x = std::round(a0 * q);
      const float y = std::round(b0 * q);
      p.rect(mx + x, my + y, mx + std::max(x + 1.0f, std::round(a1 * q)), my + std::max(y + 1.0f, std::round(b1 * q)),
             kNameGold);
    };
    const float mark = std::round(16.0f * q);
    p.edge(mx, my, mx + mark, my + mark, std::max(1.0f, q), kNameGold);
    at(3, 11, 13, 13);
    at(7, 3, 9, 7);
    at(5, 7, 11, 8);
    at(6, 8, 10, 9);
    at(7, 9, 9, 10);
    hit.add(HitKind::Reset, 0, bx0, by0, bx1, by1);
    text_x1 = bx0 - gap_b;
  }
  std::u32string prompt;
  if (box.heard_by.empty()) {
    prompt = U"No one hears you";
  } else if (hands.pad && hands.keyboard == BoxHands::Keyboard::None) {
    prompt = kNoPadKeyboard;  // whom they speak to stands at the foot
  } else if (box.partner.empty() && box.heard_by.size() > 1) {  // nobody addressed yet (O255)
    prompt = U"Speak to whoever hears you";
    prompt += kEllipsis;
  } else {
    prompt = U"Speak to ";
    append(prompt, box.partner.empty() ? box.heard_by.front() : box.partner);
    prompt += kEllipsis;
  }
  const Caret typed = paint_input(p, f, s, px, inner, hair, fx0, fy0, text_x1, fy1, edit, prompt, scroll, hit);

  // ---- §3.5's `@` list: over the rows, its foot on the input's hairline, as many of its names as the room above
  // holds; the chosen one on the selection's gold.
  if (!addressing.offers.empty()) {
    const float ox0 = x0;
    const float lpx = kLabelPx * u;
    float widest = 0;
    for (const std::string_view n : addressing.offers) widest = std::max(widest, measure(names, lpx, name_of(n)));
    const float ox1 = std::min(right, ox0 + widest + 24.0f * s);
    const float oy1 = input_top - 2.0f * s;
    const std::size_t fit = static_cast<std::size_t>(std::max(0.0f, (oy1 - rows_top - 4.0f * s) / row_h));
    const std::size_t n = std::min({addressing.offers.size(), fit, kOffersMax});
    if (n > 0) {
      const float oy0 = oy1 - static_cast<float>(n) * row_h - 4.0f * s;
      p.round_rect(ox0, oy0, ox1, oy1, radius, faded(kBoxShade, 0.96f));
      p.round_edge(ox0, oy0, ox1, oy1, radius, hair, kBoxRule);
      // The chosen one kept in view: the list's window slides to it.
      const std::size_t chosen = std::min(addressing.chosen, addressing.offers.size() - 1);
      const std::size_t first = chosen >= n ? chosen - n + 1 : 0;
      for (std::size_t i = 0; i < n; ++i) {
        const float ry = oy0 + 2.0f * s + static_cast<float>(i) * row_h;
        if (first + i == chosen) p.rect(ox0 + hair, ry, ox1 - hair, ry + row_h, kSelection);
        p.text(names, lpx, ox0 + 12.0f * s, ry + (row_h - lh(lpx)) * 0.5f, name_of(addressing.offers[first + i]),
               first + i == chosen ? kTextInk : kNameGold);
        hit.add(HitKind::Offer, first + i, ox0, ry, ox1, ry + row_h);
      }
    }
  }

  // ---- The names in hearing at the foot: the partner first, in SemiBold, then in the order they came; "+N more"
  // where the row has no room; none when no one hears.
  if (!box.heard_by.empty()) {
    const float fpx = kFootPx * u;
    const float y = names_top + (kNamesRowPx * u - lh(fpx)) * 0.5f;
    const std::u32string dot = U" · ";
    const float dot_w = measure(f.ui, fpx, dot);
    float x = x0;
    for (std::size_t i = 0; i < box.heard_by.size(); ++i) {
      const bool partner = i == 0 && box.heard_by[0] == box.partner;
      const Face& face = partner ? names : f.ui;
      const std::u32string n = name_of(box.heard_by[i]);
      const float nw = measure(face, fpx, n);
      const std::size_t left = box.heard_by.size() - i - 1;
      std::u32string more = U"+";
      append(more, std::to_string(left + 1));
      more += U" more";
      const float more_w = (i != 0 ? dot_w : 0.0f) + measure(f.ui, fpx, more);
      const float after = left > 0 ? dot_w + measure(f.ui, fpx, U"+00 more") : 0.0f;
      if (i != 0 && x + dot_w + nw + after > right) {  // no room for this one and the count after it
        if (x + more_w <= right || i == 0) {
          x = p.text(f.ui, fpx, x, y, dot, kMuted);
          const float mx = x;
          const bool more_hot = hot(HitKind::FootMore, i);
          x = p.text(f.ui, fpx, x, y, more, more_hot ? kHoverGold : kNameGold);
          if (more_hot) p.rect(mx, y + lh(fpx) * kUnderlineAt, x, y + lh(fpx) * kUnderlineAt + hair, kHoverGold);
          hit.add(HitKind::FootMore, i, mx, names_top, x, names_top + kNamesRowPx * u);
        }
        break;
      }
      if (i != 0) x = p.text(f.ui, fpx, x, y, dot, kMuted);
      const float nx = x;
      const bool name_hot = hot(HitKind::Foot, i);
      x = p.text(face, fpx, x, y, n, name_hot ? kHoverGold : kNameGold);
      if (name_hot) {
        p.rect(nx, y + lh(fpx) * kUnderlineAt, x, y + lh(fpx) * kUnderlineAt + hair, kHoverGold);
        tip_name = n;
      }
      hit.add(HitKind::Foot, i, nx, names_top, x, names_top + kNamesRowPx * u);
    }
  }
  // §3.3: a button under the pointer takes a gold tint.
  p.clip_all();
  if (input && hover.over &&
      (hover.kind == HitKind::Hint || hover.kind == HitKind::Latest || hover.kind == HitKind::Reset ||
       hover.kind == HitKind::Offer || hover.kind == HitKind::Gear || hover.kind == HitKind::Ask)) {
    if (const std::optional<Hit> b = hit.find(hover.kind, hover.index)) {
      p.rect(b->x0, b->y0, b->x1, b->y1, faded(kNameGold, kHoverTint));
    }
  }
  // §3.9: the corners' marks while the pointer is over the open box, inside the gold edge.
  if (input && hover.over) {
    const float in = std::round(2.0f * s);
    const float arm = std::round(kCornerMarkPx * s);
    const float t = std::max(1.0f, std::round(2.0f * s));
    for (std::uint8_t c = 0; c < 4; ++c) {
      const bool r = (c & 1u) != 0;
      const bool b = (c & 2u) != 0;
      const std::uint32_t colour = hover.corner == c ? kHoverGold : faded(kNameGold, 0.55f);
      const float ax0 = r ? w - in - arm : in;
      const float ay0 = b ? h - in - t : in;
      p.rect(ax0, ay0, ax0 + arm, ay0 + t, colour);
      const float vx0 = r ? w - in - t : in;
      const float vy0 = b ? h - in - arm : in;
      p.rect(vx0, vy0, vx0 + t, vy0 + arm, colour);
    }
  }
  // §3.3: the tooltip, over everything, above where the pointer was when it came (below it if no room), inside the
  // panel; names as the box shows them.
  if (input && hover.over && hover.tip && has_tip(hover.kind)) {
    std::u32string tip;
    if (hover.kind == HitKind::Reset) {
      tip = U"Reset Chatbox position to default";
    } else if (hover.kind == HitKind::Gear) {
      tip = U"Chat box settings";
    } else if (!tip_name.empty()) {
      tip = U"Reply to " + tip_name;
    }
    if (!tip.empty()) {
      const float tpx = kTipPx * u;
      const float tw = std::round(measure(f.ui, tpx, tip) + 16.0f * s);
      const float th = std::round(lh(tpx) + 8.0f * s);
      const float edge = 2.0f * s;
      const float tx0 = std::clamp(std::round(hover.tip_x - tw * 0.5f), edge, std::max(edge, w - tw - edge));
      float ty0 = std::round(hover.tip_y - th - 10.0f * s);
      if (ty0 < edge) ty0 = std::min(std::round(hover.tip_y + 18.0f * s), std::max(edge, h - th - edge));
      p.round_rect(tx0 + 2.0f * s, ty0 + 3.0f * s, tx0 + tw + 2.0f * s, ty0 + th + 3.0f * s, radius,
                   rgba(0, 0, 0, 0x59));
      p.round_rect(tx0, ty0, tx0 + tw, ty0 + th, radius, kTipGround);
      p.round_edge(tx0, ty0, tx0 + tw, ty0 + th, radius, hair, kTipEdge);
      p.text(f.ui, tpx, tx0 + 8.0f * s, ty0 + (th - lh(tpx)) * 0.5f, tip, kTipInk);
    }
  }
  return typed;
}

std::string_view to_string(HitKind k) noexcept {
  switch (k) {
    case HitKind::None: return "none";
    case HitKind::Speaker: return "speaker";
    case HitKind::Listener: return "listener";
    case HitKind::Foot: return "foot";
    case HitKind::FootMore: return "foot_more";
    case HitKind::Hint: return "hint";
    case HitKind::Latest: return "latest";
    case HitKind::Thumb: return "thumb";
    case HitKind::Track: return "track";
    case HitKind::Offer: return "offer";
    case HitKind::Input: return "input";
    case HitKind::Reset: return "reset";
    case HitKind::Gear: return "gear";
    case HitKind::SheetDown: return "sheet_down";
    case HitKind::SheetUp: return "sheet_up";
    case HitKind::SheetRow: return "sheet_row";
    case HitKind::SheetLink: return "sheet_link";
    case HitKind::Ask: return "ask";
  }
  return "none";
}

// The sheet's own letters follow the text size only so far: it is where the size is put right again.
static float sheet_scale(const BoxStyle& st) noexcept { return std::clamp(text_scale(st.text), 0.9f, 1.2f); }

BoxRect sheet_rect(const Display& d, const BoxStyle& style) noexcept {
  const BoxStyle st = clamped(style);
  const float s = d.content_scale;
  const float u = s * sheet_scale(st);
  const BoxRect box = box_rect(d, st);
  BoxRect r;
  r.width = std::min(d.width, std::round(kSheetWidthPx * u));
  const float rows_h = (static_cast<float>(kSheetRows) * kSheetRowPx + kSheetLinkPx) * u;
  r.height = std::min(d.height, std::round(20.0f * s + rows_h));
  const float gap = std::round(6.0f * s);
  r.left = std::clamp(box.left + box.width - r.width, 0.0f, std::max(0.0f, d.width - r.width));
  r.top = box.top - gap - r.height;
  if (r.top < 0) r.top = box.top + box.height + gap;  // no room above: below the box
  r.top = std::clamp(r.top, 0.0f, std::max(0.0f, d.height - r.height));
  return r;
}

GraceUiPanelDesc bottom_panel(const Display& d, const BoxRect& r) noexcept {
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_PANEL;
  p.anchor = GRACEUI_ANCHOR_BOTTOM;
  p.width = std::max(1.0f, r.width);
  p.height = std::max(1.0f, r.height);
  p.x = r.left - std::floor((d.width - p.width) * 0.5f);
  p.y = std::max(0.0f, d.height - p.height - r.top);
  return p;
}

BoxStyle sheet_step(const BoxStyle& style, std::size_t row, int dir) noexcept {
  BoxStyle st = clamped(style);
  const int step = dir < 0 ? -1 : 1;
  const auto moved = [&](std::uint32_t v, WholeRange r, std::uint32_t by) {
    const long next = static_cast<long>(v) + step * static_cast<long>(by);
    return static_cast<std::uint32_t>(std::clamp(next, static_cast<long>(r.lo), static_cast<long>(r.hi)));
  };
  switch (row) {
    case 0: st.size_pct = moved(st.size_pct, kBoxSizePct, 5); break;
    case 1: st.width_pct = moved(st.width_pct, kBoxWidthPct, 1); break;
    case 2: st.rows = moved(st.rows, kBoxRowsRange, 1); break;
    case 3: st.text = moved(st.text, kBoxText, 1); break;
    case 4: st.opacity_pct = moved(st.opacity_pct, kBoxOpacityPct, 5); break;
    case kSheetTimes: st.times = !st.times; break;
    case kSheetReset: st = homed(st); break;
    default: break;
  }
  return st;
}

void paint_sheet(Painter& p, const Faces& f, const Display& d, const BoxStyle& style, const SheetView& v,
                 HitMap* hits) {
  HitMap none;
  HitMap& hit = hits != nullptr ? *hits : none;
  hit.clear();
  const BoxStyle st = clamped(style);
  const float s = d.content_scale;
  const float u = s * sheet_scale(st);
  const BoxRect r = sheet_rect(d, st);
  const float w = r.width;
  const float h = r.height;
  const float pad = std::round(10.0f * s);
  const float radius = std::round(kCardRadius * s);
  const float hair = std::max(1.0f, std::round(s));
  p.round_rect(0, 0, w, h, radius, faded(kBoxShade, 0.94f));
  p.round_edge(0, 0, w, h, radius, hair, kBoxRule);
  const float px = kBoxHintPx * u;
  const float row_h = std::round(kSheetRowPx * u);
  const float bw = std::round(kSheetStepPx * u);
  const float x0 = pad;
  const float x1 = w - pad;
  const auto tinted = [&](HitKind k, std::size_t i) { return v.hover_kind == k && v.hover_index == i; };
  const auto button = [&](float bx0, float by0, float bx1, float by1, bool live, HitKind k, std::size_t i) {
    if (live && tinted(k, i)) p.rect(bx0, by0, bx1, by1, faded(kNameGold, kHoverTint));
    p.edge(bx0, by0, bx1, by1, hair, live ? kNameGold : faded(kNameGold, 0.4f));
    hit.add(k, i, bx0, by0, bx1, by1);
  };
  static constexpr std::array<std::u32string_view, kSheetRows> kLabels = {
      U"Size", U"Width", U"History rows", U"Text size", U"Ground opacity", U"Times", U"Place and size"};
  for (std::size_t i = 0; i < kSheetRows; ++i) {
    const float ry0 = pad + static_cast<float>(i) * row_h;
    const float ry1 = ry0 + row_h;
    const float ty = ry0 + (row_h - lh(px)) * 0.5f;
    if (v.focus_shown && v.focus == i) p.round_edge(x0 - 4.0f * s, ry0 + 1.0f * s, x1 + 4.0f * s, ry1 - 1.0f * s,
                                                    radius, hair, kNameGold);
    p.text(f.ui, px, x0, ty, kLabels[i], kHintInk);
    const float by0 = std::round(ry0 + (row_h - bw) * 0.5f);
    const float by1 = by0 + bw;
    if (i < kSheetTimes) {
      // A stepper: − the value +, the value's room the widest it can be.
      std::u32string value;
      bool low = false;
      bool high = false;
      if (i == 0) {
        value = u32(std::to_string(st.size_pct)) + U"%";
        low = st.size_pct <= kBoxSizePct.lo;
        high = st.size_pct >= kBoxSizePct.hi;
      } else if (i == 1) {
        value = u32(std::to_string(st.width_pct)) + U"%";
        low = st.width_pct <= kBoxWidthPct.lo;
        high = st.width_pct >= kBoxWidthPct.hi;
      } else if (i == 2) {
        value = u32(std::to_string(st.rows));
        low = st.rows <= kBoxRowsRange.lo;
        high = st.rows >= kBoxRowsRange.hi;
      } else if (i == 3) {
        value = u32(std::to_string(st.text));
        low = st.text <= kBoxText.lo;
        high = st.text >= kBoxText.hi;
      } else {
        value = u32(std::to_string(st.opacity_pct)) + U"%";
        low = st.opacity_pct <= kBoxOpacityPct.lo;
        high = st.opacity_pct >= kBoxOpacityPct.hi;
      }
      const float room = measure(f.ui, px, U"100%") + 16.0f * s;
      const float plus0 = x1 - bw;
      const float minus1 = plus0 - room;
      const float minus0 = minus1 - bw;
      button(minus0, by0, minus1, by1, !low, HitKind::SheetDown, i);
      button(plus0, by0, x1, by1, !high, HitKind::SheetUp, i);
      // The signs, of rectangles: a bar, and a bar crossed.
      const float t = std::max(1.0f, std::round(1.5f * s));
      const float arm = std::round(bw * 0.25f);
      const auto sign = [&](float bx0, bool cross, bool live) {
        const float cx = std::round(bx0 + bw * 0.5f);
        const float cy = std::round(by0 + bw * 0.5f);
        const std::uint32_t c = live ? kNameGold : faded(kNameGold, 0.4f);
        p.rect(cx - arm, cy - std::floor(t * 0.5f), cx + arm, cy - std::floor(t * 0.5f) + t, c);
        if (cross) p.rect(cx - std::floor(t * 0.5f), cy - arm, cx - std::floor(t * 0.5f) + t, cy + arm, c);
      };
      sign(minus0, false, !low);
      sign(plus0, true, !high);
      const float vw = measure(f.ui, px, value);
      p.text(f.ui, px, minus1 + (room - vw) * 0.5f, ty, value, kYouWords);
    } else {
      // Times as On or Off, Place and size as Reset: a button of its words, the whole row's hit.
      const std::u32string_view words = i == kSheetTimes ? (st.times ? U"On" : U"Off") : U"Reset";
      const float bw_words = measure(f.ui, px, i == kSheetTimes ? U"Off" : U"Reset") + 20.0f * s;
      const float bx0 = x1 - bw_words;
      button(bx0, by0, x1, by1, true, HitKind::SheetRow, i);
      const float ww = measure(f.ui, px, words);
      p.text(f.ui, px, bx0 + (bw_words - ww) * 0.5f, ty, words, kNameGold);
    }
  }
  // The one home of these settings (PAGES): a link where GraceUI can open the page, else plain words.
  const float ly0 = pad + static_cast<float>(kSheetRows) * row_h;
  p.rect(x0, ly0 + 2.0f * s, x1, ly0 + 2.0f * s + hair, kBoxRule);
  const std::u32string_view home = U"Kept in Settings › Interface › Chat box";
  const float hy = ly0 + (std::round(kSheetLinkPx * u) - lh(px)) * 0.5f + 2.0f * s;
  const float hx1 = p.text(f.ui, px, x0, hy, home, v.link ? (tinted(HitKind::SheetLink, 0) ? kHoverGold : kNameGold)
                                                          : kMuted);
  if (v.link) hit.add(HitKind::SheetLink, 0, x0, ly0, hx1, h - pad);
  // The keys' and the pad's ring on the link, the row after the last (kSheetRows), where it is one.
  if (v.link && v.focus_shown && v.focus == kSheetRows) {
    p.round_edge(x0 - 4.0f * s, ly0 + 4.0f * s, hx1 + 4.0f * s, h - pad, radius, hair, kNameGold);
  }
}

void paint_hint(Painter& p, const Faces& f, const Display& d, const HintLine& line) {
  const float s = d.content_scale;
  const GraceUiPanelDesc panel = hint_panel(d);
  const float px = kHintPx * s;
  const float y = 26.0f * s;
  struct Item {
    std::u32string key, words;  // the key in a cap, where it has one, and what it does
  };
  std::vector<Item> items;
  if (line.talk) {
    // The marker's 10 px diamond, centred, and the line 14 px below it.
    p.diamond(std::floor(panel.width / 2.0f), 7.0f * s, 5.0f * s, kMarker);
    const proto::TalkHint& hint = *line.talk;
    Item talk;
    switch (hint.verb) {
      case proto::HintVerb::Speak: talk.words = U" Speak "; break;
      case proto::HintVerb::Answer: talk.words = U" Answer "; break;
      case proto::HintVerb::Next: talk.words = U"Speak to "; break;
      case proto::HintVerb::CallOut: talk.words = U" Call out "; break;
    }
    if (hint.verb == proto::HintVerb::Next) {
      append(talk.words, hint.name);
      talk.words += U" next";
    } else {
      talk.key = u32(line.key);  // as the player bound it (describe_hotkey); none when the talk hotkey is unbound
      talk.words += kDash;
      talk.words += U' ';
      append(talk.words, hint.name);
    }
    items.push_back(std::move(talk));
    if (!line.menu.key.empty() && (hint.verb == proto::HintVerb::Speak || hint.verb == proto::HintVerb::Answer)) {
      items.push_back({u32(line.menu.key), line.menu.up ? U" Hide menu" : U" Show menu"});
    }
  }
  if (line.looks) items.push_back({U"Right mouse button", U" Hold to turn the camera"});
  const float key_pad = 4.0f * s;
  const auto boxed_w = [&](const std::u32string& k) { return k.empty() ? 0.0f : measure(f.ui, px, k) + 2 * key_pad; };
  const float gap = std::round(28.0f * s);
  const auto width = [&] {
    float w = 0.0f;
    for (const Item& i : items) w += (w > 0.0f ? gap : 0.0f) + boxed_w(i.key) + measure(f.ui, px, i.words);
    return w;
  };
  if (items.size() > 1 && line.looks && width() > panel.width) items.pop_back();
  float x = std::max(0.0f, std::floor((panel.width - width()) / 2.0f));
  const auto draw_key = [&](const std::u32string& k) {
    if (k.empty()) return;
    const float w = boxed_w(k);
    p.round_edge(x, y - 2.0f * s, x + w, y + lh(px) + 1.0f * s, std::round(kControlRadius * s),
                 std::max(1.0f, std::round(s)), kHintInk);
    p.text(f.ui, px, x + key_pad, y, k, kHintInk);
    x += w;
  };
  for (const Item& i : items) {
    draw_key(i.key);
    x = p.text(f.ui, px, x, y, i.words, kHintInk) + gap;
  }
}

// ---- The lower third over time ----

float LowerThird::alpha_in(std::uint64_t now) const noexcept {
  const std::uint64_t first = first_.value_or(now);
  const std::uint64_t since = now > first ? now - first : 0;
  if (current_ && current_->kind == proto::PageKind::Card) {
    // The card's "…" pulses (NPC §6.2), stepped: a triangle between 0.45 and 1.
    const std::uint64_t t = since % kPulseMs;
    const float phase = static_cast<float>(t) / static_cast<float>(kPulseMs);
    return 0.45f + 0.55f * (phase < 0.5f ? 1.0f - 2.0f * phase : 2.0f * phase - 1.0f);
  }
  // The first frame drawn is never transparent: its time is the one PageShown names.
  return std::min(1.0f, static_cast<float>(since + kSubmitEveryMs) / static_cast<float>(kFadeInMs));
}

void LowerThird::update(const std::optional<proto::PageView>& page, std::uint64_t now) {
  const bool same = page && current_ && current_->id == page->id && current_->kind == page->kind;
  if (same) {
    current_ = page;  // its count and `last` may grow; its text is sealed
    return;
  }
  if (current_ && first_) {
    // The page up leaves: a cross-fade to the next, or the last fade-out.
    leaving_ = current_;
    leave_from_ = alpha_in(now);
    leave_at_ = now;
    leave_ms_ = page ? kCrossFadeMs : kFadeOutMs;
  }
  current_ = page;
  first_.reset();
  acked_ = false;
}

std::vector<LowerThird::Drawn> LowerThird::frame(std::uint64_t now) const {
  std::vector<Drawn> out;
  if (leaving_ && now < leave_at_ + leave_ms_) {
    const float left = 1.0f - static_cast<float>(now - leave_at_) / static_cast<float>(leave_ms_);
    if (left > 0) out.push_back(Drawn{*leaving_, leave_from_ * left});
  }
  if (current_) out.push_back(Drawn{*current_, alpha_in(now)});
  return out;
}

std::optional<proto::UiEvent::PageShown> LowerThird::submitted(std::uint64_t now) {
  if (leaving_ && now >= leave_at_ + leave_ms_) leaving_.reset();
  if (!current_) return std::nullopt;
  if (!first_) first_ = now;
  if (current_->kind != proto::PageKind::Speech || acked_) return std::nullopt;
  acked_ = true;
  return proto::UiEvent::PageShown{current_->id, *first_};
}

bool LowerThird::moving(std::uint64_t now) const noexcept {
  if (leaving_ && now < leave_at_ + leave_ms_ + kSubmitEveryMs) return true;
  if (!current_) return false;
  return !first_ || current_->kind == proto::PageKind::Card || alpha_in(now) < 1.0f ||
         now < *first_ + kFadeInMs + kSubmitEveryMs;
}

bool LowerThird::empty(std::uint64_t now) const noexcept {
  return !current_ && !(leaving_ && now < leave_at_ + leave_ms_);
}

// ---- Toasts ----

std::vector<ToastBook::Call> ToastBook::update(std::span<const proto::Toast> toasts) {
  std::vector<Call> calls;
  const auto listed = [&](std::uint32_t id) {
    return std::any_of(toasts.begin(), toasts.end(), [&](const proto::Toast& t) { return t.id == id; });
  };
  for (std::size_t k = 0; k < on_.size(); ++k) {
    if (on_[k] != 0 && !listed(on_[k])) {
      calls.push_back(Call{kToastKeys[k], std::string(), GRACEUI_TONE_NORMAL});
      done_.push_back(on_[k]);
      on_[k] = 0;
    }
  }
  if (done_.size() > kDoneKept) {
    done_.erase(done_.begin(), done_.begin() + static_cast<std::ptrdiff_t>(done_.size() - kDoneKept));
  }
  for (const proto::Toast& t : toasts) {
    if (t.id == 0 || t.text.empty()) continue;
    if (std::find(on_.begin(), on_.end(), t.id) != on_.end()) continue;
    if (std::find(done_.begin(), done_.end(), t.id) != done_.end()) continue;
    const auto free = std::find(on_.begin(), on_.end(), 0u);
    if (free == on_.end()) break;  // it waits for a key
    *free = t.id;
    std::string text = t.text.substr(0, utf8_fit(t.text, proto::kToastMaxBytes));
    calls.push_back(Call{kToastKeys[static_cast<std::size_t>(free - on_.begin())], std::move(text), tone_of(t.level)});
  }
  return calls;
}

void ToastBook::not_taken(std::uint32_t key) noexcept {
  for (std::size_t k = 0; k < on_.size(); ++k) {
    if (kToastKeys[k] == key) on_[k] = 0;  // not into done_: it was never shown
  }
}

std::size_t ToastBook::showing() const noexcept {
  return static_cast<std::size_t>(std::count_if(on_.begin(), on_.end(), [](std::uint32_t id) { return id != 0; }));
}

// ---- Input ----

char32_t key_char(std::uint32_t vk) noexcept {
  if (vk >= 0x41 && vk <= 0x5A) return static_cast<char32_t>(vk + 0x20);  // 'A'..'Z' type 'a'..'z'
  if (vk >= 0x30 && vk <= 0x39) return static_cast<char32_t>(vk);
  if (vk == kVkSpace) return U' ';
  return 0;
}

void InputMap::open(std::uint64_t now, std::uint32_t vk) noexcept {
  swallow_ = key_char(vk);
  until_ = now + kSwallowMs;
}

InputMap::Mapped InputMap::map(const GraceUiEvent& e, std::uint64_t now) noexcept {
  Mapped m;
  switch (e.kind) {
    case GRACEUI_EVENT_KEY: {
      const bool down = e.pressed != 0;
      const bool fresh = down && e.repeat == 0;
      if (e.key == kVkEscape) {
        m.action = fresh ? Action::Escape : Action::None;
      } else if (e.key == kVkReturn) {
        m.action = fresh ? Action::Submit : Action::None;
      } else if (e.key == kVkTab) {
        m.action = fresh ? Action::Skip : Action::None;
      } else if (e.key == kVkPrior || e.key == kVkNext) {
        m.action = down ? Action::Scroll : Action::None;  // held, it repeats
        m.scroll = e.key == kVkPrior ? Scroll::PageUp : Scroll::PageDown;
      } else if (e.key == kVkEnd && down) {
        m.action = Action::End;
      } else {
        m.action = Action::Edit;
      }
      return m;
    }
    case GRACEUI_EVENT_CHARACTER: {
      const char32_t c = e.code_point;
      const char32_t key = swallow_;
      const bool armed = key != 0 && now <= until_;
      swallow_ = 0;  // only the first character after the open is looked at
      if (armed && (c == key || (c >= U'A' && c <= U'Z' && c + 0x20 == key))) {
        m.swallowed = true;
        return m;
      }
      if (c < 0x20 || c == 0x7F) return m;  // Enter's, Tab's, Esc's and Backspace's own characters
      m.action = Action::Edit;
      return m;
    }
    case GRACEUI_EVENT_PAD:
      if (e.button == kPadB) {
        m.action = e.pressed != 0 ? Action::Escape : Action::None;
      } else if (e.button == kPadA) {
        m.action = e.pressed != 0 ? Action::Submit : Action::None;
      } else if (e.button == kPadLb || e.button == kPadRb || e.button == kPadUp || e.button == kPadDown) {
        m.action = e.pressed != 0 ? Action::Scroll : Action::None;
        m.scroll = e.button == kPadLb   ? Scroll::PageUp
                   : e.button == kPadRb ? Scroll::PageDown
                   : e.button == kPadUp ? Scroll::RowUp
                                        : Scroll::RowDown;
      } else {
        m.action = Action::Edit;
      }
      return m;
    case GRACEUI_EVENT_INPUT_ENDED:
      m.action = Action::Ended;
      switch (e.why) {
        case GRACEUI_CLOSED_RELEASED: break;  // the box's own release, or its panel hidden by it
        case GRACEUI_CLOSED_FOCUS_LOST: m.reason = proto::CloseReason::FocusLost; break;
        case GRACEUI_CLOSED_FAULT: m.reason = proto::CloseReason::Fault; break;
        case GRACEUI_CLOSED_OPEN_PAGE: m.reason = proto::CloseReason::OpenPage; break;  // the sheet's link (D375)
        default: m.reason = proto::CloseReason::InputLost; break;  // the menu key, danger, loading, no render, the exit
      }
      return m;
    default:
      return m;  // the pointer: v0.2's box takes no pointer (its field keeps the focus)
  }
}

}  // namespace en::overlay::surfaces
