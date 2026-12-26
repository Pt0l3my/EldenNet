// Whom the game has loaded and not shown (there.hpp; K556): never drawn is not there, unless something shows that they
// are, and nobody is marked where the build reads no mark of the kind.
#include <doctest.h>

#include "en/core/there.hpp"

using namespace en;
using core::There;

namespace {

proto::Chr body(std::uint64_t h, bool drawn = false) {
  proto::Chr c;
  c.handle = proto::ChrHandle{h};
  c.on_screen = drawn;
  c.dist_m = 5;
  return c;
}

proto::WorldSnapshot at(std::uint64_t ms, std::initializer_list<proto::Chr> chars) {
  proto::WorldSnapshot s;
  s.mono_ms = ms;
  s.player.emplace();
  s.player->handle = proto::ChrHandle{1};
  for (const proto::Chr& c : chars) REQUIRE(s.chars.try_push_back(c));
  return s;
}

}  // namespace

TEST_CASE("there: never drawn since they came near is not there; once drawn they stay") {
  There there;
  auto s = at(1000, {body(2, true), body(3), body(1)});
  there.mark(s);
  CHECK(s.chars[0].off == false);
  CHECK(s.chars[1].off == true);
  CHECK_FALSE(s.chars[2].off.has_value());  // the Tarnished's own body
  s = at(1100, {body(2), body(3, true)});  // the first behind the camera, the other in view
  there.mark(s);
  CHECK(s.chars[0].off == false);
  CHECK(s.chars[1].off == false);
  s = at(1100 + There::kForgetMs - 1, {body(2)});
  there.mark(s);
  CHECK(s.chars[0].off == false);
  s = at(1100 + There::kForgetMs, {body(2), body(3)});  // the second was out of the list for as long as that
  there.mark(s);
  CHECK(s.chars[0].off == false);
  CHECK(s.chars[1].off == true);
  there.clear();  // a load: the same handles are other bodies
  s = at(20'000, {body(2)});
  there.mark(s);
  CHECK(s.chars[0].off == true);
}

TEST_CASE("there: nobody is marked where nothing was ever drawn, and a reader's own answer stands") {
  There there;
  auto s = at(1000, {body(2), body(3)});
  there.mark(s);
  CHECK_FALSE(s.chars[0].off.has_value());
  CHECK_FALSE(s.chars[1].off.has_value());
  proto::Chr told = body(4, true);
  told.off = true;
  s = at(1100, {told, body(5)});
  there.mark(s);
  CHECK(s.chars[0].off == true);
  CHECK(s.chars[1].off == true);
}

TEST_CASE("there: the game's switch must read off for a second before somebody who was there is gone") {
  const auto told = [](std::uint64_t h, bool off) {
    proto::Chr c = body(h, true);
    c.off = off;
    return c;
  };
  There there;
  const auto look = [&](std::uint64_t ms, bool off) {
    auto s = at(ms, {told(4, off)});
    there.mark(s);
    return s.chars[0].off;
  };
  CHECK(look(900, true) == true);  // just come, and not switched on yet: not there
  CHECK(look(1000, false) == false);
  CHECK(look(1100, true) == false);  // three looks off, and on again
  CHECK(look(1300, true) == false);
  CHECK(look(1500, false) == false);
  CHECK(look(1500 + There::kOffHoldMs - 1, true) == false);  // counted from the last look that read it on
  CHECK(look(1500 + There::kOffHoldMs, true) == true);
  CHECK(look(2600, true) == true);
  CHECK(look(2700, false) == false);
  there.clear();  // a load: the same handle is another body
  CHECK(look(2800, true) == true);
}

TEST_CASE("there: the offer, a blow, the lock, a call and a bar each show that someone is there; the dead are left alone") {
  const auto off = [](auto&& change) {
    There there;
    auto s = at(1000, {body(2, true), body(3)});
    change(s);
    there.mark(s);
    return s.chars[1].off;
  };
  const proto::ChrHandle who{3};
  CHECK(off([](proto::WorldSnapshot&) {}) == true);
  CHECK(off([&](proto::WorldSnapshot& s) { s.ui.offer_at_hand = who; }) == false);
  CHECK(off([&](proto::WorldSnapshot& s) { s.player->locked_on = who; }) == false);
  CHECK(off([&](proto::WorldSnapshot& s) { s.player->last_hit_by = who; }) == false);
  CHECK(off([&](proto::WorldSnapshot& s) { s.chars[1].last_hit_by = proto::ChrHandle{1}; }) == false);
  CHECK(off([&](proto::WorldSnapshot& s) { s.chars[1].called = true; }) == false);
  CHECK(off([&](proto::WorldSnapshot& s) { REQUIRE(s.boss.bars.try_push_back(proto::BossBar{who, 9, 0})); }) == false);
  CHECK_FALSE(off([&](proto::WorldSnapshot& s) { s.chars[1].dead = true; }).has_value());
}
