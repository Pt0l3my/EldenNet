// The journey's pictures, EldenNet's side (pictures.hpp; S14.3.e; WHY§1129): which stored moments ask a capture, the
// key and the prefix, the count against the limit (the store's, the waiting and the taken since its read), freshness,
// a capture's end, and a journey's forget. Every persona and number here is invented.
#include <doctest.h>

#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

#include "en/overlay/pictures.hpp"
#include "graceui.h"

using en::overlay::Crop;
using en::overlay::crop_of;
using en::overlay::Pictures;
namespace pr = en::proto;

namespace {

// A camera at `at`, turned `yaw` about the vertical (0: looking along +z), level, with tan(fov / 2) = 0.5: rows 0 to 2
// its right, up and forward axes, row 3 its place (barks.hpp's reading).
pr::CameraView camera(std::array<float, 3> at, float yaw = 0.0f) {
  pr::CameraView c;
  const float s = std::sin(yaw), k = std::cos(yaw);
  c.view = {k, 0, -s, 0, 0, 1, 0, 0, s, 0, k, 0, at[0], at[1], at[2], 1};
  c.fov_rad = 2.0f * std::atan(0.5f);
  c.aspect = 1.0f;  // not read: the display's aspect is given
  return c;
}
constexpr float kWide = 16.0f / 9.0f;
const std::array<float, 3> kEye{0.0f, 1.6f, 0.0f};

pr::StoredEvent event(pr::EventId id, std::string kind, std::string subject, std::string payload, bool seen = false,
                      std::uint16_t journey = 1, pr::Pt pt = 60000) {
  pr::StoredEvent e;
  e.id = id;
  e.journey = journey;
  e.t_play_ms = pt;
  e.kind = std::move(kind);
  e.subject = std::move(subject);
  e.payload = std::move(payload);
  e.seen = seen;
  return e;
}

pr::StoredEvent talk(pr::EventId id, std::uint16_t journey = 1, pr::Pt pt = 60000) {
  return event(id, "ConversationEnded", "persona:ferry_warden", R"({"reason":"idle","committed":3})", false, journey,
               pt);
}

}  // namespace

TEST_CASE("pictures: the moments the Journey draws ask a capture, keyed by journey and event; nothing else does") {
  Pictures p;
  p.counted(1, 0);
  const auto t = p.want(talk(41), 60000);
  REQUIRE(t);
  CHECK(t->journey == 1);
  CHECK(t->event == 41);
  CHECK(t->key == "j1.s41");
  CHECK(t->persona == "ferry_warden");  // whom the crop frames
  CHECK(p.want(event(42, "FoughtBeside", "persona:ferry_warden", R"({"boss":900})"), 60000));
  CHECK(p.want(event(43, "PersonaDied", "persona:ferry_warden", R"({"by_player":false})", true), 60000));
  const auto felled = p.want(event(44, "BossFightEnded", "", R"({"bars":[900],"outcome":"Victory"})", true), 60000);
  REQUIRE(felled);
  CHECK(felled->persona.empty());  // a foe's fall (S14.3.f): the whole frame
  CHECK(felled->key == "j1.s44");
  CHECK_FALSE(p.want(event(49, "BossFightEnded", "", R"({"bars":[],"outcome":"Victory"})", true), 60000));  // no bar
  CHECK_FALSE(p.want(event(49, "BossFightStarted", "", R"({"bars":[900]})", true), 60000));
  // A death or a foe felled the Tarnished did not perceive (SP7), a loss, and anything the Journey does not draw.
  CHECK_FALSE(p.want(event(45, "PersonaDied", "persona:ferry_warden", R"({"by_player":false})", false), 60000));
  CHECK_FALSE(p.want(event(46, "BossFightEnded", "", R"({"bars":[900],"outcome":"Death"})", true), 60000));
  CHECK_FALSE(p.want(event(47, "PersonaApproached", "persona:ferry_warden", "{}"), 60000));
  CHECK_FALSE(p.want(event(48, "NpcSaid", "persona:ferry_warden", "{}"), 60000));
  // A native talk is a meeting, never a step of its own: a quest step seen at it has no picture of its own (S14.3.d).
  CHECK_FALSE(p.want(event(50, "NativeTalkEnded", "persona:ferry_warden", R"({"held_ms":900,"stage":"base"})"), 60000));
  // No id yet, or no journey.
  CHECK_FALSE(p.want(talk(0), 60000));
  CHECK_FALSE(p.want(talk(49, 0), 60000));
  CHECK(Pictures::key(3, 410) == "j3.s410");
  CHECK(Pictures::prefix(3) == "j3.");
}

TEST_CASE("pictures: a sighting or a stage change asks one for the quest step that stands at it, once a session") {
  using en::overlay::StageLine;
  const en::overlay::StageLines lines = [](std::string_view persona, std::string_view stage) {
    std::optional<StageLine> l;
    if (persona != "ferry_warden") return l;
    if (stage == "behind_bars") l = StageLine{"Behind the bars", "Seen behind bars.", false, StageLine::On::Seen};
    if (stage == "burnt") l = StageLine{"The pyre", "The pyre was lit.", false, StageLine::On::Event};
    if (stage == "door") l = StageLine{"The door", "A talk at the door."};
    if (stage == "fell_only") l = StageLine{"", "", false, StageLine::On::Meeting, "Fell there."};
    return l;
  };
  Pictures p;
  p.counted(1, 0);
  const auto seen = [](pr::EventId id, const char* stage, std::uint16_t journey = 1) {
    return event(id, "PersonaSeen", "persona:ferry_warden", std::string(R"({"stage":")") + stage + R"("})", true,
                 journey);
  };
  const auto changed = [](pr::EventId id, const char* to) {
    return event(id, "StageChanged", "persona:ferry_warden", std::string(R"({"from":"base","to":")") + to + R"("})");
  };
  CHECK_FALSE(p.want(seen(51, "behind_bars"), 60000));  // without the lines, no sighting asks one
  const auto a = p.want(seen(51, "behind_bars"), 60000, lines);
  REQUIRE(a);
  CHECK(a->key == "j1.s51");
  p.tried(*a);  // whatever GraceUI answers
  CHECK_FALSE(p.want(seen(52, "behind_bars"), 60000, lines));  // tried this session
  CHECK(p.want(seen(53, "behind_bars", 2), 60000, lines) == std::nullopt);  // journey 2 unread
  p.counted(2, 0);
  CHECK(p.want(seen(53, "behind_bars", 2), 60000, lines));  // another journey's own
  const auto c = p.want(changed(54, "burnt"), 60000, lines);
  REQUIRE(c);
  p.tried(*c);
  CHECK_FALSE(p.want(changed(55, "burnt"), 60000, lines));
  // A stage whose step stands elsewhere, a stage with a fell line alone, a stage with none, and the wrong kind.
  CHECK_FALSE(p.want(seen(56, "door"), 60000, lines));
  CHECK_FALSE(p.want(changed(57, "door"), 60000, lines));
  CHECK_FALSE(p.want(seen(58, "fell_only"), 60000, lines));
  CHECK_FALSE(p.want(seen(59, "nowhere"), 60000, lines));
  CHECK_FALSE(p.want(changed(60, "behind_bars"), 60000, lines));
  CHECK_FALSE(p.want(seen(61, "burnt"), 60000, lines));
  // A journey's forget starts its tries again.
  p.forgotten(1);
  CHECK(p.want(seen(62, "behind_bars"), 60000, lines));
}

TEST_CASE("pictures: a moment older than three seconds of play, or a journey whose count is unread, asks nothing") {
  Pictures p;
  CHECK_FALSE(p.want(talk(41), 60000));  // the store's count not read yet
  CHECK_FALSE(p.held(1));
  p.counted(1, 0);
  CHECK(p.want(talk(41, 1, 60000), 63000));
  CHECK_FALSE(p.want(talk(41, 1, 60000), 63001));  // held while the file opened: a later frame would stand for it
  CHECK(p.want(talk(41, 1, 60000), 59000));        // a snapshot older than the event
  CHECK_FALSE(p.want(talk(41, 2), 60000));         // another journey, unread
}

TEST_CASE("pictures: the count is the store's with the captures waiting and taken since, and stops at the limit") {
  Pictures p;
  p.set_limit(1);
  CHECK(p.limit() == Pictures::kMinLimit);  // clamped
  p.set_limit(5000);
  CHECK(p.limit() == Pictures::kMaxLimit);
  p.set_limit(10);
  p.counted(1, 8);
  const auto a = p.want(talk(41), 60000);
  REQUIRE(a);
  p.asked(*a, 1);
  CHECK(*p.held(1) == 9);
  CHECK_FALSE(p.want(talk(41), 60000));  // asked already
  const auto b = p.want(talk(42), 60000);
  REQUIRE(b);
  p.asked(*b, 2);
  CHECK(*p.held(1) == 10);
  CHECK_FALSE(p.want(talk(43), 60000));  // at the limit: no more for this journey
  // Not taken: its count back.
  CHECK_FALSE(p.ended(2, GRACEUI_CAPTURE_OFF, 0, 0));
  CHECK(*p.held(1) == 9);
  // Taken: recorded, and counted until the store's next read has it.
  const auto taken = p.ended(1, GRACEUI_CAPTURE_OK, 512, 288);
  REQUIRE(taken);
  CHECK(taken->journey == 1);
  CHECK(taken->event == 41);
  CHECK(taken->width == 512);
  CHECK(taken->height == 288);
  CHECK(*p.held(1) == 9);
  CHECK_FALSE(p.ended(1, GRACEUI_CAPTURE_OK, 512, 288));  // told once
  p.counted(1, 9);  // the store's read, with it
  CHECK(*p.held(1) == 9);
  // A limit lowered below what the journey holds keeps what it has and takes no more.
  p.set_limit(10);
  p.counted(1, 12);
  CHECK_FALSE(p.want(talk(44), 60000));
  // Another journey has a count of its own.
  p.counted(2, 0);
  CHECK(p.want(talk(45, 2), 60000));
}

TEST_CASE("pictures: an end other than ok, a size out of bounds, or a ticket not ours records nothing") {
  Pictures p;
  p.counted(1, 0);
  for (std::uint64_t t = 1; t <= 4; ++t) p.asked(*p.want(talk(static_cast<pr::EventId>(40 + t)), 60000), t);
  CHECK_FALSE(p.ended(1, GRACEUI_CAPTURE_OVERLAID, 0, 0));
  CHECK_FALSE(p.ended(2, GRACEUI_CAPTURE_FAILED, 0, 0));
  CHECK_FALSE(p.ended(3, GRACEUI_CAPTURE_OK, 513, 288));
  CHECK_FALSE(p.ended(4, GRACEUI_CAPTURE_OK, 512, 0));
  CHECK_FALSE(p.ended(99, GRACEUI_CAPTURE_OK, 512, 288));
  CHECK(p.waiting() == 0);
  CHECK(*p.held(1) == 0);
}

TEST_CASE("pictures: a journey's forget drops its captures waiting and starts its count again; others keep theirs") {
  Pictures p;
  p.counted(1, 7);
  p.counted(2, 3);
  p.asked(*p.want(talk(41, 1), 60000), 1);
  p.asked(*p.want(talk(42, 2), 60000), 2);
  p.forgotten(1);
  CHECK(*p.held(1) == 0);
  CHECK(*p.held(2) == 4);
  CHECK_FALSE(p.ended(1, GRACEUI_CAPTURE_OK, 512, 288));  // a capture of the forgotten journey's: not recorded
  CHECK(p.ended(2, GRACEUI_CAPTURE_OK, 512, 288));
  CHECK(p.want(talk(43, 1), 60000));  // the journey goes on: its later moments are captured again
  p.reset();
  CHECK(p.waiting() == 0);
}

// ---- The crop (S14.3.e; WHY§1137, WHY§1159, WHY§1164) ----

TEST_CASE("pictures' crop: a figure ahead fills six tenths of a crop in the frame's shape, centred on it") {
  // 10 m ahead, the eye 1.6 m up: feet at ndc y -0.32, head (2 m) at 0.08; the figure 0.2 of the frame's height.
  const std::optional<Crop> c = crop_of(camera(kEye), {0.0f, 0.0f, 10.0f}, kWide);
  REQUIRE(c);
  CHECK(c->w == doctest::Approx(0.2f / 0.6f));
  CHECK(c->h == c->w);  // the frame's own shape: its thumbnail's square middle is the figure
  CHECK(c->x == doctest::Approx(0.5f - c->w / 2));
  CHECK(c->y == doctest::Approx(0.56f - c->w / 2));  // the box's middle 0.12 below the centre in ndc
  // A turned camera reads its rows as right, up and forward: the same figure, ahead along +x, frames the same.
  const std::optional<Crop> turned = crop_of(camera(kEye, 3.14159265f / 2.0f), {10.0f, 0.0f, 0.0f}, kWide);
  REQUIRE(turned);
  CHECK(turned->x == doctest::Approx(c->x));
  CHECK(turned->y == doctest::Approx(c->y));
  CHECK(turned->w == doctest::Approx(c->w));
}

TEST_CASE("pictures' crop: far, a quarter of the frame at least; near, the whole frame") {
  const std::optional<Crop> far = crop_of(camera(kEye), {0.0f, 0.0f, 40.0f}, kWide);
  REQUIRE(far);
  CHECK(far->w == en::overlay::kCropMinSide);
  CHECK(far->h == en::overlay::kCropMinSide);
  CHECK(far->x == doctest::Approx(0.375f));
  CHECK(far->y == doctest::Approx(0.515f - 0.125f));
  CHECK_FALSE(crop_of(camera(kEye), {0.0f, 0.0f, 3.0f}, kWide));  // a crop as large as the frame
}

TEST_CASE("pictures' crop: moved inside the frame at its edge, never shrunk; none off the screen or behind") {
  // 8 m right of 10 m ahead: ndc x 0.9, so the box's middle lies 0.95 across; the crop is moved in to end at the edge.
  const std::optional<Crop> edge = crop_of(camera(kEye), {8.0f, 0.0f, 10.0f}, kWide);
  REQUIRE(edge);
  CHECK(edge->w == doctest::Approx(0.2f / 0.6f));
  CHECK(edge->x + edge->w == doctest::Approx(1.0f));
  CHECK(edge->x + edge->w <= 1.001f);  // GraceUI's leeway
  CHECK(edge->x >= 0.0f);
  CHECK(edge->y >= 0.0f);
  CHECK_FALSE(crop_of(camera(kEye), {30.0f, 0.0f, 10.0f}, kWide));   // its middle off the screen
  CHECK_FALSE(crop_of(camera(kEye), {0.0f, 0.0f, -10.0f}, kWide));   // behind the camera
  CHECK_FALSE(crop_of(camera(kEye), {0.0f, 0.0f, 0.05f}, kWide));    // the feet at the lens
}

TEST_CASE("pictures' crop: no aspect, a position or a camera that is not finite: the whole frame") {
  CHECK_FALSE(crop_of(camera(kEye), {0.0f, 0.0f, 10.0f}, 0.0f));
  CHECK_FALSE(crop_of(camera(kEye), {std::nanf(""), 0.0f, 10.0f}, kWide));
  pr::CameraView bad = camera(kEye);
  bad.fov_rad = std::nanf("");
  CHECK_FALSE(crop_of(bad, {0.0f, 0.0f, 10.0f}, kWide));
  CHECK_FALSE(crop_of(pr::CameraView{}, {0.0f, 0.0f, 10.0f}, kWide));  // no field of view
}

// ---- The portrait (O243; S14.1.v) ----

TEST_CASE("pictures' portrait: head and shoulders fill a square in the display's pixels, for a character near enough") {
  using en::overlay::portrait_of;
  using en::overlay::PortraitBand;
  constexpr std::array<float, 3> kAway{0.0f, 0.0f, -2.0f};  // the Tarnished behind the camera
  // 5 m ahead, a metre is 216 pixels of 1080: the band of 1.2 m is 259 of them, its middle 0.1 m under the eye.
  const std::optional<Crop> c = portrait_of(camera(kEye), {0.0f, 0.0f, 5.0f}, {}, kAway, 1920.0f, 1080.0f);
  REQUIRE(c);
  CHECK(c->w * 1920.0f == doctest::Approx(259.2f));
  CHECK(c->h * 1080.0f == doctest::Approx(259.2f));
  CHECK(c->x == doctest::Approx(0.4325f));
  CHECK(c->y == doctest::Approx(0.4f));
  // Too far, and too narrow a part of a very wide display.
  CHECK_FALSE(portrait_of(camera(kEye), {0.0f, 0.0f, 6.0f}, {}, kAway, 1920.0f, 1080.0f));
  CHECK_FALSE(portrait_of(camera(kEye), {0.0f, 0.0f, 4.5f}, {}, kAway, 5120.0f, 1080.0f));
  // Another band, for one who sits.
  const std::optional<Crop> low = portrait_of(camera(kEye), {0.0f, 0.0f, 4.0f}, {0.2f, 1.4f}, kAway, 1920.0f, 1080.0f);
  REQUIRE(low);
  CHECK(low->y > c->y);
  CHECK_FALSE(portrait_of(camera(kEye), {0.0f, 0.0f, 4.0f}, {1.4f, 0.2f}, kAway, 1920.0f, 1080.0f));
}

TEST_CASE("pictures' portrait: none with any of it off the screen, behind the camera, or without a display") {
  using en::overlay::portrait_of;
  constexpr std::array<float, 3> kAway{0.0f, 0.0f, -2.0f};
  CHECK_FALSE(portrait_of(camera(kEye), {4.0f, 0.0f, 5.0f}, {}, kAway, 1920.0f, 1080.0f));   // its edge past the right
  CHECK(portrait_of(camera(kEye), {3.0f, 0.0f, 5.0f}, {}, kAway, 1920.0f, 1080.0f));
  CHECK_FALSE(portrait_of(camera(kEye), {0.0f, 2.5f, 5.0f}, {}, kAway, 1920.0f, 1080.0f));   // past the top
  CHECK_FALSE(portrait_of(camera(kEye), {0.0f, 0.0f, -5.0f}, {}, kAway, 1920.0f, 1080.0f));
  CHECK_FALSE(portrait_of(camera(kEye), {0.0f, 0.0f, 5.0f}, {}, kAway, 0.0f, 1080.0f));
  const float nan = std::numeric_limits<float>::quiet_NaN();
  CHECK_FALSE(portrait_of(camera(kEye), {nan, 0.0f, 5.0f}, {}, kAway, 1920.0f, 1080.0f));
}

TEST_CASE("pictures' portrait: none while the Tarnished stands before the character") {
  using en::overlay::portrait_of;
  const auto with = [](std::array<float, 3> player) {
    return portrait_of(camera(kEye), {0.0f, 0.0f, 5.0f}, {}, player, 1920.0f, 1080.0f).has_value();
  };
  CHECK_FALSE(with({0.0f, 0.0f, 3.0f}));  // between the two
  CHECK_FALSE(with({0.6f, 0.0f, 3.0f}));  // a shoulder over the face
  CHECK(with({0.7f, 0.0f, 3.0f}));        // beside it
  CHECK(with({-1.5f, 0.0f, 3.0f}));
  CHECK(with({0.0f, 0.0f, 8.0f}));        // behind the character
  CHECK(with({0.0f, 0.0f, -2.0f}));       // behind the camera
  CHECK(with({0.0f, -4.0f, 3.0f}));       // on the floor below
}

TEST_CASE("pictures' portraits: one waiting at a time, a try every two seconds, and none kept for a journey forgotten") {
  using en::overlay::Portraits;
  CHECK(Portraits::key(1, "wren") == "j1.p.wren");
  CHECK(Portraits::key(1, "wren").starts_with(Pictures::prefix(1)));
  Portraits p;
  CHECK(p.ready(0));
  p.tried(1000);
  CHECK_FALSE(p.ready(1000));
  CHECK_FALSE(p.ready(2999));
  CHECK(p.ready(3000));
  p.asked(7, 1, "wren");
  CHECK_FALSE(p.ready(60000));  // one waits
  CHECK_FALSE(p.ended(8, GRACEUI_CAPTURE_OK));  // a moment's picture, not this
  CHECK_FALSE(p.ready(60000));
  const auto taken = p.ended(7, GRACEUI_CAPTURE_OK);
  REQUIRE(taken);
  CHECK(taken->journey == 1);
  CHECK(taken->persona == "wren");
  CHECK(p.ready(60000));
  CHECK_FALSE(p.ended(7, GRACEUI_CAPTURE_OK));  // told once
  // A capture that failed is tried again; one of a journey forgotten meanwhile is not told.
  p.asked(9, 1, "wren");
  CHECK_FALSE(p.ended(9, GRACEUI_CAPTURE_OK + 1));
  CHECK(p.ready(60000));
  p.asked(10, 2, "wren");
  p.forgotten(1);
  CHECK(p.ended(10, GRACEUI_CAPTURE_OK));
  p.asked(11, 2, "wren");
  p.forgotten(2);
  CHECK_FALSE(p.ended(11, GRACEUI_CAPTURE_OK));
  // The overlay went: no end will come.
  p.asked(12, 2, "wren");
  p.reset();
  CHECK(p.ready(60000));
}

TEST_CASE("pictures' portraits: a capture waits until the square lies still between two snapshots") {
  using en::overlay::Crop;
  using en::overlay::Portraits;
  Portraits p;
  const Crop at{0.30f, 0.20f, 0.25f, 0.44f};
  CHECK_FALSE(p.still(at, 1000));  // the first tells nothing
  CHECK_FALSE(p.still(at, 1000));  // nor the same snapshot again
  CHECK(p.still(at, 1250));
  CHECK(p.still({0.305f, 0.195f, 0.255f, 0.445f}, 1500));  // a breath of movement
  CHECK_FALSE(p.still({0.34f, 0.20f, 0.25f, 0.44f}, 1750));  // the camera turned
  CHECK(p.still({0.34f, 0.20f, 0.25f, 0.44f}, 2000));
  CHECK_FALSE(p.still({0.34f, 0.20f, 0.20f, 0.35f}, 2250));  // nearer or farther
  CHECK_FALSE(p.still({0.34f, 0.20f, 0.20f, 0.35f}, 3251));  // long after the last
}
