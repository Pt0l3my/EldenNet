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
  Mono now = 10'000;
  std::optional<proto::ChrHandle> partner;
  bool free = true, calm = true;
  proto::Chr guide, other;
  bool listed = true;

  Road() {
    guide.handle = kGuide;
    guide.dist_m = 2;
    guide.on_screen = true;
    other = guide;
    other.handle = kOther;
  }
  std::optional<TurnOrder> look() {
    now += 250;
    proto::WorldSnapshot s;
    s.mono_ms = now;
    (void)s.chars.try_push_back(other);
    if (listed) (void)s.chars.try_push_back(guide);
    return turning.step({now, &s, partner, free, calm});
  }
  std::optional<TurnOrder> looks(int n) {
    for (int i = 1; i < n; ++i) look();
    return look();
  }
};

const TurnOrder kFaces{kGuide, true}, kStays{kGuide, false};

}  // namespace

TEST_CASE("turning: the one talked with, who stands free, for as long as the talk lasts") {
  Road r;
  CHECK_FALSE(r.looks(3));  // nobody talks
  r.partner = kGuide;
  CHECK_FALSE(r.turning.step({r.now, nullptr, r.partner, true, true}));  // not before a look
  CHECK(r.look() == kFaces);
  CHECK(r.looks(400) == kFaces);

  Road sits;
  sits.free = false;  // sits, leans, or nobody knows
  sits.partner = kGuide;
  CHECK_FALSE(sits.looks(5));
}

TEST_CASE("turning: nobody who is far, down, asleep, called, switched off, or resting in a pose") {
  const auto begins = [](auto&& change) {
    Road r;
    r.partner = kGuide;
    change(r.guide);
    return r.looks(3).has_value();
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
  CHECK_FALSE(r.look());
  r.listed = true;
  CHECK(r.look() == kFaces);  // there again, and the talk goes on

  r.calm = false;
  CHECK_FALSE(r.turning.step({r.now, nullptr, r.partner, true, false}));  // without waiting for a look
  CHECK_FALSE(r.look());
  r.calm = true;
  CHECK(r.look() == kFaces);
  r.guide.dist_m = kTurnLeaveM;
  CHECK(r.look() == kFaces);
  r.guide.dist_m = kTurnLeaveM + 0.1f;
  CHECK_FALSE(r.look());
}

TEST_CASE("turning: after the talk they stay as they stand while they are in view, and then go back") {
  Road r;
  r.partner = kGuide;
  REQUIRE(r.look() == kFaces);
  r.partner.reset();
  CHECK(r.look() == kStays);
  CHECK(r.looks(40) == kStays);
  r.partner = kGuide;  // spoken to again
  CHECK(r.look() == kFaces);
  r.partner.reset();
  r.guide.on_screen = false;
  CHECK(r.looks(6) == kStays);  // 1,500 ms from the first look without them in view
  CHECK_FALSE(r.look());

  // Another one is spoken to: the first is given back before, and the next look turns the second.
  Road two;
  two.partner = kGuide;
  REQUIRE(two.look() == kFaces);
  two.partner = kOther;
  CHECK_FALSE(two.look());
  CHECK(two.look() == TurnOrder{kOther, true});
}
