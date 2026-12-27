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
  CHECK(desc.anchor == GRACEUI_ANCHOR_TOP_LEFT);
  CHECK(desc.width == kHd.width);  // the list stands at either side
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
  CHECK(menu.left >= 902.0f);
  st::View other = list_of(13, 4);
  other.left = true;
  CHECK(paint(other, false).first.left == kEdgePx);  // put at the other side
  CHECK(paint(other, false).first.width == game.width);
  CHECK(paint(other, true).first.left == menu.left);  // over the menu there is one place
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
  // On a low screen the other steps go first, then the end of the words: the keys and the note's box stay.
  const surfaces::Display low{1280, 720, 1.0f, 1.0f};
  st::View much = list_of(13, 6);
  much.words = {std::string(), "What should happen: it is there."};
  for (int i = 0; i < 40; ++i) much.words[0] += "a word of it ";
  much.typing = st::Typing{"A note.", {"one", "two", "three", "four"}, {3, 4}, {3, 4}, true};
  const GraceUiPanelDesc small = steps_panel(low);
  surfaces::Painter q;
  q.reset(small.width, small.height, 0x7E01, 0.5f, 0.5f);
  const surfaces::BoxRect fits = paint_steps(q, face.faces(), low, much, false);
  CHECK(fits.top + fits.height < small.height);
  bool caret = false;  // the caret's thin bar is there, whole and above the card's foot
  for (const GraceUiDrawVert& at : q.vertices()) {
    caret = caret || (at.colour == surfaces::kNameGold && at.x > fits.left + fits.width / 4 &&
                      at.y > fits.height * 0.7f);
  }
  CHECK(caret);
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

TEST_CASE("steps in the picture: a note's rows and the caret's place") {
  const FakeFace face;
  const surfaces::Faces f = face.faces();
  // Ten letters fit: a line the field broke is one row, a longer one is broken after its last blank (which may
  // hang over the edge), a word too long where the width ends, and no letter is lost.
  st::Typing t;
  t.lines = {"one two", "", "three four five", "abcdefghijklmno"};
  const std::vector<NoteRow> rows = note_rows(f.ui, 20.0f, t, 100.0f);
  std::vector<std::u32string> words;
  for (const NoteRow& r : rows) words.push_back(r.text);
  CHECK(words == std::vector<std::u32string>{U"one two", U"", U"three four ", U"five", U"abcdefghij", U"klmno"});
  CHECK(rows[3].line == 2);
  CHECK(rows[3].from == 11);
  CHECK(caret_row(rows, {0, 7}) == 0);
  CHECK(caret_row(rows, {1, 0}) == 1);
  CHECK(caret_row(rows, {2, 10}) == 2);
  CHECK(caret_row(rows, {2, 11}) == 3);
  CHECK(caret_row(rows, {3, 15}) == 5);
  CHECK(caret_row(rows, {99, 0}) == 5);
  CHECK(note_rows(f.ui, 20.0f, {}, 100.0f).size() == 1);  // no word yet: an empty row, where the caret stands
  CHECK(note_rows(f.ui, 20.0f, t, 1.0f).size() > 20);     // no room at all: a letter a row, and it ends
}

TEST_CASE("steps in the picture: a note is written in the list and over the menu") {
  const FakeFace face;
  const GraceUiPanelDesc desc = steps_panel(kHd);
  const auto paint = [&](const st::View& v, bool menu) {
    surfaces::Painter p;
    p.reset(desc.width, desc.height, 0x7E01, 0.5f, 0.5f);
    const surfaces::BoxRect card = paint_steps(p, face.faces(), kHd, v, menu);
    std::size_t marked = 0, gold = 0;
    for (const GraceUiDrawVert& at : p.vertices()) {
      marked += at.colour == kMarkedGround ? 1u : 0u;
      gold += at.colour == surfaces::kNameGold ? 1u : 0u;
    }
    struct Seen {
      surfaces::BoxRect card;
      std::size_t glyphs, marked, gold;
    };
    return Seen{card, p.glyphs(), marked, gold};
  };
  const st::View plain = list_of(5, 1);
  st::View v = plain;
  v.typing = st::Typing{"A note. Enter keeps it, Escape drops it.", {""}, {}, {}, true};
  for (const bool menu : {false, true}) {
    CAPTURE(menu);
    const auto before = paint(plain, menu);
    const auto empty = paint(v, menu);
    CHECK(empty.card.height > before.card.height);
    CHECK(empty.marked == 0);
    // Every letter typed is there at once; the box has two lines from the first on and doesn't jump with the second.
    st::View more = v;
    more.typing->lines = {"which", "one?"};
    more.typing->from = more.typing->to = {1, 4};
    const auto two = paint(more, menu);
    CHECK(two.glyphs == empty.glyphs + 9);
    CHECK(two.card.height == empty.card.height);
    CHECK(two.gold == empty.gold);
    more.typing->from = {0, 2};  // marked from the first line into the second: a piece of each
    CHECK(paint(more, menu).marked == 8);
    more.typing->from = {1, 4};
    more.typing->live = false;  // another window has the keys: no caret, and the edge is dim
    CHECK(paint(more, menu).gold < two.gold);
    // A long note shows its end, and the box ends to grow.
    more.typing->live = true;
    for (int i = 0; i < 30; ++i) more.typing->lines.push_back("a line of it");
    more.typing->from = more.typing->to = {31, 12};
    const auto far = paint(more, menu);
    CHECK(far.card.height > two.card.height);
    more.typing->lines.resize(16);
    more.typing->from = more.typing->to = {15, 12};
    CHECK(paint(more, menu).card.height == far.card.height);
  }
  // Past the list's end there is the note alone, in the same place and form.
  st::View alone;
  alone.heading = "EldenNet";
  alone.typing = v.typing;
  for (const bool menu : {false, true}) {
    CHECK(paint(alone, menu).card.height > 60.0f);
    CHECK(paint(alone, menu).card.height < paint(v, menu).card.height + 1.0f);
    CHECK(paint(alone, menu).gold > 0);
  }
  // What the round asks is lit and gives its place to the box; a key's word stands in both forms.
  st::View asked = plain;
  asked.question = "Step 1 was not gathered: what did you see? Press Scroll Lock.";
  CHECK(paint(asked, false).glyphs > paint(plain, false).glyphs);
  asked.typing = v.typing;
  CHECK(paint(asked, false).glyphs == paint(v, false).glyphs);
  st::View told = plain;
  told.said = "Picture kept.";
  CHECK(paint(told, false).glyphs == paint(plain, false).glyphs + 12);
  CHECK(paint(told, true).glyphs == paint(plain, true).glyphs + 12);
  told.rows[0].said = "Got it.";
  CHECK(paint(told, false).glyphs == paint(plain, false).glyphs + 18);
}

TEST_CASE("steps in the picture: the strip stays while the menu is left for another window") {
  MenuLook look;
  CHECK_FALSE(look.strip(false, true, 1000));
  CHECK_FALSE(look.strip(false, false, 1100));  // no menu was open: the list, wherever the tester is
  CHECK(look.strip(true, true, 2000));
  // The note's field takes the keyboard: the menu stays drawn and says no more that it is open.
  CHECK(look.strip(false, true, 2100));  // the launcher's word comes a moment later
  CHECK(look.strip(false, false, 2200));
  CHECK(look.strip(false, false, 60'000));
  CHECK(look.strip(false, true, 60'100));  // back in the game, and the menu says so again
  CHECK(look.strip(true, true, 60'500));
  CHECK(look.strip(false, true, 60'600));  // closed: the list comes back a moment later
  CHECK_FALSE(look.strip(false, true, 60'500 + MenuLook::kTellMs));
  // Closed by the time the game is in front again.
  CHECK(look.strip(true, true, 70'000));
  CHECK(look.strip(false, false, 70'200));
  CHECK(look.strip(false, true, 70'200 + MenuLook::kBackMs - 1));
  CHECK_FALSE(look.strip(false, true, 70'200 + MenuLook::kBackMs));
  CHECK_FALSE(look.strip(false, false, 80'000));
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
