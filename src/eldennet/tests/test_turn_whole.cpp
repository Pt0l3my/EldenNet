// Somebody turned to the Tarnished, from the talk to the heading in memory (O261): the core's order (Turning), the
// shell's rule (Facing) and the writer (en-ledger's, by play's rules, behind its post) together, each at the pace of
// its own thread, over one body of the test's own. The steps between them are turned.cpp's: what is asked of the
// writer, and when.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <random>

#include "en/core/turning.hpp"
#include "en/ledger/turn_post.hpp"
#include "en/shell/facing.hpp"

using namespace en;
using namespace en::shell;
using ledger::Heading;
using What = FacingAsk::What;

namespace {

constexpr std::uint64_t kHandleAt = 0x100008, kLeadAt = 0x110068, kPart = 0x120000, kPlace = kPart + 0x50;
constexpr std::uint64_t kLookMs = 50, kOrderMs = 1'000, kSnapshotMs = 250;  // turned.cpp's two, and the reader's pace
constexpr std::uint64_t kStepMs = 6;  // the writer's: its wait, and what a write takes
const proto::ChrHandle kGuide{0x500};

bool same(const Heading& a, const Heading& b) {
  using Bits = std::array<std::uint32_t, 4>;
  return std::bit_cast<Bits>(a) == std::bit_cast<Bits>(b);
}

struct Body final : ledger::Memory {
  Heading now{};
  std::uint64_t handle = kGuide.raw;
  std::uint32_t writes = 0;
  bool plain(std::uint64_t at, std::uint32_t size) noexcept override { return at == kPlace && size == 16; }
  bool read(std::uint64_t at, std::uint32_t, std::uint64_t& value) noexcept override {
    value = at == kHandleAt ? handle : kPart;
    return at == kHandleAt || at == kLeadAt;
  }
  bool write(std::uint64_t, std::uint32_t, std::uint64_t) noexcept override {
    FAIL("a word is written");
    return false;
  }
  bool read_heading(std::uint64_t at, Heading& value) noexcept override { return at == kPlace && (value = now, true); }
  bool write_heading(std::uint64_t at, const Heading& value) noexcept override {
    ++writes;
    return at == kPlace && (now = value, true);
  }
};

struct World {
  Body body;
  ledger::TurnPost turner;
  ledger::TurnWork writer{body, ledger::kPlayTurn};
  core::Turning turning;
  Facing facing;
  // What the world is, for a test to change.
  bool talks = false, may = true, calm = true, free = true, reads = true;
  float at_deg = 0, at_m = 2;  // the Tarnished: aside of the way the person looks at rest, and how far
  std::array<float, 3> feet{10, 2, -4};
  Heading rest;
  // The threads' own.
  std::uint64_t ms = 50'000, want_ms = 0, looked_ms = 0;
  core::TurnOrder want;
  std::int32_t held = -1;
  std::uint32_t opens = 0, refused = 0;
  ledger::TurnTold last{};  // of the last turn that is over

  explicit World(float stands = 0.7f) : rest(ledger::heading_of(stands)) { body.now = rest; }

  std::array<float, 3> self() const {
    const float way = ledger::way_of(rest) + at_deg * kDegree;
    return {feet[0] - at_m * std::sin(way), feet[1], feet[2] - at_m * std::cos(way)};
  }
  // How far the Tarnished is from straight before them, in degrees; and the person from their rest.
  float off() const { return std::abs(aside(ledger::way_of(body.now), way_to(feet, self()))) / kDegree; }
  float away() const { return std::abs(aside(ledger::way_of(body.now), ledger::way_of(rest))) / kDegree; }
  bool at_rest() const { return same(body.now, rest) && !turner.open_now(); }

  void core_step() {  // T6, a snapshot each
    proto::WorldSnapshot s;
    s.mono_ms = ms;
    proto::Chr guide;
    guide.handle = kGuide;
    guide.dist_m = at_m;
    (void)s.chars.try_push_back(guide);
    want = turning.step({&s, talks ? std::optional(kGuide) : std::nullopt, talks, free, may, calm});
    want_ms = ms;
  }
  void look() {  // the reading thread's
    if (ms - want_ms > kOrderMs) want = {};
    if (!want.body && held < 0) return facing.clear();
    if (ms - looked_ms < kLookMs) return;
    looked_ms = ms;
    turner.heard(ms * 1'000);
    Facing::In in{want, {}, self(), turner.open_now()};
    if (want.body) in.body = Facing::In::Body{feet, {body.now.x, body.now.y, body.now.z, body.now.w}};
    if (held >= 0 && !in.open) last = turner.told(held), held = -1;
    const FacingAsk a = facing.step(in);
    switch (a.what) {
      case What::Nothing: break;
      case What::Aim: turner.aim(a.to); break;
      case What::Back: turner.back(false); break;
      case What::BackNow: turner.back(true); break;
      case What::Open: {
        ledger::TurnAsk ask;
        ask.guards = 2;
        ask.copies = 1;
        ask.guard[0] = {kHandleAt, kGuide.raw, 8, 0};
        ask.guard[1] = {kLeadAt, kPart, 8, 0};
        ask.address[0] = kPlace;
        ask.rest[0] = body.now;
        ask.to = a.to;
        held = turner.open(ask);
        ++(held >= 0 ? opens : refused);
        break;
      }
    }
  }
  void run(std::uint64_t for_ms) {
    for (const std::uint64_t end = ms + for_ms; ms < end;) {
      ++ms;
      if (ms % kSnapshotMs == 0) core_step();
      if (reads && ms % 10 == 0) look();
      if (ms % kStepMs == 0) turner.give(writer.step(turner.take(), ms * 1'000));
    }
  }
};

}  // namespace

TEST_CASE("turned, as a whole: a talk from behind, a walk round them, and back to the last bit at its end") {
  World w;
  w.at_deg = 120;
  w.run(2'000);
  CHECK(w.at_rest());  // nobody talks
  w.talks = true;
  w.run(3'000);
  CHECK(w.off() < 1);
  for (int i = 0; i < 200; ++i) {  // once round them in twenty seconds
    w.at_deg += 1.8f;
    w.run(100);
    CHECK(w.off() < 50);  // the thirty that are let pass, and what the walk goes on meanwhile
  }
  w.run(2'000);
  CHECK(w.off() < 31);
  w.at_deg = 120;  // back where the talk began, so that there is a way to go at its end
  w.run(3'000);
  w.talks = false;
  w.run(700);
  CHECK(w.away() > 30);  // by a slide, as they came
  w.run(5'000);
  CHECK(w.at_rest());
  CHECK(w.opens == 1);
  CHECK(w.refused == 0);
  CHECK(w.last.end == ledger::TurnEnd::Back);
}

TEST_CASE("turned, as a whole: a talk that begins again while they are on the way back turns them again") {
  World w;
  w.at_deg = 150;
  w.talks = true;
  w.run(4'000);
  CHECK(w.off() < 1);
  w.talks = false;
  w.run(700);
  REQUIRE(w.turner.open_now());
  REQUIRE(w.away() > 30);  // on the way back
  w.talks = true;
  w.run(6'000);
  CHECK(w.off() < 1);
  CHECK(w.opens == 2);
}

TEST_CASE("turned, as a whole: a short line of the game's own gives them back, and they turn again after it") {
  World w;
  w.at_deg = -100;
  w.talks = true;
  w.run(4'000);
  w.may = false;
  w.run(700);
  CHECK(w.off() > 1);
  w.may = true;
  w.run(6'000);
  CHECK(w.off() < 1);
}

TEST_CASE("turned, as a whole: a fight gives them back in one write, on their way back too, and nothing is written in it") {
  for (const bool leaving : {false, true}) {
    CAPTURE(leaving);
    World w;
    w.at_deg = 160;
    w.talks = true;
    w.run(4'000);
    w.talks = !leaving;
    if (leaving) w.run(500);
    REQUIRE(w.away() > 30);
    w.calm = false;
    w.run(kSnapshotMs + kLookMs + 20);  // the next snapshot, the next look and the next pass
    CHECK(w.at_rest());
    const std::uint32_t writes = w.body.writes;
    w.run(5'000);
    CHECK(w.body.writes == writes);
    w.calm = w.talks = true;
    w.run(4'000);
    CHECK(w.off() < 1);
  }
}

TEST_CASE("turned, as a whole: a reading thread that hangs gives them back in one write") {
  World w;
  w.at_deg = 90;
  w.talks = true;
  w.run(4'000);
  w.reads = false;
  w.run(2'100);
  CHECK(w.at_rest());
}

TEST_CASE("turned, as a whole: whatever comes, they look at whoever talks with them in peace, and are given back after") {
  std::mt19937 rng(261);
  const auto one_in = [&](int n) { return std::uniform_int_distribution<int>(1, n)(rng) == 1; };
  for (int round = 0; round < 40; ++round) {
    CAPTURE(round);
    World w(std::uniform_real_distribution<float>(-3, 3)(rng));
    std::uint64_t quiet = 0, idle = 0, fight = 0;
    for (int i = 0; i < 400; ++i) {
      const auto talked = [&] { return w.talks && w.may && w.calm && w.at_m <= 5; };
      const bool same_talk = talked();
      const float deg = w.at_deg;
      if (one_in(40)) w.talks = !w.talks;
      if (one_in(40)) w.calm = false;
      if (!w.calm && one_in(4)) w.calm = true;
      if (one_in(40)) w.may = false;
      if (!w.may && one_in(4)) w.may = true;
      if (one_in(30)) w.at_m = one_in(3) ? 9.0f : 2.0f;
      if (one_in(10)) w.at_deg = std::uniform_real_distribution<float>(-180, 180)(rng);
      const std::uint64_t step = std::uniform_int_distribution<std::uint64_t>(50, 900)(rng);
      w.run(step);
      quiet = same_talk && talked() && deg == w.at_deg ? quiet + step : 0;
      idle = w.talks && w.may ? 0 : idle + step;
      fight = w.calm ? 0 : fight + step;
      CAPTURE(i);
      if (quiet > 7'000) REQUIRE(w.off() <= 30.1f);  // a way back of two seconds, half a round in two, and the paces
      if (idle > 4'000) REQUIRE(w.at_rest());        // the talk is over, or the game has one
      if (fight > 400) REQUIRE(w.at_rest());         // a snapshot, a look and a pass
    }
    w.talks = false;
    w.run(4'000);
    REQUIRE(w.at_rest());
    CHECK(w.refused == 0);
  }
}
