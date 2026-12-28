// The turner over a small memory of the test's own: one person with a handle, two parts and four places of a heading.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <vector>

#include "en/ledger/turn.hpp"

namespace {

using namespace en::ledger;

constexpr std::uint64_t kMs = 1'000, kSec = 1'000'000;
constexpr std::uint64_t kBody = 0x100000, kParts = 0x110000, kMotion = 0x120000, kCopied = 0x130000;
constexpr float kDegree = 3.14159265f / 180.0f;
constexpr auto no(No why) { return static_cast<std::int32_t>(why); }
bool same(const Heading& a, const Heading& b) {
  using Bits = std::array<std::uint32_t, 4>;
  return std::bit_cast<Bits>(a) == std::bit_cast<Bits>(b);
}
float degrees(const Heading& h) { return way_of(h) / kDegree; }
float apart(const Heading& h, float to_degrees) {
  return std::abs(round_to(way_of(h), to_degrees * kDegree)) / kDegree;
}

struct Body final : Memory {
  std::map<std::uint64_t, std::uint64_t> words;
  std::map<std::uint64_t, Heading> headings;
  std::vector<std::uint64_t> wrote;
  std::uint64_t refuses = 0, not_plain = 0;
  bool plain(std::uint64_t at, std::uint32_t size) noexcept override {
    return at != not_plain && size == 16 && headings.contains(at);
  }
  bool read(std::uint64_t at, std::uint32_t size, std::uint64_t& value) noexcept override {
    if (size != 8 || !words.contains(at)) return false;
    value = words[at];
    return true;
  }
  bool write(std::uint64_t, std::uint32_t, std::uint64_t) noexcept override {
    FAIL("a word is written");
    return false;
  }
  bool read_heading(std::uint64_t at, Heading& value) noexcept override {
    if (!headings.contains(at)) return false;
    value = headings[at];
    return true;
  }
  bool write_heading(std::uint64_t at, const Heading& value) noexcept override {
    if (at == refuses) return false;
    wrote.push_back(at);
    headings[at] = value;
    return true;
  }
};

struct Fix {
  Body g;
  Turner t;
  std::uint64_t now = 7 * kSec;
  float most_step = 0;  // the farthest that the first place moved between two ticks

  explicit Fix(float stands = 30.0f, const TurnRules& rules = kTrialTurn) : t{g, rules} {
    g.words[kBody + 0x8] = 0x1234;
    g.words[kParts + 0x68] = kMotion;
    g.words[kParts + 0xC0] = kCopied;
    const Heading h = heading_of(stands * kDegree);
    for (const std::uint64_t at : places()) g.headings[at] = h;
  }
  static std::array<std::uint64_t, 4> places() { return {kMotion + 0x50, kMotion + 0x60, kCopied + 0x3A0, kCopied + 0x3B0}; }
  Heading& first() { return g.headings[places()[0]]; }
  TurnAsk ask(float to_degrees, std::uint32_t copies = 1) {
    TurnAsk a;
    a.guards = copies > 2 ? 3 : 2;
    a.copies = copies;
    a.guard = {Guard{kBody + 0x8, 0x1234, 8, 0}, Guard{kParts + 0x68, kMotion, 8, 0}, Guard{kParts + 0xC0, kCopied, 8, 0}};
    a.address = places();
    for (std::uint32_t i = 0; i < copies; ++i) a.rest[i] = g.headings[a.address[i]];
    a.to = to_degrees * kDegree;
    return a;
  }
  // The game's own step after each of ours, where a test has one.
  void run(std::uint64_t ms, const std::function<void()>& game = {}, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; ++i) {
      now += kMs;
      if (heard) t.heard(now);
      const float before = degrees(first());
      t.tick(now);
      most_step = std::max(most_step, apart(first(), before));
      if (game) game();
    }
  }
};

TEST_CASE("a heading is told and made about the upright axis alone") {
  for (int d = -350; d <= 350; d += 25) {
    const Heading h = heading_of(static_cast<float>(d) * kDegree);
    CHECK(upright(h));
    CHECK(apart(h, static_cast<float>(d)) < 0.01f);
  }
  CHECK(round_to(170 * kDegree, -170 * kDegree) == doctest::Approx(20 * kDegree).epsilon(0.001));
  CHECK(round_to(-170 * kDegree, 170 * kDegree) == doctest::Approx(-20 * kDegree).epsilon(0.001));
  CHECK_FALSE(upright({0.1f, 0.0f, 0.0f, 1.0f}));
  CHECK_FALSE(upright({0.0f, 0.0f, -0.1f, 1.0f}));
  CHECK_FALSE(upright({0.0f, 0.5f, 0.0f, 0.5f}));
  CHECK_FALSE(upright({0.0f, 0.0f, 0.0f, 0.0f}));
  const float none = std::numeric_limits<float>::quiet_NaN();
  CHECK_FALSE(upright({none, 0.0f, 0.0f, 1.0f}));
  CHECK_FALSE(upright({0.0f, none, 0.0f, 1.0f}));
}

TEST_CASE("a person turns softly, stands so, and turns back to the last bit") {
  for (const float to : {120.0f, -60.0f, 200.0f, -149.0f}) {
    CAPTURE(to);
    Fix f;
    const Heading rest = f.first();
    const std::int32_t id = f.t.open(f.ask(to), f.now);
    REQUIRE(id == 0);
    CHECK(f.g.wrote.empty());
    f.run(100);
    CHECK(apart(f.first(), 30.0f) < 2.0f);  // the speed is gained: a tenth of a second is next to nothing
    CHECK(apart(f.first(), 30.0f) > 0.5f);
    f.run(2'100);
    CHECK(apart(f.first(), to) < 0.01f);
    CHECK(f.most_step < 0.13f);  // 120 degrees a second, and no more
    const std::size_t wrote = f.g.wrote.size();
    f.run(3'000);
    CHECK(f.g.wrote.size() == wrote);  // while it stands nothing is written
    CHECK(f.t.told(id).end == TurnEnd::Open);
    f.t.back(false, f.now);
    f.run(2'200);
    CHECK_FALSE(f.t.open_now());
    CHECK(same(f.first(), rest));
    CHECK(f.most_step < 0.13f);
    const TurnTold told = f.t.told(id);
    CHECK(told.end == TurnEnd::Back);
    CHECK(told.copies == 1);
    CHECK(told.held[0] == told.looks);
    CHECK(told.at_rest[0] == 0);
    CHECK(told.other[0] == 0);
    CHECK(told.aims == 1);
    CHECK(static_cast<float>(told.farthest) / 10.0f ==
          doctest::Approx(std::abs(round_to(30.0f * kDegree, to * kDegree)) / kDegree).epsilon(0.01));
    CHECK(told.open_ms > 6'000);
    CHECK(told.leaving_ms > 500);
    CHECK(told.leaving_ms < 2'200);
    CHECK(std::all_of(f.g.wrote.begin(), f.g.wrote.end(), [](std::uint64_t at) { return at == Fix::places()[0]; }));
    f.run(1'000);
    CHECK(same(f.first(), rest));
  }
}

TEST_CASE("a half turn takes two seconds") {
  Fix f;
  REQUIRE(f.t.open(f.ask(-150.0f), f.now) == 0);
  f.run(1'900);
  CHECK(apart(f.first(), -150.0f) > 0.5f);
  f.run(150);
  CHECK(apart(f.first(), -150.0f) < 0.01f);
}

TEST_CASE("the heading keeps the signs it had") {
  Fix f;
  Heading& h = f.first();
  h = {0.0f, -h.y, 0.0f, -h.w};  // the same way, with the other signs
  Heading before = h;
  REQUIRE(f.t.open(f.ask(170.0f), f.now) == 0);
  f.run(2'000, [&] {
    CHECK(f.first().y * before.y + f.first().w * before.w > 0.99f);  // never a leap to the other signs
    before = f.first();
  });
  CHECK(apart(f.first(), 170.0f) < 0.01f);
}

TEST_CASE("another way is taken up on the way, without a leap") {
  Fix f;
  REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
  f.run(600);
  f.t.aim(-40.0f * kDegree);
  f.run(2'500);
  CHECK(apart(f.first(), -40.0f) < 0.01f);
  CHECK(f.most_step < 0.13f);
  CHECK(f.t.told(0).aims == 2);
  f.t.aim(std::numeric_limits<float>::infinity());
  f.run(100);
  CHECK(apart(f.first(), -40.0f) < 0.01f);
  CHECK(f.t.told(0).aims == 2);
}

TEST_CASE("a late step goes no farther than one of twenty milliseconds") {
  Fix f;
  REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
  f.run(600);  // at full speed
  const float before = degrees(f.first());
  f.now += 400 * kMs;
  f.t.heard(f.now);
  f.t.tick(f.now);
  CHECK(apart(f.first(), before) < 2.5f);
  CHECK(apart(f.first(), before) > 2.0f);
}

TEST_CASE("the copies go along, and all of them go back") {
  Fix f;
  const Heading rest = f.first();
  REQUIRE(f.t.open(f.ask(90.0f, 4), f.now) == 0);
  f.run(1'500);
  for (const std::uint64_t at : Fix::places()) CHECK(apart(f.g.headings[at], 90.0f) < 0.01f);
  f.t.back(false, f.now);
  f.run(1'500);
  for (const std::uint64_t at : Fix::places()) CHECK(same(f.g.headings[at], rest));
  const TurnTold told = f.t.told(0);
  CHECK(told.end == TurnEnd::Back);
  for (std::size_t i = 0; i < 4; ++i) CHECK(told.held[i] == told.looks);
}

TEST_CASE("each copy gets back its own numbers, not a heading that only looks the same") {
  Fix f;
  std::vector<Heading> rests;
  float more = 1.0f;
  for (const std::uint64_t at : Fix::places()) {  // the game's own numbers are never quite those of a rotation
    Heading& h = f.g.headings[at];
    h = {0.0f, h.y * more, 0.0f, h.w * more};
    more += 0.0001f;
    rests.push_back(h);
  }
  REQUIRE(f.t.open(f.ask(90.0f, 4), f.now) == 0);
  f.run(1'500);
  f.t.back(false, f.now);
  f.run(1'500);
  CHECK(f.t.told(0).end == TurnEnd::Back);
  for (std::size_t i = 0; i < 4; ++i) CHECK(same(f.g.headings[Fix::places()[i]], rests[i]));
}

TEST_CASE("the counts tell whether the game keeps it") {
  SUBCASE("the first place put back at each of its steps") {
    Fix f;
    const Heading rest = f.first();
    REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
    std::uint32_t n = 0;
    f.run(3'000, [&] {
      if (++n % 16 == 0) f.first() = rest;
    });
    const TurnTold told = f.t.told(0);
    CHECK(told.end == TurnEnd::Open);
    CHECK(told.at_rest[0] > 150);
    CHECK(told.held[0] > 2'500);
    CHECK(told.other[0] == 0);
  }
  SUBCASE("a copy that the game keeps where it was") {
    Fix f;
    const Heading rest = f.first();
    REQUIRE(f.t.open(f.ask(120.0f, 4), f.now) == 0);
    f.run(3'000, [&] { f.g.headings[Fix::places()[2]] = rest; });
    CHECK(f.t.told(0).end == TurnEnd::Open);
    CHECK(f.t.told(0).held[0] == f.t.told(0).looks);
    CHECK(f.t.told(0).at_rest[2] > 2'900);
  }
  SUBCASE("a copy that trails") {
    Fix f;
    REQUIRE(f.t.open(f.ask(120.0f, 2), f.now) == 0);
    std::vector<Heading> past;
    f.run(500, [&] {
      past.push_back(f.first());
      if (past.size() > 30) f.g.headings[Fix::places()[1]] = past[past.size() - 30];
    });
    CHECK(f.t.told(0).end == TurnEnd::Open);
    CHECK(f.t.told(0).other[1] > 300);
  }
  SUBCASE("the game's own rounding is still ours") {
    Fix f;
    REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
    f.run(3'000, [&] { f.first().w = std::nextafter(f.first().w, 2.0f); });
    CHECK(f.t.told(0).held[0] == f.t.told(0).looks);
    f.t.back(true, f.now);
    CHECK(f.t.told(0).end == TurnEnd::Back);
  }
}

TEST_CASE("a turn of the game's own is left to it") {
  Fix f;
  const Heading rest = f.first();
  REQUIRE(f.t.open(f.ask(120.0f, 2), f.now) == 0);
  f.run(1'000);
  const Heading theirs = heading_of(-90.0f * kDegree);
  f.first() = theirs;
  f.run(1);
  CHECK_FALSE(f.t.open_now());
  CHECK(f.t.told(0).end == TurnEnd::Taken);
  CHECK(same(f.first(), theirs));
  CHECK(same(f.g.headings[Fix::places()[1]], rest));  // where ours still stood
  const std::size_t wrote = f.g.wrote.size();
  f.run(3'000);
  CHECK(f.g.wrote.size() == wrote);
}

TEST_CASE("nothing is written once a guard no longer holds, or the memory went") {
  for (const int how : {0, 1, 2, 3, 4}) {
    CAPTURE(how);
    Fix f;
    REQUIRE(f.t.open(f.ask(120.0f, 4), f.now) == 0);
    f.run(500);
    const std::size_t wrote = f.g.wrote.size();
    if (how == 0) f.g.words[kBody + 0x8] = 0x9999;
    if (how == 1) f.g.words[kParts + 0x68] = kMotion + 0x1000;
    if (how == 2) f.g.words.erase(kParts + 0xC0);
    if (how == 3) f.g.not_plain = Fix::places()[3];
    if (how == 4) f.g.headings.erase(Fix::places()[1]);
    f.run(100);
    CHECK_FALSE(f.t.open_now());
    CHECK(f.t.told(0).end == TurnEnd::Gone);
    CHECK(f.g.wrote.size() == wrote);
  }
}

TEST_CASE("a place that holds no upright heading any more is let go, and the others go back") {
  Fix f;
  const Heading rest = f.first();
  REQUIRE(f.t.open(f.ask(120.0f, 4), f.now) == 0);
  f.run(500);
  const Heading else_ = {0.7f, 0.0f, 0.0f, 0.7f};
  f.g.headings[Fix::places()[2]] = else_;
  f.run(1);
  CHECK(f.t.told(0).end == TurnEnd::Gone);
  CHECK(same(f.first(), rest));
  CHECK(same(f.g.headings[Fix::places()[1]], rest));
  CHECK(same(f.g.headings[Fix::places()[2]], else_));
  CHECK(same(f.g.headings[Fix::places()[3]], rest));
}

TEST_CASE("everything goes back at once, at every way out") {
  for (const int how : {0, 1, 2}) {
    CAPTURE(how);
    Fix f;
    const Heading rest = f.first();
    REQUIRE(f.t.open(f.ask(120.0f, 4), f.now) == 0);
    f.run(700);
    if (how == 0) f.t.back(true, f.now);
    if (how == 1) f.t.stop(f.now);
    if (how == 2) {
      f.run(1'990, {}, false);
      CHECK(f.t.open_now());
      f.run(20, {}, false);  // the caller is not heard any more
    }
    CHECK_FALSE(f.t.open_now());
    CHECK(f.t.told(0).end == TurnEnd::Back);
    for (const std::uint64_t at : Fix::places()) CHECK(same(f.g.headings[at], rest));
    CHECK(f.t.open(f.ask(60.0f), f.now) == (how == 1 ? no(No::Stopped) : 1));
  }
  // In the middle of the soft way back too.
  Fix f;
  const Heading rest = f.first();
  REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
  f.run(1'500);
  f.t.back(false, f.now);
  f.run(200);
  CHECK(f.t.open_now());
  f.t.stop(f.now);
  CHECK(same(f.first(), rest));
}

TEST_CASE("its time is a minute, and then it turns back by itself") {
  Fix f;
  const Heading rest = f.first();
  REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
  f.run(59'900);
  CHECK(apart(f.first(), 120.0f) < 0.01f);
  f.run(400);
  CHECK(f.t.told(0).end == TurnEnd::Leaving);
  f.t.aim(-90.0f * kDegree);  // not heard any more
  f.run(1'500);
  CHECK(f.t.told(0).end == TurnEnd::Back);
  CHECK(same(f.first(), rest));
}

TEST_CASE("a way back that the game holds up is cut short") {
  Fix f;
  REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
  f.run(1'500);
  f.t.back(false, f.now);
  f.g.refuses = Fix::places()[0];
  f.run(10);
  CHECK(f.t.told(0).end == TurnEnd::Gone);
}

TEST_CASE("what may not be turned is refused, and nothing is written") {
  Fix f;
  const auto refused = [&](const TurnAsk& a, No why) {
    CHECK(f.t.open(a, f.now) == no(why));
    CHECK(f.g.wrote.empty());
    CHECK(f.t.count() == 0);
  };
  TurnAsk a = f.ask(120.0f, 4);
  a.guards = 1;
  refused(a, No::Unknown);
  a = f.ask(120.0f, 4);
  a.guards = 4;
  refused(a, No::Unknown);
  a = f.ask(120.0f, 4);
  a.copies = 0;
  refused(a, No::Unknown);
  a.copies = 5;
  refused(a, No::Unknown);
  a = f.ask(120.0f, 4);
  a.guards = 2;  // two of the places lie in a part that nothing guards
  refused(a, No::Unknown);
  a = f.ask(std::numeric_limits<float>::quiet_NaN());
  refused(a, No::Unknown);
  a = f.ask(120.0f);
  a.address[0] += 8;
  refused(a, No::Unknown);
  a = f.ask(120.0f, 2);
  a.address[1] = a.address[0];
  refused(a, No::Unknown);
  a = f.ask(120.0f);
  a.guard[0].value = 0x77;
  refused(a, No::Unguarded);
  a = f.ask(120.0f);
  a.guard[0].size = 4;
  refused(a, No::Unguarded);
  a = f.ask(120.0f);
  a.rest[0] = heading_of(1.0f);
  refused(a, No::NotAtRest);
  a.rest[0] = {0.7f, 0.0f, 0.0f, 0.7f};
  refused(a, No::Unknown);
  f.g.headings[Fix::places()[3]] = heading_of(33.0f * kDegree);  // the copies don't agree: somebody who moves
  refused(f.ask(120.0f, 4), No::NotAtRest);
  f.g.not_plain = Fix::places()[0];
  refused(f.ask(120.0f), No::NotPlain);
}

TEST_CASE("one at a time, and eight in a run") {
  Fix f;
  for (int i = 0; i < 8; ++i) {
    REQUIRE(f.t.open(f.ask(120.0f), f.now) == i);
    CHECK(f.t.open(f.ask(120.0f), f.now) == no(No::Full));
    f.run(100);
    f.t.back(true, f.now);
  }
  CHECK(f.t.open(f.ask(120.0f), f.now) == no(No::Full));
  CHECK(f.t.count() == 8);
  CHECK(f.t.told(8).copies == 0);
  CHECK(f.t.told(-1).copies == 0);
}

TEST_CASE("in play a person is held for as long as the caller is heard") {
  Fix f(30.0f, kPlayTurn);
  const Heading rest = f.first();
  REQUIRE(f.t.open(f.ask(120.0f), f.now) == 0);
  f.run(5 * 60'000);
  CHECK(f.t.told(0).end == TurnEnd::Open);
  CHECK(apart(f.first(), 120.0f) < 0.01f);
  SUBCASE("then the word") {
    f.t.back(false, f.now);
    f.run(2'000);
  }
  SUBCASE("then silence") { f.run(2'002, {}, false); }
  SUBCASE("then the key") { f.t.stop(f.now); }
  CHECK(f.t.told(0).end == TurnEnd::Back);
  CHECK(same(f.first(), rest));
}

TEST_CASE("in play as many are turned as come, one at a time, and the last eight are told of") {
  Fix f(30.0f, kPlayTurn);
  for (int i = 0; i < 20; ++i) {
    REQUIRE(f.t.open(f.ask(120.0f), f.now) == i);
    CHECK(f.t.open(f.ask(120.0f), f.now) == no(No::Full));
    f.run(100 + static_cast<std::uint64_t>(i));
    f.t.back(true, f.now);
  }
  CHECK(f.t.count() == 20);
  CHECK(f.t.told(20).copies == 0);
  CHECK(f.t.told(11).copies == 0);
  CHECK(f.t.told(12).open_ms == 112);
  CHECK(f.t.told(19).open_ms == 119);
  CHECK(f.t.told(12).end == TurnEnd::Back);
}

}  // namespace
