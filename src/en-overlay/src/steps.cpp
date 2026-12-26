// A package's test steps in the game's picture: see steps.hpp.
#include "en/overlay/steps.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace en::overlay::steps {

namespace {

using surfaces::Face;
using proto::steps::Row;
using proto::steps::Sign;

constexpr std::size_t kTitleLines = 2;
constexpr std::size_t kWordsLines = 24;
constexpr std::size_t kNoteLines = 5;

float lh(float px) noexcept { return px * 1.2f; }

std::uint32_t row_colour(Sign s) noexcept {
  return s == Sign::Now ? surfaces::kTextInk : s == Sign::Wrong ? surfaces::kCalloutInk : surfaces::kMuted;
}

// A line of text at its place in the card; the card's ground is drawn first, once its height is known.
struct Line {
  const Face* face;
  float px;
  float x;
  float y;
  std::u32string text;
  std::uint32_t colour;
};
struct Mark {
  Sign sign;
  float cx;
  float cy;
};

void sign(surfaces::Painter& p, const Mark& m, float s) {
  const float half = std::round(5.0f * s);
  const float thin = std::max(1.0f, std::round(1.5f * s));
  switch (m.sign) {
    case Sign::Now:
      p.diamond(m.cx, m.cy, std::round(7.0f * s), surfaces::kNameGold);
      return;
    case Sign::Later:
      p.edge(m.cx - half, m.cy - half, m.cx + half, m.cy + half, thin, surfaces::kMuted);
      return;
    case Sign::Done:
      p.rect(m.cx - half, m.cy - half, m.cx + half, m.cy + half, surfaces::kBoxEdge);
      return;
    case Sign::Wrong:
      p.rect(m.cx - half, m.cy - half, m.cx + half, m.cy + half, surfaces::kCalloutEdge);
      return;
    case Sign::Skipped:
      p.rect(m.cx - half, m.cy - thin, m.cx + half, m.cy + thin, surfaces::kMuted);
      return;
  }
}

}  // namespace

Span rows_shown(const proto::steps::View& v) noexcept {
  const std::size_t n = v.rows.size();
  if (n <= kRowsWhole) return {0, n};
  std::size_t at = n - 1;
  for (std::size_t i = 0; i < n; ++i) {
    if (v.rows[i].sign == Sign::Now) {
      at = i;
      break;
    }
  }
  constexpr std::size_t kShown = kRowsBefore + 1 + kRowsAfter;
  const std::size_t from = std::min(at > kRowsBefore ? at - kRowsBefore : 0, n - kShown);
  return {from, from + kShown};
}

GraceUiPanelDesc steps_panel(const surfaces::Display& d) noexcept {
  const float s = d.content_scale;
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_MODAL;  // over the menu, which a step may ask for; under the notices
  p.anchor = GRACEUI_ANCHOR_TOP_RIGHT;
  p.x = std::round(kEdgePx * s);
  p.y = std::round(kTopPx * s);
  p.width = std::max(1.0f, std::floor(std::min(kWidthPx * s, kWidthShare * d.width)));
  p.height = std::max(1.0f, std::floor(d.height - p.y - std::round(kEdgePx * s)));
  return p;
}

surfaces::BoxRect paint_steps(surfaces::Painter& p, const surfaces::Faces& f, const surfaces::Display& d,
                              const proto::steps::View& v, bool menu) {
  const float s = d.content_scale;
  const GraceUiPanelDesc panel = steps_panel(d);
  const float w = panel.width;
  const float pad = std::round(kPadPx * s);
  const float gap = std::round(6.0f * s);
  const float indent = std::round(24.0f * s);
  std::vector<Line> lines;
  std::vector<Mark> marks;
  float y = pad;
  const auto one = [&](const Face& face, float px, std::string_view text, float x, float width, std::size_t most,
                       std::uint32_t colour) {
    for (std::u32string& l : surfaces::wrap(face, px, surfaces::decode(text), width, most)) {
      lines.push_back({&face, px, x, y, std::move(l), colour});
      y += lh(px);
    }
  };
  // A timer stands at the right end of a line that begins at `top`.
  const auto timer = [&](const std::string& text, float px, float top, std::uint32_t colour) {
    if (text.empty()) return;
    const std::u32string t = surfaces::decode(text);
    lines.push_back({&f.ui, px, w - pad - surfaces::measure(f.ui, px, t), top, t, colour});
  };
  const float timer_w = std::round(86.0f * s);
  const auto now = std::find_if(v.rows.begin(), v.rows.end(), [](const Row& r) { return r.sign == Sign::Now; });
  float band_top = 0.0f;
  float band_bottom = 0.0f;
  one(f.names(), kHeadingPx * s, v.heading, pad, w - 2 * pad - (menu ? timer_w : 0.0f), 1, surfaces::kNameGold);
  if (menu) {
    if (now != v.rows.end()) {
      timer(now->timer, kTitlePx * s, pad, surfaces::kNameGold);
      one(f.names(), kTitlePx * s, now->title, pad, w - 2 * pad, kTitleLines, surfaces::kTextInk);
    }
    y += gap / 2;
    one(f.ui, kWordsPx * s, v.words, pad, w - 2 * pad, kWordsLines, surfaces::kTextInk);
  } else {
    y += gap;
    const Span shown = rows_shown(v);
    if (shown.from != 0) {
      one(f.ui, kNotePx * s, std::to_string(shown.from) + " before", pad + indent, w - 2 * pad - indent, 1,
          surfaces::kMuted);
      y += gap;
    }
    for (std::size_t i = shown.from; i < shown.to; ++i) {
      const Row& r = v.rows[i];
      const bool on = r.sign == Sign::Now;
      const float top = y;
      if (on) band_top = top - gap / 2;
      marks.push_back({r.sign, pad + std::round(7.0f * s), top + lh(kTitlePx * s) / 2.0f});
      one(on ? f.names() : f.ui, kTitlePx * s, r.title, pad + indent, w - 2 * pad - indent - timer_w, kTitleLines,
          row_colour(r.sign));
      if (y == top) y += lh(kTitlePx * s);  // a row without a title
      timer(r.timer, kTitlePx * s, top, on ? surfaces::kNameGold : row_colour(r.sign));
      if (on) {
        one(f.ui, kWordsPx * s, v.words, pad + indent, w - 2 * pad - indent, kWordsLines, surfaces::kTextInk);
        band_bottom = y + gap / 2;
      }
      y += gap;
    }
    if (shown.to != v.rows.size()) {
      one(f.ui, kNotePx * s, "and " + std::to_string(v.rows.size() - shown.to) + " more", pad + indent,
          w - 2 * pad - indent, 1, surfaces::kMuted);
    }
  }
  y += gap;
  one(f.names(), kNotePx * s, v.keys, pad, w - 2 * pad, kNoteLines, surfaces::kNameGold);
  if (!menu) {
    one(f.ui, kNotePx * s, v.foot, pad, w - 2 * pad, kNoteLines, surfaces::kTextInk);
    one(f.ui, kNotePx * s, v.note, pad, w - 2 * pad, kNoteLines, surfaces::kMuted);
  }
  const float height = std::min(std::ceil(y + pad), panel.height);
  const float at = menu ? panel.height - height : 0.0f;
  const float radius = std::round(surfaces::kCardRadius * s);
  p.round_rect(0, at, w, at + height, radius, kGround);
  p.round_edge(0, at, w, at + height, radius, std::max(1.0f, std::round(s)), surfaces::kBoxRule);
  p.clip(0, at, w, at + height);  // a list taller than the screen ends at its foot
  if (band_bottom > band_top) p.rect(1.0f, at + band_top, w - 1.0f, at + band_bottom, kNowGround);
  for (const Mark& m : marks) sign(p, {m.sign, m.cx, at + m.cy}, s);
  for (const Line& l : lines) p.text(*l.face, l.px, std::round(l.x), std::round(at + l.y), l.text, l.colour);
  p.clip_all();
  return {0, at, w, height};
}

Teller::Teller(proto::steps::Share& share, std::uint64_t white) noexcept : share_(share) {
  vertex_[1].x = 1.0f;
  vertex_[2].y = 1.0f;
  for (GraceUiDrawVert& v : vertex_) v.u = v.v = 0.5f;  // and no colour: every channel 0, the alpha too
  command_.clip_x1 = 1.0f;
  command_.clip_y1 = 1.0f;
  command_.texture = white;
  command_.vertex_count = 3;
  command_.index_count = 3;
}

std::uint32_t Teller::on_present(void* user, const GraceUiPresentFrame* frame, GraceUiDrawList* list) noexcept {
  if (user == nullptr || frame == nullptr || list == nullptr) return GRACEUI_PRESENT_KEEP;
  auto& self = *static_cast<Teller*>(user);
  self.menu_.store((frame->flags & GRACEUI_PRESENT_MENU_OPEN) != 0, std::memory_order_relaxed);
  self.frames_.fetch_add(1, std::memory_order_relaxed);
  if (self.share_.away.load(std::memory_order_acquire) != 0) {
    self.share_.gone.fetch_add(1, std::memory_order_release);
    list->vertex_count = 3;
    list->index_count = 3;
    list->command_count = 1;
    list->vertices = self.vertex_.data();
    list->indices = self.index_.data();
    list->commands = &self.command_;
    return GRACEUI_PRESENT_DRAW;
  }
  const std::int64_t at_ms = frame->time_us / 1000;
  self.share_.drawn_ms.store(at_ms > 0 ? static_cast<std::uint64_t>(at_ms) : 0, std::memory_order_relaxed);
  return GRACEUI_PRESENT_KEEP;
}

}  // namespace en::overlay::steps
