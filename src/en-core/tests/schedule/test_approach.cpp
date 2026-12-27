// The game speaks first (approach.hpp; DESIGN §8.9 rule 2).
#include <doctest.h>

#include <algorithm>
#include <optional>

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
  float talk_m = 8.0f;  // the player's range.talk_m
  bool held(Mono t) {  // whether the first one's lines wait at t
    w.now.mono = t;
    watch.step(w, talk_m);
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

// The game's line for whoever comes begins 2 s after they are within 8 m (timed in play), however far off ours may be
// said from. The Tarnished comes from 40 m and stops 2 m away.
TEST_CASE("the game first: noticed from 25 m, nobody begins a moment before the game's own line, at any pace") {
  for (const float pace : {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f, 12.0f}) {
    CAPTURE(pace);
    Meeting m(Approach::Unknown);
    m.talk_m = 25.0f;
    std::optional<Mono> near_at, game_at, free_at;  // free_at: the last moment before the game's that ours could begin
    for (Mono t = 1000; t < 60000; t += 50) {
      m.one().dist_m = std::max(2.0f, 40.0f - pace * static_cast<float>(t - 1000) / 1000.0f);
      if (!near_at && m.one().dist_m <= 8.0f) near_at = t;
      if (near_at && !game_at && t >= *near_at + 2000) game_at = t;
      m.says(game_at && t < *game_at + 4000 ? std::optional(kOne) : std::nullopt);
      const bool held = m.held(t);
      if (!game_at && !held) free_at = t;
      if (!game_at) CHECK(held == (m.one().dist_m <= kGameWaitM));  // from afar nothing is waited for
      if (game_at && t > *game_at + 4000) CHECK_FALSE(held);        // it has spoken
    }
    REQUIRE((game_at && free_at));
    CHECK(*game_at - *free_at >= 2000);
  }
}

TEST_CASE("the game first: from afar a line comes at once, and near by the game may speak first again") {
  Meeting m(Approach::Unknown);
  m.talk_m = 25.0f;
  m.one().dist_m = 20.0f;
  CHECK_FALSE(m.held(1000));
  m.one().dist_m = 9.0f;
  CHECK(m.held(10000));
  m.one().dist_m = 7.0f;
  CHECK(m.held(12000));
  CHECK(m.held(12000 + kGameFirstMs - 1));  // from the nearer of the two
  CHECK_FALSE(m.held(12000 + kGameFirstMs));
  m.one().dist_m = 11.0f;  // a step back is no going
  CHECK_FALSE(m.held(18000));
  m.one().dist_m = 7.0f;
  CHECK_FALSE(m.held(19000));
  m.one().dist_m = 15.0f;  // gone from them, if not from their sight, and come again
  CHECK_FALSE(m.held(20000));
  m.one().dist_m = 7.0f;
  CHECK(m.held(21000));
}

TEST_CASE("the game first: from afar too, what the game says is heard out") {
  Meeting m(Approach::Unknown);
  m.talk_m = 25.0f;
  m.one().dist_m = 20.0f;
  m.says(kOther);
  CHECK(m.held(1000));
  m.says(std::nullopt);
  CHECK(m.held(1000 + kGameFirstMs - 1));
  CHECK_FALSE(m.held(1000 + kGameFirstMs));
  m.says(kOne);  // for them: then it has spoken, and near by nothing more is waited for
  CHECK(m.held(8000));
  m.says(std::nullopt);
  CHECK_FALSE(m.held(9000));
  m.one().dist_m = 7.0f;
  CHECK_FALSE(m.held(10000));

  Meeting n(Approach::Unknown);  // another stage is another line to wait for, near by alone
  n.talk_m = 25.0f;
  n.one().dist_m = 20.0f;
  CHECK_FALSE(n.held(1000));
  n.one().stage = 3;
  CHECK_FALSE(n.held(2000));
  n.one().dist_m = 7.0f;
  CHECK(n.held(3000));
  CHECK_FALSE(n.held(9000));
  n.one().stage = 4;
  CHECK(n.held(10000));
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

TEST_CASE("the game first: whoever the game speaks for again and again waits until it has long been silent") {
  Meeting m(Approach::Unknown);
  m.one().dist_m = 60.0f;  // heard from far beyond a visit
  m.says(kOne);
  CHECK_FALSE(m.held(1000));
  m.says(std::nullopt);
  CHECK_FALSE(m.held(5000));  // once: it has spoken
  m.says(kOne);
  CHECK(m.held(15000));
  m.says(std::nullopt);
  CHECK(m.held(18000));
  m.one().dist_m = 7.0f;  // now with them, and the 5 s are long over
  CHECK(m.held(19000));
  CHECK(m.held(19000 + kGameFirstMs));
  CHECK(m.held(18000 + kGameAgainMs - 1));
  CHECK_FALSE(m.held(18000 + kGameAgainMs));
  // Silent as long as that, the next is a first one again.
  m.says(kOne);
  CHECK(m.held(60000));  // while it speaks
  m.says(std::nullopt);
  CHECK_FALSE(m.held(61000));
}

TEST_CASE("the game first: a talk's own pauses are no second call, and another's lines are the other's") {
  Meeting m(Approach::Unknown);
  m.one().dist_m = 5.0f;
  m.w.actors[1].dist_m = 6.0f;
  m.says(kOne);
  CHECK(m.held(1000));
  m.w.native_speaker.reset();  // between two lines of one talk
  CHECK(m.held(2000));
  m.w.native_speaker = proto::ChrHandle{kOne};
  CHECK(m.held(3000));
  m.says(std::nullopt);
  CHECK_FALSE(m.held(4000));
  m.says(kOther);
  CHECK_FALSE(m.held(9000));
  m.says(std::nullopt);
  CHECK_FALSE(m.held(10000));
  m.says(kOther);
  CHECK_FALSE(m.held(15000));
  CHECK(m.w.actors[1].game_first);  // the other's second
}

TEST_CASE("the game first: loading ends the count of calls too") {
  Meeting m(Approach::Unknown);
  for (const Mono t : {1000, 9000}) {
    m.says(kOne);
    (void)m.held(t);
    m.says(std::nullopt);
    (void)m.held(t + 1000);
  }
  CHECK(m.held(11000));
  m.w.active = false;
  CHECK_FALSE(m.held(12000));
  m.w.active = true;
  CHECK_FALSE(m.held(13000));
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
