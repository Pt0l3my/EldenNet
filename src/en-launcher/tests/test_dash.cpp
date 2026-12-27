// The dashboard's program (dash.hpp): what a start does, when the browser opens, when it ends and what it says.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/launcher/dash.hpp"

using namespace en::launcher;
using en::proto::offgame::State;
using en::proto::offgame::Why;

namespace {

// Looks once a second, as the program does.
struct Clock {
  DashLife life;
  DashLook l;
  Clock() : life(1000) { l.now = 1000; }
  DashStep one() {
    l.now += 1000;
    const DashStep s = life.step(l);
    l.show = false;
    return s;
  }
  // Looks until it ends, for at most `seconds`; answers how many looks it took.
  int until_end(int seconds, DashEnd* end) {
    for (int i = 1; i <= seconds; ++i) {
      const DashStep s = one();
      if (s.end != DashEnd::None) {
        *end = s.end;
        return i;
      }
    }
    *end = DashEnd::None;
    return seconds;
  }
};

}  // namespace

TEST_CASE("dash: a start serves, joins another one, or leaves it to the game") {
  CHECK(first_step({false, false, false, 0, true}) == DashFirst::Serve);
  CHECK(first_step({true, false, false, 0, true}) == DashFirst::Other);
  // Without the launcher it opens the running game's alone.
  CHECK(first_step({}) == DashFirst::Alone);
  CHECK(first_step({true, false, false, 0, false}) == DashFirst::Alone);
  CHECK(dash_text(DashFirst::Alone)->text.find("EldenNet.exe") != std::string::npos);
  CHECK(first_step({false, true, true, 8642}) == DashFirst::InGame);
  CHECK(first_step({false, true, true, 0}) == DashFirst::NotYet);
  CHECK(first_step({false, true, false, 0}) == DashFirst::Without);
  // The other one is about to end with the game there: the game's is the dashboard to open.
  CHECK(first_step({true, true, true, 8642}) == DashFirst::InGame);
  CHECK_FALSE(dash_text(DashFirst::Serve));
  CHECK_FALSE(dash_text(DashFirst::Other));
  CHECK_FALSE(dash_text(DashFirst::InGame));
  CHECK(dash_text(DashFirst::Without)->text.find("EldenNet.exe") != std::string::npos);
  CHECK(dash_text(DashFirst::NotYet));
}

TEST_CASE("dash: the browser opens once, when the address is held, and again when the player starts it again") {
  Clock c;
  CHECK_FALSE(c.one().browser);
  c.l.state = State::Open;
  CHECK_FALSE(c.one().browser);  // no address yet
  c.l.port = 8642;
  CHECK(c.one().browser);
  CHECK_FALSE(c.one().browser);
  c.l.tabs = 1;
  CHECK_FALSE(c.one().browser);
  c.l.show = true;
  CHECK(c.one().browser);
  CHECK_FALSE(c.one().browser);
  CHECK(dash_address(8642) == "http://127.0.0.1:8642/");
}

TEST_CASE("dash: asked for while it still starts, one browser opens and not two") {
  Clock c;
  c.l.show = true;
  CHECK_FALSE(c.one().browser);
  c.l.state = State::Open;
  c.l.port = 8642;
  CHECK(c.one().browser);
  CHECK_FALSE(c.one().browser);
}

TEST_CASE("dash: half a minute after the last tab closed it ends, and never while one is open") {
  Clock c;
  c.l.state = State::Open;
  c.l.port = 8642;
  c.l.tabs = 1;
  DashEnd end{};
  CHECK(c.until_end(3600, &end) == 3600);
  CHECK(end == DashEnd::None);
  c.l.tabs = 0;
  CHECK(c.until_end(3600, &end) == 30);
  CHECK(end == DashEnd::Idle);
  CHECK_FALSE(dash_text(end, Why::None));
  c.l.tabs = 1;
  CHECK(c.one().end == DashEnd::Idle);  // once said, it stays
}

TEST_CASE("dash: a browser that never came has two minutes from its opening; a tab for a second starts the half minute") {
  Clock c;
  c.l.state = State::Open;
  c.l.port = 8642;
  CHECK(c.one().browser);
  DashEnd end{};
  CHECK(c.until_end(119, &end) == 119);
  CHECK(end == DashEnd::None);
  c.l.tabs = 1;
  CHECK(c.one().end == DashEnd::None);
  c.l.tabs = 0;
  CHECK(c.until_end(3600, &end) == 30);
  CHECK(end == DashEnd::Idle);
}

TEST_CASE("dash: the game ends it at once, whatever it was doing, and so does the launcher") {
  for (const State s : {State::Starting, State::Open, State::Failed}) {
    Clock c;
    c.l.state = s;
    c.l.port = 8642;
    c.l.tabs = 2;
    c.l.game = true;
    c.l.asked = true;
    CHECK(c.one().end == DashEnd::Game);
  }
  Clock c;
  c.l.state = State::Open;
  c.l.port = 8642;
  c.l.tabs = 1;
  c.l.asked = true;
  const DashStep s = c.one();
  CHECK(s.end == DashEnd::Asked);
  CHECK_FALSE(s.browser);
  CHECK_FALSE(dash_text(DashEnd::Game, Why::None));
  CHECK_FALSE(dash_text(DashEnd::Asked, Why::None));
  // The launcher's window is gone: it ends with a tab still open.
  for (const State at : {State::Starting, State::Open}) {
    Clock with;
    with.l.state = at;
    with.l.port = 8642;
    with.l.tabs = 1;
    with.l.closed = true;
    CHECK(with.one().end == DashEnd::Closed);
  }
  CHECK_FALSE(dash_text(DashEnd::Closed, Why::None));
}

TEST_CASE("dash: no answer in a minute, an address held for twenty seconds, and each reason EldenNet gives") {
  DashEnd end{};
  Clock silent;
  CHECK(silent.until_end(3600, &end) == 60);
  CHECK(end == DashEnd::Silent);
  Clock held;
  held.l.state = State::Open;
  CHECK(held.until_end(3600, &end) == 21);
  CHECK(end == DashEnd::NoPort);
  // Held once and lost again (another program took it): GraceUI tries on, and only the idle rule ends it.
  Clock lost;
  lost.l.state = State::Open;
  lost.l.port = 8642;
  (void)lost.one();
  lost.l.port = 0;
  CHECK(lost.until_end(3600, &end) == 120);
  CHECK(end == DashEnd::Idle);
  Clock failed;
  failed.l.state = State::Failed;
  CHECK(failed.one().end == DashEnd::Failed);
  std::vector<std::string> texts;
  for (const Why w : {Why::Version, Why::Anticheat, Why::Folder, Why::GraceUi, Why::None}) {
    const auto t = dash_text(DashEnd::Failed, w);
    REQUIRE(t);
    for (const std::string& o : texts) CHECK(o != t->text);
    texts.push_back(t->text);
  }
  CHECK(dash_text(DashEnd::Silent, Why::None)->text == texts.back());
  CHECK(dash_text(DashEnd::NoPort, Why::None));
}

TEST_CASE("dash: its command line") {
  CHECK(parse_dash_options({})->idle_ms == kDashIdleMs);
  const auto o = parse_dash_options({"--launcher", "4242", "--no-dialogs", "--no-browser", "--idle-ms", "1500", "--game", "g",
                                     "--steam", "s", "--dll", "d", "--appdata", "a"});
  REQUIRE(o);
  CHECK(o->launcher == 4242);
  CHECK_FALSE(o->alone);
  CHECK(parse_dash_options({"--alone"})->alone);
  for (const char* wrong : {"0", "x", "12x", ""}) CHECK_FALSE(parse_dash_options({"--launcher", wrong}));
  CHECK(o->no_dialogs);
  CHECK(o->no_browser);
  CHECK(o->idle_ms == 1500);
  CHECK(o->game == "g");
  CHECK(o->steam == "s");
  CHECK(o->dll == "d");
  CHECK(o->appdata == "a");
  CHECK_FALSE(parse_dash_options({"--game"}));
  CHECK_FALSE(parse_dash_options({"--idle-ms", "10s"}));
  CHECK_FALSE(parse_dash_options({"start"}));
}
