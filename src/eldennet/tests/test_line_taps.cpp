// The picker's two sides (O286; line_taps.hpp): the window as snapshots tell it, and GraceUI's taps with their numbers.
#include <doctest.h>

#include <cstdint>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "en/shell/line_taps.hpp"

using namespace en;
using namespace en::shell;

namespace {

using Lines = proto::Ui::Lines;
using Kind = proto::Ui::Window;

proto::Ui window(std::uint32_t number, Kind kind, std::uint8_t lines, std::uint8_t lit) {
  proto::Ui ui;
  ui.talk_window_number = number;
  ui.talk_choice = proto::Ui::kNoEntry;
  ui.talk_kind = kind;
  (kind == Kind::List ? ui.talk_list : ui.talk_question) = Lines{lines, lit};
  return ui;
}
constexpr LineTaps::Hand kOurs{true, false}, kTheirs{}, kTurns{true, true};

proto::Ui gone(std::uint32_t number, std::uint32_t choice) {
  proto::Ui ui;
  ui.talk_window_number = number;
  ui.talk_choice = choice;
  return ui;
}

// GraceUI as the DLL has it: every ask gets the next number, and is taken unless `say` holds another answer for it.
struct Grace {
  std::vector<Tap> asked;
  std::uint64_t ticket = 40;
  std::vector<Tapped> say;  // for the asks to come, in order

  LineTaps::Ask ask() {
    return [this](Tap t) {
      asked.push_back(t);
      const Tapped now = say.empty() ? Tapped::Taken : say.front();
      if (!say.empty()) say.erase(say.begin());
      return LineTaps::Asked{now, now == Tapped::Taken ? ++ticket : 0};
    };
  }
};

// One answer chosen before, in an earlier window: the light has gone where it was sent, so the next one needs no step away
// and back first (line_pick.hpp).
void shown_to_work(WindowLook& w, LineTaps& t, Grace& g) {
  t.want({1, 1, 12}, 2, 8'000);
  CHECK_FALSE(t.step(w.look(window(1, Kind::Question, 2, 0), 8'250), kOurs, true, 8'250, g.ask()));
  t.over({g.ticket, Tapped::Given});
  CHECK_FALSE(t.step(w.look(window(1, Kind::Question, 2, 0), 8'300), kOurs, true, 8'300, g.ask()));
  CHECK_FALSE(t.step(w.look(window(1, Kind::Question, 2, 1), 8'500), kOurs, true, 8'500, g.ask()));
  t.over({g.ticket, Tapped::Given});
  const auto end = t.step(w.look(gone(1, 12), 8'750), kOurs, true, 8'750, g.ask());
  REQUIRE(end);
  REQUIRE(end->how == PickEnd::Done);
  g.asked.clear();
}

}  // namespace

TEST_CASE("line taps: the window as it is looked at, its kind's lines alone") {
  WindowLook w;
  CHECK_FALSE(w.look(proto::Ui{}, 1'000));
  proto::Ui ui = window(3, Kind::List, 5, 2);
  ui.talk_question = Lines{9, 1};  // the other kind's place may hold anything
  CHECK(w.look(ui, 1'250) == WindowSeen{3, 5, 2, std::nullopt, 1'250});
  CHECK(w.look(window(4, Kind::Question, 2, 1), 1'500) == WindowSeen{4, 2, 1, std::nullopt, 1'500});
  // Of a window whose kind nobody knows nothing is told.
  ui = window(5, Kind::List, 5, 2);
  ui.talk_kind.reset();
  CHECK_FALSE(w.look(ui, 1'750));
}

TEST_CASE("line taps: a look that reads nothing leaves the one before, with its own time, and not for long") {
  WindowLook w;
  const WindowSeen first{3, 5, 2, std::nullopt, 1'000};
  CHECK(w.look(window(3, Kind::List, 5, 2), 1'000) == first);
  CHECK(w.look(gone(3, proto::Ui::kNoEntry), 1'250) == first);
  CHECK_FALSE(w.look(gone(3, proto::Ui::kNoEntry), 1'300));
  CHECK_FALSE(w.look(gone(3, proto::Ui::kNoEntry), 1'310));
  // Another window's number: at once.
  CHECK(w.look(window(3, Kind::List, 5, 2), 2'000));
  CHECK_FALSE(w.look(gone(4, proto::Ui::kNoEntry), 2'010));
}

TEST_CASE("line taps: what was chosen is told once the window has gone, with its lines as they were") {
  WindowLook w;
  CHECK(w.look(window(3, Kind::List, 5, 2), 1'000));
  CHECK(w.look(gone(3, 7), 1'250) == WindowSeen{3, 5, 2, 7, 1'250});
  CHECK(w.look(gone(3, 7), 1'500) == WindowSeen{3, 5, 2, 7, 1'500});
  // The next window has nothing chosen.
  CHECK(w.look(window(4, Kind::List, 5, 0), 1'750) == WindowSeen{4, 5, 0, std::nullopt, 1'750});
  // One that nobody saw up is none, whatever was chosen in it.
  w.clear();
  CHECK_FALSE(w.look(gone(4, 7), 2'000));
}

TEST_CASE("line taps: down to the line and chosen, each tap after the end of the one before") {
  WindowLook w;
  LineTaps t;
  Grace g;
  std::uint64_t now = 10'000;
  const auto step = [&](const proto::Ui& ui) { return t.step(w.look(ui, now), kOurs, true, now, g.ask()); };
  t.want({3, 1, 12}, 3, now);
  CHECK(t.busy());
  now += 250;
  CHECK_FALSE(step(window(3, Kind::List, 3, 0)));
  REQUIRE(g.asked == std::vector{Tap::Down});
  now += 60;
  t.over({g.ticket - 1, Tapped::Player});  // an earlier tap's end: nobody's any more
  CHECK_FALSE(step(window(3, Kind::List, 3, 0)));
  CHECK(g.asked.size() == 1);
  now += 40;
  t.over({g.ticket, Tapped::Given});
  CHECK_FALSE(step(window(3, Kind::List, 3, 0)));
  CHECK(g.asked.size() == 1);  // a look from before the end, or one that still shows the old line
  now += 250;
  CHECK_FALSE(step(window(3, Kind::List, 3, 1)));
  REQUIRE(g.asked == std::vector{Tap::Down, Tap::Choose});
  now += 60;
  t.over({g.ticket, Tapped::Given});
  CHECK_FALSE(step(window(3, Kind::List, 3, 1)));
  now += 190;
  const auto end = step(gone(3, 12));
  REQUIRE(end);
  CHECK(end->id == 3);
  CHECK(end->how == PickEnd::Done);
  CHECK(end->taps == 1);
  CHECK(end->ms == now - 10'000);
  CHECK_FALSE(t.busy());
  CHECK_FALSE(step(gone(3, 12)));
  CHECK(g.asked.size() == 2);
}

TEST_CASE("line taps: the first answer on a line that is lit already goes one away and back before it is chosen") {
  WindowLook w;
  LineTaps t;
  Grace g;
  std::uint64_t now = 10'000;
  t.want({3, 0, 11}, 2, now);
  for (const std::uint8_t lit : {0, 1, 0}) {
    now += 250;
    CHECK_FALSE(t.step(w.look(window(3, Kind::List, 2, lit), now), kOurs, true, now, g.ask()));
    now += 60;
    t.over({g.ticket, Tapped::Given});
    CHECK_FALSE(t.step(w.look(window(3, Kind::List, 2, lit), now), kOurs, true, now, g.ask()));
  }
  CHECK(g.asked == std::vector{Tap::Down, Tap::Up, Tap::Choose});
  now += 250;
  const auto end = t.step(w.look(gone(3, 11), now), kOurs, true, now, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Done);
  CHECK(end->taps == 2);
}

TEST_CASE("line taps: put off it is asked for again at the next wake, once a wake") {
  WindowLook w;
  LineTaps t;
  Grace g;
  shown_to_work(w, t, g);
  g.say = {Tapped::Later, Tapped::Later};
  std::uint64_t now = 10'000;
  t.want({3, 0, 11}, 2, now);
  for (int i = 1; i <= 3; ++i) {
    now += 250;
    CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), now), kOurs, true, now, g.ask()));
    CHECK(g.asked.size() == static_cast<std::size_t>(i));
  }
  // Taken by now: nothing more is asked for.
  now += 250;
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), now), kOurs, true, now, g.ask()));
  CHECK(g.asked == std::vector{Tap::Choose, Tap::Choose, Tap::Choose});
}

TEST_CASE("line taps: refused, or ended by the player, it is over in the same wake") {
  for (const auto& [say, how] : {std::pair{Tapped::Refused, PickEnd::Refused}, std::pair{Tapped::Player, PickEnd::Player}}) {
    WindowLook w;
    LineTaps t;
    Grace g;
    g.say = {say};
    t.want({3, 1, 12}, 2, 10'000);
    const auto end = t.step(w.look(window(3, Kind::Question, 2, 0), 10'250), kOurs, true, 10'250, g.ask());
    REQUIRE(end);
    CHECK(end->how == how);
    CHECK(told(end->how) == core::ChoiceEnd::ByHand);
    CHECK_FALSE(t.busy());
  }
}

TEST_CASE("line taps: an answer that can't be begun ends at the next step, and no key is asked for") {
  WindowLook w;
  LineTaps t;
  Grace g;
  t.want({3, 2, 13}, 2, 10'000);  // the third of two
  CHECK(t.busy());
  const auto end = t.step(w.look(window(3, Kind::Question, 2, 0), 10'250), kOurs, true, 10'250, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Changed);
  CHECK(g.asked.empty());
  CHECK_FALSE(t.busy());
}

TEST_CASE("line taps: the wrong line chosen once, nothing is ever pressed again") {
  WindowLook w;
  LineTaps t;
  Grace g;
  shown_to_work(w, t, g);
  std::uint64_t now = 10'000;
  t.want({3, 0, 11}, 2, now);
  now += 250;
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), now), kOurs, true, now, g.ask()));
  now += 250;
  auto end = t.step(w.look(gone(3, 12), now), kOurs, true, now, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Wrong);
  CHECK(t.spoiled());
  t.want({4, 0, 11}, 2, now);
  now += 250;
  end = t.step(w.look(window(4, Kind::Question, 2, 0), now), kOurs, true, now, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Refused);
  CHECK(g.asked.size() == 1);
}

// A shop's page comes up in the same moment as its line is chosen, so no look finds the list gone with its number (the
// owner's round with prealpha.25).
TEST_CASE("line taps: the number that stands there once the game's own page is up already") {
  WindowLook w;
  const WindowSeen list{3, 5, 2, std::nullopt, 1'000};
  CHECK(w.look(window(3, Kind::List, 5, 2), 1'000) == list);
  const auto page = w.look(gone(4, 7), 1'100);
  REQUIRE(page);
  CHECK(page->id == 3);
  CHECK(page->at == 1'000);  // no tap is asked for on it
  CHECK_FALSE(page->chosen);
  CHECK(page->after == 7);
  CHECK(w.look(gone(4, 7), 1'290));
  CHECK_FALSE(w.look(gone(4, 7), 1'300));  // and not for long
  CHECK_FALSE(w.look(gone(4, 7), 1'310));
  // Not of a window before the last one, nor where the list was seen to close with its own number.
  CHECK(w.look(window(5, Kind::List, 5, 2), 2'000));
  CHECK_FALSE(w.look(gone(7, 7), 2'100));
  CHECK(w.look(window(8, Kind::List, 5, 2), 3'000));
  CHECK(w.look(gone(8, 1), 3'100)->chosen == 1);
  CHECK_FALSE(w.look(gone(9, 1), 3'200));

  for (const std::uint32_t number : {11u, 12u}) {
    WindowLook look;
    LineTaps t;
    Grace g;
    shown_to_work(look, t, g);
    std::uint64_t now = 10'000;
    const auto step = [&](const proto::Ui& ui) { return t.step(look.look(ui, now), kOurs, true, now, g.ask()); };
    t.want({3, 0, 11}, 5, now);
    now += 100;
    CHECK_FALSE(step(window(3, Kind::List, 5, 0)));
    REQUIRE(g.asked == std::vector{Tap::Choose});
    now += 100;
    std::optional<LineTaps::End> end = step(gone(4, number));
    for (int i = 0; i < 60 && !end; ++i) {
      now += 50;
      if (i == 1) t.over({g.ticket, Tapped::Player});  // GraceUI let go of it: our box went with the page
      end = step(gone(4, number));
    }
    REQUIRE(end);
    CHECK(end->chose);
    CHECK(end->how == (number == 11 ? PickEnd::Done : PickEnd::Gone));
    CHECK(end->said == (number == 11 ? PickSaid::Wanted : PickSaid::Other));
    CHECK(g.asked.size() == 1);
    CHECK_FALSE(t.spoiled());  // not yet known to mean that
  }
  // Chosen by hand while the answer was on its way: nothing is pressed on the page.
  WindowLook look;
  LineTaps t;
  Grace g;
  shown_to_work(look, t, g);
  t.want({3, 1, 12}, 5, 10'000);
  CHECK_FALSE(t.step(look.look(window(3, Kind::List, 5, 0), 10'050), kTheirs, true, 10'050, g.ask()));
  const auto end = t.step(look.look(gone(4, 11), 10'100), kOurs, true, 10'100, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Gone);
  CHECK_FALSE(end->chose);
  CHECK(g.asked.empty());
}

TEST_CASE("line taps: stopped, nothing more is asked for and nobody is told") {
  WindowLook w;
  LineTaps t;
  Grace g;
  t.want({3, 1, 12}, 2, 10'000);
  t.stop();
  CHECK_FALSE(t.busy());
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), 10'250), kOurs, true, 10'250, g.ask()));
  CHECK(g.asked.empty());
  // And while our box doesn't hold all of the player's input, nothing is asked for either.
  t.want({3, 1, 12}, 2, 10'300);
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), 10'500), kTheirs, true, 10'500, g.ask()));
  CHECK(g.asked.empty());
  CHECK(t.busy());
}

TEST_CASE("line taps: once the box it was said in has gone, the answer is over for good") {
  WindowLook w;
  LineTaps t;
  Grace g;
  shown_to_work(w, t, g);
  t.want({3, 1, 12}, 2, 10'000);
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), 10'250), kOurs, true, 10'250, g.ask()));
  CHECK(g.asked == std::vector<Tap>{Tap::Down});
  t.over({g.ticket, Tapped::Given});
  // A fight, Escape: the light stands where it was wanted, and nothing is chosen, now or under the next box.
  const auto end = t.step(w.look(window(3, Kind::Question, 2, 1), 10'500), kTheirs, false, 10'500, g.ask());
  REQUIRE(end);
  CHECK(end->id == 3);
  CHECK(end->how == PickEnd::Player);
  CHECK(end->taps == 1);
  CHECK_FALSE(t.busy());
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 1), 10'750), kOurs, true, 10'750, g.ask()));
  CHECK(g.asked.size() == 1);
  // The choice's tap taken, it is followed to what the game says: the window goes, and our box with it.
  t.want({3, 1, 12}, 2, 11'000);
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 1), 11'250), kOurs, true, 11'250, g.ask()));
  CHECK(g.asked.back() == Tap::Choose);
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 1), 11'300), kTheirs, false, 11'300, g.ask()));
  t.over({g.ticket, Tapped::Given});
  const auto done = t.step(w.look(gone(3, 12), 11'500), kTheirs, false, 11'500, g.ask());
  REQUIRE(done);
  CHECK(done->how == PickEnd::Done);
}

TEST_CASE("line taps: our screen holds all of the player's input, so nothing has to be held back") {
  HeldBack h;
  int asked = 0;
  const auto ask = [&] { return ++asked, Tapped::Taken; };
  CHECK(h.now(true, true, 1'000, ask) == Tapped::Taken);
  CHECK(h.now(true, false, 1'000, ask) == Tapped::Taken);
  CHECK(asked == 0);
}

TEST_CASE("line taps: the mouse held back for a choice, which waits for one more look") {
  HeldBack h;
  int asked = 0;
  Tapped say = Tapped::Taken;
  const auto ask = [&] { return ++asked, say; };
  h.look(900);
  h.look(1'000);
  CHECK(h.now(false, true, 1'010, ask) == Tapped::Later);  // held back now, and the light may have moved before
  CHECK(asked == 1);
  CHECK(h.now(false, true, 1'030, ask) == Tapped::Later);
  CHECK(asked == 1);
  h.look(1'100);
  CHECK(h.now(false, true, 1'110, ask) == Tapped::Taken);
  CHECK(asked == 1);
  // GraceUI lets go after 150 ms, and holds nothing back again for half a second.
  CHECK(h.now(false, true, 1'150, ask) == Tapped::Later);
  h.look(1'600);
  h.look(1'700);
  CHECK(h.now(false, true, 1'709, ask) == Tapped::Later);
  CHECK(asked == 1);
  CHECK(h.now(false, true, 1'710, ask) == Tapped::Later);
  CHECK(asked == 2);
  h.look(1'800);
  CHECK(h.now(false, true, 1'805, ask) == Tapped::Taken);
  // What GraceUI says to it is the answer, and it may be asked again at once.
  h.look(2'380);
  h.look(2'480);
  say = Tapped::Refused;
  CHECK(h.now(false, true, 2'500, ask) == Tapped::Refused);
  say = Tapped::Later;
  CHECK(h.now(false, true, 2'501, ask) == Tapped::Later);
  CHECK(asked == 4);
}

TEST_CASE("line taps: a look too soon after the mouse was held back isn't one to choose by") {
  HeldBack h;
  int asked = 0;
  const auto ask = [&] { return ++asked, Tapped::Taken; };
  h.look(900);
  h.look(1'000);
  CHECK(h.now(false, true, 1'060, ask) == Tapped::Later);  // the next look comes in 40 ms: not held back for that
  CHECK(asked == 0);
  h.look(1'100);
  CHECK(h.now(false, true, 1'120, ask) == Tapped::Later);
  CHECK(asked == 1);
  h.look(1'165);  // sooner than it was due
  CHECK(h.now(false, true, 1'166, ask) == Tapped::Later);
  h.look(1'200);
  CHECK(h.now(false, true, 1'201, ask) == Tapped::Taken);
  CHECK(asked == 1);
}

TEST_CASE("line taps: for the talk key no newer look is needed, and it is held back at once") {
  HeldBack h;
  int asked = 0;
  const auto ask = [&] { return ++asked, Tapped::Taken; };
  CHECK(h.now(false, false, 1'000, ask) == Tapped::Taken);
  CHECK(h.now(false, false, 1'100, ask) == Tapped::Taken);  // still held
  CHECK(asked == 1);
  CHECK(h.now(false, false, 1'200, ask) == Tapped::Later);
  CHECK(h.now(false, false, 1'700, ask) == Tapped::Taken);
  CHECK(asked == 2);
}

TEST_CASE("line taps: with looks five a second the mouse is held back shortly before the next") {
  for (const std::uint64_t gap : {100u, 133u, 200u, 240u}) {
    CAPTURE(gap);
    HeldBack h;
    std::uint64_t from = 0;
    std::optional<std::uint64_t> taken;
    std::uint64_t at = 1'000;
    for (std::uint64_t now = 1'000; now < 6'000 && !taken; now += 16) {
      for (; at <= now; at += gap) h.look(at);
      const std::uint64_t last = at - gap;
      if (now > last + 150) continue;  // the picker asks on a fresh look alone
      if (h.now(false, true, now, [&] { return from = now, Tapped::Taken; }) == Tapped::Taken) {
        taken = now;
        CHECK(last > from);            // on a look within it
        CHECK(now < from + 150);       // and while GraceUI still holds
      }
    }
    CHECK(taken.has_value());
  }
}

TEST_CASE("line taps: while the player turns the camera nothing is asked, and the answer begins anew from the light") {
  WindowLook w;
  LineTaps t;
  Grace g;
  shown_to_work(w, t, g);
  t.want({3, 2, 12}, 4, 10'000);
  const auto at = [&](std::uint64_t now, LineTaps::Hand hand, std::uint8_t lit) {
    return t.step(w.look(window(3, Kind::List, 4, lit), now), hand, true, now, g.ask());
  };
  CHECK_FALSE(at(10'100, kOurs, 0));
  REQUIRE(g.asked == std::vector{Tap::Down});
  // GraceUI lets go of the tap, and the mouse takes the light to the last line.
  t.over({g.ticket, Tapped::Player});
  CHECK_FALSE(at(10'200, kTurns, 1));
  CHECK_FALSE(at(10'300, kTurns, 3));
  CHECK_FALSE(at(18'000, kTurns, 3));  // long past the five seconds that an answer has
  CHECK_FALSE(at(18'100, kOurs, 2));  // over: the mouse may have moved the light after this very look
  CHECK(g.asked.size() == 1);
  CHECK_FALSE(at(18'200, kOurs, 2));  // nor is a look so soon after it believed: the game may show the light late
  CHECK(g.asked.size() == 1);
  CHECK_FALSE(at(18'300, kOurs, 3));
  REQUIRE(g.asked == std::vector{Tap::Down, Tap::Up});
  t.over({g.ticket, Tapped::Given});
  CHECK_FALSE(at(18'350, kOurs, 3));
  CHECK_FALSE(at(18'450, kOurs, 2));
  CHECK(g.asked == std::vector{Tap::Down, Tap::Up, Tap::Choose});
}

TEST_CASE("line taps: a turn of the camera keeps an answer no longer than its time, nor past its window") {
  WindowLook w;
  LineTaps t;
  Grace g;
  const auto look = [&](std::uint64_t now) { return w.look(window(3, Kind::List, 4, 0), now); };
  t.want({3, 2, 12}, 4, 10'000);
  for (std::uint64_t now = 10'100; now < 10'000 + LineTaps::kTurnsMs; now += 100) {
    CHECK_FALSE(t.step(look(now), kTurns, true, now, g.ask()));
  }
  auto end = t.step(look(25'000), kTurns, true, 25'000, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Late);
  CHECK(end->ms == LineTaps::kTurnsMs);
  CHECK_FALSE(t.busy());

  // The player chose by hand, or the window went, while the camera turned.
  t.want({3, 2, 12}, 4, 30'000);
  CHECK_FALSE(t.step(look(30'100), kTurns, true, 30'100, g.ask()));
  end = t.step(w.look(window(4, Kind::List, 4, 0), 30'200), kTurns, true, 30'200, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Changed);
  CHECK(g.asked.empty());
}

TEST_CASE("line taps: a choice that is pressed already is followed to its end, whether the camera turns or not") {
  WindowLook w;
  LineTaps t;
  Grace g;
  shown_to_work(w, t, g);
  t.want({3, 0, 11}, 2, 10'000);
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 0), 10'250), kOurs, true, 10'250, g.ask()));
  REQUIRE(g.asked == std::vector{Tap::Choose});
  t.over({g.ticket, Tapped::Player});
  CHECK_FALSE(t.step(w.look(window(3, Kind::Question, 2, 1), 10'300), kTurns, true, 10'300, g.ask()));
  const auto end = t.step(w.look(gone(3, 11), 10'500), kTurns, true, 10'500, g.ask());
  REQUIRE(end);
  CHECK(end->how == PickEnd::Done);
  CHECK(g.asked.size() == 1);
}

namespace {

// The game's list with GraceUI before it, and a player who turns the camera now and then: the mouse moves the light.
struct Turned {
  std::mt19937 rng;
  std::uint32_t lines = 4, lit = 0, rare = 120;  // how seldom a turn begins: one in so many milliseconds
  std::uint32_t shown = 0, late = 0;             // where the game shows the light, so much later than it moved
  std::vector<std::pair<std::uint64_t, std::uint32_t>> moves;
  std::optional<std::uint32_t> chosen;
  std::optional<Tap> under_way;
  std::uint64_t ticket = 0, reads_at = 0;
  bool read = false;          // the tap under way, by the game
  std::uint64_t until = 0;    // the turn's end; 0: none
  bool turned = false;        // since our last wake
  std::vector<LineTaps::Over> news;

  explicit Turned(std::uint32_t seed) : rng(seed) {}
  std::uint32_t of(std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); }
  void over(Tapped how) {
    news.push_back({ticket, how});
    under_way.reset();
  }
  void move(std::uint32_t to, std::uint64_t now) {
    lit = to;
    moves.emplace_back(now + late, to);
  }
  void pass(std::uint64_t now) {
    for (; !moves.empty() && now >= moves.front().first; moves.erase(moves.begin())) shown = moves.front().second;
    if (under_way && !read && now >= reads_at) {
      read = true;
      if (*under_way == Tap::Choose) {
        chosen = lit;
      } else {
        move((lit + (*under_way == Tap::Down ? 1 : lines - 1)) % lines, now);
      }
    }
    if (until == 0 && of(rare) == 0) {
      until = now + 20 + of(600);
      turned = true;
      if (under_way) over(Tapped::Player);
    }
    if (until != 0) {
      if (of(4) == 0 && !chosen) move(of(lines), now);
      if (now >= until) until = 0;
    }
    if (under_way && read && now >= reads_at + 30) over(of(40) == 0 ? Tapped::Unread : Tapped::Given);
  }
  LineTaps::Asked ask(Tap t, std::uint64_t now) {
    if (until != 0 || under_way) return {Tapped::Later, 0};
    under_way = t;
    read = false;
    reads_at = now + 1 + of(60);
    return {Tapped::Taken, ++ticket};
  }
};

}  // namespace

TEST_CASE("line taps: random turns of the camera, short and long: never a line that wasn't meant, and nearly always chosen") {
  std::uint32_t done = 0, by_hand = 0, restless = 0, restless_done = 0;  // restless: the camera hardly stands still
  for (std::uint32_t seed = 0; seed < 3'000; ++seed) {
    Turned g(seed);
    g.lines = 2 + g.of(6);
    g.lit = g.shown = g.of(g.lines);
    if (g.of(4) != 0) g.rare = 1'500;
    g.late = g.of(4) * 30;  // up to five frames and more
    const std::uint32_t meant = g.of(g.lines);
    const std::uint64_t looks = g.of(4) == 0 ? 200 : 100, wakes = 10 + g.of(60);
    WindowLook w;
    LineTaps t;
    std::uint64_t now = 10'000, looked = 0, woke = 0;
    std::optional<LineTaps::End> end;
    t.want({3, meant, 20 + static_cast<std::int64_t>(meant)}, g.lines, now);
    const std::optional<WindowSeen>* seen = nullptr;
    for (; !end && now < 40'000; ++now) {
      g.pass(now);
      if (now >= looked + looks) {
        looked = now;
        proto::Ui ui = window(3, Kind::List, static_cast<std::uint8_t>(g.lines), static_cast<std::uint8_t>(g.shown));
        if (g.chosen) ui = gone(3, 20 + *g.chosen);
        seen = &w.look(ui, now);
      }
      if (seen == nullptr || now < woke + wakes) continue;
      woke = now;
      for (const LineTaps::Over& o : std::exchange(g.news, {})) t.over(o);
      const bool turns = std::exchange(g.turned, false) || g.until != 0;
      end = t.step(*seen, {true, turns}, true, now, [&](Tap tap) { return g.ask(tap, now); });
    }
    REQUIRE(end);
    if (g.chosen) REQUIRE(*g.chosen == meant);
    CHECK(end->how != PickEnd::Wrong);
    if (g.rare == 120)
      ++restless, restless_done += end->how == PickEnd::Done ? 1 : 0;
    else
      ++(end->how == PickEnd::Done ? done : by_hand);
  }
  CAPTURE(done);
  CAPTURE(by_hand);
  CAPTURE(restless);
  CAPTURE(restless_done);
  CHECK(done > 2'200);
  CHECK(restless_done > 300);
}

TEST_CASE("line taps: a mouse that moves the light until it is held back: chosen only where the light really is") {
  std::mt19937 rng(7);
  const auto of = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  std::uint32_t chosen = 0;
  for (std::uint32_t round = 0; round < 2'000; ++round) {
    const std::uint64_t gap = 60 + of(140), wakes = 8 + of(20), late = of(45);
    HeldBack h;
    std::uint64_t held = 0, moved = 0, looked = 1'000;
    std::uint32_t lit = 0, before = 0, seen = 0;  // `before`: what the game shows until `moved + late`
    for (std::uint64_t now = 1'000; now < 9'000; ++now) {
      const bool holds = held != 0 && now < held + 150;
      if (!holds && of(12) == 0) before = now >= moved + late ? lit : before, lit = of(5), moved = now;
      if (now >= looked + gap) {
        looked = now;
        seen = now >= moved + late ? lit : before;
        h.look(now);
      }
      if (now % wakes != 0 || seen != 2 || now > looked + 150) continue;  // the second line is wanted
      if (h.now(false, true, now, [&] { return held = now, Tapped::Taken; }) != Tapped::Taken) continue;
      REQUIRE(lit == 2);
      ++chosen;
      break;
    }
  }
  CAPTURE(chosen);
  CHECK(chosen > 1'300);
}
