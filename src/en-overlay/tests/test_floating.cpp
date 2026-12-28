// Floating Text (floating.hpp, O257), in every build, on an invented glyph table and invented render feeds: the
// settings' bounds, lines as even as their words allow, a sheet laid out, and the present thread's half: the words over
// the head in every frame while the camera turns between two sheets, whole at the screen's edges, clear of each other,
// fading between two sheets, where the speaker was last seen once they are gone, and nothing without a camera or with
// a sheet nobody renews; no allocation in a frame; and a page's place: over the head or at the foot, held 150 ms and
// cross-faded.
#include <doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "alloc_watch.hpp"
#include "en/overlay/barks.hpp"
#include "en/overlay/floating.hpp"
#include "heads_fixture.hpp"

using namespace en::overlay::floating;
using namespace heads_fixture;
namespace surfaces = en::overlay::surfaces;

namespace {

constexpr std::uint64_t kNow = 10'000;  // T6's milliseconds; the render feed's clock is the same in microseconds

struct Stand {
  FakeFace face;
  Faces f = face.faces();
  Display d = kHd;
  proto::Latest<proto::RenderFeed> heads;
  std::unique_ptr<Follower> follower = std::make_unique<Follower>();
  Writer writer;
  GraceUiDrawList list{};

  Stand() { follower->heads(&heads); }

  static Item item(std::uint64_t id, proto::ChrHandle who, float alpha = 1.0f, float next = 1.0f) {
    Item i;
    i.id = id;
    i.group = static_cast<std::uint32_t>(id);
    i.body = who;
    i.lift_m = lift(Style{});
    i.lift_joint_m = lift_over_crown(Style{});
    i.alpha = alpha;
    i.alpha_next = next;
    return i;
  }
  // A sheet at `now` of these, each saying `rows`.
  void sheet(const std::vector<Item>& items, const std::vector<std::u32string>& rows, std::uint64_t now = kNow,
             float px = 20.0f) {
    Sheet& s = follower->next();
    writer.begin(s, d, now);
    for (const Item& i : items) REQUIRE(writer.add(s, f, i, rows, {}, px, false));
    (void)follower->publish();
  }
  void feed(proto::RenderFeed f_now, std::uint64_t us) {
    f_now.qpc_us = us;
    heads.publish(f_now);
  }
  // `f_now` read twice, a game frame of 16 ms apart, and the screen's frame at the second: the text stands a game frame
  // behind the newest reading, so this is what it shows.
  bool still(const proto::RenderFeed& f_now, std::uint64_t us) {
    feed(f_now, us);
    (void)frame(us);
    feed(f_now, us + 16'000);
    return frame(us + 16'000);
  }
  bool frame(std::uint64_t us) {
    list = GraceUiDrawList{};
    return follower->frame(us, list);
  }
  const Follower::Spot& spot(std::size_t i) const { return follower->spots().at(i); }
};

// The camera turned by `turn` radians about y, a speaker 5 m ahead of where it looks at 0.
proto::RenderFeed turned(float turn) {
  proto::RenderFeed f = camera_feed();
  f.view = {std::cos(turn), 0, -std::sin(turn), 0, 0, 1, 0, 0, std::sin(turn), 0, std::cos(turn), 0, 0, 0, 0, 1};
  head(f, kA, 0, 0, 5);
  return f;
}

float middle(const Follower::Spot& s) { return (s.x0 + s.x1) / 2.0f; }

proto::PageView page(proto::ChrHandle who) {
  proto::PageView p;
  p.id = proto::PageId{1, 1, 0};
  p.speaker = "Lantern-Keeper";  // invented
  p.text = "Hm. The road runs on past the lamp.";
  p.body = who;
  return p;
}

}  // namespace

TEST_CASE("floating: the settings within their bounds, and what they do to the size and the place") {
  CHECK(clamped(Style{10, -9.0f, true}) == Style{75, -1.0f, true});
  CHECK(clamped(Style{900, 9.0f, false}) == Style{200, 2.0f, false});
  CHECK(clamped(Style{120, std::numeric_limits<float>::quiet_NaN(), false}) == Style{120, 0.0f, false});
  CHECK(text_px(kHd, Style{}, 1.0f) == doctest::Approx(26.0f));
  CHECK(text_px(kHd, Style{200, 0, false}, 1.0f) == doctest::Approx(52.0f));
  CHECK(text_px(Display{3840, 2160, 2.0f, 2.0f}, Style{}, 0.5f) == doctest::Approx(26.0f));
  CHECK(lift(Style{}) == doctest::Approx(barks::kLabelHeightM));
  CHECK(lift(Style{100, 0.5f, false}) == doctest::Approx(barks::kLabelHeightM + 0.5f));
}

TEST_CASE("floating: a giant's words stand over their head, and most people's all at one height") {
  // The gap over the head grows with the body, as the head does.
  CHECK(lift(Style{}, {7.0f}) == doctest::Approx(8.0f));
  CHECK(lift(Style{100, -0.5f, false}, {7.0f}) == doctest::Approx(7.5f));  // the player's setting on top
  CHECK(lift(Style{}, {1.9f}) == doctest::Approx(1.9f + kGapM * 1.9f / kMostM));
  CHECK(lift(Style{}, {1.7f}) == doctest::Approx(barks::kLabelHeightM));  // most people
  CHECK(lift(Style{}, {0.9f}) == doctest::Approx(barks::kLabelHeightM));  // a low number is a beast's back
  for (const float no : {0.0f, -3.0f, 400.0f, std::numeric_limits<float>::quiet_NaN(),
                         std::numeric_limits<float>::infinity()}) {
    CHECK(lift(Style{}, {no}) == doctest::Approx(barks::kLabelHeightM));
  }
  CHECK(tall_of({{kB, {3.0f}}, {kA, {4.5f}}}, kA) == Stature{4.5f});
  CHECK(tall_of({{kB, {3.0f}}}, kA) == Stature{});
  CHECK(tall_of({}, kA) == Stature{});

  // A height read once stays with its body: where a later look can't tell it, and for five seconds where none has it.
  Statures all;
  all.seen(kA, {7.2f}, 1000);
  all.seen(kB, {}, 1000);
  CHECK(all.list(1000) == std::vector<Tall>{{kA, {7.2f}}});
  CHECK(all.newest_has(kB));
  all.seen(kA, {}, 1100);
  CHECK(all.newest_has(kA));
  CHECK_FALSE(all.newest_has(kB));
  CHECK(all.list(1100) == std::vector<Tall>{{kA, {7.2f}}});
  CHECK(all.list(1100 + Statures::kKeptMs) == std::vector<Tall>{{kA, {7.2f}}});
  CHECK(all.list(1101 + Statures::kKeptMs).empty());
  all.seen(kA, {7.2f}, 8000);
  all.look(8100);  // a snapshot with nobody in it: the game was at its list of who is near
  CHECK_FALSE(all.newest_has(kA));
  CHECK(all.list(8100) == std::vector<Tall>{{kA, {7.2f}}});
  // How somebody rests is as last told, their height beside it.
  all.seen(kA, {7.2f, kSeat}, 9000);
  all.seen(kA, {0.0f, 1.0f}, 9100);
  CHECK(all.list(9100) == std::vector<Tall>{{kA, {7.2f, 1.0f}}});
  // Never more than its room: the one unseen longest goes.
  for (std::uint64_t i = 0; i < Statures::kMost; ++i) all.seen(proto::ChrHandle{0x9000 + i}, {3.0f}, 9200 + i);
  CHECK(all.list(9400).size() == Statures::kMost);
  CHECK(tall_of(all.list(9400), kA) == Stature{});
}

TEST_CASE("floating: the words of one who sits, kneels or lies stand over their head as they are") {
  const float ground = lift(Style{}, {0.0f, kGround}), seat = lift(Style{}, {0.0f, kSeat});
  const float kneels = lift(Style{}, {0.0f, kKneels}), lies = lift(Style{}, {0.0f, kLies});
  CHECK(ground == doctest::Approx(1.18f).epsilon(0.01));  // a head at about 0.93 m, and the gap
  CHECK(seat == doctest::Approx(1.55f).epsilon(0.01));
  CHECK(kneels == doctest::Approx(1.48f).epsilon(0.01));
  CHECK(lies == doctest::Approx(0.78f).epsilon(0.01));
  CHECK(lift(Style{}, {7.2f, kSeat}) == doctest::Approx(6.36f).epsilon(0.01));  // a giant on a seat
  CHECK(lift(Style{100, 0.5f, false}, {0.0f, kGround}) == doctest::Approx(ground + 0.5f));
}

TEST_CASE("floating: the words hang from the head's own joint where it is read, about where they stood without") {
  proto::Head h{kA, {3.0f, 10.0f, 4.0f}, true};
  const Hung without = hung(h, Style{}, {});
  CHECK(without.from == h.pos);
  CHECK(without.lift_m == lift(Style{}));
  h.joint = {3.1f, 11.48f, 4.0f};  // one who stands
  h.joint_known = true;
  h.crown_m = 0.2f;
  const Hung with = hung(h, Style{}, {});
  CHECK(with.from == h.joint);
  CHECK(std::abs(with.from[1] + with.lift_m - (without.from[1] + without.lift_m)) < 0.1f);
  // Seated on the ground: lower with the head, whatever the character's file says of a pose; and the setting on top.
  h.joint[1] = 10.65f;
  CHECK(hung(h, Style{}, {0.0f, kGround}).from[1] + hung(h, Style{}, {}).lift_m == doctest::Approx(11.1f));
  CHECK(hung(h, Style{100, 0.5f, false}, {}).lift_m == doctest::Approx(with.lift_m + 0.5f));
  // A giant's head ends far over its joint: the words clear it by the same gap.
  h.crown_m = 1.1f;
  CHECK(hung(h, Style{}, {7.2f, kSeat}).lift_m == doctest::Approx(1.35f));
}

TEST_CASE("floating: the words come down with a head that sits down, softly, and keep it through a frame without") {
  Stand s;
  const auto at = [](float up, bool known = true) {
    proto::RenderFeed cam = camera_feed();
    (void)cam.heads.try_push_back(proto::Head{kA, {0.0f, -1.93f, 5.0f}, true, {0.0f, -1.93f + up, 5.0f}, known, 0.2f});
    return cam;
  };
  std::uint64_t us = kNow * 1000;
  const auto frames = [&](int n, float up, bool known = true) {
    for (int i = 0; i < n; ++i) {
      us += 16'667;
      s.feed(at(up, known), us);
      s.sheet({Stand::item(1, kA)}, {U"aaa"}, us / 1000);
      REQUIRE(s.frame(us));
      REQUIRE(s.spot(0).shown);
    }
    return s.spot(0).y1;
  };
  const float standing = frames(4, 1.48f);
  CHECK(standing == doctest::Approx(540.0f).epsilon(0.002));  // 1.48 and the 0.45 over it
  // A breath: two centimetres up and down in turn move the words by less than half as much.
  float low = standing, high = standing;
  for (int i = 0; i < 12; ++i) {
    const float y = frames(1, i % 2 == 0 ? 1.50f : 1.46f);
    low = std::min(low, y);
    high = std::max(high, y);
  }
  const float metre = 1080.0f / (2.0f * std::tan(0.45f)) / 5.0f;  // in pixels, five metres off
  CHECK(high - low < 0.02f * metre);
  // Down to the ground: on its way in the first frame, there within half a second.
  const float first = frames(1, 0.65f);
  CHECK(first > standing);
  CHECK(first < standing + 0.3f * metre);
  const float seated = frames(40, 0.65f);
  CHECK(seated == doctest::Approx(540.0f + 0.83f * metre).epsilon(0.01));
  // Not read for a moment: they stay. Not read any more: over the body's height again.
  CHECK(frames(10, 0.0f, false) == doctest::Approx(seated).epsilon(0.002));
  const float without = frames(40, 0.0f, false);
  CHECK(without == doctest::Approx(540.0f - 0.07f * metre).epsilon(0.01));
  CHECK(s.follower->take_counts().on_head >= 60);
}

TEST_CASE("floating: lines as even as their words allow, and nothing of a page left out") {
  CHECK(even_lines(U"Short one.", 45, 3) == std::vector<std::u32string>{U"Short one."});
  const std::u32string_view text = U"The road runs on past the lamp, and nobody who took it came back.";
  const auto rows = even_lines(text, 45, 6);
  REQUIRE(rows.size() == 2);
  CHECK(rows[0].size() <= 45);
  CHECK(std::max(rows[0].size(), rows[1].size()) - std::min(rows[0].size(), rows[1].size()) <= 12);  // no lone word
  CHECK(rows[0] + U" " + rows[1] == text);
  // A page's longest text, in words of every length: whole within a page's lines.
  std::u32string longest;
  for (int i = 0; longest.size() < 110; ++i) longest += std::u32string(3 + i % 9, U'a') + U" ";
  longest.pop_back();
  std::u32string back;
  for (const std::u32string& r : even_lines(longest, 45, kPageLines)) {
    CHECK(r.size() <= 45);
    back += (back.empty() ? U"" : U" ") + r;
  }
  CHECK(back == longest);
  // What does not fit a line of their own accord ends in an ellipsis, at the whole width.
  const auto cut = even_lines(std::u32string(400, U'a'), 45, 3);
  REQUIRE(cut.size() == 3);
  CHECK(cut[2].back() == U'…');
  CHECK(cut[0].size() == 45);
  CHECK(even_lines(U"", 45, 3).empty());
}

TEST_CASE("floating: the words follow the head in every frame, with the camera turned between two sheets") {
  Stand s;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  s.feed(cam, kNow * 1000);
  s.sheet({Stand::item(1, kA)}, {U"aaa", U"aa"});
  REQUIRE(s.frame(kNow * 1000));
  CHECK(s.follower->drawn() == 1);
  REQUIRE(s.spot(0).shown);
  CHECK(middle(s.spot(0)) == doctest::Approx(960.0f).epsilon(0.002));  // centred over them ...
  CHECK(s.spot(0).y1 == doctest::Approx(540.0f).epsilon(0.002));       // ... its foot at the place over their head
  CHECK(s.spot(0).x1 - s.spot(0).x0 == doctest::Approx(30.0f));        // three glyphs of 10
  // GraceUI's list: one command of glyphs from the shared atlas, a quad and its two shadows each.
  CHECK(s.list.command_count == 1);
  CHECK(s.list.vertex_count == 5 * 3 * 4);
  CHECK(s.list.index_count == 5 * 3 * 6);
  CHECK(s.list.atlas_generation == 1);
  CHECK(s.list.commands->texture == kAtlas);
  CHECK(s.list.commands->clip_x1 == 1920.0f);
  // Sixty frames a second, the camera moving a little in each: no new sheet, and in every frame the place of the game's
  // frame before, which is the one on the screen.
  for (int i = 1; i <= 6; ++i) {
    const std::uint64_t us = kNow * 1000 + static_cast<std::uint64_t>(i) * 16'667;
    const auto p = barks::project(cam, {0, 0, 5}, 16.0f / 9.0f);
    cam.view[12] = 0.1f * static_cast<float>(i);
    s.feed(cam, us);
    REQUIRE(s.frame(us));
    CHECK(std::abs(middle(s.spot(0)) - barks::to_pixels(kHd, p.ndc_x, p.ndc_y)[0]) <= 0.01f);
  }
  // One second of a camera that turns, at 60 and at 120 frames a second, a new sheet at T6's ten a second: a new place
  // in every frame, each where the head was a game frame before.
  for (const std::uint64_t rate : {60u, 120u}) {
    CAPTURE(rate);
    Stand t;
    t.sheet({Stand::item(1, kA)}, {U"aaa"});
    (void)t.follower->take_counts();
    std::uint64_t sheet_at = kNow;
    proto::RenderFeed before;
    for (std::uint64_t i = 0; i < rate; ++i) {
      const std::uint64_t us = kNow * 1000 + i * 1'000'000 / rate;
      if (us / 1000 >= sheet_at + 100) {
        sheet_at = us / 1000;
        t.sheet({Stand::item(1, kA)}, {U"aaa"}, sheet_at);
      }
      const proto::RenderFeed at = turned(0.4f * (static_cast<float>(i) / static_cast<float>(rate) - 0.5f));
      if (i == 0) before = at;
      t.feed(at, us);
      REQUIRE(t.frame(us));
      const auto p = barks::project(before, {0, 0, 5}, 16.0f / 9.0f);
      CHECK(std::abs(middle(t.spot(0)) - barks::to_pixels(kHd, p.ndc_x, p.ndc_y)[0]) <= 0.02f);
      before = at;
    }
    const Drawn drawn = t.follower->take_counts();
    CHECK(drawn.frames == rate);
    CHECK(drawn.moved == rate - 2);  // the first two show the first reading
    CHECK(std::abs(static_cast<int>(drawn.gap_us) - 1'000'000 / static_cast<int>(rate)) <= 1);
  }
  // They walk: likewise.
  proto::RenderFeed walked = camera_feed();
  head(walked, kA, -2, 0, 5);
  REQUIRE(s.still(walked, kNow * 1000 + 116'000));
  CHECK(middle(s.spot(0)) < 600.0f);
}

TEST_CASE("floating: even steps where the screen shows more frames than the game makes, or falls out of step with it") {
  // The game at 60 a second, the camera turning steadily.
  double shown_us = 0;  // between two frames of the screen
  SUBCASE("a frame made between every two") { shown_us = 1e6 / 120; }
  SUBCASE("three made between every two") { shown_us = 1e6 / 240; }
  SUBCASE("a screen a little faster than the game") { shown_us = 1e6 / 61.7; }
  SUBCASE("a screen a little slower than the game") { shown_us = 1e6 / 58.3; }
  Stand s;
  s.sheet({Stand::item(1, kA)}, {U"aaa"});
  constexpr double kGame = 1e6 / 60;
  double next_game = 0;
  std::vector<float> xs;
  for (double at = 3000; at < 1e6; at += shown_us) {
    while (next_game <= at) {
      s.feed(turned(0.4f * static_cast<float>(next_game / 1e6 - 0.5)),
             kNow * 1000 + static_cast<std::uint64_t>(next_game));
      next_game += kGame;
    }
    REQUIRE(s.frame(kNow * 1000 + static_cast<std::uint64_t>(at)));
    if (at > 100'000) xs.push_back(middle(s.spot(0)));
  }
  std::vector<float> steps;
  for (std::size_t i = 1; i < xs.size(); ++i) steps.push_back(std::abs(xs[i] - xs[i - 1]));
  const auto [least, most] = std::minmax_element(steps.begin(), steps.end());
  CHECK(*least > 0.8f * *most);  // with the newest reading alone: none in one frame and twice as much in the next
  CHECK(*most < 6.0f * static_cast<float>(shown_us / kGame) * 2.0f);
}

TEST_CASE("floating: the camera begins to turn after a rest: even steps from the first, no matter how long the rest") {
  Stand s;
  s.sheet({Stand::item(1, kA)}, {U"aaa"});
  constexpr std::uint64_t kGame = 16'667;
  std::uint64_t at = kNow * 1000;
  std::vector<float> xs;
  std::uint64_t sheet_at = kNow;
  // Twice a rest, read ten times a second, and a turn, read in each of its frames; the screen shows twice as many.
  for (int round = 0; round < 2; ++round) {
    std::uint64_t given = 0;
    const float from = 0.1f * static_cast<float>(round);
    for (int i = 0; i < 100; ++i, at += kGame / 2) {
      const int turned_by = std::max(0, i / 2 - 26);  // the turn's first frame comes in the middle of a rest's reading
      if (at / 1000 >= sheet_at + 100) s.sheet({Stand::item(1, kA)}, {U"aaa"}, sheet_at = at / 1000);
      if (i % 2 == 0 && (turned_by > 0 || given == 0 || at - given >= 100'000)) {
        s.feed(turned(from + 0.004f * static_cast<float>(turned_by)), given = at);
      }
      REQUIRE(s.frame(at));
      if (i >= 40) xs.push_back(middle(s.spot(0)));
    }
    std::vector<float> steps;
    for (std::size_t i = 1; i < xs.size(); ++i) {
      if (const float d = std::abs(xs[i] - xs[i - 1]); d > 0.05f) steps.push_back(d);
    }
    REQUIRE(steps.size() >= 40);
    const auto [least, most] = std::minmax_element(steps.begin(), steps.end());
    CAPTURE(round);
    CHECK(*least > 0.75f * *most);
    xs.clear();
  }
}

TEST_CASE("floating: a camera that cuts to another place takes the words there at once, never across the screen") {
  Stand s;
  s.sheet({Stand::item(1, kA)}, {U"aaa"});
  s.feed(turned(-0.4f), kNow * 1000);
  REQUIRE(s.frame(kNow * 1000));
  const float left = middle(s.spot(0));
  s.feed(turned(0.4f), kNow * 1000 + 16'000);
  std::vector<float> seen;
  for (std::uint64_t us = 16'000; us <= 32'000; us += 2'000) {
    REQUIRE(s.frame(kNow * 1000 + us));
    seen.push_back(middle(s.spot(0)));
  }
  const float right = seen.back();
  CHECK(std::abs(right - left) > 500.0f);
  for (const float x : seen) CHECK((x == left || x == right));
}

TEST_CASE("floating: the words shrink with the distance, never by a step, as someone walks away") {
  CHECK(barks::size_at(0.0f) == 1.0f);
  CHECK(barks::size_at(5.0f) == 1.0f);
  CHECK(barks::size_at(10.0f) == doctest::Approx(0.90f));
  CHECK(barks::size_at(12.5f) == doctest::Approx(0.85f));
  CHECK(barks::size_at(200.0f) == doctest::Approx(0.60f));
  CHECK(barks::size_at(std::numeric_limits<float>::quiet_NaN()) == 1.0f);
  Stand s;
  s.sheet({Stand::item(1, kA)}, {U"aaaaaaaaaa"});
  float before = 0.0f;
  for (int i = 0; i <= 100; ++i) {  // from 4 m to 24 m in 1.7 s, faster than anyone
    const std::uint64_t us = kNow * 1000 + static_cast<std::uint64_t>(i) * 16'667;
    proto::RenderFeed cam = camera_feed();
    head(cam, kA, 0, 0, 4.0f + 0.2f * static_cast<float>(i));
    s.feed(cam, us);
    REQUIRE(s.frame(us));
    const float width = s.spot(0).x1 - s.spot(0).x0;
    if (i > 0) {
      CHECK(width <= before);
      CHECK(before - width <= 0.6f);
    }
    before = width;
  }
  CHECK(before == doctest::Approx(100.0f * barks::size_at(23.8f)).epsilon(0.001));  // a game frame before the last
}

TEST_CASE("floating: whole at the screen's edges, and gone behind the camera") {
  Stand s;
  s.sheet({Stand::item(1, kA)}, {std::u32string(30, U'a')});
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 4.2f, 0, 5);  // its middle near the right edge
  s.feed(cam, kNow * 1000);
  REQUIRE(s.frame(kNow * 1000));
  CHECK(s.spot(0).x1 == doctest::Approx(1920.0f - std::floor(kEdge * 1920.0f)));
  CHECK(s.spot(0).x1 - s.spot(0).x0 == doctest::Approx(300.0f * barks::size_at(std::hypot(4.2f, 5.0f))));
  // Close by, the place over them above the screen: under its top edge.
  proto::RenderFeed close = camera_feed();
  head(close, kA, 0, 1.6f, 1.5f);
  REQUIRE(s.still(close, kNow * 1000 + 16'000));
  CHECK(s.spot(0).y0 == doctest::Approx(std::floor(kEdge * 1080.0f)));
  proto::RenderFeed behind = camera_feed();
  head(behind, kA, 0, 0, -5);
  CHECK_FALSE(s.still(behind, kNow * 1000 + 48'000));
  CHECK_FALSE(s.spot(0).shown);
  CHECK(s.follower->drawn() == 1);  // the frame was drawn all the same: T6 waits for nothing
}

TEST_CASE("floating: two speakers near each other: the second stands clear over the first, and slides there") {
  Stand s;
  s.sheet({Stand::item(1, kA), Stand::item(2, kB)}, {U"aaaaaaaaaa"});
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  head(cam, kB, 0, 0, 5.2f);
  s.feed(cam, kNow * 1000);
  REQUIRE(s.frame(kNow * 1000));
  REQUIRE(s.spot(0).shown);
  REQUIRE(s.spot(1).shown);
  CHECK(s.spot(1).y1 <= s.spot(0).y0 - kGapPx + 1.0f);
  // Two blocks of one group (a page and the one it fades from) are drawn over each other.
  Item one = Stand::item(1, kA);
  Item two = Stand::item(2, kA);
  two.group = one.group;
  Stand g;
  g.sheet({one, two}, {U"aaaaaaaaaa"});
  g.feed(cam, kNow * 1000);
  REQUIRE(g.frame(kNow * 1000));
  CHECK(g.spot(0).y0 == g.spot(1).y0);
  // One walks across behind the other: no frame moves the words up or down by more than a small step.
  Stand w;
  w.sheet({Stand::item(1, kA), Stand::item(2, kB)}, {U"aaaaaaaaaa"});
  float before = -1.0f;
  float highest = 1080.0f;
  for (int i = 0; i <= 120; ++i) {
    const std::uint64_t us = kNow * 1000 + static_cast<std::uint64_t>(i) * 16'667;
    if (i % 60 == 59) w.sheet({Stand::item(1, kA), Stand::item(2, kB)}, {U"aaaaaaaaaa"}, us / 1000);
    proto::RenderFeed both = camera_feed();
    head(both, kA, 0, 0, 5);
    head(both, kB, -1.2f + 0.02f * static_cast<float>(i), 0, 5.2f);  // 1.2 m a second
    w.feed(both, us);
    REQUIRE(w.frame(us));
    if (before >= 0.0f) CHECK(std::abs(w.spot(1).y1 - before) <= 6.0f);
    before = w.spot(1).y1;
    highest = std::min(highest, before);
  }
  CHECK(highest <= w.spot(0).y0 - kGapPx + 2.0f);  // clear of it on the way
}

TEST_CASE("floating: a fade runs on between two sheets, and a sheet nobody renews is not drawn") {
  Stand s;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  s.sheet({Stand::item(1, kA, 0.0f, 1.0f)}, {U"a"});
  const auto ink = [&] { return s.list.vertices[s.list.vertex_count - 1].colour >> 24; };  // the last quad is the ink's
  s.feed(cam, kNow * 1000);
  CHECK_FALSE(s.frame(kNow * 1000));  // nothing of it yet
  std::uint32_t last = 0;
  for (std::uint64_t ms = 20; ms <= 100; ms += 20) {
    s.feed(cam, (kNow + ms) * 1000);
    REQUIRE(s.frame((kNow + ms) * 1000));
    CHECK(ink() > last);
    last = ink();
  }
  CHECK(last == 255);
  s.feed(cam, (kNow + 1900) * 1000);
  CHECK(s.frame((kNow + 1900) * 1000));
  s.feed(cam, (kNow + 2100) * 1000);
  CHECK_FALSE(s.frame((kNow + 2100) * 1000));  // T6 has stopped
}

TEST_CASE("floating: a speaker who is gone leaves the words where they stood; no camera, no words") {
  Stand s;
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 1, 0, 5);
  s.sheet({Stand::item(1, kA)}, {U"aaa"});
  s.feed(cam, kNow * 1000);
  REQUIRE(s.frame(kNow * 1000));
  const float x = s.spot(0).x0;
  proto::RenderFeed gone = camera_feed();
  head(gone, kA, 9, 9, 9, false);  // read, and not there
  s.feed(gone, kNow * 1000 + 16'000);
  REQUIRE(s.frame(kNow * 1000 + 16'000));
  CHECK(s.spot(0).x0 == x);
  // Nobody has been seen yet, though the camera reads: nothing drawn, whoever they are.
  Stand t;
  t.sheet({Stand::item(5, kB)}, {U"aaa"});
  t.feed(cam, kNow * 1000);
  CHECK_FALSE(t.frame(kNow * 1000));
  // The camera down, or a render feed half a second old.
  proto::RenderFeed down = cam;
  down.camera_ok = false;
  s.feed(down, kNow * 1000 + 32'000);
  CHECK_FALSE(s.frame(kNow * 1000 + 32'000));
  s.feed(cam, kNow * 1000 + 48'000);
  REQUIRE(s.frame(kNow * 1000 + 48'000));
  CHECK_FALSE(s.frame(kNow * 1000 + 600'000));
  // No feed at all, and no sheet at all.
  Follower none;
  GraceUiDrawList list{};
  CHECK_FALSE(none.frame(1, list));
}

TEST_CASE("floating: in bold or not, each at the size its letters were baked for, and the usual ones where bold is "
          "missing") {
  const auto baked = [](float px) {
    static const GraceUiGlyph kOne{};
    surfaces::Face f;
    f.glyphs = std::span<const GraceUiGlyph>(&kOne, 1);
    f.pixel_height = px;
    return f;
  };
  surfaces::Faces f;
  f.text = f.ui = baked(30.0f);
  f.large = baked(52.0f);
  f.bold = baked(30.0f);
  f.bold_large = baked(52.0f);
  CHECK(&f.over_head(26.0f, false) == &f.text);
  CHECK(&f.over_head(40.0f, false) == &f.large);
  CHECK(&f.over_head(26.0f, true) == &f.bold);
  CHECK(&f.over_head(40.0f, true) == &f.bold_large);
  f.bold_large = {};
  CHECK(&f.over_head(40.0f, true) == &f.bold);
  f.bold = {};  // a GraceUI without the file
  CHECK(&f.over_head(26.0f, true) == &f.text);
  CHECK(&f.over_head(40.0f, true) == &f.large);
  CHECK_FALSE(Style{}.bold);  // the owner's word of 2026-12-26: normal by default
}

TEST_CASE("floating: the soft edge under the whole block first, then the letters; moved copies only without one") {
  Stand s;
  FakeFace baked;  // the edges: the same glyphs, their quads 3 px further out, elsewhere in the atlas
  for (GraceUiGlyph& g : baked.glyphs) {
    if (g.code_point == U' ') continue;
    g.x0 -= 3;
    g.y0 -= 3;
    g.x1 += 3;
    g.y1 += 3;
    g.u0 += 0.5f;
    g.u1 += 0.5f;
  }
  s.f.text = s.f.text.edged(baked.table);
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  s.feed(cam, kNow * 1000);
  s.sheet({Stand::item(1, kA)}, {U"aaa", U"aa"});
  REQUIRE(s.frame(kNow * 1000));
  REQUIRE(s.list.vertex_count == 5 * 2 * 4);  // two quads a glyph, where the shadows take three
  for (std::uint32_t i = 0; i < 20; ++i) {
    CAPTURE(i);
    const GraceUiDrawVert& edge = s.list.vertices[i];
    const GraceUiDrawVert& ink = s.list.vertices[i + 20];
    CHECK(edge.u >= 0.5f);
    CHECK((edge.colour & 0xFFFFFFu) == 0u);           // black ...
    CHECK((edge.colour >> 24) == (surfaces::kSoftEdge >> 24));  // ... at 0.8
    CHECK(ink.u < 0.5f);
    CHECK(ink.colour == surfaces::kTextInk);
    CHECK(std::abs(edge.x - ink.x) == doctest::Approx(3.0f).epsilon(0.02));  // the same pens
    CHECK(std::abs(edge.y - ink.y) == doctest::Approx(3.0f).epsilon(0.02));
  }
  // Of another bake they are not this face's, and the shadows are drawn.
  FakeFace other;
  other.table.generation = 2;
  s.f.text = s.f.text.edged(other.table);
  CHECK(s.f.text.edges.empty());
  s.sheet({Stand::item(2, kA)}, {U"aaa", U"aa"}, kNow + 100);
  REQUIRE(s.frame((kNow + 100) * 1000));
  CHECK(s.list.vertex_count == 5 * 3 * 4);
}

TEST_CASE("floating: what does not fit a sheet is left out whole, and the sheet stays good") {
  Stand s;
  Sheet& sheet = s.follower->next();
  s.writer.begin(sheet, s.d, kNow);
  const std::vector<std::u32string> page_rows(kPageLines, std::u32string(kChars, U'a'));
  CHECK_FALSE(s.writer.add(sheet, s.f, Stand::item(1, kA), {}, {}, 20.0f, false));                  // nothing to say
  CHECK_FALSE(s.writer.add(sheet, s.f, Stand::item(1, kA), {U"a"}, {}, 0.0f, false));               // no size
  REQUIRE(s.writer.add(sheet, s.f, Stand::item(1, kA), page_rows, U"LANTERN-KEEPER", 26.0f, false));
  REQUIRE(s.writer.add(sheet, s.f, Stand::item(2, kA), page_rows, {}, 26.0f, false));
  const std::uint32_t vertices = sheet.vertices;
  CHECK_FALSE(s.writer.add(sheet, s.f, Stand::item(3, kB), page_rows, {}, 26.0f, false));  // a third of the longest
  CHECK(sheet.vertices == vertices);
  CHECK(sheet.count == 2);
  REQUIRE(s.writer.add(sheet, s.f, Stand::item(3, kB), {U"aaa"}, {}, 26.0f, false));  // ... and a short one still fits
  (void)s.follower->publish();
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  head(cam, kB, 2, 0, 5);
  s.feed(cam, kNow * 1000);
  REQUIRE(s.frame(kNow * 1000));
  for (std::uint32_t i = 0; i < s.list.index_count; ++i) REQUIRE(s.list.indices[i] < s.list.vertex_count);
}

TEST_CASE("floating: GraceUI's callback answers KEEP without words, and DRAW with them, allocating nothing") {
  Stand s;
  GraceUiPresentFrame at{};
  at.size = sizeof at;
  at.time_us = static_cast<std::int64_t>(kNow * 1000);
  CHECK(Follower::on_present(nullptr, &at, &s.list) == GRACEUI_PRESENT_KEEP);
  CHECK(Follower::on_present(s.follower.get(), nullptr, &s.list) == GRACEUI_PRESENT_KEEP);
  CHECK(Follower::on_present(s.follower.get(), &at, &s.list) == GRACEUI_PRESENT_KEEP);
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  s.feed(cam, kNow * 1000);
  s.sheet({Stand::item(1, kA)}, {U"aaa"});
  std::uint32_t drew = 0;
  std::uint64_t allocations = 0;
  {
    const en::overlay::test::Watching watch;
    for (int i = 0; i < 100; ++i) {
      cam.view[12] = 0.01f * static_cast<float>(i);
      cam.qpc_us = kNow * 1000 + static_cast<std::uint64_t>(i) * 1000;
      s.heads.publish(cam);
      at.time_us = static_cast<std::int64_t>(cam.qpc_us);
      drew += Follower::on_present(s.follower.get(), &at, &s.list) == GRACEUI_PRESENT_DRAW ? 1u : 0u;
    }
    allocations = watch.allocations();
  }
  CHECK(drew == 100);
  CHECK(allocations == 0);
}

TEST_CASE("floating: what a frame with words cost is counted by GraceUI's measure, and only for frames that had some") {
  Stand s;
  GraceUiPresentFrame at{};
  at.size = sizeof at;
  // Each call carries what the one before took: nothing was drawn before these, so none of it counts.
  for (int i = 0; i < 3; ++i) {
    at.time_us = static_cast<std::int64_t>(kNow * 1000 + static_cast<std::uint64_t>(i));
    at.spent_us = 700.0f;
    CHECK(Follower::on_present(s.follower.get(), &at, &s.list) == GRACEUI_PRESENT_KEEP);
  }
  CHECK(s.follower->cost().count() == 0);
  proto::RenderFeed cam = camera_feed();
  head(cam, kA, 0, 0, 5);
  s.feed(cam, kNow * 1000 + 10);
  s.sheet({Stand::item(1, kA)}, {U"aaa"});
  for (int i = 0; i < 4; ++i) {
    at.time_us = static_cast<std::int64_t>(kNow * 1000 + 10 + static_cast<std::uint64_t>(i));
    at.spent_us = 40.0f;
    CHECK(Follower::on_present(s.follower.get(), &at, &s.list) == GRACEUI_PRESENT_DRAW);
  }
  const proto::StepTimes t = proto::step_times(s.follower->cost());
  CHECK(t.steps == 3);  // the first of the four told of a frame without words, and the last's own cost comes next
  CHECK(t.sum_us == 120);
  CHECK(t.max_us == 40);
}

TEST_CASE("floating: a page stands over a giant's head where that is in sight, though a person's place is not") {
  const proto::PageView p = page(kA);
  proto::RenderFeed f = camera_feed();
  head(f, kA, 0, -9.0f, 8);  // the head() of the fixture puts the place for words at y: far below what is seen
  const barks::Camera camera{&f, kNow, true};
  PagePlace person, giant;
  person.update(&p, camera, kHd, Style{}, true, kNow);
  CHECK_FALSE(person.over());
  giant.update(&p, camera, kHd, Style{}, true, kNow, {9.0f});
  CHECK(giant.over());
}

TEST_CASE("floating: a page's place: over the head in sight and near, else at the foot, held 150 ms, cross-faded") {
  const Style style;
  const proto::PageView p = page(kA);
  proto::RenderFeed near = camera_feed();
  head(near, kA, 0, 0, 6);
  proto::RenderFeed behind = camera_feed();
  head(behind, kA, 0, 0, -6);
  const auto camera = [](const proto::RenderFeed& f, std::uint64_t now) { return barks::Camera{&f, now, true}; };
  PagePlace place;
  place.update(&p, camera(near, kNow), kHd, style, true, kNow);
  CHECK(place.over());
  CHECK(place.head(kNow) == 1.0f);
  CHECK_FALSE(place.moving(kNow));
  // Out of sight for a moment: it stays; for longer: to the foot, over 200 ms.
  place.update(&p, camera(behind, kNow + 100), kHd, style, true, kNow + 100);
  CHECK(place.over());
  place.update(&p, camera(near, kNow + 200), kHd, style, true, kNow + 200);
  place.update(&p, camera(behind, kNow + 300), kHd, style, true, kNow + 300);
  place.update(&p, camera(behind, kNow + 400), kHd, style, true, kNow + 400);
  CHECK(place.over());
  place.update(&p, camera(behind, kNow + 460), kHd, style, true, kNow + 460);
  CHECK_FALSE(place.over());
  CHECK(place.moving(kNow + 460));
  CHECK(place.head(kNow + 560) == doctest::Approx(0.5f));
  CHECK(place.head(kNow + 660) == 0.0f);
  // The next page of the same talk starts where this one is.
  proto::PageView next = page(kA);
  next.id.index = 1;
  place.update(&next, camera(behind, kNow + 1000), kHd, style, true, kNow + 1000);
  CHECK_FALSE(place.over());
  CHECK_FALSE(place.waiting());
  // Nothing up: the one after starts afresh, over the head at once.
  place.update(nullptr, camera(near, kNow + 2000), kHd, style, true, kNow + 2000);
  place.update(&p, camera(near, kNow + 2100), kHd, style, true, kNow + 2100);
  CHECK(place.over());
  CHECK_FALSE(place.moving(kNow + 2100));
  // Far away: at the foot past 25 m, and back only within 23.
  for (const auto& [z, over] : std::vector<std::pair<float, bool>>{{24.0f, true}, {26.0f, false}, {24.0f, false},
                                                                   {22.0f, true}}) {
    CAPTURE(z);
    proto::RenderFeed at = camera_feed();
    head(at, kA, 0, 0, z);
    static std::uint64_t t = kNow + 3000;
    for (int i = 0; i < 3; ++i, t += 100) place.update(&p, camera(at, t), kHd, style, true, t);
    CHECK(place.over() == over);
  }
}

TEST_CASE("floating: a page waits up to 250 ms for its speaker's head, and is at the foot without a body or frames") {
  const Style style;
  const proto::PageView p = page(kA);
  const proto::RenderFeed empty = camera_feed();  // the camera reads, and nobody is tracked yet
  proto::RenderFeed near = camera_feed();
  head(near, kA, 0, 0, 6);
  PagePlace place;
  place.update(&p, barks::Camera{&empty, kNow, true}, kHd, style, true, kNow);
  CHECK(place.waiting());
  place.update(&p, barks::Camera{&near, kNow + 100, true}, kHd, style, true, kNow + 100);
  CHECK_FALSE(place.waiting());
  CHECK(place.over());
  PagePlace never;
  never.update(&p, barks::Camera{&empty, kNow, true}, kHd, style, true, kNow);
  CHECK(never.waiting());
  never.update(&p, barks::Camera{&empty, kNow + 250, true}, kHd, style, true, kNow + 250);
  CHECK_FALSE(never.waiting());
  CHECK_FALSE(never.over());
  CHECK(never.head(kNow + 250) == 0.0f);
  // No body: at the foot at once. No frames from the present thread: at the foot at once, and without a fade.
  const proto::PageView bodiless = page(proto::ChrHandle{});
  PagePlace none;
  none.update(&bodiless, barks::Camera{&near, kNow, true}, kHd, style, true, kNow);
  CHECK_FALSE(none.waiting());
  CHECK_FALSE(none.over());
  place.update(&p, barks::Camera{&near, kNow + 200, true}, kHd, style, false, kNow + 200);
  CHECK_FALSE(place.over());
  CHECK(place.head(kNow + 200) == 0.0f);
  // Their words higher up by the setting: still theirs, in sight by their chest.
  proto::RenderFeed close = camera_feed();
  head(close, kA, 0, 1.0f, 1.8f);
  PagePlace tall;
  tall.update(&p, barks::Camera{&close, kNow, true}, kHd, Style{100, 2.0f, false}, true, kNow);
  CHECK(tall.over());
}
