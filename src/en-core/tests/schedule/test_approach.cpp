// The game speaks first (approach.hpp; DESIGN §8.9 rule 2).
#include <doctest.h>

#include "en/core/approach.hpp"

using namespace en;
using namespace en::core;

namespace {

constexpr std::uint64_t kOne = 7, kOther = 8;

struct Meeting {
  ApproachWatch watch;
  BarkWorld w;

  explicit Meeting(Approach approach) {
    w.active = true;
    for (const std::uint64_t h : {kOne, kOther}) {
      BarkActor a;
      a.handle = proto::ChrHandle{h};
      a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, static_cast<std::uint32_t>(h), 0};
      a.persona = h;
      a.approach = approach;
      a.dist_m = 30.0f;
      w.actors.push_back(a);
    }
  }
  BarkActor& one() { return w.actors[0]; }
  bool held(Mono t) {  // whether the first one's lines wait at t
    w.now.mono = t;
    watch.step(w, 8.0f);
    return one().game_first;
  }
  void says(std::optional<std::uint64_t> who) {
    w.native_talk = who.has_value();
    w.native_speaker = who ? std::optional(proto::ChrHandle{*who}) : std::nullopt;
  }
};

}  // namespace

TEST_CASE("the game first: unknown waits 5 s from the Tarnished's coming, once a visit") {
  Meeting m(Approach::Unknown);
  CHECK_FALSE(m.held(1000));  // far off: nothing is waited for
  m.one().dist_m = 7.0f;
  CHECK(m.held(2000));
  m.one().dist_m = 11.0f;  // still with them
  CHECK(m.held(2000 + kGameFirstMs - 1));
  CHECK_FALSE(m.held(2000 + kGameFirstMs));
  m.one().dist_m = 7.0f;
  CHECK_FALSE(m.held(20000));
  m.one().dist_m = 13.0f;  // gone, and come again
  CHECK_FALSE(m.held(21000));
  m.one().dist_m = 7.0f;
  CHECK(m.held(22000));
}

TEST_CASE("the game first: its own line for them ends the wait, another's begins it anew") {
  Meeting m(Approach::Unknown);
  m.one().dist_m = 5.0f;
  CHECK(m.held(1000));
  m.says(kOther);
  CHECK(m.held(3000));
  m.says(std::nullopt);
  CHECK(m.held(3000 + kGameFirstMs - 1));  // quiet since the other's line
  CHECK_FALSE(m.held(3000 + kGameFirstMs));

  Meeting n(Approach::Unknown);
  n.one().dist_m = 5.0f;
  CHECK(n.held(1000));
  n.says(kOne);
  CHECK(n.held(2000));
  n.says(std::nullopt);
  CHECK_FALSE(n.held(2100));
}

TEST_CASE("the game first: a new stage may have a line of its own") {
  Meeting m(Approach::Unknown);
  m.one().dist_m = 5.0f;
  CHECK(m.held(1000));
  CHECK_FALSE(m.held(1000 + kGameFirstMs));
  m.one().stage = 1;
  CHECK(m.held(1100 + kGameFirstMs));
  CHECK_FALSE(m.held(1100 + 2 * kGameFirstMs));
}

TEST_CASE("the game first: native waits for its line and nothing else, none for nothing") {
  Meeting m(Approach::Native);
  CHECK(m.held(1000));  // it may come from afar
  m.one().dist_m = 5.0f;
  CHECK(m.held(2000));
  CHECK(m.held(200000));
  m.says(kOne);
  CHECK(m.held(200100));
  m.says(std::nullopt);
  CHECK_FALSE(m.held(200200));

  Meeting n(Approach::None);
  n.one().dist_m = 5.0f;
  CHECK_FALSE(n.held(1000));
}

TEST_CASE("the game first: loading ends the visit") {
  Meeting m(Approach::Unknown);
  m.one().dist_m = 5.0f;
  CHECK(m.held(1000));
  CHECK_FALSE(m.held(1000 + kGameFirstMs));
  m.w.active = false;
  CHECK_FALSE(m.held(20000));
  m.w.active = true;
  CHECK(m.held(21000));
}
