// The shifter over a small memory of the test's own: a static, two objects on the way, and the numbers in the last.
#include <doctest.h>

#include <bit>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <vector>

#include "en/ledger/shift.hpp"

namespace {

using namespace en::ledger;

constexpr std::uint64_t kMs = 1'000, kSec = 1'000'000;
constexpr std::uint64_t kStatic = 0x5000, kFirst = 0x200000, kHolder = 0x300000, kClass = 0x7000;
constexpr std::uint64_t kLink = kFirst + 0x70, kX = kHolder + 0x60, kY = kHolder + 0x64;
constexpr auto no(No why) { return static_cast<std::int32_t>(why); }
constexpr std::uint32_t f32(float v) { return std::bit_cast<std::uint32_t>(v); }
constexpr std::uint32_t i32(std::int32_t v) { return std::bit_cast<std::uint32_t>(v); }

struct Picture final : Memory {
  std::map<std::uint64_t, std::uint64_t> words{{kStatic, kFirst}, {kLink, kHolder}, {kHolder, kClass}};
  std::map<std::uint64_t, std::uint32_t> numbers{{kX, f32(-140.0f)}, {kY, f32(-8700.0f)}};
  std::vector<std::uint64_t> wrote;  // where, in its order
  std::uint64_t not_plain = 0, refuses = 0;
  bool plain(std::uint64_t at, std::uint32_t size) noexcept override {
    return at != not_plain && size == 4 && numbers.contains(at);
  }
  bool read(std::uint64_t at, std::uint32_t size, std::uint64_t& value) noexcept override {
    if (size == 8 && words.contains(at)) return value = words.at(at), true;
    if (size == 4 && numbers.contains(at)) return value = numbers.at(at), true;
    return false;
  }
  bool write(std::uint64_t at, std::uint32_t size, std::uint64_t value) noexcept override {
    CHECK(size == 4);
    CHECK((at == kX || at == kY));
    CHECK(value <= 0xFFFFFFFFu);
    if (at == refuses) return false;
    wrote.push_back(at);
    numbers[at] = static_cast<std::uint32_t>(value);
    return true;
  }
};

struct Fix {
  Picture g;
  Shifter s{g, kTrialShift};
  std::uint64_t now = 7 * kSec;
  float x() { return std::bit_cast<float>(g.numbers[kX]); }
  float y() { return std::bit_cast<float>(g.numbers[kY]); }
  static ShiftAsk ask(float by_x = 2000.0f, float by_y = 1000.0f) {
    ShiftAsk a;
    a.guard[0] = Guard{kStatic, kFirst, 8, 0};
    a.guard[1] = Guard{kLink, kHolder, 8, 0};
    a.guard[2] = Guard{kHolder, kClass, 8, 0};
    a.guards = 3;
    a.object = kHolder;
    a.address = {kX, kY};
    a.by = {by_x, by_y};
    return a;
  }
  // The game's own step before each of ours, where a test has one.
  void run(std::uint64_t ms, const std::function<void(std::uint64_t)>& game = {}, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; ++i) {
      now += kMs;
      if (game) game(i);
      if (heard && i % 50 == 0) s.heard(now);
      s.tick(now);
    }
  }
};

}  // namespace

TEST_CASE("shift: both numbers by their step in a write each, left alone, and back in one each") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  CHECK(f.x() == 1860.0f);
  CHECK(f.y() == -7700.0f);
  f.run(10'000);
  CHECK(f.s.open_now());
  CHECK(f.g.wrote == std::vector<std::uint64_t>{kX, kY});
  f.s.back(f.now);
  CHECK_FALSE(f.s.open_now());
  CHECK(f.x() == -140.0f);
  CHECK(f.y() == -8700.0f);
  CHECK(f.g.wrote.size() == 4);
  const ShiftTold t = f.s.told(0);
  CHECK(t.end == ShiftEnd::Back);
  CHECK(t.open_ms == 10'000);
  CHECK(t.writes == 2);
  CHECK(t.number[0].held == 10'001);  // the look that puts it back is one too
  CHECK(t.first_us == ShiftTold::kNever);
  f.s.back(f.now);  // nothing more, a second time
  CHECK(f.g.wrote.size() == 4);
}

TEST_CASE("shift: one number alone, and whole numbers") {
  Fix f;
  f.g.numbers[kX] = i32(-140);
  ShiftAsk a = Fix::ask(300.0f);
  a.form = Form::I32;
  a.address[1] = 0;
  REQUIRE(f.s.open(a, f.now) == 0);
  CHECK(f.g.numbers[kX] == i32(160));
  f.run(20);
  f.s.back(f.now);
  CHECK(f.g.numbers[kX] == i32(-140));
  CHECK(f.y() == -8700.0f);
  a.by[0] = 2.5f;
  CHECK(f.s.open(a, f.now) == no(No::Unknown));  // no half step for a whole number
}

TEST_CASE("shift: the game sets its own again in every frame, and the step is added again each time") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  f.run(1'600, [&](std::uint64_t i) {
    if (i % 16 == 15) f.g.numbers[kX] = f32(-140.0f);
  });
  CHECK(f.x() == 1860.0f);
  f.s.back(f.now);
  CHECK(f.x() == -140.0f);
  const ShiftTold t = f.s.told(0);
  CHECK(t.end == ShiftEnd::Back);
  CHECK(t.number[0].rested == 100);
  CHECK(t.number[1].rested == 0);
  CHECK(t.writes == 102);
  CHECK(t.first_us == 16'000);
}

TEST_CASE("shift: another number of the game's gets the step too, and is the one that goes back") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  f.run(3, [&](std::uint64_t i) {
    if (i == 1) f.g.numbers[kX] = f32(-100.0f);
  });
  CHECK(f.x() == 1900.0f);
  CHECK(f.s.told(0).number[0].moved == 1);
  f.s.back(f.now);
  CHECK(f.x() == -100.0f);
  CHECK(f.y() == -8700.0f);
}

TEST_CASE("shift: ours moved on by the game stays where it is, and goes back by the step alone") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  f.run(10, [&](std::uint64_t) { f.g.numbers[kX] = f32(f.x() + 5.0f); });
  CHECK(f.x() == 1910.0f);
  CHECK(f.g.wrote.size() == 2);
  CHECK(f.s.told(0).number[0].carried == 10);
  f.s.back(f.now);
  CHECK(f.x() == -90.0f);
}

TEST_CASE("shift: the game's own there at the end is left as it is") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  f.g.numbers[kX] = f32(-140.0f);
  f.g.numbers[kY] = f32(-8700.0f);
  f.s.back(f.now);
  CHECK(f.s.told(0).end == ShiftEnd::Rest);
  CHECK(f.g.wrote.size() == 2);
}

TEST_CASE("shift: what is no number of a picture's is left, and the other one goes back") {
  for (const std::uint32_t odd : {f32(std::numeric_limits<float>::quiet_NaN()), f32(3.0e9f)}) {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
    f.g.numbers[kX] = odd;
    f.run(1);
    CHECK_FALSE(f.s.open_now());
    CHECK(f.s.told(0).end == ShiftEnd::Taken);
    CHECK(f.g.numbers[kX] == odd);
    CHECK(f.y() == -8700.0f);
  }
}

TEST_CASE("shift: a way that leads elsewhere ends it with no write") {
  for (const std::uint64_t at : {kStatic, kLink, kHolder}) {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
    f.g.words[at] += 8;
    f.run(1);
    CHECK(f.s.told(0).end == ShiftEnd::Gone);
    CHECK(f.g.wrote.size() == 2);
    f.s.back(f.now);
    CHECK(f.g.wrote.size() == 2);
  }
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  f.g.not_plain = kX;
  f.run(1);
  CHECK(f.s.told(0).end == ShiftEnd::Gone);
  CHECK(f.g.wrote.size() == 2);
}

TEST_CASE("shift: it goes back by itself after its time, and when the caller is silent") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  f.run(12'002);
  CHECK(f.s.told(0).end == ShiftEnd::Back);
  CHECK(f.x() == -140.0f);
  REQUIRE(f.s.open(Fix::ask(), f.now) == 1);
  f.run(2'002, {}, false);
  CHECK(f.s.told(1).end == ShiftEnd::Back);
  CHECK(f.x() == -140.0f);
  // With no time of its own it stays until the caller says so.
  Picture g;
  Shifter s{g, ShiftRules{.most = 1, .most_us = 0, .silent_us = 2 * kSec}};
  std::uint64_t now = kSec;
  REQUIRE(s.open(Fix::ask(), now) == 0);
  for (int i = 0; i < 3'600; ++i) {
    now += kSec;
    s.heard(now);
    s.tick(now);
  }
  CHECK(s.open_now());
}

TEST_CASE("shift: what it refuses, with nothing written") {
  Fix f;
  const auto refused = [&](const std::function<void(ShiftAsk&)>& with, No why) {
    ShiftAsk a = Fix::ask();
    with(a);
    CHECK(f.s.open(a, f.now) == no(why));
  };
  refused([](ShiftAsk& a) { a.object = 0; }, No::Unknown);
  refused([](ShiftAsk& a) { a.address[0] = 0; }, No::Unknown);
  refused([](ShiftAsk& a) { a.address[0] = kHolder + 4; }, No::Unknown);  // in the object's first word
  refused([](ShiftAsk& a) { a.address[0] = kX + 2; }, No::Unknown);
  refused([](ShiftAsk& a) { a.address[1] = kX; }, No::Unknown);
  refused([](ShiftAsk& a) { a.address[1] = kHolder + Shifter::kMostSpan; }, No::Unknown);
  refused([](ShiftAsk& a) { a.by[0] = 0.5f; }, No::Unknown);
  refused([](ShiftAsk& a) { a.by[1] = std::numeric_limits<float>::infinity(); }, No::Unknown);
  refused([](ShiftAsk& a) { a.by[1] = 2.0e6f; }, No::Unknown);
  refused([](ShiftAsk& a) { a.guards = 1; }, No::Unguarded);
  refused([](ShiftAsk& a) { a.guards = 9; }, No::Unguarded);
  refused([](ShiftAsk& a) { a.guard[1].value = 0; }, No::Unguarded);
  refused([](ShiftAsk& a) { a.guard[1].value = kHolder + 8; }, No::Unguarded);
  refused([](ShiftAsk& a) { a.guard[1] = a.guard[2], a.guards = 2; }, No::Unguarded);  // all hold, and none leads there
  refused([](ShiftAsk& a) { a.guard[2].value = kClass + 8; }, No::Unguarded);
  f.g.not_plain = kY;
  refused([](ShiftAsk&) {}, No::NotPlain);
  f.g.not_plain = 0;
  f.g.numbers[kY] = f32(std::numeric_limits<float>::quiet_NaN());
  refused([](ShiftAsk&) {}, No::NotAtRest);
  f.g.numbers[kY] = f32(-8700.0f);
  f.g.refuses = kX;
  refused([](ShiftAsk&) {}, No::Failed);
  CHECK(f.g.wrote.empty());
  CHECK(f.s.count() == 0);
  // The second number refused: the first one is put back at once.
  f.g.refuses = kY;
  refused([](ShiftAsk&) {}, No::Failed);
  CHECK(f.g.wrote == std::vector<std::uint64_t>{kX, kX});
  CHECK(f.x() == -140.0f);
  f.g.refuses = 0;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  refused([](ShiftAsk&) {}, No::Full);  // one at a time
  f.s.stop(f.now);
  CHECK(f.x() == -140.0f);
  refused([](ShiftAsk&) {}, No::Stopped);
  CHECK(f.s.told(-1).writes == 0);
  CHECK(f.s.told(1).writes == 0);
}
