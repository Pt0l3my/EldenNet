// The asking for a silent sound of the game's own (silent_ask.hpp), with a reader of the test's own. Every number is
// invented.
#include <doctest.h>

#include <string>
#include <variant>
#include <vector>

#include "en/shell/silent_ask.hpp"
#include "scripted_reader.hpp"

using namespace en::shell;
using en::shell::test::Scripted;
namespace msg = en::dk::messages;
using State = SilentAsk::State;
using Where = msg::SilenceFound::Where;

namespace {

struct Rig {
  Scripted process;
  SilentAsk ask{process, "9.9.9", "C:\\Games\\Somewhere\\eldenring.exe"};
  std::uint64_t now = 1'000'000;

  void step(std::uint64_t ms = 500) {
    now += ms;
    ask.step(now);
  }
  void open() {
    ask.want(4'000'100);
    step();
    process.ready("9.9.9");
    step();
  }
  msg::Silence question() {
    REQUIRE(!process.asked.empty());
    const auto* q = std::get_if<msg::Silence>(&process.asked.back());
    REQUIRE(q != nullptr);
    return *q;
  }
  void answer(std::vector<msg::SilenceFound::Silent> voices) {
    msg::SilenceFound a;
    a.id = question().id;
    a.voices = std::move(voices);
    process.say(a);
    step();
  }
};

}  // namespace

TEST_CASE("a silent sound is asked for once, and the process goes with the answer") {
  Rig r;
  CHECK(r.ask.state() == State::Nothing);
  r.step();
  CHECK(r.process.starts == 1);  // nobody's voice is known yet: the game is opened all the same
  r.process.ready("9.9.9");
  for (int i = 0; i < 200; ++i) r.step();  // longer than any answer may take
  CHECK(r.process.asked.size() == 1);
  CHECK(r.ask.open_ms() == 500);
  r.ask.want(4'000'100);
  r.step();
  CHECK(r.ask.state() == State::Asking);
  CHECK(r.question().voice == 4'000'100);
  r.answer({{700'001, 12'000, Where::Common}, {700'002, 7'000, Where::Common}, {700'003, 3'500, Where::Own}, {700'004, 250, Where::Own}});
  CHECK(r.ask.state() == State::Found);
  CHECK(r.ask.longest().number == 700'001);
  CHECK(r.ask.longest().ms == 12'000);
  CHECK_FALSE(r.ask.longest().own);
  CHECK(r.ask.shorter().number == 700'003);  // half as long at most
  CHECK(r.ask.shorter().own);
  CHECK(r.ask.told() == 4);
  CHECK(r.ask.took_ms() == 500);
  CHECK(r.process.ends == 1);
  r.ask.want(4'000'200);
  for (int i = 0; i < 10; ++i) r.step();
  CHECK(r.process.starts == 1);
  CHECK(r.process.asked.size() == 2);
  r.ask.close(r.now);
  CHECK(r.ask.state() == State::Found);
}

TEST_CASE("one silent sound alone, or two alike, leave no shorter one; none is told as none") {
  Rig one, alike, none;
  one.open();
  one.answer({{700'001, 9'000, Where::Own}});
  CHECK(one.ask.state() == State::Found);
  CHECK(one.ask.shorter().number == 0);
  alike.open();
  alike.answer({{700'001, 9'000, Where::Own}, {700'002, 8'000, Where::Common}});
  CHECK(alike.ask.shorter().number == 0);
  none.open();
  none.answer({});
  CHECK(none.ask.state() == State::None);
  CHECK(none.ask.longest().number == 0);
  CHECK(none.process.ends == 1);
}

TEST_CASE("a reader that stops is started once more, one that can't answer is not, and nothing waits for ever") {
  Rig r;
  r.open();
  r.process.open = false;  // it is gone
  r.step();
  CHECK(r.ask.state() == State::Asking);
  r.step(SilentAsk::kAgainMs - 1);
  CHECK(r.process.starts == 1);  // not at once
  r.step(1);
  CHECK(r.process.starts == 2);
  r.process.ready("9.9.9");
  r.step();
  CHECK(r.question().voice == 4'000'100);  // asked again, of the second one
  r.answer({{700'001, 9'000, Where::Own}});
  CHECK(r.ask.state() == State::Found);
  CHECK(r.ask.starts() == 2);

  Rig twice;
  twice.open();
  twice.step(SilentAsk::kAnswerMs);
  twice.step(1'100);
  CHECK(twice.process.starts == 2);
  twice.step(SilentAsk::kOpenMs);
  CHECK(twice.ask.state() == State::Failed);
  CHECK(twice.ask.why() == "no_answer");

  Rig other;  // of another build
  other.ask.want(4'000'100);
  other.step();
  other.process.ready("1.1.1");
  other.step();
  CHECK(other.ask.state() == State::Failed);
  CHECK(other.ask.why() == "release");
  CHECK(other.process.starts == 1);

  Rig missing;
  missing.process.started = ReaderProcess::Started::NoProgram;
  missing.ask.want(4'000'100);
  missing.step();
  CHECK(missing.ask.state() == State::Failed);
  CHECK(missing.ask.why() == "no_program");

  Rig fault;
  fault.open();
  msg::Fault f;
  f.id = fault.question().id;
  f.why = msg::Outcome::Busy;
  fault.process.say(f);
  fault.step();
  CHECK(fault.ask.state() == State::Failed);
  CHECK(fault.ask.why() == msg::to_string(msg::Outcome::Busy));

  Rig left;
  left.open();
  left.ask.close(left.now);
  CHECK(left.ask.state() == State::Failed);
  CHECK(left.process.ends == 1);
}
