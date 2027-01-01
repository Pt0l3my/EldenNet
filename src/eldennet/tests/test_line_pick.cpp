// The game's own list answered for the player (O286; line_pick.hpp), against a window of our own that takes its taps and
// is looked at four times a second, as the game's is.
#include <doctest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "en/shell/line_pick.hpp"

using namespace en;
using namespace en::shell;

namespace {

constexpr std::uint64_t kStepMs = 16;

// The game's window, and GraceUI's taps on it.
struct Window {
  std::uint32_t id = 3, lines = 4, lit = 0;
  bool round = true;  // a list; a question stops at its ends
  std::optional<std::int64_t> chosen;
  std::vector<std::int64_t> numbers{11, 12, 13, 99};
  bool up = true;

  std::uint64_t look_ms = 250;
  std::optional<WindowSeen> seen;
  std::uint64_t looked = 0;

  Tap under_way = Tap::None;
  std::uint64_t ends = 0;
  Tapped end = Tapped::Given;

  std::vector<Tap> pressed;

  void press(Tap t) {
    pressed.push_back(t);
    if (!up || chosen) return;
    if (t == Tap::Choose) {
      chosen = numbers[lit];
    } else if (t == Tap::Down) {
      lit = lit + 1 < lines ? lit + 1 : round ? 0 : lit;
    } else {
      lit = lit > 0 ? lit - 1 : round ? lines - 1 : 0;
    }
  }
  void look(std::uint64_t now) {
    if (now < looked + look_ms) return;
    looked = now;
    seen.reset();
    if (up) seen = WindowSeen{id, lines, lit, chosen, now};
  }
};

struct Table {
  LinePick pick;
  Window w;
  std::uint64_t now = 100'000;
  bool ours = true;
  std::optional<PickEnd> end;
  Tapped news = Tapped::Nothing;

  bool begin(std::uint32_t index) {
    w.look(now);
    return pick.begin({w.id, index, w.numbers[index]}, w.lines, now);
  }
  // One frame: the tap's news, then the picker's word; what GraceUI answers to it is known by the next.
  void frame(const std::function<Tapped(Tap)>& answer = {}) {
    now += kStepMs;
    if (w.under_way != Tap::None && now >= w.ends) {
      if (w.end == Tapped::Given) w.press(w.under_way);
      news = w.end;
      w.under_way = Tap::None;
    }
    w.look(now);
    const LinePick::Out out = pick.step({now, w.seen, ours, std::exchange(news, Tapped::Nothing)});
    if (out.end) {
      end = out.end;
      return;
    }
    if (out.tap == Tap::None) return;
    REQUIRE(w.under_way == Tap::None);
    news = answer ? answer(out.tap) : Tapped::Taken;
    if (news == Tapped::Taken) {
      w.under_way = out.tap;
      w.ends = now + 60;
    }
  }
  void run(std::uint64_t ms, const std::function<Tapped(Tap)>& answer = {}) {
    for (const std::uint64_t until = now + ms; now < until && !end;) frame(answer);
  }
};

int count(const std::vector<Tap>& t, Tap what) {
  int n = 0;
  for (const Tap x : t) n += x == what ? 1 : 0;
  return n;
}

}  // namespace

TEST_CASE("the line picked: the light goes straight to it, one line at a time, and it is chosen once") {
  for (std::uint32_t from = 0; from < 4; ++from) {
    for (std::uint32_t to = 0; to < 4; ++to) {
      CAPTURE(from);
      CAPTURE(to);
      Table t;
      t.w.lit = from;
      REQUIRE(t.begin(to));
      CHECK_FALSE(t.begin(to));  // one at a time
      t.run(6'000);
      REQUIRE(t.end);
      CHECK(*t.end == PickEnd::Done);
      CHECK(told(*t.end) == core::ChoiceEnd::Done);
      CHECK(t.w.chosen == t.w.numbers[to]);
      const auto away = static_cast<int>(from > to ? from - to : to - from);
      // Lit already: one line away and back, for nothing has shown yet that the game hears a tap.
      const int there = away ? away : 2;
      if (away) CHECK(count(t.w.pressed, from > to ? Tap::Up : Tap::Down) == away);
      else CHECK(t.w.pressed.front() == (from < 3 ? Tap::Down : Tap::Up));
      CHECK(t.w.pressed.size() == static_cast<std::size_t>(there) + 1);
      CHECK(t.pick.taps() == static_cast<std::uint32_t>(there));
      CHECK(t.pick.proven());
      CHECK_FALSE(t.pick.busy());
    }
  }
}

TEST_CASE("the line picked: nothing is chosen before the light has gone where it was sent, once in a run of the game") {
  Table t;  // the wanted line is lit
  REQUIRE(t.begin(0));
  t.run(6'000);
  CHECK(t.end == PickEnd::Done);
  CHECK(t.w.pressed == std::vector<Tap>{Tap::Down, Tap::Up, Tap::Choose});

  Table deaf;  // the same, and the game hears no tap at all
  REQUIRE(deaf.begin(0));
  while (!deaf.end) {
    deaf.frame();
    deaf.w.lit = 0;  // whatever was pressed
  }
  CHECK(deaf.end == PickEnd::Lost);
  CHECK(count(deaf.w.pressed, Tap::Choose) == 0);
  CHECK_FALSE(deaf.pick.proven());

  // The next window of the same run: lit already, and chosen with one tap.
  t.w.id = 4, t.w.chosen.reset(), t.w.pressed.clear(), t.end.reset();
  t.w.look_ms = 0;
  REQUIRE(t.begin(t.w.lit));
  t.run(4'000);
  CHECK(t.end == PickEnd::Done);
  CHECK(t.w.pressed == std::vector<Tap>{Tap::Choose});

  Table one;  // nowhere to go, and nothing to choose wrongly
  one.w.lines = 1;
  REQUIRE(one.begin(0));
  one.run(4'000);
  CHECK(one.end == PickEnd::Done);
  CHECK(one.w.pressed == std::vector<Tap>{Tap::Choose});
}

TEST_CASE("the line picked: nothing is pressed on an old look, nor while our box doesn't hold the player's keys") {
  Table t;
  REQUIRE(t.begin(0));
  t.w.look_ms = 1'000'000;  // the one look is from before the asking
  t.run(4'000);
  CHECK(t.w.pressed.empty());
  CHECK_FALSE(t.end);
  t.run(2'000);
  CHECK(t.end == PickEnd::Late);
  CHECK(told(*t.end) == core::ChoiceEnd::ByHand);

  Table u;
  u.ours = false;
  REQUIRE(u.begin(2));
  u.run(3'000);
  CHECK(u.w.pressed.empty());
  u.ours = true;
  u.run(1'900);
  CHECK(u.end == PickEnd::Done);
}

TEST_CASE("the line picked: whatever isn't as it was ends it") {
  SUBCASE("another window") {
    Table t;
    REQUIRE(t.begin(3));
    t.run(300);
    t.w.id = 4;
    t.run(1'000);
    CHECK(t.end == PickEnd::Changed);
    CHECK(t.w.chosen == std::nullopt);
  }
  SUBCASE("a line fewer") {
    Table t;
    REQUIRE(t.begin(1));
    t.w.lines = 3;
    t.run(1'000);
    CHECK(t.end == PickEnd::Changed);
    CHECK(t.w.pressed.empty());
  }
  SUBCASE("it goes away") {
    Table t;
    REQUIRE(t.begin(3));
    t.run(300);
    t.w.up = false;
    t.run(1'000);
    CHECK(t.end == PickEnd::Gone);
    CHECK_FALSE(told(*t.end));
    CHECK(count(t.w.pressed, Tap::Choose) == 0);
  }
  SUBCASE("chosen by hand") {
    Table t;
    REQUIRE(t.begin(3));
    t.run(300);
    t.w.chosen = 12;
    t.run(1'000);
    CHECK(t.end == PickEnd::Gone);
    CHECK_FALSE(t.pick.spoiled());  // the player's own choice says nothing against what we know
  }
  SUBCASE("something else holds the light, a pointer that rests on a line") {
    Table t;
    REQUIRE(t.begin(3));
    for (int i = 0; i < 400 && !t.end; ++i) {
      t.frame();
      t.w.lit = 1;
    }
    CHECK(t.end == PickEnd::Lost);
    CHECK(count(t.w.pressed, Tap::Choose) == 0);
  }
  SUBCASE("the player presses something, or GraceUI takes no taps") {
    Table t;
    t.w.end = Tapped::Player;
    REQUIRE(t.begin(3));
    t.run(1'000);
    CHECK(t.end == PickEnd::Player);
    Table u;
    REQUIRE(u.begin(3));
    u.run(1'000, [](Tap) { return Tapped::Refused; });
    CHECK(u.end == PickEnd::Refused);
    CHECK(u.w.pressed.empty());
  }
}

TEST_CASE("the line picked: not just now is asked again, and a move that never arrived is made again, a choice never") {
  Table t;
  int refused = 0;
  REQUIRE(t.begin(1));
  t.run(4'000, [&](Tap) { return ++refused <= 20 ? Tapped::Later : Tapped::Taken; });
  CHECK(t.end == PickEnd::Done);

  Table lost;
  lost.w.end = Tapped::Unread;
  REQUIRE(lost.begin(3));
  lost.run(6'000);
  CHECK(lost.end == PickEnd::Lost);
  CHECK(lost.pick.taps() == 3 + kPickSpareTaps + 2);  // and the two to show that it works

  Table once;
  once.w.end = Tapped::Unread;
  once.w.lines = 1;
  REQUIRE(once.begin(0));  // lit already
  int asked = 0;
  once.run(6'000, [&](Tap a) {
    CHECK(a == Tap::Choose);
    ++asked;
    return Tapped::Taken;
  });
  CHECK(asked == 1);
  CHECK(once.end == PickEnd::Lost);  // the window still waits: the player's to choose
  CHECK(told(*once.end) == core::ChoiceEnd::ByHand);
}

TEST_CASE("the line picked: another line chosen than the wanted one, and nothing is chosen for the player any more") {
  Table t;
  t.w.numbers = {11, 12, 13, 99};
  t.w.look(t.now);
  REQUIRE(t.pick.begin({t.w.id, 1, 13}, 4, t.now));  // what we hold of its lines is out of order
  t.run(4'000);
  CHECK(t.end == PickEnd::Wrong);
  CHECK(t.pick.spoiled());
  CHECK_FALSE(t.pick.begin({5, 0, 11}, 4, t.now));
}

TEST_CASE("the line picked: what can't be, and a stop") {
  LinePick p;
  CHECK_FALSE(p.begin({1, 0, 1}, 0, 5));
  CHECK_FALSE(p.begin({1, 2, 1}, 2, 5));
  CHECK_FALSE(p.begin({1, 0, 1}, kPickLines + 1, 5));
  CHECK(p.begin({1, 0, 1}, 2, 5));
  p.stop();
  CHECK_FALSE(p.busy());
  CHECK(p.step({6, std::nullopt, true, Tapped::Nothing}).end == std::nullopt);
}

TEST_CASE("the line picked: a place told of a window with other lines than it has now is no place in it") {
  LinePick p;
  CHECK_FALSE(p.begin({3, 1, 12, 4}, 5, 1'000));  // one more has come since, perhaps above it
  CHECK_FALSE(p.begin({3, 1, 12, 4}, 3, 1'000));
  CHECK_FALSE(p.busy());
  CHECK(p.begin({3, 1, 12, 4}, 4, 1'000));
}

TEST_CASE("the line picked: random windows, taps that fail and a player in between: never a line that wasn't meant") {
  std::mt19937 rng(286);
  const auto some = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  std::array<int, 8> ends{};
  for (int round = 0; round < 20'000; ++round) {
    Table t;
    t.w.lines = 1 + some(kPickLines);
    t.w.round = some(2) == 0;
    t.w.lit = some(t.w.lines);
    t.w.look_ms = some(4) == 0 ? 500 : 250;
    t.w.numbers.clear();
    for (std::uint32_t i = 0; i < t.w.lines; ++i) t.w.numbers.push_back(100 + i);
    const std::uint32_t to = some(t.w.lines);
    REQUIRE(t.begin(to));
    const bool calm = some(3) != 0;
    bool by_hand = false;
    for (int i = 0; i < 700 && !t.end; ++i) {
      const std::size_t before = t.w.pressed.size();
      const std::uint32_t lit = t.w.lit;
      t.w.end = calm || some(12) != 0 ? Tapped::Given : some(2) == 0 ? Tapped::Unread : Tapped::Player;
      t.frame([&](Tap) { return calm || some(10) != 0 ? Tapped::Taken : Tapped::Later; });
      if (t.w.pressed.size() > before && t.w.pressed.back() == Tap::Choose && !by_hand) {
        INFO(round);
        REQUIRE(lit == to);
      }
      if (!calm && some(300) == 0) {
        const std::uint32_t what = some(3);
        if (what == 0) t.w.up = false;
        if (what == 1) t.w.id += 1;
        if (what == 2 && !t.w.chosen) t.w.chosen = t.w.numbers[t.w.lit], by_hand = true;
      }
    }
    REQUIRE(t.end);
    CHECK(count(t.w.pressed, Tap::Choose) <= 1);
    ++ends[static_cast<std::size_t>(*t.end)];
    if (calm) {
      const std::uint32_t away = t.w.lit > to ? t.w.lit - to : to - t.w.lit;
      CHECK((*t.end == PickEnd::Done || *t.end == PickEnd::Late));
      if (*t.end == PickEnd::Done) CHECK(away == 0);
    }
  }
  CHECK(ends[static_cast<std::size_t>(PickEnd::Done)] > 10'000);
  MESSAGE("done " << ends[0] << ", gone " << ends[1] << ", changed " << ends[2] << ", lost " << ends[3] << ", player "
                  << ends[4] << ", refused " << ends[5] << ", late " << ends[6] << ", wrong " << ends[7]);
}
