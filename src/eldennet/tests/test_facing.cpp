// What the file that turns somebody is asked for (O261; facing.hpp).
#include <doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <random>

#include "en/shell/facing.hpp"

using namespace en;
using namespace en::shell;
using What = FacingAsk::What;

namespace {

const proto::ChrHandle kGuide{0x500}, kOther{0x600};

std::array<float, 4> turned(float way) { return {0, std::sin(way / 2), 0, std::cos(way / 2)}; }

// Somebody at the middle, the Tarnished on a circle round them, and a writer that turns at once.
struct Round {
  Facing facing;
  core::TurnOrder order{kGuide};
  Facing::In::Body body{{10, 2, -4}, turned(0)};
  std::array<float, 3> self{};
  bool open = false, refuses = false, slow_back = false;
  float rest = 0;
  int opens = 0, aims = 0, backs = 0, nows = 0;

  // `deg` aside of the way they look at rest, `m` away.
  void stand(float deg, float m = 2) {
    // A way of 0 looks towards smaller z.
    self = {body.feet[0] - m * std::sin(deg * kDegree), 2, body.feet[2] - m * std::cos(deg * kDegree)};
  }
  FacingAsk look(bool seen = true) {
    const FacingAsk a = facing.step({order, seen ? std::optional(body) : std::nullopt, self, open});
    switch (a.what) {
      case What::Nothing: break;
      case What::Open:
        ++opens;
        CHECK_FALSE(open);
        if (!refuses) open = true, body.turn = turned(a.to);
        break;
      case What::Aim:
        ++aims;
        CHECK(open);
        body.turn = turned(a.to);
        break;
      case What::Back:
      case What::BackNow:
        ++(a.what == What::Back ? backs : nows);
        CHECK(open);
        if (!slow_back) open = false;
        body.turn = turned(rest);
        break;
    }
    return a;
  }
  // How far the Tarnished is from straight before them, in degrees.
  float off() const { return std::abs(aside(way_of(body.turn), way_to(body.feet, self))) / kDegree; }
};

}  // namespace

TEST_CASE("facing: the way to a place is the one that looks there, and the shorter way round is told") {
  CHECK(way_to({0, 0, 0}, {0, 5, -3}) == doctest::Approx(0));
  CHECK(way_to({0, 0, 0}, {-3, 0, 0}) == doctest::Approx(90 * kDegree));
  CHECK(way_to({0, 0, 0}, {3, 0, 0}) == doctest::Approx(-90 * kDegree));
  CHECK(way_of(turned(1.2f)) == doctest::Approx(1.2));
  CHECK(aside(170 * kDegree, -170 * kDegree) == doctest::Approx(20 * kDegree));
  CHECK(aside(-170 * kDegree, 170 * kDegree) == doctest::Approx(-20 * kDegree));
}

TEST_CASE("facing: nobody is turned for a little, and whoever is follows as the Tarnished walks round them") {
  Round r;
  r.stand(25);
  CHECK(r.look() == FacingAsk{});
  r.stand(120);
  CHECK(r.look().what == What::Open);
  CHECK(r.off() < 1);
  for (int deg = 120; deg <= 840; deg += 2) {  // twice round
    r.stand(static_cast<float>(deg));
    r.look();
    CHECK(r.off() <= 31);
  }
  CHECK(r.opens == 1);
  CHECK(r.aims >= 22);
  CHECK(r.aims <= 24);
  r.stand(500, 0.2f);  // through them
  CHECK(r.look() == FacingAsk{});
}

TEST_CASE("facing: they go back when the order goes, and the next one waits until they have") {
  Round r;
  r.stand(90);
  REQUIRE(r.look().what == What::Open);
  r.slow_back = true;
  r.order = {};
  CHECK(r.look().what == What::Back);
  CHECK(r.look() == FacingAsk{});  // on the way: asked for once
  // Another is spoken to meanwhile: not before the first one is back.
  r.order = {kOther};
  CHECK(r.look() == FacingAsk{});
  r.open = false;
  CHECK(r.look().what == What::Open);
  CHECK(r.backs == 1);

  // And the same one: the talk was opened again while they were on their way back.
  Round same;
  same.slow_back = true;
  same.stand(90);
  REQUIRE(same.look().what == What::Open);
  same.order = {};
  REQUIRE(same.look().what == What::Back);
  same.order = {kGuide};
  for (int i = 0; i < 5; ++i) CHECK(same.look() == FacingAsk{});
  same.open = false;
  CHECK(same.look().what == What::Open);
}

TEST_CASE("facing: a fight or a scene gives them back in one write, on their way back too") {
  Round r;
  r.stand(90);
  REQUIRE(r.look().what == What::Open);
  r.order = {std::nullopt, true};
  CHECK(r.look().what == What::BackNow);
  CHECK(r.look() == FacingAsk{});

  Round slides;
  slides.slow_back = true;
  slides.stand(90);
  REQUIRE(slides.look().what == What::Open);
  slides.order = {};
  REQUIRE(slides.look().what == What::Back);
  slides.order = {std::nullopt, true};
  CHECK(slides.look().what == What::BackNow);
  CHECK(slides.look() == FacingAsk{});  // asked for once
  slides.open = false;
  CHECK(slides.look() == FacingAsk{});

  Round low;  // given back for another reason, with the order still there
  low.slow_back = true;
  low.stand(90);
  REQUIRE(low.look().what == What::Open);
  low.body.head_m = 1.0f;
  REQUIRE(low.look().what == What::Back);
  low.order = {std::nullopt, true};
  CHECK(low.look().what == What::BackNow);
}

TEST_CASE("facing: one the game moves is given back at once, and what the writer refuses or lets go of isn't begun again") {
  Round moved;
  moved.stand(90);
  REQUIRE(moved.look().what == What::Open);
  CHECK(moved.look(false) == FacingAsk{});  // one look without them says nothing
  moved.body.feet[0] += 0.4f;
  CHECK(moved.look().what == What::BackNow);
  for (int i = 0; i < 5; ++i) CHECK(moved.look() == FacingAsk{});

  Round no;
  no.refuses = true;
  no.stand(90);
  CHECK(no.look().what == What::Open);
  for (int i = 0; i < 5; ++i) CHECK(no.look() == FacingAsk{});
  no.refuses = false;
  no.order = {};
  CHECK(no.look() == FacingAsk{});
  no.order = {kGuide};  // the next talk may
  CHECK(no.look().what == What::Open);
  no.open = false;  // the game took them over
  no.stand(200);
  CHECK(no.look() == FacingAsk{});
}

TEST_CASE("facing: one whose head is low sits or crouches: not begun, and given back softly if it comes to that") {
  Round r;
  r.stand(90);
  r.body.head_m = 0.82f;
  for (int i = 0; i < 5; ++i) CHECK(r.look().what == What::Nothing);
  CHECK(r.opens == 0);
  r.body.head_m = 1.43f;  // got up
  CHECK(r.look().what == What::Open);
  r.body.head_m = 1.2f;
  CHECK(r.look().what == What::Back);
  r.body.head_m = 1.5f;
  for (int i = 0; i < 5; ++i) CHECK(r.look().what == What::Nothing);  // not begun again in this talk
  CHECK(r.opens == 1);
}

TEST_CASE("facing: nothing without a place, and nothing of numbers that are none") {
  Round r;
  r.stand(90);
  CHECK(r.facing.step({r.order, std::nullopt, r.self, false}) == FacingAsk{});
  CHECK(r.facing.step({r.order, r.body, std::nullopt, false}) == FacingAsk{});
  r.self[0] = NAN;
  CHECK(r.look() == FacingAsk{});
  r.stand(90);
  r.body.turn = {NAN, NAN, NAN, NAN};
  CHECK(r.look() == FacingAsk{});
  CHECK(r.opens == 0);
}

TEST_CASE("facing: random talks: one held at a time, always given back once the order goes") {
  std::mt19937 rng(261);
  const auto some = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  for (int round = 0; round < 3'000; ++round) {
    Round r;
    r.slow_back = some(2) == 0;
    r.rest = static_cast<float>(some(360)) * kDegree;
    r.body.turn = turned(r.rest);
    for (int i = 0; i < 200; ++i) {
      if (some(20) == 0) r.order = some(3) == 0 ? core::TurnOrder{std::nullopt, some(3) == 0} : core::TurnOrder{some(2) != 0 ? kGuide : kOther};
      if (some(3) == 0) r.stand(static_cast<float>(some(360)), 0.1f * static_cast<float>(some(60)));
      if (some(40) == 0) r.body.feet[2] += 0.5f;
      if (r.open && some(30) == 0) r.open = false;
      r.look(some(10) != 0);
    }
    r.slow_back = false;
    r.order = {};
    for (int i = 0; i < 3; ++i) r.look();
    if (r.open) {  // it was asked for before, and the writer is on its way
      r.open = false;
      r.look();
    }
    CHECK(r.look() == FacingAsk{});
    CHECK_FALSE(r.open);
  }
}
