// The ledger of the trials that write (O268), over a small memory of the test's own.
#include <doctest.h>

#include <map>

#include "en/trial/trial.hpp"

namespace {

using namespace en::trial;

constexpr std::uint64_t kBody = 0x10000, kPart = 0x20000, kRow = 0x30000, kEntry = 0x40000, kNone = 0,
                        kMe = 0x1234567800000001, kThem = 0x1234567800000077, kSec = 1'000'000, kMs = 1'000;

struct Game final : Memory {
  std::map<std::uint64_t, std::uint64_t> at;  // by address, each of whatever size it is asked with
  bool is_plain = true, writes_take = true, gone = false;
  std::uint32_t written = 0;
  bool plain(std::uint64_t address, std::uint32_t) noexcept override { return is_plain && at.contains(address); }
  bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept override {
    if (gone || !at.contains(address)) return false;
    value = size == 4 ? at[address] & 0xFFFFFFFFu : at[address];
    return true;
  }
  bool write(std::uint64_t address, std::uint32_t, std::uint64_t value) noexcept override {
    ++written;
    if (writes_take) at[address] = value;
    return writes_take;
  }
};

struct Fix {
  Game g;
  Ledger l{g};
  std::uint64_t now = 5 * kSec;
  Fix() { g.at = {{kBody, kThem}, {kPart + 0x30, kNone}, {kRow + 4, 901000}, {kRow + 8, 901000}, {kEntry, 77}}; }
  // `ms` milliseconds of the file's own thread, the caller heard all along.
  void run(std::uint64_t ms, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; ++i) {
      now += kMs;
      if (heard) l.heard(now);
      l.tick(now);
    }
  }
  End end(std::int32_t id) const { return l.told(id).end; }
};

Ask look() {
  Ask a{Place::Look, 1, kPart + 0x30, kNone, kMe, {}};
  a.guard[0] = {kBody, kThem, 8, 0};
  return a;
}
Ask line(Place place = Place::LineText) {
  Ask a{place, 1, place == Place::LineText ? kRow + 4 : kRow + 8, 901000, 0xFFFFFFFF, {}};
  a.guard[0] = {kEntry, 77, 4, 0};
  return a;
}
constexpr auto no(No why) { return static_cast<std::int32_t>(why); }

TEST_CASE("a look is named again whenever the game empties it, and left to empty itself at the end") {
  Fix f;
  const auto id = f.l.open(look(), f.now);
  REQUIRE(id == 0);
  CHECK(f.g.at[kPart + 0x30] == kMe);
  for (int i = 0; i < 100; ++i) {
    f.g.at[kPart + 0x30] = kNone;  // the game, at its own step
    f.run(1);
    CHECK(f.g.at[kPart + 0x30] == kMe);
    f.run(15);
  }
  f.l.close(id, f.now);
  CHECK(f.end(id) == End::Leaving);
  f.run(7);
  f.g.at[kPart + 0x30] = kNone;
  f.run(1);
  const Told t = f.l.told(id);
  CHECK(t.end == End::Rest);
  CHECK(t.writes == 101);
  CHECK(t.emptied == 101);
  CHECK(t.held == 1500);
  CHECK(t.leaving_ms == 8);
  CHECK(t.open_ms == 1608);
  CHECK(f.g.at[kPart + 0x30] == kNone);
}

TEST_CASE("a look that the game does not empty is put back after two seconds, and its time ends by itself") {
  Fix f;
  const auto id = f.l.open(look(), f.now);
  f.run(12'001);
  CHECK(f.end(id) == End::Leaving);
  CHECK(f.g.at[kPart + 0x30] == kMe);
  f.run(2'001);
  CHECK(f.end(id) == End::Back);
  CHECK(f.g.at[kPart + 0x30] == kNone);
}

TEST_CASE("a row is written once and goes back at the caller's word, or when its time is over") {
  Fix f;
  const auto text = f.l.open(line(), f.now), voice = f.l.open(line(Place::LineVoice), f.now);
  REQUIRE(voice == 1);
  CHECK(f.g.at[kRow + 4] == 0xFFFFFFFF);
  CHECK(f.g.at[kRow + 8] == 0xFFFFFFFF);
  f.run(3000);
  f.l.close(text, f.now);
  CHECK(f.end(text) == End::Back);
  CHECK(f.g.at[kRow + 4] == 901000);
  CHECK(f.g.at[kRow + 8] == 0xFFFFFFFF);
  f.run(107'500);
  CHECK(f.end(voice) == End::Back);
  CHECK(f.g.at[kRow + 8] == 901000);
  CHECK(f.g.written == 4);
}

TEST_CASE("whatever else the game puts there stays, and we let go") {
  Fix f;
  const auto who = f.l.open(look(), f.now), row = f.l.open(line(), f.now);
  f.g.at[kPart + 0x30] = kThem;  // somebody else
  f.g.at[kRow + 4] = 55;
  f.run(60);
  CHECK(f.end(who) == End::Taken);
  CHECK(f.end(row) == End::Taken);
  f.l.close_all(f.now);
  CHECK(f.g.at[kPart + 0x30] == kThem);
  CHECK(f.g.at[kRow + 4] == 55);
  CHECK(f.g.written == 2);
}

TEST_CASE("nothing is written once the person, the row or the memory is another") {
  Fix f;
  const auto who = f.l.open(look(), f.now), row = f.l.open(line(), f.now);
  f.g.at[kBody] = kMe;  // the memory is somebody else's by now
  f.g.at[kEntry] = 78;
  f.g.at[kPart + 0x30] = kNone;
  f.run(60);
  f.l.close_all(f.now);
  CHECK(f.end(who) == End::Gone);
  CHECK(f.end(row) == End::Gone);
  CHECK(f.g.written == 2);
  Fix h;
  const auto id = h.l.open(line(), h.now);
  h.g.gone = true;
  h.l.close(id, h.now);
  CHECK(h.end(id) == End::Gone);
  CHECK(h.g.written == 1);
}

TEST_CASE("a voice's number may be led to one of the soundless kind, and goes back like any other") {
  Fix f;
  for (const std::uint64_t to : {901999ull, 901998ull, 999'999'999ull}) {
    CAPTURE(to);
    Ask a = line(Place::LineVoice);
    a.ours = to;
    const auto id = f.l.open(a, f.now);
    REQUIRE(id >= 0);
    CHECK(f.g.at[kRow + 8] == to);
    f.run(60);
    f.l.close(id, f.now);
    CHECK(f.g.at[kRow + 8] == 901000);
    CHECK(f.end(id) == End::Back);
  }
}

TEST_CASE("a voice's number may be led to a silent sound that was given, once and before anything is written") {
  const auto to = [](std::uint64_t ours, Place place = Place::LineVoice) {
    Ask a = line(place);
    a.ours = ours;
    return a;
  };
  Fix f;
  CHECK(f.l.open(to(777'001), f.now) == no(No::Unknown));  // before it is given
  CHECK_FALSE(f.l.give({0, 777'002}));
  CHECK_FALSE(f.l.give({1'000'000'000, 0}));
  CHECK_FALSE(f.l.give({777'001, 0xFFFFFFFF}));
  REQUIRE(f.l.give({777'001, 777'002}));
  CHECK_FALSE(f.l.give({777'003, 0}));  // no second time
  for (const std::uint64_t ours : {777'001ull, 777'002ull}) {
    CAPTURE(ours);
    const auto id = f.l.open(to(ours), f.now);
    REQUIRE(id >= 0);
    CHECK(f.g.at[kRow + 8] == ours);
    f.l.close(id, f.now);
    CHECK(f.g.at[kRow + 8] == 901000);
  }
  const std::uint32_t written = f.g.written;
  CHECK(f.l.open(to(777'003), f.now) == no(No::Unknown));
  CHECK(f.l.open(to(0), f.now) == no(No::Unknown));
  CHECK(f.l.open(to(777'001, Place::LineText), f.now) == no(No::Unknown));  // never a text
  CHECK(f.g.written == written);

  Fix one;  // without a shorter one
  REQUIRE(one.l.give({777'001, 0}));
  CHECK(one.l.open(to(0), one.now) == no(No::Unknown));
  Fix late;
  REQUIRE(late.l.open(line(), late.now) == 0);
  CHECK_FALSE(late.l.give({777'001, 0}));  // something is written already
  Fix stopped;
  stopped.l.stop(stopped.now);
  CHECK_FALSE(stopped.l.give({777'001, 0}));
}

TEST_CASE("everything goes back when the caller falls silent, and at the tester's key for good") {
  Fix f;
  (void)f.l.open(look(), f.now);
  (void)f.l.open(line(), f.now);
  f.run(1'900, false);
  CHECK(f.l.open_count() == 2);
  f.run(200, false);
  CHECK(f.l.open_count() == 0);
  CHECK(f.end(0) == End::Back);
  CHECK(f.end(1) == End::Back);

  const auto again = f.l.open(line(), f.now);
  REQUIRE(again == 2);
  (void)f.l.open(look(), f.now);
  f.l.stop(f.now);
  CHECK(f.l.stopped());
  CHECK(f.l.open_count() == 0);
  CHECK(f.g.at[kRow + 4] == 901000);
  CHECK(f.g.at[kPart + 0x30] == kNone);
  CHECK(f.l.open(line(), f.now) == no(No::Stopped));
}

TEST_CASE("a place is refused in doubt, and nothing is written") {
  Fix f;
  Ask a = line();
  a.place = static_cast<Place>(9);
  CHECK(f.l.open(a, f.now) == no(No::Unknown));
  a = line();
  a.address += 2;
  CHECK(f.l.open(a, f.now) == no(No::Unknown));
  a = line();
  a.ours = a.rest;
  CHECK(f.l.open(a, f.now) == no(No::Unknown));
  a = line();
  a.ours = std::uint64_t{1} << 40;  // more than such a place holds
  CHECK(f.l.open(a, f.now) == no(No::Unknown));
  a = line();
  a.ours = 902999;  // another text: never
  CHECK(f.l.open(a, f.now) == no(No::Unknown));
  a = line(Place::LineVoice);
  a.ours = 902001;  // a voice's number that is not of the soundless kind
  CHECK(f.l.open(a, f.now) == no(No::Unknown));
  a = line();
  a.guards = 0;
  CHECK(f.l.open(a, f.now) == no(No::Unguarded));
  a = line();
  a.guard[0].value = 76;
  CHECK(f.l.open(a, f.now) == no(No::Unguarded));
  a = line();
  a.rest = 900999;
  CHECK(f.l.open(a, f.now) == no(No::NotAtRest));
  f.g.is_plain = false;
  CHECK(f.l.open(line(), f.now) == no(No::NotPlain));
  f.g.is_plain = true;
  CHECK(f.g.written == 0);
  f.g.writes_take = false;
  CHECK(f.l.open(line(), f.now) == no(No::Failed));
  f.g.writes_take = true;
  REQUIRE(f.l.open(line(), f.now) == 0);
  CHECK(f.l.open(line(), f.now) == no(No::Full));
  REQUIRE(f.l.open(look(), f.now) == 1);
  Ask other = look();
  other.address += 0x100;
  f.g.at[other.address] = kNone;
  CHECK(f.l.open(other, f.now) == no(No::Full));  // one look at a time
}

}  // namespace
