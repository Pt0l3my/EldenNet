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

// A plain rectangle: under the words (a box's ground, what is marked), or over them (the caret).
struct Block {
  float x0;
  float y0;
  float x1;
  float y1;
  std::uint32_t colour;
  float radius = 0.0f;
  float edge = 0.0f;  // a frame so thick, and no ground
};

// What is drawn, gathered first: the ground comes before it, and its height is known only then.
struct Sheet {
  std::vector<Block> under;
  std::vector<Block> over;
  std::vector<Line> lines;
  std::vector<Mark> marks;
  float y = 0.0f;

  void add(const Face& face, float px, std::string_view text, float x, float width, std::size_t most,
           std::uint32_t colour) {
    for (std::u32string& l : surfaces::wrap(face, px, surfaces::decode(text), width, most)) {
      lines.push_back({&face, px, x, y, std::move(l), colour});
      y += lh(px);
    }
  }
  // One line that ends at `right`, at `top`; answers its width.
  float ending(const Face& face, float px, std::string_view text, float right, float top, std::uint32_t colour) {
    std::u32string t = surfaces::decode(text);
    const float w = surfaces::measure(face, px, t);
    if (!t.empty()) lines.push_back({&face, px, right - w, top, std::move(t), colour});
    return w;
  }
  void draw(surfaces::Painter& p, float at, float s) const {
    const auto blocks = [&](const std::vector<Block>& all) {
      for (const Block& b : all) {
        if (b.edge > 0.0f) {
          p.round_edge(b.x0, at + b.y0, b.x1, at + b.y1, b.radius, b.edge, b.colour);
        } else if (b.radius > 0.0f) {
          p.round_rect(b.x0, at + b.y0, b.x1, at + b.y1, b.radius, b.colour);
        } else {
          p.rect(b.x0, at + b.y0, b.x1, at + b.y1, b.colour);
        }
      }
    };
    blocks(under);
    for (const Mark& m : marks) sign(p, {m.sign, m.cx, at + m.cy}, s);
    for (const Line& l : lines) p.text(*l.face, l.px, std::round(l.x), std::round(at + l.y), l.text, l.colour);
    blocks(over);
  }
};

const Row* under_way(const proto::steps::View& v) noexcept {
  const auto it = std::find_if(v.rows.begin(), v.rows.end(), [](const Row& r) { return r.sign == Sign::Now; });
  return it != v.rows.end() ? &*it : nullptr;
}

// The note's box: what is asked, then the field with the words so far, what is marked of them, and the caret while the
// keys go into it.
void note_box(Sheet& sheet, const surfaces::Faces& f, const proto::steps::Typing& t, float x, float wide, float s) {
  const float px = kWordsPx * s;
  const float pad = std::round(8.0f * s);
  const float thin = std::max(1.0f, std::round(s));
  sheet.y += std::round(4.0f * s);
  sheet.add(f.names(), kNotePx * s, t.heading, x, wide, kNoteLines, t.live ? surfaces::kNameGold : surfaces::kMuted);
  sheet.y += std::round(4.0f * s);
  const float right = x + std::min(wide, std::round(proto::steps::kNoteEms * px) + 2 * pad);
  const std::vector<NoteRow> rows = note_rows(f.ui, px, t, right - x - 2 * pad);
  const std::size_t caret = caret_row(rows, t.to);
  const std::size_t shown = std::clamp(rows.size(), kBoxLeast, kBoxMost);
  const std::size_t from = caret >= shown ? caret + 1 - shown : 0;
  const float top = sheet.y;
  const float bottom = top + 2 * pad + static_cast<float>(shown) * lh(px);
  const float radius = std::round(4.0f * s);
  sheet.under.push_back({x, top, right, bottom, kBoxGround, radius});
  sheet.under.push_back({x, top, right, bottom, t.live ? surfaces::kNameGold : surfaces::kMuted, radius, thin});
  const auto [first, last] = std::minmax(t.from, t.to);
  float y = top + pad;
  for (std::size_t i = from; i < rows.size() && i < from + shown; ++i, y += lh(px)) {
    const NoteRow& r = rows[i];
    const auto length = static_cast<std::uint32_t>(r.text.size());
    // Where a letter of this line stands in this row, or at the row's nearer end.
    const auto at = [&](std::uint32_t letter) {
      const std::uint32_t n = std::clamp(letter, r.from, r.from + length) - r.from;
      return x + pad + surfaces::measure(f.ui, px, std::u32string_view(r.text).substr(0, n));
    };
    if (first != last && r.line >= first.line && r.line <= last.line) {
      const float a = r.line == first.line ? at(first.letter) : x + pad;
      const float b = r.line == last.line ? at(last.letter) : at(r.from + length) + std::round(4.0f * s);
      if (b > a) sheet.under.push_back({std::round(a), y, std::round(b), y + lh(px), kMarkedGround});
    }
    if (!r.text.empty()) sheet.lines.push_back({&f.ui, px, x + pad, y, r.text, surfaces::kTextInk});
    if (t.live && i == caret) {
      const float c = std::round(at(t.to.letter));
      sheet.over.push_back({c, y, c + std::max(1.0f, std::round(1.5f * s)), y + lh(px), surfaces::kNameGold});
    }
  }
  sheet.y = bottom + std::round(4.0f * s);
}

// What stands under the steps and their keys, in both forms: a question of the round's, lit; the note's box in its
// place while the tester writes; and what a key has just done.
void below(Sheet& sheet, const surfaces::Faces& f, const proto::steps::View& v, float x, float wide, float s) {
  if (v.typing) {
    note_box(sheet, f, *v.typing, x, wide, s);
  } else if (!v.question.empty()) {
    const float pad = std::round(6.0f * s);
    sheet.y += pad;
    const float top = sheet.y;
    const std::size_t at = sheet.under.size();
    sheet.under.push_back({x, top, x + wide, top, kNowGround, std::round(4.0f * s)});
    sheet.y += pad;
    sheet.add(f.names(), kNotePx * s, v.question, x + pad, wide - 2 * pad, kNoteLines, surfaces::kTextInk);
    sheet.y += pad;
    sheet.under[at].y1 = sheet.y;
  }
  sheet.add(f.names(), kNotePx * s, v.said, x, wide, kTitleLines, surfaces::kNameGold);
}

// The keys from the first, as many as `width` holds, on one line; `from` moves past them (one at least).
std::string keys_line(const Face& face, float px, const std::vector<std::string>& keys, std::size_t& from,
                      float width) {
  std::string line;
  for (; from < keys.size(); ++from) {
    const std::string longer = line.empty() ? keys[from] : line + "     " + keys[from];
    if (!line.empty() && surfaces::measure(face, px, surfaces::decode(longer)) > width) break;
    line = longer;
  }
  return line;
}

// The list laid out, with what is left away where the screen is too low for all of it.
struct Room {
  bool rows = true;                  // the steps about the one under way too
  std::size_t words = kWordsLines;   // lines of each of its paragraphs
};
struct List {
  Sheet sheet;
  float band_top = 0.0f;
  float band_bottom = 0.0f;
};

List lay_list(const surfaces::Faces& f, const proto::steps::View& v, const Room& room, float left, float w, float s) {
  const float pad = std::round(kPadPx * s);
  const float gap = std::round(6.0f * s);
  const float indent = std::round(24.0f * s);
  const float x = left + pad;
  const float wide = w - 2 * pad;
  const float right = left + w - pad;
  const float timer_w = std::round(86.0f * s);
  List out;
  Sheet& sheet = out.sheet;
  sheet.y = pad;
  sheet.add(f.names(), kHeadingPx * s, v.heading, x, wide, 1, surfaces::kNameGold);
  sheet.y += gap;
  Span shown = rows_shown(v);
  if (const Row* const now = under_way(v); !room.rows && now != nullptr) {
    shown.from = static_cast<std::size_t>(now - v.rows.data());
    shown.to = shown.from + 1;
  }
  if (shown.from != 0) {
    sheet.add(f.ui, kNotePx * s, std::to_string(shown.from) + " before", x + indent, wide - indent, 1,
              surfaces::kMuted);
    sheet.y += gap;
  }
  for (std::size_t i = shown.from; i < shown.to; ++i) {
    const Row& r = v.rows[i];
    const bool on = r.sign == Sign::Now;
    const float top = sheet.y;
    if (on) out.band_top = top - gap / 2;
    sheet.marks.push_back({r.sign, x + std::round(7.0f * s), top + lh(kTitlePx * s) / 2.0f});
    sheet.add(on ? f.names() : f.ui, kTitlePx * s, r.title, x + indent, wide - indent - timer_w, kTitleLines,
              row_colour(r.sign));
    if (sheet.y == top) sheet.y += lh(kTitlePx * s);  // a row without a title
    (void)sheet.ending(f.ui, kTitlePx * s, r.timer, right, top, on ? surfaces::kNameGold : row_colour(r.sign));
    sheet.add(f.ui, kNotePx * s, r.said, x + indent, wide - indent, 1, row_colour(r.sign));
    if (on) {
      for (const std::string& words : v.words) {
        sheet.add(f.ui, kWordsPx * s, words, x + indent, wide - indent, room.words, surfaces::kTextInk);
      }
      out.band_bottom = sheet.y + gap / 2;
    }
    sheet.y += gap;
  }
  if (shown.to < v.rows.size()) {
    sheet.add(f.ui, kNotePx * s, "and " + std::to_string(v.rows.size() - shown.to) + " more", x + indent,
              wide - indent, 1, surfaces::kMuted);
  }
  sheet.y += gap;
  for (std::size_t from = 0; from < v.keys.size();) {
    sheet.add(f.names(), kNotePx * s, keys_line(f.names(), kNotePx * s, v.keys, from, wide), x, wide, kTitleLines,
              surfaces::kNameGold);
  }
  sheet.add(f.ui, kNotePx * s, v.foot, x, wide, kNoteLines, surfaces::kTextInk);
  if (!v.typing) sheet.add(f.ui, kNotePx * s, v.note, x, wide, kNoteLines, surfaces::kMuted);
  below(sheet, f, v, x, wide, s);
  return out;
}

// Beside the game: the list, at the screen's right, or at its left where the tester has put it. On a low screen the
// other steps go first and then the end of the words: never the keys, nor the note's box.
surfaces::BoxRect paint_list(surfaces::Painter& p, const surfaces::Faces& f, const surfaces::Display& d,
                             const GraceUiPanelDesc& panel, const proto::steps::View& v) {
  const float s = d.content_scale;
  const float w = std::floor(std::min(kWidthPx * s, kWidthShare * d.width));
  const float edge = std::round(kEdgePx * s);
  const float left = v.left ? edge : panel.width - edge - w;
  const float pad = std::round(kPadPx * s);
  const float most = panel.height - edge;
  List list;
  for (const Room& room : {Room{}, Room{false, kWordsLines}, Room{false, 12}, Room{false, 6}, Room{false, 3}}) {
    list = lay_list(f, v, room, left, w, s);
    if (std::ceil(list.sheet.y + pad) <= most) break;
  }
  const float height = std::min(std::ceil(list.sheet.y + pad), most);
  const float radius = std::round(surfaces::kCardRadius * s);
  p.round_rect(left, 0, left + w, height, radius, kGround);
  p.round_edge(left, 0, left + w, height, radius, std::max(1.0f, std::round(s)), surfaces::kBoxRule);
  p.clip(left, 0, left + w, height);  // a list taller than the screen ends at its foot
  if (list.band_bottom > list.band_top) {
    p.rect(left + 1.0f, list.band_top, left + w - 1.0f, list.band_bottom, kNowGround);
  }
  list.sheet.draw(p, 0.0f, s);
  p.clip_all();
  return {left, 0, w, height};
}

// Over the menu: the step under way on the menu's foot. Its first line has the step's name, its time and as many of the
// keys as there is room for; the words follow whole.
surfaces::BoxRect paint_strip(surfaces::Painter& p, const surfaces::Faces& f, const surfaces::Display& d,
                              const GraceUiPanelDesc& panel, const proto::steps::View& v) {
  const float s = d.content_scale;
  const float w = std::floor(std::clamp(d.width - kHintsPx * s, std::min(320.0f * s, d.width), kFootShare * d.width));
  const float left = panel.width - std::round(kFootEdgePx * s) - w;
  const float pad = std::round(8.0f * s);
  const float px = kStripPx * s;
  const float right = left + w - pad;
  const float gap = std::round(18.0f * s);
  const Row* const now = under_way(v);
  Sheet sheet;
  sheet.y = std::round(4.0f * s);
  const float top = sheet.y;
  float free = right;  // where the first line's right part begins
  if (now != nullptr && !now->timer.empty()) {
    free -= sheet.ending(f.ui, px, now->timer, right, top, surfaces::kNameGold) + gap;
  }
  const std::string title = now != nullptr && !now->title.empty() ? v.heading + ": " + now->title : v.heading;
  const float title_w = surfaces::measure(f.names(), px, surfaces::decode(title));
  std::string keys;
  for (const std::string& key : v.keys) {
    const std::string longer = keys.empty() ? key : keys + "     " + key;
    if (left + pad + title_w + gap + surfaces::measure(f.ui, px, surfaces::decode(longer)) > free) break;
    keys = longer;
  }
  if (!keys.empty()) free -= sheet.ending(f.ui, px, keys, free, top, surfaces::kNameGold) + gap;
  sheet.add(f.names(), px, title, left + pad, free - left - pad, 1, surfaces::kTextInk);
  sheet.y = std::max(sheet.y, top + lh(px));
  sheet.add(f.ui, px, v.brief, left + pad, w - 2 * pad, kStripLines, surfaces::kTextInk);
  below(sheet, f, v, left + pad, w - 2 * pad, s);
  const float height = std::max(std::ceil(sheet.y + std::round(4.0f * s)), std::round(kFootPx * s));
  const float at = panel.height - height;
  p.rect(left, at, left + w, panel.height, kStripGround);
  p.rect(left, at, left + w, at + std::max(1.0f, std::round(s)), surfaces::kBoxRule);
  sheet.draw(p, at, s);
  return {left, at, w, height};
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

std::vector<NoteRow> note_rows(const Face& face, float px, const proto::steps::Typing& t, float width) {
  std::vector<NoteRow> out;
  for (std::size_t i = 0; i < t.lines.size(); ++i) {
    const std::u32string text = surfaces::decode(t.lines[i]);
    std::size_t from = 0;
    do {
      // As many letters as the width holds, one at least; broken after its last blank, whose letter stays: every
      // letter stands in a row, or the caret would have no place.
      std::size_t to = from;
      while (to < text.size() &&
             (to == from ||
              surfaces::measure(face, px, std::u32string_view(text).substr(from, to + 1 - from)) <= width)) {
        ++to;
      }
      if (to < text.size()) {
        const std::size_t blank = text.rfind(U' ', to);
        if (blank != std::u32string::npos && blank > from) to = blank + 1;
      }
      out.push_back({text.substr(from, to - from), static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(from)});
      from = to;
    } while (from < text.size());
  }
  if (out.empty()) out.emplace_back();
  return out;
}

std::size_t caret_row(const std::vector<NoteRow>& rows, proto::steps::Place at) noexcept {
  std::size_t found = 0;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (rows[i].line < at.line || (rows[i].line == at.line && rows[i].from <= at.letter)) found = i;
  }
  return found;
}

bool MenuLook::strip(bool open, bool in_front, std::uint64_t now) noexcept {
  if (open || (strip_ && !in_front)) {
    at_ = now;
    hold_ = open ? kTellMs : kBackMs;
    return strip_ = true;
  }
  return strip_ = strip_ && now - at_ < hold_;
}

GraceUiPanelDesc steps_panel(const surfaces::Display& d) noexcept {
  const float s = d.content_scale;
  GraceUiPanelDesc p{};
  p.size = sizeof p;
  p.layer = GRACEUI_LAYER_MODAL;  // over the menu, which a step may ask for; under the notices
  p.anchor = GRACEUI_ANCHOR_TOP_LEFT;  // and the screen's whole width: the list stands at either side
  p.y = std::round(kTopPx * s);
  p.width = std::max(1.0f, std::floor(d.width));
  p.height = std::max(1.0f, std::floor(d.height) - p.y);
  return p;
}

surfaces::BoxRect paint_steps(surfaces::Painter& p, const surfaces::Faces& f, const surfaces::Display& d,
                              const proto::steps::View& v, bool menu) {
  const GraceUiPanelDesc panel = steps_panel(d);
  return menu ? paint_strip(p, f, d, panel, v) : paint_list(p, f, d, panel, v);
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
