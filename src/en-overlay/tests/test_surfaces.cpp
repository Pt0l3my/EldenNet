// The conversation's surfaces (surfaces.hpp), in every build: the model to draw lists in GraceUI's form, the glyph
// layout from an invented glyph table, the fades and PageShown, the toasts' notice keys and the box's input mapping.
#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "en/overlay/surfaces.hpp"

using namespace en::overlay::surfaces;
namespace proto = en::proto;

namespace {

constexpr std::uint64_t kAtlas = 0xA71A5;
constexpr std::uint64_t kWhite = 0x7E01;

// An invented face: every printable ASCII glyph and a few more, 10 px wide at a baked 20 px, its quad 1 to 9 across
// and 2 to 18 down from the pen, on the atlas from u = `u0`; the space has no quad.
struct FakeFace {
  std::vector<GraceUiGlyph> glyphs;
  GraceUiGlyphTable table{};
  explicit FakeFace(bool with_fallback = true, std::uint32_t generation = 1, float u0 = 0.1f) {
    std::vector<char32_t> cps;
    for (char32_t c = 0x20; c < 0x7F; ++c) cps.push_back(c);
    for (const char32_t c : {U'É', U'é', U'—', U'…'}) cps.push_back(c);
    if (with_fallback) cps.push_back(0xFFFD);
    for (const char32_t c : cps) {
      GraceUiGlyph g{};
      g.code_point = c;
      g.advance = 10.0f;
      if (c != U' ') {
        g.x0 = 1;
        g.y0 = 2;
        g.x1 = 9;
        g.y1 = 18;
        g.u0 = u0;
        g.v0 = 0.2f;
        g.u1 = u0 + 0.2f;
        g.v1 = 0.4f;
      }
      glyphs.push_back(g);
    }
    table.size = sizeof table;
    table.generation = generation;
    table.face_id = 16;
    table.glyph_count = static_cast<std::uint32_t>(glyphs.size());
    table.pixel_height = 20.0f;
    table.ascent = 16.0f;
    table.descent = -4.0f;
    table.atlas = kAtlas;
    table.glyphs = glyphs.data();
  }
  Faces faces() const {
    Faces f;  // no italic: the Tarnished's lines upright; no name line's face: the name in the text's
    f.text = Face::of(table);
    f.ui = Face::of(table);
    return f;
  }
};

const Display kHd{1920, 1080, 1.0f, 1.0f};

// GraceUI's checks on a list (graceui.h's submit, D76), as the fake GraceUI makes them.
// The alpha a list's triangles give the centre of pixel (x, y), as a renderer interpolates it: the first triangle that
// holds the point, by its vertices' alphas (0 to 1); 0 where none does.
float alpha_at(const Painter& p, int x, int y) {
  const float px = static_cast<float>(x) + 0.5f;
  const float py = static_cast<float>(y) + 0.5f;
  const auto& v = p.vertices();
  const auto& idx = p.indices();
  for (const GraceUiDrawCommand& c : p.commands()) {
    for (std::uint32_t k = 0; k + 2 < c.index_count; k += 3) {
      const GraceUiDrawVert& a = v[c.vertex_offset + idx[c.index_offset + k]];
      const GraceUiDrawVert& b = v[c.vertex_offset + idx[c.index_offset + k + 1]];
      const GraceUiDrawVert& d = v[c.vertex_offset + idx[c.index_offset + k + 2]];
      const float area = (b.x - a.x) * (d.y - a.y) - (d.x - a.x) * (b.y - a.y);
      if (std::abs(area) < 1e-6f) continue;
      const float wb = ((px - a.x) * (d.y - a.y) - (d.x - a.x) * (py - a.y)) / area;
      const float wd = ((b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y)) / area;
      const float wa = 1.0f - wb - wd;
      if (wa < -1e-4f || wb < -1e-4f || wd < -1e-4f) continue;
      const auto alpha = [](const GraceUiDrawVert& q) { return static_cast<float>(q.colour >> 24) / 255.0f; };
      return wa * alpha(a) + wb * alpha(b) + wd * alpha(d);
    }
  }
  return 0.0f;
}

bool valid(const Painter& p, float w, float h, std::string& why) {
  const GraceUiDrawList l = p.view();
  if (l.command_count == 0 || l.command_count > GRACEUI_DRAW_COMMANDS_MAX) return why = "commands", false;
  if (std::uint64_t{l.vertex_count} * sizeof(GraceUiDrawVert) > GRACEUI_DRAW_VERTEX_BYTES_MAX) {
    return why = "vertices", false;
  }
  for (std::uint32_t i = 0; i < l.command_count; ++i) {
    const GraceUiDrawCommand& c = l.commands[i];
    if (c.vertex_count > 65536 || std::uint64_t{c.vertex_offset} + c.vertex_count > l.vertex_count) {
      return why = "vertex_range", false;
    }
    if (std::uint64_t{c.index_offset} + c.index_count > l.index_count || c.index_count % 3 != 0) {
      return why = "index_range", false;
    }
    for (std::uint32_t k = 0; k < c.index_count; ++k) {
      if (l.indices[c.index_offset + k] >= c.vertex_count) return why = "index", false;
    }
    if (!(c.clip_x0 >= 0 && c.clip_y0 >= 0 && c.clip_x1 <= w && c.clip_y1 <= h && c.clip_x0 <= c.clip_x1 &&
          c.clip_y0 <= c.clip_y1)) {
      return why = "clip", false;
    }
    if (c.texture != kAtlas && c.texture != kWhite) return why = "texture", false;
  }
  return true;
}

proto::PageView speech(std::uint8_t index, std::string text, bool last = false) {
  proto::PageView p;
  p.id = proto::PageId{3, 1, index};
  p.kind = proto::PageKind::Speech;
  p.speaker = "Lantern-Keeper";  // the invented test persona's name, as a fake game would show it
  p.text = std::move(text);
  p.count = static_cast<std::uint8_t>(index + 1);
  p.last = last;
  p.hold_ms = 3000;
  return p;
}

GraceUiEvent key(std::uint32_t vk, bool down, bool repeat = false) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_KEY;
  e.key = vk;
  e.pressed = down ? 1 : 0;
  e.repeat = repeat ? 1 : 0;
  return e;
}

GraceUiEvent character(char32_t c) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_CHARACTER;
  e.code_point = c;
  return e;
}

GraceUiEvent ended(std::uint32_t why) {
  GraceUiEvent e{};
  e.size = sizeof e;
  e.kind = GRACEUI_EVENT_INPUT_ENDED;
  e.why = why;
  return e;
}

}  // namespace

TEST_CASE("surfaces: the panels sit where NPC §10.1 puts them, within the display") {
  const GraceUiPanelDesc page = page_panel(kHd);
  CHECK(page.anchor == GRACEUI_ANCHOR_BOTTOM);
  CHECK(page.layer == GRACEUI_LAYER_HUD);
  CHECK(page.y == doctest::Approx(216));  // the block's bottom at 0.80 H
  CHECK(page.width <= 0.70f * 1920);
  const GraceUiPanelDesc box = box_panel(kHd);
  CHECK(box.layer == GRACEUI_LAYER_PANEL);
  CHECK((box.flags & GRACEUI_PANEL_TAKES_INPUT) != 0);
  // Proposal 0012 §3.1, 0024 §10: 0.35 W, centred, attached to the bottom edge; 6 rows of 28 px, the hints, the input
  // and the names: 10 + 168 + 6 + 22 + 6 + 42 + 6 + 24 + 10.
  CHECK(box.anchor == GRACEUI_ANCHOR_BOTTOM);
  CHECK(box.width == doctest::Approx(672));
  CHECK(box.y == 0);
  CHECK(box_height(6) == doctest::Approx(294));
  CHECK(box.height == doctest::Approx(294));
  const GraceUiPanelDesc hint = hint_panel(kHd);
  CHECK(hint.anchor == GRACEUI_ANCHOR_TOP);
  CHECK(hint.y + 26.0f == doctest::Approx(0.68f * 1080).epsilon(0.002));
  // At 4K and a larger Menu size, the same fractions, the heights by the content scale.
  const Display uhd{3840, 2160, 2.4f, 2.4f};
  CHECK(box_panel(uhd).width == doctest::Approx(1344));
  CHECK(box_panel(uhd).height == doctest::Approx(706));  // 294 × 2.4, rounded up
  CHECK(page_panel(uhd).height > page_panel(kHd).height * 2.3f);
}

TEST_CASE("surfaces: the lower third clear of the box: 16 px above it, or below it with no room above") {
  // Proposal 0012 §3.1.
  const GraceUiPanelDesc page = page_panel(kHd);
  const GraceUiPanelDesc box = box_panel(kHd);
  const GraceUiPanelDesc up = page_clear_of(kHd, page, box);
  CHECK(up.y == doctest::Approx(294 + 16));
  CHECK(up.width == page.width);
  CHECK(up.height == page.height);
  CHECK(up.anchor == page.anchor);
  CHECK(up.layer == page.layer);
  // At 4K and a larger Menu size, the gap by the content scale (16 × 2.4, rounded).
  const Display uhd{3840, 2160, 2.4f, 2.4f};
  CHECK(page_clear_of(uhd, page_panel(uhd), box_panel(uhd)).y == doctest::Approx(706 + 38));
  // Clear of it already: where it was.
  GraceUiPanelDesc low = box;
  low.height = 100;
  CHECK(page_clear_of(kHd, page, low).y == page.y);
  // No room above it (a box near the top, as moving it will allow): 16 px below it.
  GraceUiPanelDesc high = box;
  high.y = 1080 - 294 - 10;
  GraceUiPanelDesc over = page;
  over.y = 800;
  CHECK(page_clear_of(kHd, over, high).y == doctest::Approx(high.y - 16 - page.height));
  // Another anchor: as given.
  GraceUiPanelDesc top = box;
  top.anchor = GRACEUI_ANCHOR_TOP;
  CHECK(page_clear_of(kHd, page, top).y == page.y);
}

TEST_CASE("surfaces: a portrait stands beside the box, on the side with more room") {
  const auto left_of = [](const Display& d, const GraceUiPanelDesc& p) {
    return std::floor((d.width - p.width) * 0.5f) + p.x;
  };
  // The box as it is at first (883 px, centred): the right, 8 px beside it, as high as the box, their feet level.
  const GraceUiPanelDesc box = box_panel(kHd);
  const auto p = portrait_panel(kHd, box);
  REQUIRE(p);
  CHECK(portrait_side(kHd, box) == PortraitSide::Right);
  CHECK(p->width == p->height);
  CHECK(p->height == doctest::Approx(box.height));
  CHECK(left_of(kHd, *p) == doctest::Approx(left_of(kHd, box) + box.width + 8));
  CHECK(p->y == box.y);
  CHECK(p->anchor == GRACEUI_ANCHOR_BOTTOM);
  CHECK(p->layer == GRACEUI_LAYER_PANEL);
  CHECK((p->flags & GRACEUI_PANEL_TAKES_INPUT) == 0);
  // A low box and a high one: never under 240 px nor over 360.
  GraceUiPanelDesc low = box;
  low.height = 120;
  CHECK(portrait_panel(kHd, low)->height == doctest::Approx(240));
  GraceUiPanelDesc high = box;
  high.height = 700;
  CHECK(portrait_panel(kHd, high)->height == doctest::Approx(360));
  // The box moved to the right: the left side, its right edge 8 px before the box. A side given is kept.
  GraceUiPanelDesc right = box;
  right.x = 1920 - box.width - std::floor((1920 - box.width) * 0.5f);
  const auto l = portrait_panel(kHd, right);
  REQUIRE(l);
  CHECK(portrait_side(kHd, right) == PortraitSide::Left);
  CHECK(left_of(kHd, *l) + l->width == doctest::Approx(left_of(kHd, right) - 8));
  CHECK_FALSE(portrait_panel(kHd, right, PortraitSide::Right));  // no room there while it is dragged
  // Little room beside a wide box: narrower, its foot still level, 16 px free at the screen's edge; under 160 px none.
  GraceUiPanelDesc wide = box;
  wide.x = 0;
  wide.width = 1920 - 2 * (200 + 8 + 16);
  const auto n = portrait_panel(kHd, wide);
  REQUIRE(n);
  CHECK(n->width == doctest::Approx(200));
  CHECK(n->height == doctest::Approx(200));
  CHECK(left_of(kHd, *n) + n->width == doctest::Approx(1920 - 16));
  wide.width = 1920 - 2 * (150 + 8 + 16);
  CHECK_FALSE(portrait_panel(kHd, wide));
  // The box near the screen's top: no part of the picture over the edge.
  GraceUiPanelDesc up = low;
  up.y = 1080 - 120;
  CHECK_FALSE(portrait_panel(kHd, up));
  // At 4K and a larger Menu size every size by the content scale (2.4).
  const Display uhd{3840, 2160, 2.4f, 2.4f};
  GraceUiPanelDesc small = box_panel(uhd);
  small.height = 100;
  const auto u = portrait_panel(uhd, small);
  REQUIRE(u);
  CHECK(u->height == doctest::Approx(576));
  // No display yet, and another anchor: none.
  CHECK_FALSE(portrait_panel(Display{}, box));
  GraceUiPanelDesc top = box;
  top.anchor = GRACEUI_ANCHOR_TOP;
  CHECK_FALSE(portrait_panel(kHd, top));
}

TEST_CASE("surfaces: text, decoded, upper-cased and wrapped") {
  CHECK(decode("Kal\xC3\xA9") == U"Kalé");
  CHECK(decode("a\xFF" "b") == U"a�b");                 // a byte that starts nothing
  CHECK(decode("\xE2\x80") == U"��");              // a sequence cut short
  CHECK(decode("\xC0\xAF") == U"��");              // an overlong form
  CHECK(decode("\xED\xA0\x80") == U"���");    // a surrogate
  CHECK(upper("Kal\xC3\xA9 the \xC4\x81") == "KAL\xC3\x89 THE \xC4\x80");
  CHECK(chars("Kal\xC3\xA9") == 4);
  const FakeFace ff;
  const Face f = Face::of(ff.table);
  CHECK(measure(f, 20, U"abc") == doctest::Approx(30));
  CHECK(measure(f, 40, U"abc") == doctest::Approx(60));              // scaled from the baked size
  CHECK(measure(f, 20, U"ab", 0.08f) == doctest::Approx(20 + 2 * 1.6f));  // tracking per glyph
  REQUIRE(f.find(U'一') != nullptr);
  CHECK(f.find(U'一')->code_point == 0xFFFD);  // a glyph the face lacks draws U+FFFD
  const FakeFace bare(false);
  CHECK(Face::of(bare.table).find(U'一')->code_point == U'?');
  // 10 px a glyph at 20 px: a 100 px line holds ten.
  const auto lines = wrap(f, 20, U"the road runs on past the lamp", 100, 3);
  REQUIRE(lines.size() == 3);
  CHECK(lines[0] == U"the road");
  CHECK(lines[1] == U"runs on");
  CHECK(lines[2] == U"past the…");  // "lamp" does not fit: the last line ends in "…"
  CHECK(wrap(f, 20, U"abcdefghijklmnop", 100, 2) == std::vector<std::u32string>{U"abcdefghij", U"klmnop"});
  CHECK(wrap(f, 20, U"", 100, 2).empty());
}

TEST_CASE("surfaces: two characters whose ink would touch stand apart, or are the font's one glyph for both") {
  // The owner, 2026-12-26: "I noticed that the exclamation mark overlaps into letters". GraceUI's measure (D493): at the
  // 20 px of the bake, "f!" needs 4 px more, "fl" has a glyph of its own and 1 px of room without it, that glyph and "e"
  // need 2.
  FakeFace face;
  GraceUiGlyph both = face.glyphs.front();
  both.code_point = 0xFB02;
  both.advance = 16.0f;
  both.x0 = 1;
  both.x1 = 15;
  both.y0 = 2;
  both.y1 = 18;
  both.u0 = 0.7f;
  both.u1 = 0.8f;
  const auto at = std::lower_bound(face.glyphs.begin(), face.glyphs.end(), 0xFB02u,
                                   [](const GraceUiGlyph& g, std::uint32_t c) { return g.code_point < c; });
  face.glyphs.insert(at, both);
  const std::vector<GraceUiPair> pairs = {{U'f', U'!', 4.0f, 0}, {U'f', U'l', 1.0f, 0xFB02}, {0xFB02, U'e', 2.0f, 0}};
  face.table.glyphs = face.glyphs.data();
  face.table.glyph_count = static_cast<std::uint32_t>(face.glyphs.size());
  Face f = Face::of(face.table);
  CHECK(measure(f, 20.0f, U"if!") == 30.0f);  // a GraceUI without the pairs: by the advances alone, as before
  face.table.pairs = pairs.data();
  face.table.pair_count = static_cast<std::uint32_t>(pairs.size());
  f = Face::of(face.table);
  CHECK(measure(f, 20.0f, U"if!") == 34.0f);
  CHECK(measure(f, 40.0f, U"if!") == 68.0f);             // with the text's size
  CHECK(measure(f, 20.0f, U"if!", 0.1f) == 38.0f);       // three times 2 px of tracking, and 2 of the 4 px still wanting
  CHECK(measure(f, 20.0f, U"if!", 0.5f) == 60.0f);       // tracking enough of itself: nothing added, nothing taken
  CHECK(measure(f, 20.0f, U"f f!") == 44.0f);            // only beside each other
  CHECK(measure(f, 20.0f, U"fle") == 28.0f);             // the one glyph, its 2 px before the e, and the e
  CHECK(measure(f, 20.0f, U"fle", 0.05f) == 33.0f);      // with tracking the two by themselves
  // Drawn where they are measured: the same pens, and the one glyph for two characters.
  Painter p;
  p.reset(200, 40, kWhite, 0.5f, 0.5f);
  CHECK(p.text(f, 20.0f, 5.0f, 0.0f, U"if!", kTextInk) == 39.0f);
  REQUIRE(p.vertices().size() == 12);
  CHECK(p.vertices()[8].x == 5.0f + 24.0f + 1.0f);  // the "!": its pen after the f's advance and the room
  p.reset(200, 40, kWhite, 0.5f, 0.5f);
  CHECK(p.text(f, 20.0f, 0.0f, 0.0f, U"fle", kTextInk) == 28.0f);
  REQUIRE(p.vertices().size() == 8);
  CHECK(p.vertices()[0].u == doctest::Approx(0.7f));
  // A line is broken by the same measure: "if! a" is 54 px wide, and 50 without the room.
  CHECK(wrap(f, 20.0f, U"if! a", 52.0f, 3).size() == 2);
  CHECK(wrap(f, 20.0f, U"if! a", 54.0f, 3).size() == 1);
  // The glyph for both missing from the table: the two, with their room.
  const std::vector<GraceUiPair> gone = {{U'f', U'l', 1.0f, 0xFB04}};
  face.table.pairs = gone.data();
  face.table.pair_count = 1;
  CHECK(measure(Face::of(face.table), 20.0f, U"fl") == 21.0f);
}

TEST_CASE("surfaces: a page's draw list, in GraceUI's form, from the glyph table") {
  const FakeFace ff;
  const Faces faces = ff.faces();
  const GraceUiPanelDesc panel = page_panel(kHd);
  Painter p;
  p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(p, faces, kHd, speech(0, "The road runs on past the lamp."), 1.0f);
  std::string why;
  CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
  // The name in upper case and the text, each with its shadow: two quads a glyph that has ink.
  const std::size_t ink = std::string("LANTERN-KEEPER").size() + std::string("Theroadrunsonpastthelamp.").size();
  CHECK(p.glyphs() == 2 * ink);
  CHECK(p.view().atlas_generation == 1);
  for (const GraceUiDrawCommand& c : p.commands()) CHECK(c.texture == kAtlas);
  // At no opacity nothing is drawn; at half, every vertex's alpha is halved.
  Painter none;
  none.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(none, faces, kHd, speech(0, "Hm."), 0.0f);
  CHECK(none.empty());
  Painter half;
  half.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(half, faces, kHd, speech(0, "Hm."), 0.5f);
  CHECK((half.vertices().back().colour >> 24) == 0x80);
  // A card: the name and "…".
  proto::PageView card = speech(0, "");
  card.kind = proto::PageKind::Card;
  Painter c;
  c.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(c, faces, kHd, card, 1.0f);
  CHECK(c.glyphs() == 2 * (std::string("LANTERN-KEEPER").size() + 1));
  // No usable face: nothing at all (the surface waits for GraceUI's warm-up).
  Painter blank;
  blank.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(blank, Faces{}, kHd, speech(0, "Hm."), 1.0f);
  CHECK(blank.empty());
}

TEST_CASE("surfaces: Plain text's name line in its own face, the text in the text's; the text's without one") {
  // O134: with Plain text on at launch the speaker's name is Noto Sans SemiBold's (told here by its place on the atlas,
  // u 0.6), the page's text Noto Sans Regular's; with the serif no name face is registered, and the name is the text's.
  const FakeFace text;
  const FakeFace bold(true, 1, 0.6f);
  const GraceUiPanelDesc panel = page_panel(kHd);
  const auto quads = [](const Painter& p, float u0) {
    std::size_t n = 0;
    for (const GraceUiDrawVert& v : p.vertices()) n += std::abs(v.u - u0) < 1e-6f ? 1 : 0;
    return n / 2;
  };
  const std::size_t name = std::string("LANTERN-KEEPER").size();
  const std::size_t words = std::string("Hm.Thelampburnslow.").size();
  Faces plain = text.faces();
  plain.name = Face::of(bold.table);
  CHECK(&plain.name_line() == &plain.name);
  Painter with;
  with.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(with, plain, kHd, speech(0, "Hm. The lamp burns low."), 1.0f);
  std::string why;
  CHECK_MESSAGE(valid(with, panel.width, panel.height, why), why);
  CHECK(quads(with, 0.6f) == 2 * name);  // each glyph with its shadow
  CHECK(quads(with, 0.1f) == 2 * words);
  const Faces serif = text.faces();
  CHECK(&serif.name_line() == &serif.text);
  Painter without;
  without.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_page(without, serif, kHd, speech(0, "Hm. The lamp burns low."), 1.0f);
  CHECK(quads(without, 0.6f) == 0);
  CHECK(quads(without, 0.1f) == 2 * (name + words));
}

TEST_CASE("surfaces: the type at connect: Plain text only with GraceUI's cap and its 1 (O134, D268)") {
  CHECK(type_at_connect(true, 1) == Type::Plain);
  CHECK(type_at_connect(true, 0) == Type::Serif);
  CHECK(type_at_connect(false, 1) == Type::Serif);  // an older GraceUI: what EldenNet set, whatever it is
  CHECK(type_at_connect(false, 0) == Type::Serif);
  CHECK(type_at_connect(true, 2) == Type::Serif);   // nothing GraceUI writes: 1 or 0 alone
  CHECK(std::string(to_string(Type::Serif)) == "serif");
  CHECK(std::string(to_string(Type::Plain)) == "plain");
}

TEST_CASE("surfaces: each type's faces: the serif's files, or Plain text's Noto Sans Regular and SemiBold") {
  const auto listed = [](Type t) {
    std::vector<std::string> out;
    for (const FaceFile& f : faces_of(t)) {
      out.push_back(std::to_string(static_cast<int>(f.role)) + " " + std::string(f.file) + " " +
                    std::to_string(static_cast<int>(f.px)));
    }
    return out;
  };
  // Roles: 0 the text, 1 the ui, 2 the italic, 3 the name line, 4 the box's names (proposal 0012 §3.2, in both types),
  // 5 the text again for Floating Text's larger sizes (O257), 6 and 7 Floating Text in bold at the same two.
  CHECK(listed(Type::Serif) == std::vector<std::string>{"0 fonts\\EBGaramond-Regular.ttf 30",
                                                        "5 fonts\\EBGaramond-Regular.ttf 52",
                                                        "1 fonts\\NotoSans-Regular.ttf 18",
                                                        "2 fonts\\EBGaramond-Italic.ttf 30",
                                                        "4 fonts\\NotoSans-SemiBold.ttf 17",
                                                        "6 fonts\\EBGaramond-SemiBold.ttf 30",
                                                        "7 fonts\\EBGaramond-SemiBold.ttf 52"});
  CHECK(listed(Type::Plain) == std::vector<std::string>{"0 fonts\\NotoSans-Regular.ttf 30",
                                                        "5 fonts\\NotoSans-Regular.ttf 52",
                                                        "1 fonts\\NotoSans-Regular.ttf 18",
                                                        "3 fonts\\NotoSans-SemiBold.ttf 20",
                                                        "4 fonts\\NotoSans-SemiBold.ttf 17",
                                                        "6 fonts\\NotoSans-SemiBold.ttf 30",
                                                        "7 fonts\\NotoSans-SemiBold.ttf 52"});
  // Neither carries the other's faces (O134: nobody bakes both sets): the serif's one Noto Sans SemiBold is the box's names', in
  // both types; and each stays within EldenNet's eight (D139).
  for (const FaceFile& f : faces_of(Type::Plain)) CHECK(f.file.find("Garamond") == std::string_view::npos);
  for (const FaceFile& f : faces_of(Type::Serif)) {
    CHECK((f.file.find("NotoSans-SemiBold") == std::string_view::npos || f.role == Role::Label));
  }
  CHECK(faces_of(Type::Serif).size() <= GRACEUI_FACES_ELDENNET);
  CHECK(faces_of(Type::Plain).size() <= GRACEUI_FACES_ELDENNET);
  CHECK(face_name("fonts\\NotoSans-SemiBold.ttf") == "NotoSans-SemiBold");
  CHECK(face_name("EBGaramond-Italic.ttf") == "EBGaramond-Italic");
  CHECK(face_name("fonts/NotoSans-Regular") == "NotoSans-Regular");
}

TEST_CASE("surfaces: the box: history, input, selection and the caret, scrolled to show it") {
  const FakeFace ff;
  const Faces faces = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.conv = 3;
  box.state = proto::ConvState::Open;
  box.partner = "Lantern-Keeper";
  box.heard_by = {"Lantern-Keeper"};
  box.history = {{proto::HistoryLine::Who::Tarnished, "", "Good evening.", false},
                 {proto::HistoryLine::Who::Npc, "Lantern-Keeper", "Hm. Evening.", false},
                 {proto::HistoryLine::Who::Tarnished, "", "And the lamp?", true}};
  const std::string text = "Where does it go";
  EditView edit{text, text.size(), 6, 10};
  float scroll = 0;
  HistoryView view;
  Painter p;
  p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  const Caret caret = paint_box(p, faces, kHd, BoxStyle{}, box, edit, nullptr, 0, scroll, view);
  std::string why;
  CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
  CHECK(scroll == 0);  // the line fits
  CHECK(caret.height > 0);
  // The caret after the last glyph: the field's left, its inner pad, 16 glyphs of 24 px (12 px each), a pixel clear.
  CHECK(caret.x == doctest::Approx(10 + 6 + 16 * 12 + 1).epsilon(0.01));
  bool white = false;
  bool atlas = false;
  for (const GraceUiDrawCommand& c : p.commands()) {
    white = white || c.texture == kWhite;
    atlas = atlas || c.texture == kAtlas;
  }
  CHECK(white);
  CHECK(atlas);
  // A line longer than the field scrolls so the caret stays inside; Home scrolls back.
  const std::string longer(120, 'x');
  EditView end{longer, longer.size(), longer.size(), longer.size()};
  Painter q;
  q.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  const Caret far = paint_box(q, faces, kHd, BoxStyle{}, box, end, nullptr, 0, scroll, view);
  CHECK(scroll > 0);
  CHECK(far.x <= panel.width - 10);
  CHECK(far.x >= 10);
  CHECK_MESSAGE(valid(q, panel.width, panel.height, why), why);
  EditView home{longer, 0, 0, 0};
  Painter r;
  r.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  const Caret back = paint_box(r, faces, kHd, BoxStyle{}, box, home, nullptr, 0, scroll, view);
  CHECK(scroll == 0);
  CHECK(back.x == doctest::Approx(16));
  // The strip alone (subtitles off, the box hidden by danger): no input, no caret; a strip page joins its lines.
  box.view = proto::BoxView::Strip;
  proto::PageView strip = speech(0, "Hm.");
  strip.surface = proto::Surface::HistoryStrip;
  Painter st;
  st.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  const Caret none = paint_box(st, faces, kHd, BoxStyle{}, box, edit, &strip, 1.0f, scroll, view);
  CHECK(none.height == 0);
  CHECK_MESSAGE(valid(st, panel.width, panel.height, why), why);
  // The playthrough's 200 lines, each far longer than a row: still within GraceUI's bounds, at every scale, scrolled
  // to the latest or to the earliest.
  box.view = proto::BoxView::Open;
  box.history.assign(200, proto::HistoryLine{proto::HistoryLine::Who::Npc, "Lantern-Keeper", std::string(230, 'w'),
                                             false});
  for (const Display& d : {kHd, Display{3840, 2160, 2.4f, 2.4f}, Display{1280, 720, 0.6f, 0.6f}}) {
    const GraceUiPanelDesc bp = box_panel(d);
    for (const long rows : {0L, 100000L}) {
      HistoryView v;
      Painter big;
      big.reset(bp.width, bp.height, kWhite, 0.5f, 0.5f);
      (void)paint_box(big, faces, d, BoxStyle{}, box, edit, nullptr, 0, scroll, v);
      v.by(rows);
      big.reset(bp.width, bp.height, kWhite, 0.5f, 0.5f);
      (void)paint_box(big, faces, d, BoxStyle{}, box, edit, nullptr, 0, scroll, v);
      CHECK_MESSAGE(valid(big, bp.width, bp.height, why), why);
      CHECK(v.back == (rows == 0 ? 0 : v.total - v.shown));
      CHECK(v.total > 200);  // each line wrapped to rows of its own
    }
  }
}

namespace {

// The quads drawn from a face, told by its place on the atlas: two of a quad's four vertices carry its u0.
std::size_t quads_of(const Painter& p, float u0) {
  std::size_t n = 0;
  for (const GraceUiDrawVert& v : p.vertices()) n += std::abs(v.u - u0) < 1e-6f ? 1 : 0;
  return n / 2;
}

// Four faces each on its own place: the text's words (u 0.1), the Tarnished's italic (0.35), the names' SemiBold
// (0.6) and the ui's times, arrows, hints and notes (0.83); each quad spans 0.2 of u, so no two share a u.
struct FourFaces {
  FakeFace text, italic{true, 1, 0.35f}, label{true, 1, 0.6f}, ui{true, 1, 0.83f};
  Faces faces() const {
    Faces f;
    f.text = Face::of(text.table);
    f.italic = Face::of(italic.table);
    f.label = Face::of(label.table);
    f.ui = Face::of(ui.table);
    return f;
  }
};

proto::HistoryLine said(proto::HistoryLine::Who who, std::string speaker, std::string text) {
  return proto::HistoryLine{who, std::move(speaker), std::move(text), false};
}

}  // namespace

TEST_CASE("surfaces: small words are drawn with the face's cut nearest to their size, and measured as ever") {
  // Cuts at 0.7, 0.5 and 0.35 of a face of 20 px, each at its own place in the atlas.
  const FakeFace whole;
  const auto cut = [](float share, float u0) {
    FakeFace f(true, 1, u0);
    f.table.pixel_height *= share;
    for (GraceUiGlyph& g : f.glyphs) {
      for (float* v : {&g.advance, &g.x0, &g.y0, &g.x1, &g.y1}) *v *= share;
    }
    return f;
  };
  const std::array<FakeFace, 3> cuts = {cut(0.7f, 0.3f), cut(0.5f, 0.5f), cut(0.35f, 0.7f)};
  const Face bare = Face::of(whole.table);
  Face face = bare;
  for (std::size_t i = 0; i < cuts.size(); ++i) {
    GraceUiGlyphTable t = cuts[i].table;
    t.glyphs = cuts[i].glyphs.data();
    face = face.with_smaller(i, t);
  }
  const auto drawn = [&](const Face& f, float px) {
    Painter p;
    p.reset(400, 60, kWhite, 0.5f, 0.5f);
    const float end = p.text(f, px, 3, 5, U"Esc li", kTextInk);
    const GraceUiDrawList l = p.view();
    std::vector<GraceUiDrawVert> v(l.vertices, l.vertices + l.vertex_count);
    return std::pair(end, v);
  };
  for (const auto& [px, u] : {std::pair(30.0f, 0.1f),
                              {20.0f, 0.1f},
                              {17.5f, 0.1f},
                              {15.0f, 0.3f},
                              {12.5f, 0.3f},
                              {11.0f, 0.5f},
                              {9.0f, 0.5f},
                              {8.0f, 0.7f},
                              {4.0f, 0.7f}}) {
    CAPTURE(px);
    const auto [end, with] = drawn(face, px);
    const auto [as_ever, without] = drawn(bare, px);
    CHECK(end == as_ever);
    REQUIRE(with.size() == without.size());
    REQUIRE(!with.empty());
    for (std::size_t i = 0; i < with.size(); ++i) {  // the same places, another part of the atlas
      CHECK(with[i].x == doctest::Approx(without[i].x));
      CHECK(with[i].y == doctest::Approx(without[i].y));
    }
    CHECK(with.front().u == doctest::Approx(u));
  }
  // Another atlas's or generation's, or a larger one, is no cut of this face; edges are drawn as they are.
  GraceUiGlyphTable other = cuts[0].table;
  other.glyphs = cuts[0].glyphs.data();
  other.generation = 2;
  CHECK(bare.with_smaller(0, other).smaller[0].glyphs.empty());
  other.generation = 1;
  other.pixel_height = 21;
  CHECK(bare.with_smaller(0, other).smaller[0].glyphs.empty());
  CHECK(bare.with_smaller(Face::kCuts, cuts[0].table).smaller[0].glyphs.empty());
  CHECK(face.edge().smaller[0].glyphs.empty());
}

TEST_CASE(
    "surfaces: the input row's two buttons at every size: in their row, side by side, the sign inside its button") {
  // At 32 px and above as proposal 0012 §3.3 has them; 18 px with no frame where a frame would leave the sign no room.
  CHECK(box_button(1.0f).side == 32.0f);
  CHECK(box_button(1.0f).framed);
  CHECK(box_button(2.0f).unit == 2.0f);
  CHECK(box_button(0.75f).side == 24.0f);
  CHECK(box_button(0.75f).framed);
  CHECK_FALSE(box_button(0.42f).framed);
  const FourFaces ff;
  const Faces f = ff.faces();
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "A";
  box.heard_by = {"A"};
  BoxStyle away;
  away.attach_x = AttachX::Left;
  float scroll = 0;
  HistoryView view;
  for (int i = 25; i <= 300; i += 5) {
    const float u = static_cast<float>(i) / 100.0f;
    CAPTURE(u);
    const BoxButton b = box_button(u);
    CHECK(b.side >= 1.0f);
    CHECK(b.side <= kInputRowPx * u);
    CHECK(b.side == std::round(b.side));
    CHECK(16.0f * b.unit + (b.framed ? 6.0f : 0.0f) <= b.side);
    const Display d{1920.0f * u, 1080.0f * u, u, 1.0f};
    const GraceUiPanelDesc panel = box_panel(d, away);
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    HitMap hits;
    (void)paint_box(p, f, d, away, box, EditView{}, nullptr, 0, scroll, view, Addressing{}, &hits);
    std::string why;
    CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
    const Hit gear = *hits.find(HitKind::Gear);
    const Hit reset = *hits.find(HitKind::Reset);
    const Hit input = *hits.find(HitKind::Input);
    CHECK(gear.x1 - gear.x0 == doctest::Approx(b.side));
    CHECK(reset.x1 - reset.x0 == doctest::Approx(b.side));
    CHECK(reset.x1 < gear.x0);
    CHECK(input.x1 < reset.x0);
  }
}

TEST_CASE("surfaces: the box's rows: the time, the speaker and listener in SemiBold, the words; the session's rule") {
  // Proposal 0012 §3.2. The strip view alone, so only the rows draw glyphs.
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Strip;
  proto::HistoryLine you = said(Who::Tarnished, "", "Good evening.");
  you.to = Who::Npc;
  you.listener = "Lantern-Keeper";
  you.time = proto::Clock{18, 5};
  proto::HistoryLine npc = said(Who::Npc, "Lantern-Keeper", "Hm.");
  npc.to = Who::Tarnished;
  npc.time = proto::Clock{18, 6};
  box.history = {you, npc};
  float scroll = 0;
  HistoryView view;
  Painter p;
  p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(p, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  std::string why;
  CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
  // "18:05" and "18:06" and the two arrows (the fake face lacks "›": its U+FFFD) in the ui's face; "You", the
  // listener, the speaker and "You" again in SemiBold; the words in the text's and the italic.
  CHECK(quads_of(p, 0.83f) == 5 + 5 + 2);
  CHECK(quads_of(p, 0.6f) == std::string("YouLantern-KeeperLantern-KeeperYou").size());
  CHECK(quads_of(p, 0.35f) == std::string("Goodevening.").size());
  CHECK(quads_of(p, 0.1f) == std::string("Hm.").size());
  CHECK(view.total == 2);
  CHECK(view.back == 0);
  // A line with no time (one from before the game's clock was read) leaves its column empty; a line with no listener
  // has no arrow.
  box.history = {said(Who::Npc, "Lantern-Keeper", "Hm.")};
  Painter bare;
  bare.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(bare, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(quads_of(bare, 0.83f) == 0);
  CHECK(quads_of(bare, 0.6f) == std::string("Lantern-Keeper").size());
  // Earlier sessions' lines, then this session's: the "THIS SESSION" rule between them, a row of its own; with only
  // earlier lines, the rule closes them.
  proto::HistoryLine before = said(Who::Npc, "Lantern-Keeper", "Hm.");
  before.earlier = true;
  box.history = {before, said(Who::Npc, "Lantern-Keeper", "Again.")};
  Painter ruled;
  ruled.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(ruled, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(quads_of(ruled, 0.83f) == std::string("THISSESSION").size());
  CHECK(view.total == 3);
  box.history = {before};
  Painter closing;
  closing.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(closing, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(view.total == 2);
  box.history = {said(Who::Npc, "Lantern-Keeper", "Again.")};
  Painter none;
  none.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(none, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(view.total == 1);  // this session alone: no rule
  // A line wraps under its names, within the words' column.
  box.history = {said(Who::Npc, "Lantern-Keeper", std::string(150, 'w'))};
  Painter wrapped;
  wrapped.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(wrapped, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(view.total > 1);
  CHECK(quads_of(wrapped, 0.1f) == 150);
}

TEST_CASE("surfaces: the box's scrolling: by a page, held where it is as lines come, back to the latest") {
  // Proposal 0012 §3.4. Twenty one-row lines, the newest six "n", the older "ooo": the words drawn tell the rows shown.
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "A";
  box.heard_by = {"A"};
  for (int i = 0; i < 14; ++i) box.history.push_back(said(Who::Npc, "A", "ooo"));
  for (int i = 0; i < 6; ++i) box.history.push_back(said(Who::Npc, "A", "n"));
  float scroll = 0;
  HistoryView view;
  const auto paint = [&](Painter& p) {
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    (void)paint_box(p, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  };
  Painter latest;
  paint(latest);
  CHECK(view.total == 20);
  CHECK(view.shown == 6);
  CHECK(view.back == 0);
  CHECK(quads_of(latest, 0.1f) == 6);  // the newest six
  // A page back: the rows shown less one, so one row stays in sight.
  view.page(1);
  CHECK(view.back == 5);
  Painter earlier;
  paint(earlier);
  CHECK(quads_of(earlier, 0.1f) == 5 * 3 + 1);
  // "Latest ▾" while scrolled back: the word in the ui's face, the triangle drawn (no face we ship has "▾", and no
  // U+FFFD box takes its place).
  CHECK(quads_of(earlier, 0.83f) == quads_of(latest, 0.83f) + std::string("Latest").size());
  std::string why;
  CHECK_MESSAGE(valid(earlier, panel.width, panel.height, why), why);
  // Lines that come while scrolled back leave the view where it is.
  box.history.push_back(said(Who::Npc, "A", "n"));
  box.history.push_back(said(Who::Npc, "A", "n"));
  Painter held;
  paint(held);
  CHECK(view.back == 7);
  CHECK(quads_of(held, 0.1f) == 5 * 3 + 1);
  // As far back as it goes, and no further; a row at a time; then the latest again.
  view.by(1000);
  CHECK(view.back == 16);
  view.by(-1);
  CHECK(view.back == 15);
  view.page(-1);
  CHECK(view.back == 10);
  view.latest();
  Painter again;
  paint(again);
  CHECK(view.back == 0);
  CHECK(quads_of(again, 0.1f) == 6);
  CHECK(quads_of(again, 0.83f) == quads_of(latest, 0.83f));
  // A history that fits draws no thumb and cannot scroll.
  box.history.resize(3);
  Painter small;
  paint(small);
  view.page(1);
  CHECK(view.back == 0);
}

TEST_CASE("surfaces: the box's foot: the names in hearing, the partner first in SemiBold; \"+N more\"; the "
          "placeholder") {
  // Proposal 0012 §3.2 and part (h). An open box with no history: the hints, the input and the foot draw alone.
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "Lantern-Keeper";
  box.heard_by = {"Lantern-Keeper", "Rook", "Moth"};
  float scroll = 0;
  HistoryView view;
  Painter p;
  p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(p, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  std::string why;
  CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
  const std::size_t hints = std::string("EnterSendEscClosePgUpEarlier").size();
  CHECK(quads_of(p, 0.6f) == std::string("Lantern-Keeper").size());  // the partner, in SemiBold
  CHECK(quads_of(p, 0.83f) == hints + std::string("RookMoth").size() + 2);  // two middle dots, each the fake's U+FFFD
  // The placeholder in the italic: whom the line goes to.
  CHECK(quads_of(p, 0.35f) == std::u32string(U"SpeaktoLantern-Keeper…").size());
  // The partner out of hearing: the others alone, none in SemiBold.
  box.heard_by = {"Rook", "Moth"};
  Painter others;
  others.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(others, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(quads_of(others, 0.6f) == 0);
  CHECK(quads_of(others, 0.83f) == hints + std::string("RookMoth").size() + 1);
  // More names than the row holds: as many as fit, then "+N more" for the rest.
  box.heard_by = {"Lantern-Keeper"};
  for (int i = 0; i < 29; ++i) box.heard_by.push_back("Watcher");
  Painter crowd;
  crowd.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(crowd, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK_MESSAGE(valid(crowd, panel.width, panel.height, why), why);
  // At 15 px the fake's glyphs are 7.5 px: the partner and six watchers fit in the 646 px row, then "+23 more".
  CHECK(quads_of(crowd, 0.83f) == hints + 6 * (1 + 7) + 1 + std::string("+23more").size());
  // No one in hearing: no names, and the placeholder says so.
  box.heard_by.clear();
  Painter alone;
  alone.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(alone, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(quads_of(alone, 0.6f) == 0);
  CHECK(quads_of(alone, 0.83f) == hints);
  CHECK(quads_of(alone, 0.35f) == std::string("Noonehearsyou").size());
  // Typed text replaces the placeholder, in the text's face.
  const std::string typed = "Hello";
  Painter typing;
  typing.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  (void)paint_box(typing, f, kHd, BoxStyle{}, box, EditView{typed, typed.size(), 0, 0}, nullptr, 0, scroll, view);
  CHECK(quads_of(typing, 0.35f) == 0);
  CHECK(quads_of(typing, 0.1f) == typed.size());
}

TEST_CASE("surfaces: the Tarnished's lines in the italic face, the NPCs' upright; upright alone with no italic") {
  // NPC §10.1: the history's player lines italic. The italic's glyphs are told by their place on the atlas (u 0.6).
  const FakeFace serif;
  const FakeFace italic(true, 1, 0.6f);
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Strip;  // the strip alone: no hints, no input, only the history's glyphs
  box.conv = 3;
  box.history = {{proto::HistoryLine::Who::Tarnished, "", "Good evening.", false},
                 {proto::HistoryLine::Who::Npc, "Lantern-Keeper", "Hm.", false},
                 {proto::HistoryLine::Who::Tarnished, "", "And the lamp?", true}};
  const std::size_t tarnished = std::string("Goodevening.").size() + std::string("Andthelamp?(waiting)").size();
  // The NPC's words, and every name: with no SemiBold registered, the names are the ui's, here the text's own table.
  const std::size_t npc = std::string("YouLantern-KeeperHm.You").size();
  // The glyph quads drawn from each face: two of a quad's four vertices carry its u0.
  const auto quads = [](const Painter& p, float u0) {
    std::size_t n = 0;
    for (const GraceUiDrawVert& v : p.vertices()) n += std::abs(v.u - u0) < 1e-6f ? 1 : 0;
    return n / 2;
  };
  float scroll = 0;
  HistoryView view;
  Painter with;
  with.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  Faces f = serif.faces();
  f.italic = Face::of(italic.table);
  CHECK(&f.tarnished() == &f.italic);
  (void)paint_box(with, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  std::string why;
  CHECK_MESSAGE(valid(with, panel.width, panel.height, why), why);
  CHECK(quads(with, 0.6f) == tarnished);
  CHECK(quads(with, 0.1f) == npc);
  // No italic (GraceUI below 0.2.36): the same lines, every one from the serif.
  Painter without;
  without.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  const Faces upright = serif.faces();
  CHECK(&upright.tarnished() == &upright.text);
  (void)paint_box(without, upright, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
  CHECK(quads(without, 0.6f) == 0);
  CHECK(quads(without, 0.1f) == tarnished + npc);
}

TEST_CASE("surfaces: rounded corners: the corner's pixels faded, the sides' as rect() and edge() draw them") {
  // GraceUI's token radius.card (4 px at a content scale of 1), on the white texel; the probe reads pixels' centres.
  Painter fill;
  fill.reset(40, 20, kWhite, 0.5f, 0.5f);
  fill.round_rect(0, 0, 40, 20, 4, rgba(0, 0, 0, 0xFF));
  std::string why;
  CHECK_MESSAGE(valid(fill, 40, 20, why), why);
  REQUIRE(fill.commands().size() == 1);
  CHECK(fill.commands()[0].texture == kWhite);
  for (const GraceUiDrawVert& v : fill.vertices()) CHECK((v.u == 0.5f && v.v == 0.5f));
  CHECK(alpha_at(fill, 20, 10) == doctest::Approx(1));  // inside
  CHECK(alpha_at(fill, 20, 0) == doctest::Approx(1));   // the top side's row, whole as rect()'s
  CHECK(alpha_at(fill, 0, 10) == doctest::Approx(1));   // the left side's column
  CHECK(alpha_at(fill, 39, 19) == doctest::Approx(0));  // the corner's own pixel, outside the arc
  CHECK(alpha_at(fill, 0, 0) == doctest::Approx(0));
  const float near = alpha_at(fill, 0, 1);              // beside it, on the arc's fringe: partly covered
  CHECK(near > 0.05f);
  CHECK(near < 0.6f);
  CHECK(alpha_at(fill, 1, 1) > 0.5f);
  CHECK(alpha_at(fill, 3, 3) == doctest::Approx(1));
  // The frame: one pixel wide along the sides, as edge(); hollow inside; the corner faded likewise.
  Painter frame;
  frame.reset(40, 20, kWhite, 0.5f, 0.5f);
  frame.round_edge(0, 0, 40, 20, 4, 1, rgba(0xC8, 0xB2, 0x7A, 0xFF));
  CHECK_MESSAGE(valid(frame, 40, 20, why), why);
  CHECK(alpha_at(frame, 20, 0) == doctest::Approx(1));
  CHECK(alpha_at(frame, 20, 1) == doctest::Approx(0));
  CHECK(alpha_at(frame, 39, 10) == doctest::Approx(1));
  CHECK(alpha_at(frame, 38, 10) == doctest::Approx(0));
  CHECK(alpha_at(frame, 20, 10) == doctest::Approx(0));
  CHECK(alpha_at(frame, 0, 0) == doctest::Approx(0));
  CHECK(alpha_at(frame, 1, 1) > 0.5f);
  // A radius under half a pixel: rect() and edge() themselves.
  Painter square;
  square.reset(40, 20, kWhite, 0.5f, 0.5f);
  square.round_rect(0, 0, 40, 20, 0.25f, rgba(0, 0, 0, 0xFF));
  CHECK(square.vertices().size() == 4);
  square.round_edge(0, 0, 40, 20, 0, 1, rgba(0, 0, 0, 0xFF));
  CHECK(square.vertices().size() == 4 + 16);
  // The box: its ground and frame rounded with the card's radius; its list within GraceUI's bounds at every scale.
  for (const Display& d : {kHd, Display{3840, 2160, 2.4f, 2.4f}, Display{1280, 720, 0.6f, 0.6f}}) {
    const FakeFace ff;
    const GraceUiPanelDesc panel = box_panel(d);
    proto::ChatBox box;
    box.view = proto::BoxView::Open;
    box.partner = "Lantern-Keeper";
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    float scroll = 0;
    HistoryView view;
    (void)paint_box(p, ff.faces(), d, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
    CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
    const float side = alpha_at(p, static_cast<int>(panel.width / 2), 0);  // the ground's #0B0A08 at 0.80
    CHECK(side > 0.6f);
    CHECK(alpha_at(p, 0, 0) < side);  // the corner faded (at 1080 lines and above, not drawn at all)
    if (d.content_scale >= 1.0f) CHECK(alpha_at(p, 0, 0) == doctest::Approx(0));
  }
}

TEST_CASE("surfaces: the hint, its key boxed, and the marker") {
  const FakeFace ff;
  const GraceUiPanelDesc panel = hint_panel(kHd);
  proto::TalkHint hint{proto::HintVerb::Speak, "Lantern-Keeper", proto::ChrHandle{0x500}};
  Painter p;
  p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_hint(p, ff.faces(), kHd, {hint, "T", {}, false});
  std::string why;
  CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
  // "T", "Speak", the dash and the name: their glyphs with ink.
  CHECK(p.glyphs() == 1 + 5 + 1 + std::string("Lantern-Keeper").size());
  // Somebody with a menu of their own: its key beside it, and what it does. None unbound.
  for (const bool up : {false, true}) {
    Painter both;
    both.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    paint_hint(both, ff.faces(), kHd, {hint, "T", {"N", up}, false});
    CHECK_MESSAGE(valid(both, panel.width, panel.height, why), why);
    CHECK(both.glyphs() == p.glyphs() + 1 + std::string("Showmenu").size());  // as many letters as "Hide menu"
    Painter unbound;
    unbound.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    paint_hint(unbound, ff.faces(), kHd, {hint, "T", {"", up}, false});
    CHECK(unbound.glyphs() == p.glyphs());
  }
  // While the mouse is ours, what its right button does (the owner, 2027-01-02): behind the rest, by itself with the
  // box open, and not at all where a name leaves no room.
  const std::size_t looks = std::string("RightmousebuttonHoldtoturnthecamera").size();
  const auto with_looks = [&](const std::optional<proto::TalkHint>& talk) {
    Painter l;
    l.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    paint_hint(l, ff.faces(), kHd, {talk, "T", {}, true});
    CHECK_MESSAGE(valid(l, panel.width, panel.height, why), why);
    return l.glyphs();
  };
  CHECK(with_looks(hint) == p.glyphs() + looks);
  CHECK(with_looks({}) == looks);
  proto::TalkHint long_name = hint;
  long_name.name = std::string(70, 'o');
  CHECK(with_looks(long_name) == 1 + 5 + 1 + 70);
  hint.verb = proto::HintVerb::Next;
  Painter n;
  n.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_hint(n, ff.faces(), kHd, {hint, "T", {"N", false}, false});
  CHECK(n.glyphs() == std::string("SpeaktoLantern-Keepernext").size());  // no key for "Speak to … next"
  hint.verb = proto::HintVerb::CallOut;
  hint.name = "Castle soldier";
  Painter c;
  c.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
  paint_hint(c, ff.faces(), kHd, {hint, "T", {}, false});
  CHECK_MESSAGE(valid(c, panel.width, panel.height, why), why);
  CHECK(c.glyphs() == 1 + std::string("Callout").size() + 1 + std::string("Castlesoldier").size());
}

TEST_CASE("surfaces: a call-out's box: at the foot of the panel, 0.36 of the screen wide, the input alone to click") {
  for (const Display& d : {kHd, Display{3840, 2160, 2.4f, 2.4f}, Display{1280, 720, 0.6f, 0.6f}}) {
    const FakeFace ff;
    const GraceUiPanelDesc panel = box_panel(d);
    proto::ChatBox box;
    box.view = proto::BoxView::Open;
    box.callout = true;
    box.partner = "Castle soldier";
    box.heard_by = {"Castle soldier"};
    box.max_chars = proto::kCalloutMaxChars;
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    float scroll = 0;
    HistoryView view;
    HitMap hits;
    EditView edit;
    edit.text = "Who holds this gate?";
    edit.cursor = edit.select_start = edit.select_end = edit.text.size();
    std::string why;
    const Caret caret = paint_box(p, ff.faces(), d, BoxStyle{}, box, edit, nullptr, 0, scroll, view, {}, &hits);
    CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
    const float w = std::round(kCalloutWidth * d.width);
    const float h = std::round(callout_height() * d.content_scale);
    const int mid = static_cast<int>(panel.width / 2);
    const float top = static_cast<float>(panel.height) - h;
    CHECK(alpha_at(p, mid, static_cast<int>(top) - 2) == doctest::Approx(0));  // nothing above it: no history
    CHECK(alpha_at(p, mid, static_cast<int>(top)) > 0.6f);
    CHECK(alpha_at(p, static_cast<int>((panel.width - w) / 2) - 3, static_cast<int>(panel.height) - 20) ==
          doctest::Approx(0));  // and nothing beside it
    REQUIRE(hits.find(HitKind::Input));
    for (const HitKind k : {HitKind::Gear, HitKind::Reset, HitKind::Hint, HitKind::Foot, HitKind::Speaker}) {
      CHECK_FALSE(hits.find(k));
    }
    const Hit input = *hits.find(HitKind::Input);
    CHECK(caret.x > input.x0);
    CHECK(caret.x < input.x1);
    CHECK(caret.y > input.y0);
    CHECK(caret.y + caret.height <= input.y1);
    // A label past the row's room is cut short of the caption, never over it.
    box.partner = std::string(200, 'm');
    Painter q;
    q.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    (void)paint_box(q, ff.faces(), d, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view, {}, &hits);
    CHECK_MESSAGE(valid(q, panel.width, panel.height, why), why);
  }
}

TEST_CASE("surfaces: the lower third's fades, and PageShown on the first submitted frame") {
  LowerThird lt;
  CHECK(lt.empty(0));
  lt.update(speech(0, "Hm."), 1000);
  auto f = lt.frame(1000);
  REQUIRE(f.size() == 1);
  CHECK(f[0].alpha > 0);  // the first frame is never transparent
  CHECK(f[0].alpha < 1);
  CHECK(lt.moving(1000));
  const auto shown = lt.submitted(1040);
  REQUIRE(shown);
  CHECK(shown->page == proto::PageId{3, 1, 0});
  CHECK(shown->t_ms == 1040);
  CHECK_FALSE(lt.submitted(1140));  // once
  CHECK(lt.frame(1200)[0].alpha == doctest::Approx(1.0f));
  CHECK_FALSE(lt.moving(1400));
  // The same page again (its count grown) changes nothing; the next cross-fades.
  proto::PageView again = speech(0, "Hm.");
  again.count = 2;
  lt.update(again, 1500);
  CHECK_FALSE(lt.submitted(1500));
  lt.update(speech(1, "The road runs on.", true), 2000);
  f = lt.frame(2000);
  REQUIRE(f.size() == 2);
  CHECK(f[0].page.id.index == 0);
  CHECK(f[1].page.id.index == 1);
  CHECK(lt.frame(2000 + kCrossFadeMs).size() == 1);
  const auto second = lt.submitted(2050);
  REQUIRE(second);
  CHECK(second->page.index == 1);
  // The model drops the last page: it fades out over 350 ms.
  lt.update(std::nullopt, 5000);
  CHECK(lt.frame(5000).size() == 1);
  CHECK(lt.frame(5000 + kFadeOutMs / 2)[0].alpha < 0.6f);
  CHECK(lt.frame(5000 + kFadeOutMs).empty());
  CHECK(lt.empty(5000 + kFadeOutMs));
  // A page the model drops before any frame showed it is never acknowledged, and never fades.
  LowerThird gone;
  gone.update(speech(0, "Hm."), 0);
  gone.update(std::nullopt, 10);
  CHECK(gone.empty(10));
  CHECK_FALSE(gone.submitted(20));
  // A card and the "…" page are never acknowledged; the card pulses.
  LowerThird cards;
  proto::PageView card = speech(0, "");
  card.kind = proto::PageKind::Card;
  cards.update(card, 0);
  CHECK_FALSE(cards.submitted(0));
  CHECK(cards.moving(5000));
  CHECK(cards.frame(0)[0].alpha != doctest::Approx(cards.frame(kPulseMs / 2)[0].alpha));
  // The card's own id (the reply's first page) then the page itself: the page is acknowledged.
  cards.update(speech(0, "Hm."), 800);
  CHECK(cards.submitted(800));
}

TEST_CASE("surfaces: toasts as notices, each id posted once and let go when no longer listed") {
  ToastBook book;
  std::vector<proto::Toast> toasts = {{7, proto::ToastLevel::Info, "They have nothing to say to you."}};
  auto calls = book.update(toasts);
  REQUIRE(calls.size() == 1);
  CHECK(calls[0].key == kToastKeys[0]);
  CHECK(calls[0].text == "They have nothing to say to you.");
  CHECK(calls[0].tone == GRACEUI_TONE_NORMAL);
  CHECK(book.update(toasts).empty());  // listed again: nothing posted again
  toasts.push_back({8, proto::ToastLevel::Error, "No answer: the provider failed"});
  toasts.push_back({9, proto::ToastLevel::Warning, "A third, waiting"});
  calls = book.update(toasts);
  REQUIRE(calls.size() == 1);  // the third finds no key and waits
  CHECK(calls[0].key == kToastKeys[1]);
  CHECK(calls[0].tone == GRACEUI_TONE_DANGER);
  CHECK(book.showing() == 2);
  toasts.erase(toasts.begin());  // 7 goes: withdrawn first, then 9 takes its key
  calls = book.update(toasts);
  REQUIRE(calls.size() == 2);
  CHECK(calls[0].key == kToastKeys[0]);
  CHECK(calls[0].text.empty());
  CHECK(calls[1].key == kToastKeys[0]);
  CHECK(calls[1].tone == GRACEUI_TONE_WARNING);
  // An id let go is never posted again, even if listed again.
  toasts.insert(toasts.begin(), proto::Toast{7, proto::ToastLevel::Info, "They have nothing to say to you."});
  calls = book.update(toasts);
  CHECK(calls.empty());
  calls = book.update({});
  CHECK(calls.size() == 2);
  CHECK(book.showing() == 0);
}

TEST_CASE("surfaces: text cut to a byte limit on a character's start, never inside one (Grace's ABI review, point 4)") {
  // A 2-, 3- and 4-byte character across the limit by one byte: cut before it.
  CHECK(utf8_fit(std::string(9, 'a') + "\xC3\xA9", 10) == 9);
  CHECK(utf8_fit(std::string(8, 'a') + "\xE2\x82\xAC", 10) == 8);
  CHECK(utf8_fit(std::string(7, 'a') + "\xF0\x9F\x8C\x99", 10) == 7);
  // Across it by more than one byte, or ending on it, or within it.
  CHECK(utf8_fit(std::string(9, 'a') + "\xF0\x9F\x8C\x99", 10) == 9);
  CHECK(utf8_fit(std::string(8, 'a') + "\xC3\xA9" + "b", 10) == 10);
  CHECK(utf8_fit("\xE2\x82\xAC", 10) == 3);
  CHECK(utf8_fit("", 10) == 0);
  CHECK(utf8_fit("\xF0\x9F\x8C\x99", 2) == 0);
  // A toast past its 160 bytes, cut the same way.
  ToastBook book;
  const std::string text = std::string(proto::kToastMaxBytes - 1, 'a') + "\xE2\x82\xAC";
  const std::vector<proto::Toast> toasts = {{1, proto::ToastLevel::Info, text}};
  const auto calls = book.update(toasts);
  REQUIRE(calls.size() == 1);
  CHECK(calls[0].text == std::string(proto::kToastMaxBytes - 1, 'a'));
}

TEST_CASE("surfaces: a toast GraceUI answered full frees its key and is posted again, not let go (WHY§900)") {
  ToastBook book;
  std::vector<proto::Toast> toasts = {{7, proto::ToastLevel::Info, "They have nothing to say to you."}};
  auto calls = book.update(toasts);
  REQUIRE(calls.size() == 1);
  book.not_taken(calls[0].key);
  CHECK(book.showing() == 0);
  calls = book.update(toasts);  // posted again, under the same key
  REQUIRE(calls.size() == 1);
  CHECK(calls[0].key == kToastKeys[0]);
  CHECK(calls[0].text == "They have nothing to say to you.");
  CHECK(book.update(toasts).empty());  // taken this time
  book.not_taken(99);                  // a key not the toasts': nothing
  CHECK(book.showing() == 1);
  // A toast not taken and no longer listed is neither withdrawn nor kept: nothing to call.
  book.not_taken(kToastKeys[0]);
  CHECK(book.update({}).empty());
  CHECK(book.showing() == 0);
}

TEST_CASE("surfaces: the box's input: Enter, Esc, Tab, the pad, the holder's end and the swallowed character") {
  using A = InputMap::Action;
  InputMap m;
  m.open(1000, 0x42);  // B, the talk key's default (O153)
  CHECK(key_char(0x42) == U'b');
  CHECK(key_char(0x54) == U't');
  CHECK(key_char(0x70) == 0);  // F1 types nothing
  // The B's own character, within 100 ms: swallowed; the next is typed.
  auto r = m.map(character(U'b'), 1030);
  CHECK(r.swallowed);
  CHECK(r.action == A::None);
  CHECK(m.map(character(U'b'), 1040).action == A::Edit);
  // Only the first character is looked at, and only within 100 ms; Shift's 'B' is the key's too.
  m.open(2000, 0x42);
  CHECK(m.map(character(U'h'), 2010).action == A::Edit);
  CHECK_FALSE(m.map(character(U'b'), 2020).swallowed);
  m.open(3000, 0x42);
  CHECK_FALSE(m.map(character(U'b'), 3101).swallowed);
  m.open(4000, 0x42);
  CHECK(m.map(character(U'B'), 4050).swallowed);
  m.open(5000, 0);  // the pad's chord: nothing to swallow
  CHECK(m.map(character(U't'), 5010).action == A::Edit);
  // The keys the box takes itself, on a fresh press only; the rest go to its editor.
  CHECK(m.map(key(0x0D, true), 0).action == A::Submit);
  CHECK(m.map(key(0x0D, true, true), 0).action == A::None);
  CHECK(m.map(key(0x0D, false), 0).action == A::None);
  CHECK(m.map(key(0x1B, true), 0).action == A::Escape);
  CHECK(m.map(key(0x09, true), 0).action == A::Skip);
  CHECK(m.map(key(0x25, true), 0).action == A::Edit);  // Left
  CHECK(m.map(key(0x08, true, true), 0).action == A::Edit);  // Backspace's repeat
  CHECK(m.map(character(U'\r'), 0).action == A::None);
  CHECK(m.map(character(U'\b'), 0).action == A::None);
  GraceUiEvent pad{};
  pad.size = sizeof pad;
  pad.kind = GRACEUI_EVENT_PAD;
  pad.button = 0x2000;  // B
  pad.pressed = 1;
  CHECK(m.map(pad, 0).action == A::Escape);
  pad.button = 0x1000;  // A
  CHECK(m.map(pad, 0).action == A::Submit);
  pad.button = 0x0004;  // the D-pad's left: the editor's
  CHECK(m.map(pad, 0).action == A::Edit);
  // The history's (proposal 0012 §3.4): LB and RB by a page, the D-pad's up and down by a row, on the press.
  using S = InputMap::Scroll;
  for (const auto& [button, way] : {std::pair{0x0100u, S::PageUp}, std::pair{0x0200u, S::PageDown},
                                    std::pair{0x0001u, S::RowUp}, std::pair{0x0002u, S::RowDown}}) {
    pad.button = button;
    pad.pressed = 1;
    CHECK(m.map(pad, 0).action == A::Scroll);
    CHECK(m.map(pad, 0).scroll == way);
    pad.pressed = 0;
    CHECK(m.map(pad, 0).action == A::None);
  }
  pad.pressed = 1;
  // PgUp and PgDn by a page, held to repeat; End to the latest (the box gives it to the editor when at the latest).
  CHECK(m.map(key(0x21, true), 0).action == A::Scroll);
  CHECK(m.map(key(0x21, true), 0).scroll == S::PageUp);
  CHECK(m.map(key(0x22, true, true), 0).scroll == S::PageDown);
  CHECK(m.map(key(0x22, true, true), 0).action == A::Scroll);
  CHECK(m.map(key(0x21, false), 0).action == A::None);
  CHECK(m.map(key(0x23, true), 0).action == A::End);
  CHECK(m.map(key(0x23, false), 0).action == A::Edit);
  GraceUiEvent pointer{};
  pointer.size = sizeof pointer;
  pointer.kind = GRACEUI_EVENT_POINTER;
  CHECK(m.map(pointer, 0).action == A::None);
  // The holder's end, by GraceUI's reason (D176): the box's own release has none.
  CHECK(m.map(ended(GRACEUI_CLOSED_RELEASED), 0).action == A::Ended);
  CHECK_FALSE(m.map(ended(GRACEUI_CLOSED_RELEASED), 0).reason);
  CHECK(m.map(ended(GRACEUI_CLOSED_FOCUS_LOST), 0).reason == proto::CloseReason::FocusLost);
  CHECK(m.map(ended(GRACEUI_CLOSED_FAULT), 0).reason == proto::CloseReason::Fault);
  for (const std::uint32_t why : {GRACEUI_CLOSED_MENU_KEY, GRACEUI_CLOSED_DANGER, GRACEUI_CLOSED_LOADING,
                                  GRACEUI_CLOSED_NO_RENDER, GRACEUI_CLOSED_PLAYER}) {
    CHECK(m.map(ended(why), 0).reason == proto::CloseReason::InputLost);
  }
}

TEST_CASE("surfaces: the rollback choice: centred on the modal layer, its bullets in their tones, three answers") {
  const GraceUiPanelDesc c = choice_panel(kHd);
  CHECK(c.layer == GRACEUI_LAYER_MODAL);
  CHECK(c.anchor == GRACEUI_ANCHOR_CENTRE);
  CHECK((c.flags & GRACEUI_PANEL_TAKES_INPUT) != 0);
  CHECK(c.x == 0);
  CHECK(c.y == 0);
  CHECK(c.width <= 1920);
  CHECK(c.height <= 1080);
  FakeFace ff;
  const Faces faces = ff.faces();
  proto::ChoicePanel panel;
  panel.id = 3;
  panel.title = "An invented title";
  panel.lead = "An invented lead that runs on.";
  panel.bullets = {proto::ChoiceBullet{proto::ChoiceTone::Save, "This save: journey 1, 10 min of play."},
                   proto::ChoiceBullet{proto::ChoiceTone::Stage, "A story would go back."}};
  panel.answers = {"Forget what came after", "Keep everything", "This is a new character"};
  Painter p;
  p.reset(c.width, c.height, kWhite, 0.5f, 0.5f);
  paint_choice(p, faces, kHd, panel, 1);
  std::string why;
  CHECK_MESSAGE(valid(p, c.width, c.height, why), why);
  CHECK(p.glyphs() > 40);
  // Each tone's square in its own colour.
  const auto has = [&](std::uint32_t colour) {
    for (const GraceUiDrawVert& v : p.vertices()) {
      if (v.colour == colour) return true;
    }
    return false;
  };
  CHECK(has(tone_colour(proto::ChoiceTone::Save)));
  CHECK(has(tone_colour(proto::ChoiceTone::Stage)));
  CHECK_FALSE(has(tone_colour(proto::ChoiceTone::Undone)));
  CHECK(has(kChoiceFocus));  // the focused answer's fill
  // More bullets than fit: only whole ones, the answers' row kept.
  panel.bullets.assign(200, proto::ChoiceBullet{proto::ChoiceTone::Undone, "A conversation, after 12 min of play."});
  p.reset(c.width, c.height, kWhite, 0.5f, 0.5f);
  paint_choice(p, faces, kHd, panel, 0);
  CHECK_MESSAGE(valid(p, c.width, c.height, why), why);
  for (const GraceUiDrawVert& v : p.vertices()) {
    CHECK(v.y <= c.height + 0.5f);  // the ground's fringe, half a pixel out, as every rounded shape's
  }
}

TEST_CASE("surfaces: the rollback choice's input: arrows and the D-pad move, Enter and A answer, Esc does nothing") {
  using A = ChoiceInput::Action;
  CHECK(ChoiceInput::map(key(0x27, true)).action == A::Next);      // Right
  CHECK(ChoiceInput::map(key(0x28, true)).action == A::Next);      // Down
  CHECK(ChoiceInput::map(key(0x09, true)).action == A::Next);      // Tab
  CHECK(ChoiceInput::map(key(0x25, true)).action == A::Previous);  // Left
  CHECK(ChoiceInput::map(key(0x26, true, true)).action == A::Previous);  // Up, held
  CHECK(ChoiceInput::map(key(0x25, false)).action == A::None);
  CHECK(ChoiceInput::map(key(0x0D, true)).action == A::Answer);
  CHECK(ChoiceInput::map(key(0x0D, true, true)).action == A::None);  // Enter's repeat answers nothing
  CHECK(ChoiceInput::map(key(0x1B, true)).action == A::None);        // no answer of EldenNet's own
  CHECK(ChoiceInput::map(character(U'x')).action == A::None);
  GraceUiEvent pad{};
  pad.size = sizeof pad;
  pad.kind = GRACEUI_EVENT_PAD;
  pad.pressed = 1;
  pad.button = 0x1000;  // A
  CHECK(ChoiceInput::map(pad).action == A::Answer);
  pad.button = 0x2000;  // B
  CHECK(ChoiceInput::map(pad).action == A::None);
  pad.button = 0x0008;  // D-pad right
  CHECK(ChoiceInput::map(pad).action == A::Next);
  pad.button = 0x0001;  // D-pad up
  CHECK(ChoiceInput::map(pad).action == A::Previous);
  const auto end = ChoiceInput::map(ended(GRACEUI_CLOSED_FOCUS_LOST));
  CHECK(end.action == A::Ended);
  CHECK(end.reason == proto::CloseReason::FocusLost);
  CHECK_FALSE(ChoiceInput::map(ended(GRACEUI_CLOSED_RELEASED)).reason.has_value());
}

TEST_CASE("surfaces: the box's settings: its width, rows, text size, ground and times (proposal 0012 §3.6)") {
  using Who = proto::HistoryLine::Who;
  // The width: a share of the screen's, never under 360 px at the scale nor over 70%; outside its bounds, clamped.
  BoxStyle st;
  st.width_pct = 20;
  CHECK(box_panel(kHd, st).width == doctest::Approx(384));
  CHECK(box_panel(Display{1280, 720, 2.0f / 3.0f, 2.0f / 3.0f}, st).width == doctest::Approx(256));
  CHECK(box_panel(Display{1024, 1080, 1.0f, 1.0f}, st).width == doctest::Approx(360));  // 20% is 204: 360 at least
  st.width_pct = 70;
  CHECK(box_panel(kHd, st).width == doctest::Approx(1344));
  st.width_pct = 99;
  CHECK(box_panel(kHd, st).width == doctest::Approx(1344));
  CHECK(clamped(st).width_pct == 70);
  // The rows and the text's size set the height: 10, the rows and the rest at the text's scale, 10.
  BoxStyle rows;
  rows.rows = 2;
  CHECK(box_panel(kHd, rows).height == doctest::Approx(182));  // 10 + (56 + 106) + 10
  rows.rows = 16;
  CHECK(box_panel(kHd, rows).height == doctest::Approx(574));  // 10 + (448 + 106) + 10
  rows.rows = 1;
  CHECK(box_panel(kHd, rows).height == doctest::Approx(182));
  BoxStyle large;
  large.text = 12;
  CHECK(box_panel(kHd, large).height == doctest::Approx(349));  // 10 + 274 × 1.2 + 10, rounded up
  BoxStyle small;
  small.text = 9;
  CHECK(box_panel(kHd, small).height == doctest::Approx(267));  // 10 + 274 × 0.9 + 10, rounded up
  CHECK(box_panel(kHd, BoxStyle{}).height == box_panel(kHd).height);
  // In numbers from 5 to 20 (the owner, 2027-01-01), each a little higher than the one before.
  float was = 0;
  for (std::uint32_t n = kBoxText.lo; n <= kBoxText.hi; ++n) {
    BoxStyle st2;
    st2.text = n;
    CHECK(box_panel(kHd, st2).height > was);
    was = box_panel(kHd, st2).height;
  }
  CHECK(was == doctest::Approx(568));  // 10 + 274 × 2 + 10
  small.text = 0;
  CHECK(clamped(small).text == 5);
  small.text = 99;
  CHECK(clamped(small).text == 20);

  // Painted: as many rows as asked are shown; with the times off, no time is drawn and the words start at the left.
  const FourFaces ff;
  const Faces f = ff.faces();
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  for (int i = 0; i < 20; ++i) {
    proto::HistoryLine l = said(Who::Npc, "Lantern-Keeper", "Hm.");
    l.time = proto::Clock{18, static_cast<std::uint8_t>(i)};
    box.history.push_back(l);
  }
  const auto paint = [&](const BoxStyle& style, HistoryView& view) {
    const GraceUiPanelDesc panel = box_panel(kHd, style);
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    float scroll = 0;
    (void)paint_box(p, f, kHd, style, box, EditView{}, nullptr, 0, scroll, view);
    std::string why;
    CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
    return p;
  };
  HistoryView six, twelve, plain;
  const Painter with = paint(BoxStyle{}, six);
  CHECK(six.shown == 6);
  BoxStyle tall;
  tall.rows = 12;
  (void)paint(tall, twelve);
  CHECK(twelve.shown == 12);
  BoxStyle untimed;
  untimed.times = false;
  const Painter without = paint(untimed, plain);
  CHECK(plain.shown == 6);
  // Six rows, each "18:xx" (five glyphs) in the ui's face, beside the hints; none with the times off.
  CHECK(quads_of(with, 0.83f) - quads_of(without, 0.83f) == 6 * 5);
  CHECK(quads_of(with, 0.6f) == quads_of(without, 0.6f));
  // The ground: its first quad at the opacity itself, its lightest (0.80 at 80%, 0.95 at 95%; WHY§1297).
  const auto top_alpha = [](const Painter& p) { return p.vertices().front().colour >> 24; };
  CHECK(top_alpha(with) == static_cast<std::uint32_t>(0.80f * 255.0f + 0.5f));
  BoxStyle dark;
  dark.opacity_pct = 95;
  HistoryView dv;
  CHECK(top_alpha(paint(dark, dv)) == static_cast<std::uint32_t>(0.95f * 255.0f + 0.5f));
  CHECK(ground_alphas(dark).low == doctest::Approx(1.0f));
}

namespace {

// WCAG 2's contrast: the relative luminance of an sRGB colour packed as rgba() packs it, and the ratio of two.
double luminance(std::uint32_t c) {
  const auto lin = [](std::uint32_t v) {
    const double x = static_cast<double>(v & 0xFFu) / 255.0;
    return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * lin(c) + 0.7152 * lin(c >> 8) + 0.0722 * lin(c >> 16);
}
double contrast(std::uint32_t a, std::uint32_t b) {
  const double la = luminance(a), lb = luminance(b);
  return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}
// `top` (its alpha its own) laid over the opaque `under`, rounded to whole channels as the screen shows them.
std::uint32_t over(std::uint32_t top, std::uint32_t under) {
  const double a = static_cast<double>(top >> 24) / 255.0;
  const auto ch = [&](int shift) {
    const double v = a * static_cast<double>((top >> shift) & 0xFFu) +
                     (1.0 - a) * static_cast<double>((under >> shift) & 0xFFu);
    return static_cast<std::uint32_t>(std::lround(v)) << shift;
  };
  return ch(0) | ch(8) | ch(16) | 0xFF000000u;
}

}  // namespace

TEST_CASE("surfaces: the box's text reads 4.5:1 or better at the default opacity, even over a white frame (§3.2)") {
  constexpr std::uint32_t kWhiteFrame = rgba(0xFF, 0xFF, 0xFF, 0xFF);
  constexpr std::uint32_t kBlackFrame = rgba(0x00, 0x00, 0x00, 0xFF);
  const GroundAlphas ga = ground_alphas(BoxStyle{});
  CHECK(ga.top == doctest::Approx(0.80f));
  CHECK(ga.low == doctest::Approx(0.86f));
  // The ground at its lightest, its top, over a white frame: #3C3B39.
  const std::uint32_t ground = over(faded(kBoxShade, ga.top), kWhiteFrame);
  CHECK(ground == rgba(0x3C, 0x3B, 0x39, 0xFF));
  // §3.2's figures: the words 8.6, gold 5.4, the Tarnished's name 5.2 and words 5.1, the muted colour 4.7.
  CHECK(contrast(kTextInk, ground) == doctest::Approx(8.6).epsilon(0.01));
  CHECK(contrast(kNameGold, ground) == doctest::Approx(5.4).epsilon(0.01));
  CHECK(contrast(kYouName, ground) == doctest::Approx(5.2).epsilon(0.01));
  CHECK(contrast(kYouWords, ground) == doctest::Approx(5.1).epsilon(0.01));
  CHECK(contrast(kMuted, ground) == doctest::Approx(4.7).epsilon(0.01));
  // Every colour the rows, the hints, the names and the input draw text in, on the ground over either frame.
  const std::uint32_t inks[] = {kTextInk, kNameGold, kYouName, kYouWords, kMuted, kHoverGold, kCaret};
  for (const std::uint32_t frame : {kWhiteFrame, kBlackFrame}) {
    const std::uint32_t g = over(faded(kBoxShade, ga.top), frame);
    for (const std::uint32_t ink : inks) {
      CAPTURE(ink);
      CHECK(contrast(ink, g) >= 4.5);
    }
    // "Latest ▾" on its own shade over the rows.
    CHECK(contrast(kNameGold, over(faded(kBoxShade, 0.9f), g)) >= 4.5);
    // `@`'s list on its ground over the rows; its chosen row's words on the selection's gold.
    const std::uint32_t list = over(faded(kBoxShade, 0.96f), g);
    CHECK(contrast(kNameGold, list) >= 4.5);
    CHECK(contrast(kTextInk, over(kSelection, list)) >= 4.5);
    // The gear's sheet stands beside the box, straight over the frame, on its own ground at 0.94.
    const std::uint32_t sheet = over(faded(kBoxShade, 0.94f), frame);
    for (const std::uint32_t ink : {kTextInk, kMuted, kNameGold, kHoverGold}) CHECK(contrast(ink, sheet) >= 4.5);
  }
  // A tooltip, on its own opaque ground.
  CHECK(contrast(kTipInk, kTipGround) >= 4.5);
  // Below the default the player chooses less: at 60%, over a white frame, the muted colour no longer reads 4.5:1.
  BoxStyle light;
  light.opacity_pct = kBoxOpacityPct.lo;
  CHECK(contrast(kMuted, over(faded(kBoxShade, ground_alphas(light).top), kWhiteFrame)) < 4.5);
}

TEST_CASE("surfaces: `@` (proposal 0012 §3.5): the list's names by any word's start, five at most; a whole name read") {
  const std::vector<std::string> names = {"Lantern-Keeper", "Mirel the Weaver", "Old Tam", "Wren", "Weylin",
                                          "Ash", "Wick"};
  using V = std::vector<std::size_t>;
  CHECK(offers_for("@", 1, names) == V{0, 1, 2, 3, 4});  // '@' alone: the first five
  CHECK(offers_for("@w", 2, names) == V{1, 3, 4, 6});     // "Weaver" and three first names, case aside
  CHECK(offers_for("@we", 3, names) == V{1, 4});
  CHECK(offers_for("@tam", 4, names) == V{2});
  CHECK(offers_for("@the w", 6, names) == V{1});  // a later word, and on past its space
  CHECK(offers_for("@zz", 3, names).empty());
  CHECK(offers_for("w", 1, names).empty());        // no '@' first
  CHECK(offers_for("@w", 0, names).empty());       // the caret before the '@'
  CHECK(offers_for("@Wren ", 6, names).empty());   // a whole name: nothing left to complete
  CHECK(offers_for("@wren", 5, names).empty());

  Addressed a = addressed("@Mirel the Weaver will you mend it?", names);
  REQUIRE(a.who);
  CHECK(*a.who == 1);
  CHECK(a.rest == "will you mend it?");
  a = addressed("@wren   hello", names);  // case aside; the spaces after the name dropped
  REQUIRE(a.who);
  CHECK(*a.who == 3);
  CHECK(a.rest == "hello");
  a = addressed("@Wren", names);
  REQUIRE(a.who);
  CHECK(a.rest.empty());
  CHECK_FALSE(addressed("@Wrenna hello", names).who);  // a name runs to a space or the end
  CHECK_FALSE(addressed("Wren hello", names).who);
  a = addressed("@Mi hello", names);
  CHECK_FALSE(a.who);
  CHECK(a.rest == "@Mi hello");
  // The longest of two that both fit.
  const std::vector<std::string> two = {"Old", "Old Tam"};
  a = addressed("@Old Tam, a word", two);
  REQUIRE(a.who);
  CHECK(*a.who == 1);
  CHECK(a.rest == "a word");  // the comma that closed the call dropped with the spaces
  a = addressed("@Wren: look!", names);
  REQUIRE(a.who);
  CHECK(*a.who == 3);
  CHECK(a.rest == "look!");
  CHECK_FALSE(addressed("@Wren's hat", names).who);  // an apostrophe goes on with the word
  CHECK_FALSE(addressed("@Wren2 hello", names).who);
  CHECK(offers_for("@Wren,", 6, names).empty());  // a whole name, closed by its comma
}

TEST_CASE("surfaces: the box draws the `@` list over its rows, the chosen one on gold, and the note in the hints row") {
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "Lantern-Keeper";
  box.heard_by = {"Lantern-Keeper", "Wren"};
  box.history.push_back(said(Who::Npc, "Lantern-Keeper", "Hm."));
  const std::string line = "@w";
  const auto paint = [&](const Addressing& a, const BoxStyle& st = {}) {
    const GraceUiPanelDesc panel = box_panel(kHd, st);
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    float scroll = 0;
    HistoryView view;
    EditView edit{line, line.size(), line.size(), line.size()};
    (void)paint_box(p, f, kHd, st, box, edit, nullptr, 0, scroll, view, a);
    std::string why;
    CHECK_MESSAGE(valid(p, panel.width, panel.height, why), why);
    return p;
  };
  const Painter plain = paint(Addressing{});
  Addressing a;
  a.offers = {"Wren", "Weylin"};
  a.chosen = 1;
  const Painter listed = paint(a);
  // The two names in the label face (SemiBold), over the rows.
  CHECK(quads_of(listed, 0.6f) - quads_of(plain, 0.6f) == 4 + 6);
  // The note: its words in the ui's face, beside the keys.
  Addressing noted;
  noted.note = "Wren cannot hear you now.";
  const Painter with_note = paint(noted);
  CHECK(quads_of(with_note, 0.83f) - quads_of(plain, 0.83f) == 21);  // the note's glyphs, its spaces drawn as none
  // Two rows of history leave room for three names, over the rows and the hints row: the list's window slides so the
  // chosen one, the fifth, stays in view.
  BoxStyle low;
  low.rows = 2;
  Addressing five;
  five.offers = {"Ab", "Cde", "Fghi", "Jklmn", "Opqrst"};
  five.chosen = 4;
  const Painter tight = paint(five, low);
  const Painter tight_plain = paint(Addressing{}, low);
  CHECK(quads_of(tight, 0.6f) - quads_of(tight_plain, 0.6f) == 4 + 5 + 6);  // the third to the fifth
}

TEST_CASE("surfaces: what the pointer can click in the box (proposal 0012 §3.8), and where a click puts the caret") {
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "A";
  box.heard_by = {"A", "B"};
  for (int i = 0; i < 14; ++i) box.history.push_back(said(Who::Npc, "Old", "ooo"));
  proto::HistoryLine mine(Who::Tarnished, "", "hi");  // "You › A": the listener alone can be clicked
  mine.to = Who::Npc;
  mine.listener = "A";
  box.history.push_back(mine);
  proto::HistoryLine old(Who::Npc, "Old", "x");  // "Old › A": Old no longer hears the player
  old.to = Who::Npc;
  old.listener = "A";
  box.history.push_back(old);
  for (int i = 0; i < 4; ++i) box.history.push_back(said(Who::Npc, "A", "n"));
  const std::string line = "hello";
  float scroll = 0;
  HistoryView view;
  const auto paint = [&](HitMap& hits, const Addressing& a = {}) {
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    const EditView edit{line, line.size(), line.size(), line.size()};
    (void)paint_box(p, f, kHd, BoxStyle{}, box, edit, nullptr, 0, scroll, view, a, &hits);
  };
  const auto count = [](const HitMap& h, HitKind k) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < h.count; ++i) n += h.hits[i].kind == k ? 1 : 0;
    return n;
  };
  HitMap hits;
  paint(hits);
  REQUIRE(view.shown == 6);
  // The rows shown, lines 14 to 19: the listener of 14 and 15, the speaker of 16 to 19; not "You", not Old.
  CHECK(count(hits, HitKind::Speaker) == 4);
  CHECK(count(hits, HitKind::Listener) == 2);
  CHECK(hits.find(HitKind::Listener, 14));
  CHECK(hits.find(HitKind::Listener, 15));
  CHECK_FALSE(hits.find(HitKind::Speaker, 15));
  for (std::size_t i = 16; i < 20; ++i) CHECK(hits.find(HitKind::Speaker, i));
  // The pad's hints in their place (NPC §5.6): four buttons, A first, each on the row; with nothing written, and none of
  // Steam's keyboards to show, the same four, and the box paints as well at every text size.
  {
    for (const BoxHands::Keyboard k : {BoxHands::Keyboard::Shown, BoxHands::Keyboard::None}) {
      for (const std::string& words : {std::string("hello"), std::string()}) {
        HitMap pad;
        Painter p;
        p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
        const EditView edit{words, words.size(), words.size(), words.size()};
        (void)paint_box(p, f, kHd, BoxStyle{}, box, edit, nullptr, 0, scroll, view, {}, &pad, {}, BoxHands{true, k});
        CHECK(count(pad, HitKind::Hint) == 4);
        for (std::size_t i = 1; i < 4; ++i) {
          const auto before = pad.find(HitKind::Hint, i - 1);
          const auto at = pad.find(HitKind::Hint, i);
          REQUIRE(before);
          REQUIRE(at);
          CHECK(before->x1 <= at->x0 + 0.01f * kHd.width);
          CHECK(at->y0 == before->y0);
        }
      }
    }
  }
  // The foot's two names, no "+N more"; the three hints; the thumb over its track; no "Latest" at the latest.
  CHECK(hits.find(HitKind::Foot, 0));
  CHECK(hits.find(HitKind::Foot, 1));
  CHECK(count(hits, HitKind::FootMore) == 0);
  CHECK(count(hits, HitKind::Hint) == 3);
  CHECK(count(hits, HitKind::Latest) == 0);
  const std::optional<Hit> track = hits.find(HitKind::Track);
  const std::optional<Hit> thumb = hits.find(HitKind::Thumb);
  REQUIRE(track);
  REQUIRE(thumb);
  CHECK(hits.thumb_travel > 0);
  CHECK(hits.at((thumb->x0 + thumb->x1) * 0.5f, (thumb->y0 + thumb->y1) * 0.5f).kind == HitKind::Thumb);
  CHECK(hits.at((track->x0 + track->x1) * 0.5f, track->y0 + 1.0f).kind == HitKind::Track);  // above the thumb
  // The input, and where its text starts; nothing outside the panel.
  const std::optional<Hit> input = hits.find(HitKind::Input);
  REQUIRE(input);
  CHECK(hits.text_x > input->x0);
  CHECK(hits.text_px > 0);
  CHECK(hits.at((input->x0 + input->x1) * 0.5f, (input->y0 + input->y1) * 0.5f).kind == HitKind::Input);
  CHECK(hits.at(-1.0f, -1.0f).kind == HitKind::None);
  // Scrolled back: "Latest ▾"; a paint starts its map again.
  view.page(1);
  HitMap back;
  paint(back);
  CHECK(count(back, HitKind::Latest) == 1);
  CHECK(count(back, HitKind::Speaker) == 0);  // lines 9 to 14: Old's and "You › A"
  CHECK(count(back, HitKind::Listener) == 1);
  paint(back);
  CHECK(count(back, HitKind::Latest) == 1);
  view.latest();
  // The `@` list's rows lie over the history's and win there.
  Addressing a;
  a.offers = {"A", "B"};
  HitMap listed;
  paint(listed, a);
  const std::optional<Hit> second = listed.find(HitKind::Offer, 1);
  REQUIRE(second);
  CHECK(listed.at((second->x0 + second->x1) * 0.5f, (second->y0 + second->y1) * 0.5f).kind == HitKind::Offer);
  // Many names: "+N more" where the row's room ends, by the first name it stands for.
  box.heard_by.clear();
  for (int i = 0; i < 12; ++i) box.heard_by.push_back("Somebody Long-Named " + std::to_string(i));
  HitMap crowded;
  paint(crowded);
  const std::optional<Hit> more = crowded.find(HitKind::FootMore);
  REQUIRE(more);
  CHECK(count(crowded, HitKind::Foot) == more->index);
  // What can be asked of the partner (O285): a button an entry, in their order, under the history and over the hints;
  // the history has that many rows fewer.
  box.heard_by = {"A", "B"};
  box.offers = {"See the lamps", "Ask after the ford"};
  HitMap asked;
  paint(asked);
  CHECK(view.shown == 5);
  CHECK(count(asked, HitKind::Ask) == 2);
  const std::optional<Hit> lamps = asked.find(HitKind::Ask, 0);
  const std::optional<Hit> ford = asked.find(HitKind::Ask, 1);
  REQUIRE(lamps);
  REQUIRE(ford);
  CHECK(lamps->x1 < ford->x0);
  CHECK(lamps->y0 == ford->y0);
  CHECK(ford->y1 <= asked.find(HitKind::Hint, 0)->y0);
  CHECK(asked.find(HitKind::Hint, 0)->y0 == hits.find(HitKind::Hint, 0)->y0);  // the foot stays where it was
  for (std::size_t i = 0; i < asked.count; ++i) {
    if (asked.hits[i].kind == HitKind::Speaker) CHECK(asked.hits[i].y1 <= lamps->y0);
  }
  // Twelve long ones: three of the six rows, and the rest counted; none past the box's edge.
  box.offers.assign(12, "Ask after the ford and the reeds beside it");
  HitMap full;
  paint(full);
  CHECK(view.shown == 3);
  CHECK(count(full, HitKind::Ask) >= 3);
  CHECK(count(full, HitKind::Ask) < 12);
  for (std::size_t i = 0; i < full.count; ++i) {
    if (full.hits[i].kind != HitKind::Ask) continue;
    CHECK(full.hits[i].x0 >= 0);
    CHECK(full.hits[i].x1 <= panel.width);
    CHECK(full.hits[i].y1 <= full.find(HitKind::Hint, 0)->y0);
  }
  box.offers.assign(1, std::string(400, 'w'));  // wider than the box: cut short, still one button
  HitMap wide;
  paint(wide);
  REQUIRE(count(wide, HitKind::Ask) == 1);
  CHECK(wide.find(HitKind::Ask, 0)->x1 <= panel.width);
  box.offers.clear();
  paint(wide);
  CHECK(view.shown == 6);
  CHECK(count(wide, HitKind::Ask) == 0);
  // The caret: before the text, after it, between letters by the nearest edge, never inside a character.
  const float px = hits.text_px;
  CHECK(caret_index(f.text, px, "hello", -5.0f) == 0);
  CHECK(caret_index(f.text, px, "hello", 1e6f) == 5);
  CHECK(caret_index(f.text, px, "hello", measure(f.text, px, U"he") + 0.4f) == 2);
  const std::string accented = "h\xC3\xA9llo";  // é takes two bytes
  for (float x = 0; x < measure(f.text, px, U"héllo") + 4.0f; x += 0.5f) {
    CHECK(caret_index(f.text, px, accented, x) != 2);
  }
}

// The owner, 2027-01-02: the hints name the right mouse button while it turns the camera.
TEST_CASE("surfaces: the hints row says that the right mouse button turns the camera, where it does and has room") {
  const FakeFace ff;
  const Faces f = ff.faces();
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "Mirel the Weaver";
  const auto paint = [&](const BoxStyle& style, const Addressing& a, const BoxHands& hands, HitMap& hits) {
    const BoxRect at = box_rect(kHd, style);
    Painter p;
    p.reset(static_cast<std::uint32_t>(at.width), static_cast<std::uint32_t>(at.height), kWhite, 0.5f, 0.5f);
    float scroll = 0;
    HistoryView view;
    (void)paint_box(p, f, kHd, style, box, EditView{}, nullptr, 0, scroll, view, a, &hits, {}, hands);
    return p.glyphs();
  };
  const BoxHands looks{false, BoxHands::Keyboard::Unasked, true};
  const std::size_t words = std::string("HoldrightmouseTurnthecamera").size();
  HitMap plain, with;
  CHECK(paint(BoxStyle{}, {}, looks, with) == paint(BoxStyle{}, {}, {}, plain) + words);
  CHECK(with.find(HitKind::Hint, 2));
  CHECK_FALSE(with.find(HitKind::Hint, 3));  // it is no button
  // Not to hands on the pad, and not where a note stands there, or in a box too narrow for both.
  HitMap other;
  const BoxHands pad{true, BoxHands::Keyboard::Unasked, false}, pad_looks{true, BoxHands::Keyboard::Unasked, true};
  CHECK(paint(BoxStyle{}, {}, pad_looks, other) == paint(BoxStyle{}, {}, pad, other));
  Addressing note;
  note.note = "Mirel the Weaver cannot hear you now.";
  CHECK(paint(BoxStyle{}, note, looks, other) == paint(BoxStyle{}, note, {}, other));
  BoxStyle narrow;
  narrow.width_pct = 25;
  narrow.text = 16;
  CHECK(paint(narrow, {}, looks, other) == paint(narrow, {}, {}, other));
}

TEST_CASE("surfaces: the box's size: letters, rows and width together, within the screen (the owner, 2027-01-01)") {
  const BoxStyle home;
  CHECK(at_size(kHd, home).content_scale == doctest::Approx(0.75f));  // what was drawn until then is 133 now
  CHECK(at_size(kHd, home).width == kHd.width);
  const BoxRect first = box_rect(at_size(kHd, home), home);
  CHECK(first.width == 672);
  CHECK(first.height == doctest::Approx(0.75f * box_rect(kHd, home).height).epsilon(0.01));
  BoxStyle half = home, twice = home;
  half.size_pct = 50;
  twice.size_pct = 200;
  const BoxRect small = box_rect(at_size(kHd, half), half), large = box_rect(at_size(kHd, twice), twice);
  CHECK(small.width == 336);
  CHECK(large.width == 1344);  // 0.70 of the screen, and never more
  CHECK(small.height == doctest::Approx(first.height / 2).epsilon(0.02));
  CHECK(large.height == doctest::Approx(first.height * 2).epsilon(0.02));
  twice.width_pct = 70;
  CHECK(box_rect(at_size(kHd, twice), twice).width == 1344);
  half.size_pct = 10;  // below its least
  CHECK(clamped(half).size_pct == 50);
  CHECK_FALSE(at_home(twice));
  CHECK(homed(twice).size_pct == 100);
}

TEST_CASE("surfaces: no size, number of rows and size of the letters together make a box taller than the screen") {
  for (const auto& [width, height] : {std::pair{1920.0f, 1080.0f}, std::pair{1280.0f, 800.0f}, std::pair{3840.0f, 2160.0f},
                                      std::pair{3440.0f, 1440.0f}}) {
    Display d = kHd;
    d.width = width;
    d.height = height;
    d.content_scale = height / 1080.0f;
    for (std::uint32_t size = kBoxSizePct.lo; size <= kBoxSizePct.hi; size += 25) {
      for (std::uint32_t text = kBoxText.lo; text <= kBoxText.hi; ++text) {
        float before = 0;
        for (std::uint32_t rows = kBoxRowsRange.lo; rows <= kBoxRowsRange.hi; ++rows) {
          BoxStyle st;
          st.size_pct = size;
          st.text = text;
          st.rows = rows;
          const BoxRect r = box_rect(at_size(d, st), st);
          REQUIRE(r.top >= 0);
          REQUIRE(r.top + r.height <= height + 1.0f);
          REQUIRE(r.height >= before);  // more rows never make it smaller
          before = r.height - 1.0f;
        }
      }
    }
  }
}

TEST_CASE("surfaces: the box's place (proposal 0012 §3.9): its edges, the centre line, fractions, and where it snaps") {
  const BoxStyle home;
  const BoxRect at_first = box_rect(kHd, home);
  CHECK(at_first.width == 672);  // 0.35 of 1920
  CHECK(at_first.left == std::floor((1920 - 672) / 2.0f));
  CHECK(at_first.top + at_first.height == 1080);
  CHECK(box_panel(kHd, home).x == 0);  // the bottom anchor's offsets: none at first
  CHECK(box_panel(kHd, home).y == 0);
  CHECK(at_home(home));
  // Attached to the top-left corner: flush there, at any size of screen; the offsets from the bottom anchor follow.
  BoxStyle corner = home;
  corner.attach_x = AttachX::Left;
  corner.attach_y = AttachY::Top;
  CHECK_FALSE(at_home(corner));
  const BoxRect tl = box_rect(kHd, corner);
  CHECK(tl.left == 0);
  CHECK(tl.top == 0);
  const GraceUiPanelDesc tl_panel = box_panel(kHd, corner);
  CHECK(tl_panel.x == -std::floor((1920 - 672) / 2.0f));
  CHECK(tl_panel.y == 1080 - tl.height);
  const Display small{1280, 720, 720.0f / 1080.0f, 1.0f};
  BoxStyle right = home;
  right.attach_x = AttachX::Right;
  const BoxRect br = box_rect(small, right);
  CHECK(br.left + br.width == 1280);
  CHECK(br.top + br.height == 720);
  // Free: by its centre's fractions, kept inside the screen.
  BoxStyle free = home;
  free.attach_x = AttachX::Free;
  free.attach_y = AttachY::Free;
  free.x = 0.25f;
  free.y = 0.3f;
  const BoxRect fr = box_rect(kHd, free);
  CHECK(fr.left + fr.width * 0.5f == doctest::Approx(480).epsilon(0.002));
  CHECK(fr.top + fr.height * 0.5f == doctest::Approx(324).epsilon(0.002));
  free.x = 0.0f;
  CHECK(box_rect(kHd, free).left == 0);
  // Left by the player: an edge within 16 px of the screen's attached and flush, the centre within 16 px of the
  // centre line centred, anything else free; never past an edge.
  BoxRect moved = at_first;
  moved.left = 10;
  moved.top = 300;
  const BoxStyle near_left = place_of(kHd, home, moved);
  CHECK(near_left.attach_x == AttachX::Left);
  CHECK(near_left.attach_y == AttachY::Free);
  CHECK(box_rect(kHd, near_left).left == 0);
  CHECK(box_rect(kHd, near_left).top == doctest::Approx(300).epsilon(0.005));
  moved.left = at_first.left + 12;
  moved.top = at_first.top - 10;
  const BoxStyle near_home = place_of(kHd, home, moved);
  CHECK(near_home.attach_x == AttachX::Centre);
  CHECK(near_home.attach_y == AttachY::Bottom);
  CHECK(at_home(near_home));
  moved.left = 700;
  CHECK(place_of(kHd, home, moved).attach_x == AttachX::Free);
  moved.left = -50;
  moved.top = 2000;
  const BoxStyle past = place_of(kHd, home, moved);
  CHECK(past.attach_x == AttachX::Left);
  CHECK(past.attach_y == AttachY::Bottom);
  CHECK(at_home(homed(past)));
  // The rows whose height is nearest, within their range.
  CHECK(rows_for(kHd, box_height(9), 10) == 9);
  CHECK(rows_for(kHd, box_height(9) + 10.0f, 10) == 9);
  CHECK(rows_for(kHd, 0, 10) == 2);
  CHECK(rows_for(kHd, 1e5f, 10) == 16);
  // The lower third: a box in the top-left corner leaves it where it is; at home it goes above the box.
  const GraceUiPanelDesc page = page_panel(kHd);
  CHECK(page_clear_of(kHd, page, tl_panel).y == page.y);
  CHECK(page_clear_of(kHd, page, box_panel(kHd, home)).y > page.y);
  // Reset's word at the input row's right end, only while the box is away from home.
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "A";
  box.heard_by = {"A"};
  const FourFaces ff;
  const Faces f = ff.faces();
  float scroll = 0;
  HistoryView view;
  for (const bool away : {false, true}) {
    const BoxStyle st = away ? corner : home;
    const GraceUiPanelDesc panel = box_panel(kHd, st);
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    HitMap hits;
    (void)paint_box(p, f, kHd, st, box, EditView{}, nullptr, 0, scroll, view, Addressing{}, &hits);
    CHECK(hits.find(HitKind::Reset).has_value() == away);
    const std::optional<Hit> input = hits.find(HitKind::Input);
    REQUIRE(input);
    CHECK(hits.row_x1 == panel.width - 10.0f);  // the pointer starts at the gear, Reset or not
    // The gear (§3.6): a 32 px button at the row's end, home or away.
    const std::optional<Hit> gear = hits.find(HitKind::Gear);
    REQUIRE(gear);
    CHECK(gear->x1 == hits.row_x1);
    CHECK(gear->x1 - gear->x0 == 32.0f);
    CHECK(gear->y1 - gear->y0 == 32.0f);
    if (away) {
      // A 32 px button before the gear, the input ending before it.
      const Hit reset = *hits.find(HitKind::Reset);
      CHECK(reset.x1 - reset.x0 == 32.0f);
      CHECK(reset.y1 - reset.y0 == 32.0f);
      CHECK(reset.x1 == gear->x0 - kBoxButtonGapPx);
      CHECK(input->x1 == reset.x0 - kBoxButtonGapPx);
      CHECK(reset.y0 >= input->y0);
      CHECK(reset.y1 <= input->y1);
    } else {
      CHECK(input->x1 == gear->x0 - kBoxButtonGapPx);
    }
  }
  // The corners' marks while the pointer is over the box: eight bars more, the one under it in the hover gold.
  const GraceUiPanelDesc panel = box_panel(kHd, home);
  const auto quads = [&](const BoxHover& hover) {
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    (void)paint_box(p, f, kHd, home, box, EditView{}, nullptr, 0, scroll, view, Addressing{}, nullptr, hover);
    std::size_t gold = 0;
    for (const GraceUiDrawVert& v : p.vertices()) gold += v.colour == kHoverGold ? 1 : 0;
    return std::pair{p.vertices().size(), gold};
  };
  const auto [plain, plain_gold] = quads(BoxHover{});
  const auto [over, over_gold] = quads(BoxHover{true, std::nullopt});
  const auto [at_corner, corner_gold] = quads(BoxHover{true, std::uint8_t{3}});
  CHECK(over == plain + 8 * 4);
  CHECK(at_corner == over);
  CHECK(over_gold == plain_gold);
  CHECK(corner_gold == plain_gold + 2 * 4);
}

TEST_CASE("surfaces: the hover (proposal 0012 §3.3): a name brightens and is underlined, a button tinted, a tooltip") {
  proto::ChatBox box;
  box.view = proto::BoxView::Open;
  box.partner = "A";
  box.heard_by = {"A", "B"};
  box.history.push_back(proto::HistoryLine{proto::HistoryLine::Who::Npc, "A", "Hm."});
  const FourFaces ff;
  const Faces f = ff.faces();
  float scroll = 0;
  HistoryView view;
  struct Drawn {
    std::size_t hover_gold = 0, tint = 0, tip_ground = 0, glyphs = 0;
    float tip_top = 1e9f, tip_bottom = -1e9f;
    HitMap hits;
  };
  const auto draw = [&](const BoxStyle& st, const BoxHover& hover) {
    const GraceUiPanelDesc panel = box_panel(kHd, st);
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    Drawn d;
    (void)paint_box(p, f, kHd, st, box, EditView{}, nullptr, 0, scroll, view, Addressing{}, &d.hits, hover);
    for (const GraceUiDrawVert& v : p.vertices()) {
      d.hover_gold += v.colour == kHoverGold ? 1 : 0;
      d.tint += v.colour == faded(kNameGold, kHoverTint) ? 1 : 0;
      if (v.colour == kTipGround) {
        ++d.tip_ground;
        d.tip_top = std::min(d.tip_top, v.y);
        d.tip_bottom = std::max(d.tip_bottom, v.y);
      }
    }
    d.glyphs = p.glyphs();
    return d;
  };
  const BoxStyle home;
  const Drawn plain = draw(home, BoxHover{});
  CHECK(plain.hover_gold == 0);
  CHECK(plain.tint == 0);
  CHECK(plain.tip_ground == 0);
  // A name at the foot under the pointer: its glyphs and an underline in the hover gold; the tooltip only once due.
  const Drawn foot = draw(home, BoxHover{true, std::nullopt, HitKind::Foot, 1});
  CHECK(foot.hover_gold >= 2 * 4);  // B's glyph and its underline
  CHECK(foot.tip_ground == 0);
  CHECK(foot.glyphs == plain.glyphs);
  const Hit b = *plain.hits.find(HitKind::Foot, 1);
  BoxHover due{true, std::nullopt, HitKind::Foot, 1, true, (b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f};
  const Drawn tip = draw(home, due);
  CHECK(tip.tip_ground > 0);
  CHECK(tip.glyphs >= plain.glyphs + 8);  // "Reply to B"
  CHECK(tip.tip_bottom <= due.tip_y);     // above the pointer
  // The speaker of a row, the same; and a tooltip with no room above goes below the pointer.
  const Drawn speaker = draw(home, BoxHover{true, std::nullopt, HitKind::Speaker, 0, true, 100.0f, 4.0f});
  CHECK(speaker.hover_gold >= 2 * 4);
  CHECK(speaker.tip_ground > 0);
  CHECK(speaker.tip_top >= 4.0f);
  // A hint under the pointer: a gold tint over it, no tooltip (its words say what it does).
  const Drawn hint = draw(home, BoxHover{true, std::nullopt, HitKind::Hint, 0, true, 100.0f, 200.0f});
  CHECK(hint.tint == 4);
  CHECK(hint.tip_ground == 0);
  // Reset, away from home: tinted, and its tooltip.
  BoxStyle away = home;
  away.attach_y = AttachY::Top;
  const Drawn reset = draw(away, BoxHover{true, std::nullopt, HitKind::Reset, 0, true, 700.0f, 200.0f});
  CHECK(reset.tint == 4);
  CHECK(reset.tip_ground > 0);
  CHECK(reset.glyphs >= plain.glyphs + 25);  // "Reset Chatbox position to default"
  // The gear (§3.6), home or away: tinted, and its tooltip.
  const Drawn gear = draw(home, BoxHover{true, std::nullopt, HitKind::Gear, 0, true, 860.0f, 200.0f});
  CHECK(gear.tint == 4);
  CHECK(gear.tip_ground > 0);
  CHECK(gear.glyphs >= plain.glyphs + 15);  // "Chat box settings"
}

TEST_CASE("surfaces: the gear's sheet (proposal 0012 §3.6): its place, its steps and bounds, its hits") {
  const FourFaces ff;
  const Faces f = ff.faces();
  const BoxStyle home;
  // Its place: above the box's right end, 6 px clear, 300 px wide at Medium; below the box when there is no room above.
  const BoxRect box = box_rect(kHd, home);
  const BoxRect r = sheet_rect(kHd, home);
  CHECK(r.width == 300.0f);
  CHECK(r.height == 20.0f + 7 * kSheetRowPx + kSheetLinkPx);
  CHECK(r.left + r.width == box.left + box.width);
  CHECK(r.top + r.height == box.top - 6.0f);
  BoxStyle high = home;
  high.attach_y = AttachY::Top;
  high.y = 0;
  const BoxRect hb = box_rect(kHd, high);
  const BoxRect hr = sheet_rect(kHd, high);
  REQUIRE(hb.top < hr.height);
  CHECK(hr.top == hb.top + hb.height + 6.0f);
  BoxStyle large = home;
  large.text = 12;
  CHECK(sheet_rect(kHd, large).width == 360.0f);
  large.text = kBoxText.hi;  // and no larger with the largest words, nor too small to read with the smallest
  CHECK(sheet_rect(kHd, large).width == 360.0f);
  large.text = kBoxText.lo;
  CHECK(sheet_rect(kHd, large).width == 270.0f);
  // Its panel: the bottom anchor's offsets for that rectangle.
  const GraceUiPanelDesc panel = bottom_panel(kHd, r);
  CHECK(panel.anchor == GRACEUI_ANCHOR_BOTTOM);
  CHECK(panel.width == r.width);
  CHECK(panel.height == r.height);
  CHECK(std::floor((kHd.width - panel.width) * 0.5f) + panel.x == r.left);
  CHECK(kHd.height - panel.height - panel.y == r.top);
  CHECK((panel.flags & GRACEUI_PANEL_TAKES_INPUT) == 0);  // the box's holder has the input
  // Its steps, each within the setting's bounds: width and rows by 1, the text by a size, opacity by 5, Times toggled,
  // Reset the first place and size.
  BoxStyle st = home;
  CHECK(sheet_step(st, 0, 1).size_pct == 105);
  CHECK(sheet_step(st, 1, 1).width_pct == 36);
  CHECK(sheet_step(st, 2, -1).rows == 5);
  CHECK(sheet_step(st, 3, 1).text == 11);
  CHECK(sheet_step(st, 3, -1).text == 9);
  CHECK(sheet_step(st, 4, -1).opacity_pct == 75);
  CHECK(sheet_step(st, kSheetTimes, 1).times == !st.times);
  CHECK(sheet_step(st, kSheetTimes, -1).times == !st.times);
  CHECK(sheet_step(st, kSheetRows, 1) == st);
  st.size_pct = kBoxSizePct.lo;
  st.width_pct = kBoxWidthPct.hi;
  st.rows = kBoxRowsRange.lo;
  st.text = kBoxText.hi;
  st.opacity_pct = kBoxOpacityPct.hi;
  CHECK(sheet_step(st, 0, -1).size_pct == kBoxSizePct.lo);
  CHECK(sheet_step(st, 1, 1).width_pct == kBoxWidthPct.hi);
  CHECK(sheet_step(st, 2, -1).rows == kBoxRowsRange.lo);
  CHECK(sheet_step(st, 3, 1).text == kBoxText.hi);
  CHECK(sheet_step(st, 4, 1).opacity_pct == kBoxOpacityPct.hi);
  st.attach_y = AttachY::Top;
  CHECK(sheet_step(st, kSheetReset, 1) == homed(st));
  CHECK(at_home(sheet_step(st, kSheetReset, 1)));
  // Its hits: − and + for the five steppers, a button each for Times and Reset, the link only where GraceUI can open
  // the page; all within the panel.
  const auto paint = [&](const BoxStyle& s, const SheetView& v, HitMap& hits) {
    const BoxRect sr = sheet_rect(kHd, s);
    Painter p;
    p.reset(sr.width, sr.height, kWhite, 0.5f, 0.5f);
    paint_sheet(p, f, kHd, s, v, &hits);
    std::size_t dimmed = 0, tint = 0;
    for (const GraceUiDrawVert& vx : p.vertices()) {
      dimmed += vx.colour == faded(kNameGold, 0.4f) ? 1 : 0;
      tint += vx.colour == faded(kNameGold, kHoverTint) ? 1 : 0;
    }
    return std::tuple{p.vertices().size(), dimmed, tint, sr};
  };
  HitMap hits;
  const auto [plain_v, plain_dim, plain_tint, sr] = paint(home, SheetView{}, hits);
  CHECK(hits.count == 12);
  for (std::size_t i = 0; i < kSheetTimes; ++i) {
    CHECK(hits.find(HitKind::SheetDown, i).has_value());
    CHECK(hits.find(HitKind::SheetUp, i).has_value());
  }
  CHECK(hits.find(HitKind::SheetRow, kSheetTimes).has_value());
  CHECK(hits.find(HitKind::SheetRow, kSheetReset).has_value());
  CHECK_FALSE(hits.find(HitKind::SheetLink).has_value());
  for (std::size_t i = 0; i < hits.count; ++i) {
    const Hit& h = hits.hits[i];
    CHECK(h.x0 >= 0);
    CHECK(h.y0 >= 0);
    CHECK(h.x1 <= sr.width);
    CHECK(h.y1 <= sr.height);
    if (h.kind == HitKind::SheetDown || h.kind == HitKind::SheetUp) CHECK(h.x1 - h.x0 == kSheetStepPx);
  }
  // Each row's hits lie in its row, top to bottom.
  CHECK(hits.find(HitKind::SheetUp, 0)->y1 <= hits.find(HitKind::SheetUp, 1)->y0);
  CHECK(hits.find(HitKind::SheetRow, kSheetTimes)->y1 <= hits.find(HitKind::SheetRow, kSheetReset)->y0);
  CHECK(plain_dim == 0);  // the defaults are at no bound
  CHECK(plain_tint == 0);
  // At its bounds a step's button is dimmed; the pointer over one tints it; the ring where the keys moved the focus.
  HitMap at_bounds;
  const auto [bv, bound_dim, bt, bsr] = paint(st, SheetView{}, at_bounds);
  CHECK(bound_dim > 0);
  HitMap tinted_hits;
  SheetView over;
  over.hover_kind = HitKind::SheetUp;
  over.hover_index = 2;
  CHECK(std::get<2>(paint(home, over, tinted_hits)) == 4);
  SheetView ring;
  ring.focus = 3;
  ring.focus_shown = true;
  HitMap ring_hits;
  CHECK(std::get<0>(paint(home, ring, ring_hits)) > plain_v);
  SheetView link;
  link.link = true;
  HitMap link_hits;
  (void)paint(home, link, link_hits);
  CHECK(link_hits.find(HitKind::SheetLink).has_value());
}

TEST_CASE("surfaces: the picked listener fades in: its name alone at the fade's alpha, the rest of the row whole") {
  // NPC §5.1, O218 (g); proposal 0012 §3.5: at the pick, the name takes the dots' place, fading in over 120 ms.
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Strip;
  proto::HistoryLine you = said(Who::Tarnished, "", "Good evening.");
  you.to = Who::Npc;
  you.listener = "Moss-Weaver";
  box.history = {said(Who::Tarnished, "", "Earlier."), you};
  box.history[0].to = Who::Npc;
  box.history[0].listener = "Moss-Weaver";
  float scroll = 0;
  // The names face's quads (u 0.6) by alpha: whole, or the fade's.
  const auto alphas = [](const Painter& p) {
    std::map<std::uint32_t, std::size_t> out;
    for (const GraceUiDrawVert& v : p.vertices()) {
      if (std::abs(v.u - 0.6f) < 1e-6f) ++out[v.colour >> 24];
    }
    for (auto& [a, n] : out) n /= 2;
    return out;
  };
  const std::size_t name = std::string("Moss-Weaver").size(), you_quads = std::string("You").size();
  for (const float fade : {0.0f, 0.5f, 1.0f}) {
    CAPTURE(fade);
    HistoryView view;
    view.fade_line = 1;
    view.fade = fade;
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    (void)paint_box(p, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
    const auto a = alphas(p);
    const auto faded_a = static_cast<std::uint32_t>(std::lround(fade * 255.0f));
    if (fade < 1.0f) {
      CHECK(a.at(255) == 2 * you_quads + name);  // both "You"s and the earlier line's listener
      CHECK((a.contains(faded_a) ? a.at(faded_a) : 0) == (fade > 0.0f ? name : 0));  // the picked one's; none at 0
      CHECK(a.size() == (fade > 0.0f ? 2u : 1u));
    } else {
      CHECK(a.at(255) == 2 * (you_quads + name));
    }
  }
}

TEST_CASE("surfaces: the picked line's words stand at the name's place while it fades in, never touching it") {
  // O218 (g), GraceUI's GR60: the name is laid out whole from the first list, so the words move once, from the dots'
  // place straight to their settled one past the name and its space, and only the name's alpha finishes; the settled
  // wrap throughout.
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  float scroll = 0;
  // The left edge of the italic words (u 0.35) on the first row, and the rows they take (two edges a row).
  const auto words = [&](const proto::HistoryLine& line, HistoryView view) {
    proto::ChatBox box;
    box.view = proto::BoxView::Strip;
    box.history = {line};
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    (void)paint_box(p, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
    std::map<float, float> left;  // a row's top by its leftmost x
    for (const GraceUiDrawVert& v : p.vertices()) {
      if (std::abs(v.u - 0.35f) > 1e-6f) continue;
      const auto [it, fresh] = left.try_emplace(v.y, v.x);
      if (!fresh) it->second = std::min(it->second, v.x);
    }
    REQUIRE_FALSE(left.empty());
    return std::make_pair(left.begin()->second, left.size());
  };
  proto::HistoryLine line = said(Who::Tarnished, "", "Good evening.");
  line.to = Who::Npc;
  line.picking = true;
  HistoryView dots;
  dots.dots = kPickingDots;
  const auto [at_dots, dot_rows] = words(line, dots);
  line.picking = false;
  line.listener = "Moss-Weaver";
  const auto [settled, rows] = words(line, HistoryView{});
  REQUIRE(settled > at_dots + 10.0f);  // the name is wider than the four dots
  for (const float fade : {0.0f, 0.5f, 1.0f}) {
    CAPTURE(fade);
    HistoryView view;
    view.fade_line = 0;
    view.fade = fade;
    const auto [x, n] = words(line, view);
    CHECK(x == doctest::Approx(settled).epsilon(0.002));
    CHECK(n == rows);
  }
  CHECK(dot_rows == rows);
}

TEST_CASE("surfaces: a line whose listener is being picked: \"You ›\" and its dots, filled once, four at most") {
  // NPC §5.1, O218 (g); proposal 0012 §3.5: none before 150 ms, then one and one more every 300 ms, held at four.
  CHECK(picking_dots(0) == 0);
  CHECK(picking_dots(149) == 0);
  CHECK(picking_dots(150) == 1);
  CHECK(picking_dots(449) == 1);
  CHECK(picking_dots(450) == 2);
  CHECK(picking_dots(750) == 3);
  CHECK(picking_dots(1050) == 4);
  CHECK(picking_dots(60000) == kPickingDots);
  using Who = proto::HistoryLine::Who;
  const FourFaces ff;
  const Faces f = ff.faces();
  const GraceUiPanelDesc panel = box_panel(kHd);
  proto::ChatBox box;
  box.view = proto::BoxView::Strip;
  proto::HistoryLine you = said(Who::Tarnished, "", "Good evening.");
  you.to = Who::Npc;
  you.picking = true;
  box.history = {you};
  float scroll = 0;
  for (const std::uint8_t dots : {std::uint8_t{0}, std::uint8_t{2}, std::uint8_t{4}}) {
    CAPTURE(int{dots});
    HistoryView view;
    view.dots = dots;
    Painter p;
    p.reset(panel.width, panel.height, kWhite, 0.5f, 0.5f);
    (void)paint_box(p, f, kHd, BoxStyle{}, box, EditView{}, nullptr, 0, scroll, view);
    // "You", then the arrow from the start, then the dots shown so far in the listener's place; the words as ever.
    CHECK(quads_of(p, 0.6f) == std::string("You").size() + dots);
    CHECK(quads_of(p, 0.83f) == 1);
    CHECK(quads_of(p, 0.35f) == std::string("Goodevening.").size());
  }
}
