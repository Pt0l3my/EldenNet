// A package's test steps in the game's picture (steps.hpp): which rows are drawn, where the card stands in its two
// forms, that its list passes GraceUI's checks, and what the callback of each frame tells and answers.
#include <doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "en/overlay/steps.hpp"

using namespace en::overlay::steps;
namespace surfaces = en::overlay::surfaces;
namespace st = en::proto::steps;

namespace {

// An invented face: printable ASCII, 10 px wide at a baked 20 px.
struct FakeFace {
  std::vector<GraceUiGlyph> glyphs;
  GraceUiGlyphTable table{};
  FakeFace() {
    for (char32_t c = 0x20; c < 0x7F; ++c) {
      GraceUiGlyph g{};
      g.code_point = c;
      g.advance = 10.0f;
      if (c != U' ') {
        g.x0 = 1;
        g.y0 = 2;
        g.x1 = 9;
        g.y1 = 18;
        g.u1 = 0.2f;
        g.v1 = 0.2f;
      }
      glyphs.push_back(g);
    }
    table.size = sizeof table;
    table.generation = 1;
    table.face_id = 16;
    table.glyph_count = static_cast<std::uint32_t>(glyphs.size());
    table.pixel_height = 20.0f;
    table.ascent = 16.0f;
    table.descent = -4.0f;
    table.atlas = 0xA71A5;
    table.glyphs = glyphs.data();
  }
  [[nodiscard]] surfaces::Faces faces() const {
    surfaces::Faces f;
    f.text = f.ui = surfaces::Face::of(table);
    return f;
  }
};

const surfaces::Display kHd{1920, 1080, 1.0f, 1.0f};

st::View list_of(std::size_t n, std::size_t now) {
  st::View v;
  v.heading = "EldenNet: step " + std::to_string(now + 1) + " of " + std::to_string(n);
  for (std::size_t i = 0; i < n; ++i) {
    v.rows.push_back({"Step " + std::to_string(i + 1), i <= now ? "0:07" : "",
                      i < now ? st::Sign::Done : i == now ? st::Sign::Now : st::Sign::Later});
  }
  v.brief = "Press F5, open the page and leave the menu open for one minute. Then close it and look at the game again.";
  v.words = {"Where: anywhere outside", v.brief, "About 2 minutes."};
  v.keys = {"As it should be: Pause", "Went wrong: F10", "Skip: F8", "Picture: F9"};
  v.note = "To write a note: press Scroll Lock.";
  return v;
}

// The rectangle every vertex lies in.
surfaces::BoxRect bounds(const surfaces::Painter& p) {
  float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
  for (const GraceUiDrawVert& v : p.vertices()) {
    x0 = std::min(x0, v.x);
    y0 = std::min(y0, v.y);
    x1 = std::max(x1, v.x);
    y1 = std::max(y1, v.y);
  }
  return {x0, y0, x1 - x0, y1 - y0};
}

}  // namespace

TEST_CASE("steps in the picture: which rows are drawn") {
  CHECK(rows_shown(list_of(7, 0)).to == 7);  // a short list whole
  const auto span = [](std::size_t n, std::size_t now) {
    const Span s = rows_shown(list_of(n, now));
    return std::pair{s.from, s.to};
  };
  CHECK(span(13, 0) == std::pair<std::size_t, std::size_t>{0, 4});
  CHECK(span(13, 1) == std::pair<std::size_t, std::size_t>{0, 4});
  CHECK(span(13, 5) == std::pair<std::size_t, std::size_t>{4, 8});
  CHECK(span(13, 12) == std::pair<std::size_t, std::size_t>{9, 13});
  CHECK(span(13, 99) == std::pair<std::size_t, std::size_t>{9, 13});  // none under way: about the end
}

TEST_CASE("steps in the picture: the card beside the game, and over the menu") {
  const FakeFace face;
  const GraceUiPanelDesc desc = steps_panel(kHd);
  CHECK(desc.layer == GRACEUI_LAYER_MODAL);  // over the menu
  CHECK(desc.flags == 0);                    // and it takes no input
  CHECK(desc.anchor == GRACEUI_ANCHOR_TOP_RIGHT);
  CHECK(desc.y + desc.height <= kHd.height);
  const auto paint = [&](const st::View& v, bool menu) {
    surfaces::Painter p;
    p.reset(desc.width, desc.height, 0x7E01, 0.5f, 0.5f);
    const surfaces::BoxRect card = paint_steps(p, face.faces(), kHd, v, menu);
    const surfaces::BoxRect in = bounds(p);
    CHECK_FALSE(p.empty());
    CHECK(in.top >= -0.51f);  // the edge's fringe
    CHECK(in.top + in.height <= desc.height + 0.51f);
    CHECK(p.vertices().size() * sizeof(GraceUiDrawVert) <= GRACEUI_DRAW_VERTEX_BYTES_MAX);
    return std::pair{card, p.glyphs()};
  };
  const auto [game, game_glyphs] = paint(list_of(13, 4), false);
  const auto [menu, menu_glyphs] = paint(list_of(13, 4), true);
  CHECK(game.top == 0.0f);
  CHECK(game.left + game.width == desc.width - kEdgePx);  // at the top right
  CHECK(menu.top + menu.height == desc.height);           // on the menu's foot, clear of its key hints
  CHECK(kHd.width - desc.width + menu.left >= 902.0f);
  CHECK(menu.height <= 60.0f);
  CHECK(menu.height >= kFootPx);
  CHECK(menu_glyphs < game_glyphs);  // the step alone
  // With a larger menu its hints are longer, and the strip is narrower; it stays on the screen on a small one too.
  for (const surfaces::Display& d : {surfaces::Display{1920, 1080, 1.2f, 1.0f}, surfaces::Display{1280, 800, 0.74f, 1.0f},
                                     surfaces::Display{1024, 768, 0.71f, 1.0f}, surfaces::Display{640, 480, 0.44f, 1.0f},
                                     surfaces::Display{3440, 1440, 1.33f, 1.0f}}) {
    const GraceUiPanelDesc at = steps_panel(d);
    surfaces::Painter p;
    p.reset(at.width, at.height, 0x7E01, 0.5f, 0.5f);
    const surfaces::BoxRect strip = paint_steps(p, face.faces(), d, list_of(9, 3), true);
    CAPTURE(d.width);
    CHECK(d.width - at.width + strip.left >= 900.0f * d.content_scale);
    CHECK(strip.left >= 0.0f);
    CHECK(strip.top >= 0.0f);
    p.reset(at.width, at.height, 0x7E01, 0.5f, 0.5f);
    CHECK(paint_steps(p, face.faces(), d, list_of(9, 3), false).left >= 0.0f);
  }
  // The longest list the file allows, its texts at their limits, still ends on the screen.
  st::View far = list_of(40, 20);
  for (st::Row& r : far.rows) r.title = std::string(27, 'w') + " " + std::string(28, 'w');
  far.words.assign(1, std::string());
  for (int i = 0; i < 160; ++i) far.words[0] += "word is ";
  far.brief = far.words[0];
  const auto [tall, glyphs] = paint(far, false);
  CHECK(tall.top + tall.height <= desc.height);
  CHECK(glyphs > 500);
  CHECK(paint(far, true).first.height <= 100.0f);  // and over the menu it stays a strip
  // No step under way, and nothing but a heading: a card all the same.
  st::View done = list_of(3, 9);
  done.words.clear();
  done.brief.clear();
  CHECK(paint(done, false).first.height > 0.0f);
  CHECK(paint(done, true).first.height > 0.0f);
}

TEST_CASE("steps in the picture: what each frame tells and answers") {
  auto share = std::make_unique<st::Share>();
  st::prepare(*share, 1);
  Teller teller(*share, 0x7E01);
  GraceUiPresentFrame frame{};
  frame.size = sizeof frame;
  frame.time_us = 5'000'000;
  GraceUiDrawList list{};
  CHECK(Teller::on_present(&teller, &frame, &list) == GRACEUI_PRESENT_KEEP);
  CHECK(st::in_picture(*share, 5'200));
  CHECK_FALSE(teller.menu());
  frame.flags = GRACEUI_PRESENT_MENU_OPEN;
  frame.time_us = 9'000'000;
  CHECK(Teller::on_present(&teller, &frame, &list) == GRACEUI_PRESENT_KEEP);
  CHECK(teller.menu());
  // A picture is taken: a list that shows nothing instead of the last one, each such frame counted, and the section
  // says nothing of a frame with the list.
  share->away.store(1);
  frame.time_us = 20'000'000;
  CHECK(Teller::on_present(&teller, &frame, &list) == GRACEUI_PRESENT_DRAW);
  CHECK(share->gone.load() == 1);
  CHECK(share->drawn_ms.load() == 9'000);
  REQUIRE(list.command_count == 1);
  REQUIRE(list.vertex_count == 3);
  for (std::uint32_t i = 0; i < 3; ++i) CHECK(list.vertices[i].colour == 0);
  CHECK(list.commands[0].texture == 0x7E01);
  CHECK(list.commands[0].clip_x1 > list.commands[0].clip_x0);
  share->away.store(0);
  CHECK(Teller::on_present(&teller, &frame, &list) == GRACEUI_PRESENT_KEEP);
  CHECK(share->drawn_ms.load() == 20'000);
  CHECK(Teller::on_present(nullptr, &frame, &list) == GRACEUI_PRESENT_KEEP);
}
