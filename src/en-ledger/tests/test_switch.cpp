// The switcher over a small memory of the test's own: a static, the HUD's object, its switch and the byte beside it.
#include <doctest.h>

#include <cstdint>
#include <functional>
#include <map>
#include <vector>

#include "en/ledger/switch.hpp"

namespace {

using namespace en::ledger;

constexpr std::uint64_t kMs = 1'000, kSec = 1'000'000;
constexpr std::uint64_t kStatic = 0x5000, kHud = 0x200000, kClass = 0x7000;
constexpr std::uint64_t kSwitch = kHud + 0x1070, kCover = kHud + 0x1068;
constexpr auto no(No why) { return static_cast<std::int32_t>(why); }

struct Hud final : Memory {
  std::map<std::uint64_t, std::uint64_t> words{{kStatic, kHud}, {kHud, kClass}};
  std::map<std::uint64_t, std::uint64_t> bytes{{kSwitch, 1}, {kCover, 0}};
  std::vector<std::uint64_t> wrote;  // what was put into the switch, in its order
  std::uint64_t not_plain = 0;
  bool refuses = false, sticks = false;
  bool plain(std::uint64_t at, std::uint32_t size) noexcept override {
    return at != not_plain && size == 1 && bytes.contains(at);
  }
  bool read(std::uint64_t at, std::uint32_t size, std::uint64_t& value) noexcept override {
    const auto& from = size == 8 ? words : bytes;
    if ((size != 8 && size != 1) || !from.contains(at)) return false;
    value = from.at(at);
    return true;
  }
  bool write(std::uint64_t at, std::uint32_t size, std::uint64_t value) noexcept override {
    CHECK(at == kSwitch);
    CHECK(size == 1);
    CHECK(value <= 1);
    CHECK(bytes[kCover] == 0);  // never while a menu is open
    if (refuses) return false;
    wrote.push_back(value);
    if (!sticks) bytes[at] = value;
    return true;
  }
};

struct Fix {
  Hud g;
  Switcher s{g, kTrialSwitch};
  std::uint64_t now = 7 * kSec;
  std::uint64_t& is() { return g.bytes[kSwitch]; }
  std::uint64_t& cover() { return g.bytes[kCover]; }
  static SwitchAsk ask(bool hold = false) {
    SwitchAsk a;
    a.guard = {Guard{kStatic, kHud, 8, 0}, Guard{kHud, kClass, 8, 0}};
    a.address = kSwitch;
    a.cover = kCover;
    a.hold = hold ? 1 : 0;
    return a;
  }
  // The game's own step before each of ours, where a test has one.
  void run(std::uint64_t ms, const std::function<void()>& game = {}, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; ++i) {
      now += kMs;
      if (game) game();
      if (heard && i % 50 == 0) s.heard(now);
      s.tick(now);
    }
  }
};

}  // namespace

TEST_CASE("switch: off in one write, left alone, and on again in one") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  CHECK(f.is() == 0);
  f.run(10'000);
  CHECK(f.s.open_now());
  CHECK(f.g.wrote == std::vector<std::uint64_t>{0});
  f.s.back(f.now);
  CHECK_FALSE(f.s.open_now());
  CHECK(f.is() == 1);
  const SwitchTold t = f.s.told(0);
  CHECK(t.end == SwitchEnd::Back);
  CHECK(t.open_ms == 10'000);
  CHECK(t.leaving_ms == 0);
  CHECK(t.looks == 10'001);
  CHECK(t.held == 10'001);
  CHECK(t.rested == 0);
  CHECK(t.covered == 0);
  CHECK(t.writes == 1);
  CHECK(t.first_us == SwitchTold::kNever);
}

TEST_CASE("switch: a game that writes it at each frame ends the way with one write, and not the one that holds") {
  const auto frame = [](Fix& f) { return [&f, n = 0]() mutable { if (++n % 16 == 0) f.is() = 1; }; };
  {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
    f.run(100, frame(f));
    const SwitchTold t = f.s.told(0);
    CHECK(t.end == SwitchEnd::Rest);
    CHECK(t.first_us == 16'000);
    CHECK(t.open_ms == 16);
    CHECK(f.g.wrote == std::vector<std::uint64_t>{0});
    CHECK(f.is() == 1);
  }
  Fix f;
  REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
  f.run(1'600, frame(f));
  CHECK(f.s.open_now());
  CHECK(f.is() == 0);
  f.s.back(f.now);
  const SwitchTold t = f.s.told(0);
  CHECK(t.end == SwitchEnd::Back);
  CHECK(t.rested == 100);
  CHECK(t.writes == 101);
  CHECK(t.first_us == 16'000);
  CHECK(f.is() == 1);
  // A game that has set it by itself just before the end: nothing is left to put back.
  REQUIRE(f.s.open(Fix::ask(true), f.now) == 1);
  f.is() = 1;
  const std::size_t wrote = f.g.wrote.size();
  f.s.back(f.now);
  CHECK(f.s.told(1).end == SwitchEnd::Rest);
  CHECK(f.g.wrote.size() == wrote);
}

TEST_CASE("switch: under a menu nothing is written, and it goes back when the menu is closed") {
  Fix f;
  REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
  f.run(500);
  f.cover() = 1;
  f.run(300);
  f.is() = 1;  // the first page: the game shows the compass there
  f.run(300);
  CHECK(f.is() == 1);
  f.is() = 0;  // the map
  f.s.back(f.now);
  CHECK(f.s.open_now());  // it waits
  CHECK(f.s.told(0).end == SwitchEnd::Leaving);
  f.run(5'000, {}, false);  // and goes on waiting while nobody is heard
  CHECK(f.g.wrote == std::vector<std::uint64_t>{0});
  f.cover() = 0;
  f.run(1);
  const SwitchTold t = f.s.told(0);
  CHECK(t.end == SwitchEnd::Back);
  CHECK(t.leaving_ms == 5'001);
  CHECK(t.covered == 300 + 300 + 1 + 5'000);
  CHECK(f.is() == 1);
  // The game sets it as it closes the menu: ours writes nothing more.
  REQUIRE(f.s.open(Fix::ask(), f.now) == 1);
  f.cover() = 1;
  f.run(100);
  f.cover() = 0;
  f.is() = 1;
  f.run(1);
  CHECK(f.s.told(1).end == SwitchEnd::Rest);
  CHECK(f.g.wrote == std::vector<std::uint64_t>{0, 1, 0});
}

TEST_CASE("switch: the key puts it back and ends all of it; so do silence and time, without the end of it") {
  SUBCASE("the key") {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
    f.run(10);
    f.s.stop(f.now);
    CHECK(f.is() == 1);
    CHECK(f.s.told(0).end == SwitchEnd::Back);
    CHECK(f.s.open(Fix::ask(), f.now) == no(No::Stopped));
    CHECK(f.is() == 1);
  }
  SUBCASE("the key under a menu: back as soon as it is closed") {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
    f.cover() = 1;
    f.s.stop(f.now);
    CHECK(f.is() == 0);
    f.cover() = 0;
    f.run(1);
    CHECK(f.is() == 1);
  }
  SUBCASE("nobody heard for two seconds") {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
    f.run(2'000, {}, false);
    CHECK(f.is() == 0);
    f.run(1, {}, false);
    CHECK(f.is() == 1);
    CHECK(f.s.told(0).end == SwitchEnd::Back);
    CHECK(f.s.open(Fix::ask(), f.now) == 1);
  }
  SUBCASE("twelve seconds in all") {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
    f.run(12'000);
    CHECK(f.is() == 0);
    f.run(1);
    CHECK(f.is() == 1);
    CHECK(f.s.told(0).open_ms == 12'001);
  }
}

TEST_CASE("switch: another object, another class, lost memory or another number: it lets go and writes nothing") {
  const auto after = [](const std::function<void(Fix&)>& change) {
    Fix f;
    REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
    f.run(10);
    change(f);
    f.run(3);
    CHECK_FALSE(f.s.open_now());
    f.s.back(f.now);
    CHECK(f.g.wrote == std::vector<std::uint64_t>{0});
    return f.s.told(0).end;
  };
  CHECK(after([](Fix& f) { f.g.words[kStatic] = kHud + 0x20000; }) == SwitchEnd::Gone);
  CHECK(after([](Fix& f) { f.g.words[kHud] = kClass + 8; }) == SwitchEnd::Gone);
  CHECK(after([](Fix& f) { f.g.words.erase(kStatic); }) == SwitchEnd::Gone);
  CHECK(after([](Fix& f) { f.g.not_plain = kSwitch; }) == SwitchEnd::Gone);
  CHECK(after([](Fix& f) { f.g.not_plain = kCover; }) == SwitchEnd::Gone);
  CHECK(after([](Fix& f) { f.is() = 2; }) == SwitchEnd::Taken);
  // A write that is refused, or doesn't take.
  Fix f;
  REQUIRE(f.s.open(Fix::ask(true), f.now) == 0);
  f.g.refuses = true;
  f.is() = 1;
  f.run(1);
  CHECK(f.s.told(0).end == SwitchEnd::Gone);
  f.g.refuses = false;
  REQUIRE(f.s.open(Fix::ask(), f.now) == 1);
  f.g.sticks = true;
  f.s.back(f.now);
  CHECK(f.s.told(1).end == SwitchEnd::Gone);
}

TEST_CASE("switch: what is refused") {
  Fix f;
  const auto with = [&](const std::function<void(SwitchAsk&)>& change) {
    SwitchAsk a = Fix::ask();
    change(a);
    return f.s.open(a, f.now);
  };
  CHECK(with([](SwitchAsk& a) { a.guard[0].value = 0; }) == no(No::Unknown));
  CHECK(with([](SwitchAsk& a) { a.guard[1].address = kHud + 8; }) == no(No::Unknown));
  CHECK(with([](SwitchAsk& a) { a.address = kHud + 0x20000; }) == no(No::Unknown));
  CHECK(with([](SwitchAsk& a) { a.address = kHud; }) == no(No::Unknown));
  CHECK(with([](SwitchAsk& a) { a.cover = a.address; }) == no(No::Unknown));
  CHECK(with([](SwitchAsk& a) { a.hold = 2; }) == no(No::Unknown));
  CHECK(with([](SwitchAsk& a) { a.guard[0].size = 4; }) == no(No::Unguarded));
  CHECK(with([](SwitchAsk& a) { a.guard[0].address = kStatic + 1; }) == no(No::Unguarded));
  CHECK(with([](SwitchAsk& a) { a.guard[1].value = kClass + 8; }) == no(No::Unguarded));
  f.g.not_plain = kSwitch;
  CHECK(f.s.open(Fix::ask(), f.now) == no(No::NotPlain));
  f.g.not_plain = 0;
  f.is() = 0;  // HUD Off, or a great foe's fight: it is off as it is
  CHECK(f.s.open(Fix::ask(), f.now) == no(No::NotAtRest));
  f.is() = 1;
  f.cover() = 1;
  CHECK(f.s.open(Fix::ask(), f.now) == no(No::NotAtRest));
  f.cover() = 0;
  f.g.refuses = true;
  CHECK(f.s.open(Fix::ask(), f.now) == no(No::Failed));
  f.g.refuses = false;
  CHECK(f.g.wrote.empty());
  CHECK(f.s.count() == 0);
  // One at a time, and eight in a run.
  REQUIRE(f.s.open(Fix::ask(), f.now) == 0);
  CHECK(f.s.open(Fix::ask(), f.now) == no(No::Full));
  f.s.back(f.now);
  for (std::int32_t i = 1; i < 8; ++i) {
    REQUIRE(f.s.open(Fix::ask(), f.now) == i);
    f.s.back(f.now);
  }
  CHECK(f.s.open(Fix::ask(), f.now) == no(No::Full));
  CHECK(f.s.told(8).writes == 0);
  CHECK(f.s.told(-1).writes == 0);
  CHECK(f.is() == 1);
}
