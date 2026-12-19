// Two NPCs come near each other (pair_near.hpp; DESIGN §6.5's CameNear in its pair form, NPC §9.8): within talk_m for
// 1 s, re-armed beyond talk_m + 4 m; a pair first seen together, or one just seen, never came near; a loading screen
// forgets every pair; X the one nearer the Tarnished; only the pairs the caller admits. Invented handles.
#include <doctest.h>

#include <vector>

#include "en/core/pair_near.hpp"

using namespace en;
using namespace en::core;

namespace {

constexpr std::uint64_t kA = 0x100;
constexpr std::uint64_t kB = 0x200;
constexpr float kTalk = 8.0f;

// A at x = 2 m from the Tarnished; B at (2, gap) unless absent.
struct Rig {
  PairNear pairs;
  Mono now = 1000;
  float gap = 30.0f;
  float b_from_tarnished = 0;  // B's own distance; 0: computed
  bool b_present = true;
  bool active = true;
  bool same_side = true;

  BarkWorld world() const {
    BarkWorld w;
    w.now = PaceClock{now, static_cast<PlayMs>(now)};
    w.active = active;
    BarkActor a;
    a.handle = proto::ChrHandle{kA};
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, 0, 0};
    a.pos = {2, 0, 0};
    a.dist_m = 2;
    w.actors.push_back(a);
    if (b_present) {
      BarkActor b = a;
      b.handle = proto::ChrHandle{kB};
      b.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, b.handle, 1, 0};
      b.pos = {2, gap, 0};
      b.dist_m = b_from_tarnished > 0 ? b_from_tarnished : dist3(b.pos, {0, 0, 0});
      w.actors.push_back(b);
    }
    return w;
  }
  std::vector<augur::Event> at(Mono t) {
    now = t;
    const bool side = same_side;
    return pairs.step(world(), kTalk, [side](const BarkActor&, const BarkActor&) { return side; });
  }
};

}  // namespace

TEST_CASE("pair near: a pair walking up fires once after 1 s within talk_m; X is the nearer the Tarnished") {
  Rig r;
  CHECK(r.at(1000).empty());
  CHECK(r.at(1100).empty());
  r.gap = 10.0f;  // within talk_m + 4: held, not inside
  CHECK(r.at(1200).empty());
  CHECK(r.pairs.held() == 1);
  r.gap = 5.0f;  // inside from 1300
  CHECK(r.at(1300).empty());
  CHECK(r.at(2299).empty());
  const auto ev = r.at(2300);
  REQUIRE(ev.size() == 1);
  const auto* c = std::get_if<augur::CameNear>(&ev[0].kind);
  REQUIRE(c != nullptr);
  CHECK(c->subject.handle == proto::ChrHandle{kA});  // 2 m from the Tarnished, B about 5.4
  CHECK(c->other.handle == proto::ChrHandle{kB});
  CHECK(ev[0].subject == c->subject);
  CHECK(ev[0].object == c->other);
  CHECK(ev[0].event_class == augur::Class::T);
  CHECK(ev[0].t_mono_ms == 2300);
  // Once: still inside, and back out within talk_m + 4 m and in again, nothing.
  CHECK(r.at(3000).empty());
  r.gap = 11.0f;
  CHECK(r.at(3100).empty());
  r.gap = 5.0f;
  CHECK(r.at(3200).empty());
  CHECK(r.at(4300).empty());
  // Beyond talk_m + 4 m (12 m) and back: armed again.
  r.gap = 13.0f;
  CHECK(r.at(4400).empty());
  CHECK(r.pairs.held() == 0);
  r.gap = 5.0f;
  CHECK(r.at(4500).empty());
  CHECK(r.at(5500).size() == 1);
}

TEST_CASE("pair near: X is whichever stands nearer the Tarnished") {
  Rig r;
  r.b_from_tarnished = 1.0f;  // B nearer than A's 2 m
  CHECK(r.at(1000).empty());
  r.gap = 4.0f;
  CHECK(r.at(1100).empty());
  const auto ev = r.at(2100);
  REQUIRE(ev.size() == 1);
  CHECK(std::get<augur::CameNear>(ev[0].kind).subject.handle == proto::ChrHandle{kB});
}

TEST_CASE("pair near: leaving within the second resets the dwell") {
  Rig r;
  CHECK(r.at(1000).empty());
  r.gap = 5.0f;
  CHECK(r.at(1100).empty());
  r.gap = 9.0f;  // out of talk_m, within the re-arm distance: still armed
  CHECK(r.at(1900).empty());
  r.gap = 5.0f;
  CHECK(r.at(2000).empty());
  CHECK(r.at(2900).empty());
  CHECK(r.at(3000).size() == 1);
}

TEST_CASE("pair near: a pair first seen together, or one just seen beside the other, never came near") {
  SUBCASE("together from the first step") {
    Rig r;
    r.gap = 3.0f;
    for (const Mono t : {1000, 2000, 3000, 9000}) CHECK(r.at(t).empty());
  }
  SUBCASE("one appears beside the other") {
    Rig r;
    r.b_present = false;
    CHECK(r.at(1000).empty());
    r.b_present = true;
    r.gap = 3.0f;
    for (const Mono t : {1100, 2200, 9000}) CHECK(r.at(t).empty());
    // Once they part beyond 12 m and meet again, they came near.
    r.gap = 20.0f;
    CHECK(r.at(9100).empty());
    r.gap = 3.0f;
    CHECK(r.at(9200).empty());
    CHECK(r.at(10200).size() == 1);
  }
  SUBCASE("a loading screen forgets every pair") {
    Rig r;
    CHECK(r.at(1000).empty());
    r.active = false;
    CHECK(r.at(1100).empty());
    CHECK(r.pairs.held() == 0);
    r.active = true;
    r.gap = 3.0f;  // after the load, side by side: first seen together
    for (const Mono t : {1200, 2300, 9000}) CHECK(r.at(t).empty());
  }
}

TEST_CASE("pair near: only the pairs the caller admits; a dead or absent NPC pairs with no one") {
  SUBCASE("not admitted") {
    Rig r;
    r.same_side = false;
    CHECK(r.at(1000).empty());
    r.gap = 3.0f;
    CHECK(r.at(1100).empty());
    CHECK(r.at(2100).empty());
    CHECK(r.pairs.held() == 0);
  }
  SUBCASE("absent for a step") {
    Rig r;
    CHECK(r.at(1000).empty());
    r.gap = 3.0f;
    CHECK(r.at(1100).empty());
    r.b_present = false;
    CHECK(r.at(1600).empty());
    r.b_present = true;  // back beside A: just seen, so not armed
    CHECK(r.at(1700).empty());
    CHECK(r.at(2800).empty());
  }
}
