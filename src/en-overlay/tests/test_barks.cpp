// The feed and the labels (barks.hpp), in every build: the distance steps, the projection and the edge, the label's
// wrap, and the stage over time on an invented glyph table and invented render feeds: BarkShown on the first frame,
// the feed's three lines and four seconds, a label's place, look and hold, the chevron within 12 m, the drops (late,
// off screen), at most two labels, a page over them, a line let go of, the persistence, the smoothing, the overlaps, no
// name on a label, the scale, and no allocation per frame after warm-up.
#include <doctest.h>

#include <cmath>
#include <string>
#include <vector>

#include "alloc_watch.hpp"
#include "en/overlay/barks.hpp"

using namespace en::overlay::barks;
namespace proto = en::proto;
namespace sf = en::overlay::surfaces;

namespace {

constexpr std::uint64_t kAtlas = 0xA71A5;
constexpr std::uint64_t kWhite = 0x7E01;

// An invented face: printable ASCII, 10 px wide at a baked 20 px, its quad 1 to 9 across and 2 to 18 down; the space
// has no quad; no chevron glyphs, so a chevron draws U+FFFD's.
struct FakeFace {
  std::vector<GraceUiGlyph> glyphs;
  GraceUiGlyphTable table{};
  FakeFace() {
    std::vector<char32_t> cps;
    for (char32_t c = 0x20; c < 0x7F; ++c) cps.push_back(c);
    cps.push_back(U'…');
    cps.push_back(0xFFFD);
    for (const char32_t c : cps) {
      GraceUiGlyph g{};
      g.code_point = c;
      g.advance = 10.0f;
      if (c != U' ') {
        g.x0 = 1;
        g.y0 = 2;
        g.x1 = 9;
        g.y1 = 18;
        g.u0 = 0.1f;
        g.v0 = 0.2f;
        g.u1 = 0.3f;
        g.v1 = 0.4f;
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
    table.atlas = kAtlas;
    table.glyphs = glyphs.data();
  }
  Faces faces() const {
    Faces f;
    f.text = sf::Face::of(table);
    f.ui = sf::Face::of(table);
    return f;
  }
};

const Display kHd{1920, 1080, 1.0f, 1.0f};
constexpr proto::ChrHandle kA{0xA1};
constexpr proto::ChrHandle kB{0xB2};
constexpr proto::ChrHandle kC{0xC3};

// The camera at the origin looking along +z, up +y, right +x (the reading barks.hpp states), 0.9 rad tall.
proto::RenderFeed camera_feed() {
  proto::RenderFeed f;
  f.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  f.fov_rad = 0.9f;
  f.aspect = 16.0f / 9.0f;
  f.camera_ok = true;
  return f;
}

// A head whose label anchor (2 m above it) is at (x, y, z).
void head(proto::RenderFeed& f, proto::ChrHandle h, float x, float y, float z, bool present = true) {
  (void)f.heads.try_push_back(proto::Head{h, {x, y - kLabelHeightM, z}, present});
}

proto::BarkView line(std::uint32_t id, proto::ChrHandle who, std::string text, std::string name = {},
                     std::uint64_t deadline = 100'000, std::uint32_t hold = 2000,
                     proto::BarkSurface surface = proto::BarkSurface::Label) {
  proto::BarkView v;
  v.id = id;
  v.speaker = who;
  v.name = std::move(name);
  v.text = std::move(text);
  v.surface = surface;
  v.deadline_ms = deadline;
  v.hold_ms = hold;
  return v;
}

struct Rig {
  FakeFace face;
  Faces f = face.faces();
  Display d = kHd;
  Stage stage;
  sf::Painter painter;
  std::vector<proto::UiEvent> events;
  std::vector<ShownNote> notes;
  bool page = false;

  // One frame at `now`: the model's lines and the camera, painted, submitted, and the drops taken.
  void frame(const std::vector<proto::BarkView>& barks, const Camera& camera, std::uint64_t now) {
    stage.update(barks, camera, page, d, f, now);
    painter.reset(d.width, d.height, kWhite, 0.5f, 0.5f);
    stage.paint(painter, f, d, now);
    stage.submitted(now, events, &notes);
    stage.take_dropped(events);
  }
  Stage::Look look(std::uint32_t id, std::uint64_t now) const { return stage.look(id, f, d, now); }
  std::size_t shown(std::uint32_t id) const {
    std::size_t n = 0;
    for (const proto::UiEvent& e : events) {
      if (const auto* s = std::get_if<proto::UiEvent::BarkShown>(&e.event); s != nullptr && s->id == id) ++n;
    }
    return n;
  }
  std::optional<proto::BarkDrop> dropped(std::uint32_t id) const {
    for (const proto::UiEvent& e : events) {
      if (const auto* x = std::get_if<proto::UiEvent::BarkDropped>(&e.event); x != nullptr && x->id == id) {
        return x->reason;
      }
    }
    return std::nullopt;
  }
};

}  // namespace

TEST_CASE("barks: the distance steps, with 0.75 m of hysteresis") {
  CHECK(distance_step(3.0f, std::nullopt) == 0);
  CHECK(distance_step(5.0f, std::nullopt) == 0);
  CHECK(distance_step(5.1f, std::nullopt) == 1);
  CHECK(distance_step(25.0f, std::nullopt) == 4);
  CHECK(distance_step(300.0f, std::nullopt) == 5);
  CHECK(kSteps[1].scale == doctest::Approx(0.90f));
  CHECK(kSteps[3].opacity == doctest::Approx(0.80f));
  // Past a bound by less than the hysteresis, the step holds; past it by more, it moves; and back the same way.
  CHECK(distance_step(5.5f, 0) == 0);
  CHECK(distance_step(5.8f, 0) == 1);
  CHECK(distance_step(4.5f, 1) == 1);
  CHECK(distance_step(4.2f, 1) == 0);
  CHECK(distance_step(29.5f, 5) == 5);
  CHECK(distance_step(29.0f, 5) == 4);
  CHECK(distance_step(29.0f, 4) == 4);
  CHECK(distance_step(3.0f, 5) == 0);  // far in at once: every step passed
}

TEST_CASE("barks: the projection through the render feed's camera, and the screen's edge") {
  const proto::RenderFeed cam = camera_feed();
  const float aspect = 16.0f / 9.0f;
  // Straight ahead: the centre, on screen, 10 m away.
  Projection p = project(cam, {0, 0, 10}, aspect);
  CHECK_FALSE(p.behind);
  CHECK(p.on_screen);
  CHECK(p.ndc_x == doctest::Approx(0.0f));
  CHECK(p.ndc_y == doctest::Approx(0.0f));
  CHECK(p.dist_m == doctest::Approx(10.0f));
  const auto centre = to_pixels(kHd, p.ndc_x, p.ndc_y);
  CHECK(centre[0] == doctest::Approx(960.0f));
  CHECK(centre[1] == doctest::Approx(540.0f));
  // Up and to the right, within the frustum: ndc = x / (z tan(fov/2) aspect), y / (z tan(fov/2)).
  const float t = std::tan(0.45f);
  p = project(cam, {2, 1, 10}, aspect);
  CHECK(p.ndc_x == doctest::Approx(2.0f / (10.0f * t * aspect)));
  CHECK(p.ndc_y == doctest::Approx(1.0f / (10.0f * t)));
  CHECK(to_pixels(kHd, p.ndc_x, p.ndc_y)[1] < 540.0f);  // up the screen
  // Past |ndc.x| 0.97: off screen, to the right.
  p = project(cam, {20, 0, 10}, aspect);
  CHECK_FALSE(p.behind);
  CHECK_FALSE(p.on_screen);
  CHECK(p.dir_x > 0.9f);
  // Behind (w <= 0.1): never on screen, its direction kept.
  p = project(cam, {-3, 0, 0.05f}, aspect);
  CHECK(p.behind);
  CHECK_FALSE(p.on_screen);
  CHECK(p.dir_x < -0.9f);
  // A camera elsewhere and turned: at (100, 0, 50), its forward along +x (right along -z), a point 8 m ahead.
  proto::RenderFeed turned = camera_feed();
  turned.view = {0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 100, 0, 50, 1};
  p = project(turned, {108, 0, 50}, aspect);
  CHECK(p.on_screen);
  CHECK(p.ndc_x == doctest::Approx(0.0f));
  CHECK(p.dist_m == doctest::Approx(8.0f));
  // A camera that gives nothing: behind, nothing on screen.
  proto::RenderFeed broken = camera_feed();
  broken.fov_rad = 0;
  CHECK(project(broken, {0, 0, 10}, aspect).behind);
  // The edge, 3% in: right, left, top and a corner's direction.
  auto e = edge_point(kHd, 1, 0);
  CHECK(e[0] == doctest::Approx(1920.0f - 57.6f));
  CHECK(e[1] == doctest::Approx(540.0f));
  e = edge_point(kHd, -1, 0);
  CHECK(e[0] == doctest::Approx(57.6f));
  e = edge_point(kHd, 0, 1);
  CHECK(e[1] == doctest::Approx(32.4f));
  e = edge_point(kHd, 0.5f, -0.866f);
  CHECK(e[1] == doctest::Approx(1080.0f - 32.4f));  // the bottom edge comes first
  CHECK(e[0] < 1920.0f - 57.6f);
}

TEST_CASE("barks: a label's text is laid out once, at 32 characters and two lines") {
  const auto two = wrap_chars(U"Hold the line here, all of you, and do not let a single one of them through", 32, 2);
  REQUIRE(two.size() == 2);
  CHECK(two[0] == U"Hold the line here, all of you,");
  CHECK(two[1].size() <= 32);
  CHECK(two[1].back() == U'…');
  CHECK(wrap_chars(U"Short one.", 32, 2) == std::vector<std::u32string>{U"Short one."});
  const auto cut = wrap_chars(std::u32string(40, U'a'), 32, 2);
  REQUIRE(cut.size() == 2);
  CHECK(cut[0].size() == 32);
  CHECK(cut[1].size() == 8);
  CHECK(wrap_chars(U"", 32, 2).empty());
  const GraceUiPanelDesc panel = barks_panel(kHd);
  CHECK(panel.layer == GRACEUI_LAYER_HUD);
  CHECK(panel.width == 1920.0f);
  CHECK(panel.height == 1080.0f);
  CHECK((panel.flags & GRACEUI_PANEL_TAKES_INPUT) == 0);
}

TEST_CASE("barks: without the camera, the feed alone; BarkShown on the first frame; 4 s, then 350 ms") {
  Rig r;
  const std::vector<proto::BarkView> m = {line(1, kA, "Over there!", "Castle soldier")};
  r.frame(m, Camera{}, 1000);
  CHECK(r.shown(1) == 1);
  REQUIRE(r.notes.size() == 1);
  CHECK_FALSE(r.notes[0].label);
  CHECK_FALSE(r.notes[0].chevron);
  auto l = r.look(1, 1000);
  CHECK(l.feed > 0.0f);
  CHECK_FALSE(l.label);
  CHECK(r.painter.glyphs() > 0);
  CHECK(r.stage.counts().shown == 1);
  // Shown once, whatever the frames after.
  r.frame(m, Camera{}, 1100);
  CHECK(r.shown(1) == 1);
  CHECK(r.look(1, 1100).feed == doctest::Approx(1.0f));
  CHECK(r.look(1, 4900).feed == doctest::Approx(1.0f));
  CHECK(r.look(1, 5175).feed == doctest::Approx(0.5f));
  // The model lists it until the 4 s are over; then its own fade ends it.
  r.frame({}, Camera{}, 5000);
  CHECK(r.look(1, 5000).listed);
  r.frame({}, Camera{}, 5400);
  CHECK_FALSE(r.look(1, 5400).listed);
  CHECK(r.stage.empty());
  // A camera too old is no camera.
  Rig s;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 4);
  s.frame(m, Camera{&cam, 1000}, 1600);
  CHECK_FALSE(s.notes.at(0).label);
}

TEST_CASE("barks: a label over its speaker, with its feed line; no name on it; the step's scale; its hold") {
  Rig r;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 4);
  const std::vector<proto::BarkView> m = {line(1, kA, "aaa", "Qq", 100'000, 1800)};
  r.frame(m, Camera{&cam, 1000}, 1000);
  REQUIRE(r.notes.size() == 1);
  CHECK(r.notes[0].label);
  auto l = r.look(1, 1000);
  CHECK(l.label);
  CHECK(l.x == doctest::Approx(960.0f));
  CHECK(l.y == doctest::Approx(540.0f));
  CHECK(l.scale == doctest::Approx(1.0f));
  CHECK(l.feed > 0.0f);
  // No name on the label: its three glyphs and their shadows, and the feed's "Qq: aaa" (six) and theirs.
  CHECK(r.painter.glyphs() == 2 * 3 + 2 * 6);
  // 10 m away: the second step (90% and 95%).
  proto::RenderFeed far = camera_feed();
  head(far, kA, 0, 0, 10);
  Rig s;
  s.frame(m, Camera{&far, 1000}, 1000);
  l = s.look(1, 1100);
  CHECK(l.scale == doctest::Approx(0.90f));
  CHECK(l.alpha == doctest::Approx(0.95f));
  // The hold: 1.8 s from the first frame, then 350 ms; the feed line stays its 4 s.
  r.frame(m, Camera{&cam, 2700}, 2700);
  CHECK(r.look(1, 2700).alpha == doctest::Approx(1.0f));
  r.frame(m, Camera{&cam, 2975}, 2975);
  CHECK(r.look(1, 2975).alpha == doctest::Approx(0.5f).epsilon(0.02));
  r.frame(m, Camera{&cam, 3200}, 3200);
  CHECK_FALSE(r.look(1, 3200).label);
  CHECK(r.look(1, 3200).feed == doctest::Approx(1.0f));
  // A line whose surface is the feed (labels off) has no label, camera or not.
  Rig t;
  const std::vector<proto::BarkView> fed = {line(2, kA, "aaa", "", 100'000, 1800, proto::BarkSurface::Feed)};
  t.frame(fed, Camera{&cam, 1000}, 1000);
  CHECK_FALSE(t.notes.at(0).label);
}

TEST_CASE("barks: a label line waits 250 ms for its head, then takes its feed line alone") {
  Rig r;
  proto::RenderFeed cam = camera_feed();  // no heads yet
  const std::vector<proto::BarkView> m = {line(1, kA, "Here!")};
  r.frame(m, Camera{&cam, 1000}, 1000);
  CHECK(r.shown(1) == 0);
  CHECK(r.look(1, 1000).waiting);
  CHECK_FALSE(r.stage.moving(1000));
  r.frame(m, Camera{&cam, 1100}, 1100);
  CHECK(r.shown(1) == 0);
  head(cam, kA, 0, 0, 4);  // the head comes
  r.frame(m, Camera{&cam, 1200}, 1200);
  CHECK(r.shown(1) == 1);
  CHECK(r.notes.at(0).label);
  // No head within 250 ms: the feed alone.
  Rig s;
  proto::RenderFeed none = camera_feed();
  s.frame(m, Camera{&none, 1000}, 1000);
  s.frame(m, Camera{&none, 1260}, 1260);
  CHECK(s.shown(1) == 1);
  CHECK_FALSE(s.notes.at(0).label);
  // A head not present counts as none.
  Rig t;
  proto::RenderFeed absent = camera_feed();
  head(absent, kA, 0, 0, 4, false);
  t.frame(m, Camera{&absent, 1000}, 1000);
  CHECK(t.shown(1) == 0);
}

TEST_CASE("barks: with the camera group reading, a label line waits for the render feed's first frame") {
  Rig r;
  const std::vector<proto::BarkView> m = {line(1, kA, "Here!")};
  Camera none;
  none.expected = true;  // the group reads, and no head was tracked before this line
  r.frame(m, none, 1000);
  CHECK(r.shown(1) == 0);
  CHECK(r.look(1, 1000).waiting);
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 4);
  Camera first{&cam, 1040, true};
  r.frame(m, first, 1100);
  CHECK(r.shown(1) == 1);
  CHECK(r.notes.at(0).label);
  // No render feed within 250 ms: the feed line alone.
  Rig s;
  s.frame(m, none, 1000);
  s.frame(m, none, 1250);
  CHECK(s.shown(1) == 1);
  CHECK_FALSE(s.notes.at(0).label);
  // A fresh render feed that says the camera is down: the feed line alone at once, the group reading or not.
  Rig t;
  proto::RenderFeed down = camera_feed();
  down.camera_ok = false;
  head(down, kA, 0, 0, 4);
  t.frame(m, Camera{&down, 1000, true}, 1000);
  CHECK(t.shown(1) == 1);
  CHECK_FALSE(t.notes.at(0).label);
  // The group not reading: at once.
  Rig u;
  u.frame(m, Camera{}, 1000);
  CHECK(u.shown(1) == 1);
}

TEST_CASE("barks: off screen within 12 m, an edge chevron with the name; beyond, the line is dropped") {
  Rig r;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, -6, 0, 1);  // 6.1 m away, far to the left
  const std::vector<proto::BarkView> m = {line(1, kA, "Behind you!", "Castle soldier")};
  r.frame(m, Camera{&cam, 1000}, 1000);
  CHECK(r.shown(1) == 1);
  CHECK(r.notes.at(0).chevron);
  CHECK_FALSE(r.notes.at(0).label);
  auto l = r.look(1, 1000);
  CHECK(l.chevron);
  CHECK(l.x == doctest::Approx(58.0f));  // 3% in from the left edge, rounded
  CHECK(l.feed > 0.0f);
  CHECK(r.stage.counts().chevrons == 1);
  // Behind the camera within 12 m: a chevron too.
  Rig b;
  proto::RenderFeed back = camera_feed();
  head(back, kB, 2, 0, -5);
  b.frame({line(2, kB, "Wait")}, Camera{&back, 1000}, 1000);
  CHECK(b.notes.at(0).chevron);
  CHECK(b.look(2, 1000).x > 960.0f);  // to the right
  // Beyond 12 m off screen: BarkDropped{Offscreen}, no feed line, never taken again.
  Rig s;
  proto::RenderFeed far = camera_feed();
  head(far, kA, -20, 0, 1);
  s.frame(m, Camera{&far, 1000}, 1000);
  CHECK(s.shown(1) == 0);
  CHECK(s.dropped(1) == proto::BarkDrop::Offscreen);
  CHECK_FALSE(s.look(1, 1000).listed);
  s.frame(m, Camera{&far, 1100}, 1100);  // the model lists it until the core takes the drop
  CHECK_FALSE(s.look(1, 1100).listed);
  CHECK(s.events.size() == 1);
  CHECK(s.stage.counts().offscreen == 1);
}

TEST_CASE("barks: a first frame past the deadline is never drawn: BarkDropped{Late}") {
  Rig r;
  const std::vector<proto::BarkView> m = {line(1, kA, "Too late", "", 2500)};
  r.frame(m, Camera{}, 2600);
  CHECK(r.shown(1) == 0);
  CHECK(r.dropped(1) == proto::BarkDrop::Late);
  CHECK(r.painter.empty());
  CHECK(r.stage.counts().late == 1);
  // Waiting for a head until past the deadline is late too.
  Rig s;
  proto::RenderFeed cam = camera_feed();
  const std::vector<proto::BarkView> w = {line(2, kA, "Late", "", 1100)};
  s.frame(w, Camera{&cam, 1000}, 1000);
  s.frame(w, Camera{&cam, 1150}, 1150);
  CHECK(s.dropped(2) == proto::BarkDrop::Late);
}

TEST_CASE("barks: at most two labels; the feed's three newest lines, the newest at the bottom") {
  Rig r;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, -1, 0, 6);
  head(cam, kB, 1, 0, 6);
  head(cam, kC, 0, 0, 8);
  std::vector<proto::BarkView> m = {line(1, kA, "One"), line(2, kB, "Two")};
  r.frame(m, Camera{&cam, 1000}, 1000);
  m.push_back(line(3, kC, "Three"));
  r.frame(m, Camera{&cam, 1100}, 1100);
  CHECK(r.notes.size() == 3);
  CHECK(r.notes[0].label);
  CHECK(r.notes[1].label);
  CHECK_FALSE(r.notes[2].label);  // a third: its feed line alone
  m.push_back(line(4, kA, "Four"));
  r.frame(m, Camera{&cam, 1200}, 1200);
  CHECK_FALSE(r.notes[3].label);
  // Four feed lines: the oldest gives its place at once.
  CHECK(r.look(1, 1200).feed == 0.0f);
  CHECK(r.look(2, 1200).feed > 0.0f);
  CHECK(r.look(4, 1200).feed > 0.0f);
  // Once a label has ended, a new line may have one again.
  r.frame(m, Camera{&cam, 3400}, 3400);
  m.push_back(line(5, kB, "Five"));
  r.frame(m, Camera{&cam, 3500}, 3500);
  CHECK(r.notes.back().label);
}

TEST_CASE("barks: a page in the lower third outranks every label") {
  Rig r;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 4);
  const std::vector<proto::BarkView> m = {line(1, kA, "Hold")};
  r.frame(m, Camera{&cam, 1000}, 1000);
  CHECK(r.look(1, 1000).label);
  r.page = true;
  r.frame(m, Camera{&cam, 1100}, 1100);
  CHECK_FALSE(r.look(1, 1100).label);
  CHECK(r.look(1, 1100).feed > 0.0f);
  // A line that arrives under a page has its feed line alone.
  r.frame({line(1, kA, "Hold"), line(2, kA, "Again")}, Camera{&cam, 1200}, 1200);
  CHECK_FALSE(r.notes.back().label);
}

TEST_CASE("barks: a line let go of: unshown, at once and never again; shown, a 300 ms fade") {
  Rig r;
  proto::RenderFeed cam = camera_feed();  // no head: line 1 waits
  r.frame({line(1, kA, "Wait")}, Camera{&cam, 1000}, 1000);
  CHECK(r.look(1, 1000).listed);
  r.frame({}, Camera{&cam, 1100}, 1100);
  CHECK_FALSE(r.look(1, 1100).listed);
  r.frame({line(1, kA, "Wait")}, Camera{}, 1200);  // listed again by a late model: not taken
  CHECK_FALSE(r.look(1, 1200).listed);
  CHECK(r.shown(1) == 0);
  // Shown, then interrupted 1 s in: its feed line and its label fade over 300 ms.
  head(cam, kA, 0, 0, 4);
  r.frame({line(2, kA, "Hold")}, Camera{&cam, 2000}, 2000);
  CHECK(r.shown(2) == 1);
  r.frame({}, Camera{&cam, 3000}, 3000);
  CHECK(r.look(2, 3150).feed == doctest::Approx(0.5f));
  CHECK(r.look(2, 3150).alpha == doctest::Approx(0.5f));
  r.frame({}, Camera{&cam, 3300}, 3300);
  CHECK_FALSE(r.look(2, 3300).listed);
}

TEST_CASE("barks: the on- and off-screen switch holds 150 ms; a head that leaves fades its label over 200 ms") {
  Rig r;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 4);
  const std::vector<proto::BarkView> m = {line(1, kA, "Hold", "Picket", 100'000, 3000)};
  r.frame(m, Camera{&cam, 1000}, 1000);
  CHECK(r.look(1, 1000).label);
  proto::RenderFeed off = camera_feed();
  head(off, kA, -6, 0, 1);
  r.frame(m, Camera{&off, 1100}, 1100);
  CHECK(r.look(1, 1100).label);  // not yet
  r.frame(m, Camera{&off, 1200}, 1200);
  CHECK(r.look(1, 1200).label);  // 100 ms
  r.frame(m, Camera{&off, 1260}, 1260);
  CHECK(r.look(1, 1260).chevron);  // 160 ms: switched
  // Back on screen for 100 ms only: still the chevron.
  r.frame(m, Camera{&cam, 1300}, 1300);
  r.frame(m, Camera{&off, 1400}, 1400);
  CHECK(r.look(1, 1400).chevron);
  // The head leaves the feed: 200 ms out, the feed line stays.
  proto::RenderFeed gone = camera_feed();
  r.frame(m, Camera{&gone, 1500}, 1500);
  CHECK(r.look(1, 1600).alpha == doctest::Approx(0.5f));
  CHECK_FALSE(r.look(1, 1700).chevron);
  CHECK(r.look(1, 1700).feed == doctest::Approx(1.0f));
}

TEST_CASE("barks: a label's place smoothed with τ = 60 ms, in whole pixels; overlaps moved up, nearest first") {
  Rig r;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 4);
  const std::vector<proto::BarkView> m = {line(1, kA, "Hold", "", 100'000, 3000)};
  r.frame(m, Camera{&cam, 1000}, 1000);
  CHECK(r.look(1, 1000).x == doctest::Approx(960.0f));
  // The head jumps 1 m right: a frame 100 ms on covers 1 - e^(-100/60) of the way.
  proto::RenderFeed moved = camera_feed();
  head(moved, kA, 1, 0, 4);
  const float to = to_pixels(kHd, project(moved, {1, 0, 4}, 16.0f / 9.0f).ndc_x, 0)[0];
  r.frame(m, Camera{&moved, 1100}, 1100);
  const float a = 1.0f - std::exp(-100.0f / 60.0f);
  const auto l = r.look(1, 1100);
  CHECK(l.x == doctest::Approx(std::round(960.0f + (to - 960.0f) * a)));
  CHECK(l.x == std::round(l.x));
  // Two speakers at one place: the nearer keeps it, the farther is moved up past it by 6 px.
  Rig s;
  proto::RenderFeed two = camera_feed();
  head(two, kA, 0, 0, 4);
  head(two, kB, 0, 0, 4.5f);
  s.frame({line(1, kB, "Far one"), line(2, kA, "Near one")}, Camera{&two, 1000}, 1000);
  const auto nearer = s.look(2, 1000);
  const auto farther = s.look(1, 1000);
  CHECK(nearer.y == doctest::Approx(540.0f));
  // The nearer block is one line of 24 px (27.6 px with its air): the farther's bottom is that and 6 px above.
  CHECK(farther.y == doctest::Approx(540.0f - std::round(27.6f + 6.0f)));
}

TEST_CASE("barks: every size times the display's content scale") {
  Rig r;
  r.d = Display{1920, 1080, 2.0f, 1.0f};
  r.frame({line(1, kA, "a")}, Camera{}, 1000);
  float top = 1e9f, bottom = -1e9f;
  for (const GraceUiDrawVert& v : r.painter.vertices()) {
    top = std::min(top, v.y);
    bottom = std::max(bottom, v.y);
  }
  // One glyph and its shadow at 40 px: the quad is 2 to 18 of the baked 20 px, doubled twice, and the shadow 3 px down.
  CHECK(bottom - top == doctest::Approx((18.0f - 2.0f) * 2.0f + 3.0f));
  CHECK(bottom <= std::round(0.70f * 1080.0f));
}

TEST_CASE("barks: a frame allocates nothing after warm-up (the allocation test)") {
  Rig r;
  r.events.reserve(16);
  r.notes.reserve(16);
  const std::vector<proto::BarkView> m = {line(1, kA, "Hold the line", "Castle soldier", 100'000, 3500),
                                          line(2, kB, "Over here!", "Castle soldier", 100'000, 3500)};
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, -1, 0, 6);
  head(cam, kB, 1, 0, 7);
  const Camera camera{&cam, 1000};
  // Warm-up: the lines arrive (laid out once) and the painter's buffers grow.
  for (std::uint64_t t = 1000; t <= 1300; t += 100) r.frame(m, Camera{&cam, t}, t);
  REQUIRE(r.shown(1) == 1);
  REQUIRE(r.shown(2) == 1);
  std::uint64_t allocations = 0;
  {
    const en::overlay::test::Watching watch;
    for (std::uint64_t t = 1400; t < 3000; t += 100) {
      // The camera moves; the speakers stay on screen.
      cam.view[12] = static_cast<float>(t - 1400) / 4000.0f;
      r.stage.update(m, Camera{&cam, t}, false, r.d, r.f, t);
      r.painter.reset(r.d.width, r.d.height, kWhite, 0.5f, 0.5f);
      r.stage.paint(r.painter, r.f, r.d, t);
      r.stage.submitted(t, r.events, &r.notes);
      r.stage.take_dropped(r.events);
      (void)r.stage.moving(t);
    }
    allocations = watch.allocations();
  }
  CHECK(allocations == 0);
  CHECK(r.look(1, 2900).label);
  (void)camera;
}
