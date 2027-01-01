// The caller's side of a turn and the thread's, and how seldom the system is asked about a stretch of memory.
#include <doctest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

#include "en/ledger/turn_post.hpp"

namespace {

using namespace en::ledger;

constexpr std::uint64_t kMs = 1'000, kSec = 1'000'000;
constexpr std::uint64_t kBody = 0x100000, kParts = 0x110000, kMotion = 0x120000, kHeading = kMotion + 0x50;
constexpr float kDegree = 3.14159265f / 180.0f;

// One person: a handle, the part that moves them, and one place of a heading in it.
struct Body final : Memory {
  std::uint64_t handle = 0x1234;
  Heading heading = heading_of(30.0f * kDegree);
  int asked = 0, looks = 0, writes = 0;
  bool is_plain = true;
  bool plain(std::uint64_t at, std::uint32_t size) noexcept override {
    ++asked;
    return is_plain && at == kHeading && size == sizeof(Heading);
  }
  bool read(std::uint64_t at, std::uint32_t, std::uint64_t& value) noexcept override {
    value = at == kBody ? handle : kMotion;
    return at == kBody || at == kParts;
  }
  bool write(std::uint64_t, std::uint32_t, std::uint64_t) noexcept override { return false; }
  bool read_heading(std::uint64_t, Heading& value) noexcept override {
    ++looks;
    value = heading;
    return true;
  }
  bool write_heading(std::uint64_t, const Heading& value) noexcept override {
    ++writes;
    heading = value;
    return true;
  }
};

struct Pair {
  Body body;
  TurnPost post;
  TurnWork work;
  std::uint64_t now = 7 * kSec;

  explicit Pair(const TurnRules& rules = kPlayTurn) : work(body, rules) {}
  TurnAsk ask(float to) const {
    TurnAsk a;
    a.guards = 2;
    a.copies = 1;
    a.guard[0] = Guard{kBody, 0x1234, 8, 0};
    a.guard[1] = Guard{kParts, kMotion, 8, 0};
    a.address[0] = kHeading;
    a.rest[0] = body.heading;
    a.to = to * kDegree;
    return a;
  }
  void thread() { post.give(work.step(post.take(), now)); }
  void run(std::uint64_t ms) {
    for (std::uint64_t i = 0; i < ms; i += 4) {
      now += 4 * kMs;
      post.heard(now);
      thread();
    }
  }
  [[nodiscard]] float off(float to) const { return round_to(way_of(body.heading), to * kDegree) / kDegree; }
};

}  // namespace

TEST_CASE("turn post: the caller gets its number at once, and nothing is looked at until the thread comes by") {
  Pair p;
  const std::int32_t id = p.post.open(p.ask(90));
  CHECK(id == 0);
  CHECK(p.post.open_now());
  CHECK(p.post.open(p.ask(90)) == static_cast<std::int32_t>(No::Full));
  CHECK(p.body.asked + p.body.looks + p.body.writes == 0);
  CHECK(p.post.told(id).copies == 0);
  p.run(2'500);
  CHECK(p.post.refused(id) == 0);
  CHECK(std::abs(p.off(90)) < 0.1f);
  CHECK(p.post.open_now());

  p.post.aim(-20 * kDegree);
  const int writes = p.body.writes;
  CHECK(p.body.writes == writes);
  p.run(2'500);
  CHECK(std::abs(p.off(-20)) < 0.1f);

  p.post.back(false);
  CHECK(p.post.open_now());  // on the way back
  p.run(3'000);
  CHECK_FALSE(p.post.open_now());
  CHECK(std::bit_cast<std::array<std::uint32_t, 4>>(p.body.heading) ==
        std::bit_cast<std::array<std::uint32_t, 4>>(heading_of(30.0f * kDegree)));
  const TurnTold told = p.post.told(id);
  CHECK(told.copies == 1);
  CHECK(told.end == TurnEnd::Back);

  const std::int32_t next = p.post.open(p.ask(60));  // and the next one has a number of its own, and nothing to tell yet
  CHECK(next == 1);
  CHECK(p.post.told(next).copies == 0);
  CHECK(p.post.told(id).copies == 0);
}

TEST_CASE("turn post: what the thread's own look says against one is told of it, and the next one may be asked for") {
  Pair p;
  p.body.handle = 7;  // another one stands there by now
  const std::int32_t id = p.post.open(p.ask(90));
  REQUIRE(id == 0);
  CHECK(p.post.refused(id) == 0);  // not known yet
  p.run(4);
  CHECK(p.post.refused(id) == static_cast<std::int32_t>(No::Unguarded));
  CHECK_FALSE(p.post.open_now());
  CHECK(p.post.told(id).copies == 0);
  CHECK(p.body.writes == 0);
  p.body.handle = 0x1234;
  const std::int32_t next = p.post.open(p.ask(90));
  CHECK(next == 1);
  CHECK(p.post.refused(next) == 0);
  CHECK(p.post.open_now());
  p.run(400);
  CHECK(p.post.refused(next) == 0);
  CHECK(p.body.writes > 0);
}

TEST_CASE("turn post: asked for and given back before the thread came by, and a stop at any time") {
  Pair p;
  REQUIRE(p.post.open(p.ask(90)) == 0);
  p.post.back(true);
  p.run(40);
  CHECK_FALSE(p.post.open_now());
  CHECK(std::abs(p.off(30)) < 0.01f);

  REQUIRE(p.post.open(p.ask(90)) == 1);
  p.run(600);
  REQUIRE(std::abs(p.off(30)) > 1.0f);
  p.post.stop();
  CHECK(p.post.stopped());
  p.run(4);
  CHECK_FALSE(p.post.open_now());
  CHECK(std::abs(p.off(30)) < 0.01f);  // in one write
  CHECK(p.post.open(p.ask(90)) == static_cast<std::int32_t>(No::Stopped));
}

TEST_CASE("turn post: a caller not heard for two seconds: they are given back") {
  Pair p;
  REQUIRE(p.post.open(p.ask(90)) == 0);
  p.run(1'000);
  REQUIRE(p.post.open_now());
  for (int i = 0; i < 1'200; ++i) {
    p.now += 4 * kMs;
    p.thread();
  }
  CHECK_FALSE(p.post.open_now());
  CHECK(std::abs(p.off(30)) < 0.01f);
}

TEST_CASE("a player's turn asks the system about the place at the beginning and four times a second; a trial's each time") {
  Pair p;
  REQUIRE(p.post.open(p.ask(90)) == 0);
  p.run(2'000);
  CHECK(p.body.looks > 400);  // the place itself at every step
  CHECK(p.body.asked >= 8);
  CHECK(p.body.asked <= 10);
  p.body.is_plain = false;  // and no longer than that after it is the game's plain data no more, nothing is written
  p.run(252);
  const int writes = p.body.writes;
  p.run(400);
  CHECK(p.body.writes == writes);
  CHECK_FALSE(p.post.open_now());

  Pair trial(kTrialTurn);
  REQUIRE(trial.post.open(trial.ask(90)) == 0);
  trial.run(400);
  CHECK(trial.body.asked == trial.body.looks);
}
