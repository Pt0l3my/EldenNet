// Whom the game's body is turned for (O261; turning.hpp).
#include <doctest.h>

#include <optional>

#include "en/core/turning.hpp"

using namespace en;
using namespace en::core;

namespace {

const proto::ChrHandle kGuide{0x500}, kOther{0x600};

struct Road {
  Turning turning;
  std::optional<proto::ChrHandle> partner;
  bool spoke = true, free = true, may = true, calm = true;
  proto::Chr guide, other;
  bool listed = true;

  Road() {
    guide.handle = kGuide;
    guide.dist_m = 2;
    guide.on_screen = true;
    other = guide;
    other.handle = kOther;
  }
  TurnOrder look() {
    proto::WorldSnapshot s;
    (void)s.chars.try_push_back(other);
    if (listed) (void)s.chars.try_push_back(guide);
    return turning.step({&s, partner, spoke, free, may, calm});
  }
  TurnOrder between() { return turning.step({nullptr, partner, spoke, free, may, calm}); }  // a step without a look
  TurnOrder looks(int n) {
    for (int i = 1; i < n; ++i) look();
    return look();
  }
};

const TurnOrder kFaces{kGuide}, kNobody{}, kAtOnce{std::nullopt, true};

}  // namespace

TEST_CASE("turning: the one talked with, who stands free, for as long as the talk lasts") {
  Road r;
  CHECK(r.looks(3) == kNobody);  // nobody talks
  r.partner = kGuide;
  CHECK(r.between() == kNobody);  // not before a look
  CHECK(r.look() == kFaces);
  CHECK(r.looks(400) == kFaces);
  CHECK(r.between() == kFaces);
  CHECK(r.turning.body() == kGuide);
  r.partner.reset();
  CHECK(r.between() == kNobody);  // with the talk's end, without waiting for a look
  CHECK_FALSE(r.turning.body());
  r.partner = kGuide;  // spoken to again
  CHECK(r.look() == kFaces);

  Road sits;
  sits.free = false;  // sits, leans, or nobody knows
  sits.partner = kGuide;
  CHECK(sits.looks(5) == kNobody);
}

TEST_CASE(
    "turning: nobody turns to a box that opens: they do with their first words, and back once they have long been "
    "silent") {
  Road r;
  r.partner = kGuide;
  r.spoke = false;
  CHECK(r.looks(100) == kNobody);
  r.spoke = true;
  CHECK(r.between() == kNobody);
  CHECK(r.look() == kFaces);
  CHECK(r.looks(100) == kFaces);
  r.spoke = false;
  const TurnOrder back = r.between();  // without waiting for a look
  CHECK(back == kNobody);
  CHECK(back.why == TurnNot::Silent);
  CHECK(r.looks(100) == kNobody);
  r.spoke = true;
  CHECK(r.look() == kFaces);
}

TEST_CASE("turning: nobody who is far, down, asleep, called, switched off, or resting in a pose") {
  const auto begins = [](auto&& change) {
    Road r;
    r.partner = kGuide;
    change(r.guide);
    return r.looks(3).body.has_value();
  };
  CHECK(begins([](proto::Chr& c) { c.dist_m = kTurnBeginM; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.dist_m = kTurnBeginM + 0.1f; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.dead = true; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.asleep = true; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.called = true; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.off = true; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.rests = true; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.reels = true; }));
  CHECK_FALSE(begins([](proto::Chr& c) { c.throw_state = 1; }));
}

TEST_CASE("turning: a fight, a scene, a talk of the game's or the distance ends it at once; one look without them doesn't") {
  Road r;
  r.partner = kGuide;
  REQUIRE(r.look() == kFaces);
  r.listed = false;
  CHECK(r.look() == kFaces);  // the list was read while the game filled it
  r.listed = true;
  CHECK(r.look() == kFaces);
  r.listed = false;
  CHECK(r.look() == kFaces);
  CHECK(r.look() == kNobody);
  r.listed = true;
  CHECK(r.look() == kFaces);  // there again, and the talk goes on

  r.calm = false;
  CHECK(r.between() == kAtOnce);  // without waiting for a look
  CHECK(r.look() == kAtOnce);
  r.calm = true;
  CHECK(r.look() == kFaces);
  r.may = false;
  CHECK(r.between() == kNobody);
  r.may = true;
  CHECK(r.look() == kFaces);
  r.guide.dist_m = kTurnLeaveM;
  CHECK(r.look() == kFaces);
  r.guide.dist_m = kTurnLeaveM + 0.1f;
  CHECK(r.look() == kNobody);
}

TEST_CASE("turning: a fight that begins after the talk is told too, for whoever is on their way back") {
  Road r;
  r.partner = kGuide;
  REQUIRE(r.look() == kFaces);
  r.partner.reset();
  CHECK(r.look() == kNobody);
  r.calm = false;
  CHECK(r.between() == kAtOnce);
}

TEST_CASE("turning: another one is spoken to: the first is given back before, and the next look turns the second") {
  Road r;
  r.partner = kGuide;
  REQUIRE(r.look() == kFaces);
  r.partner = kOther;
  CHECK(r.look() == kNobody);
  CHECK(r.look() == TurnOrder{kOther});
}
