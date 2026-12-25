// The game's own side of the reader of talk scripts (O267; talk_scripts.hpp): when the process is started, ended and
// given up, what it is asked, and what is made of its answers, of its silence and of nonsense, with a process of the
// test's own. Every number is invented.
#include <doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "en/shell/talk_scripts.hpp"

using namespace en::shell;
namespace msg = en::dk::messages;
using What = TalkScripts::Note::What;
using Of = msg::LinesFound::Of;
using Why = msg::LinesFound::Why;

namespace {

constexpr const char* kGame = "C:\\Games\\Somewhere\\eldenring.exe";

class Scripted final : public ReaderProcess {
 public:
  Started started = Started::Yes;
  bool takes = true, open = true;
  std::optional<std::uint32_t> code;
  int starts = 0, ends = 0;
  std::vector<msg::Question> asked;
  std::string to_come;

  Started start() override {
    ++starts;
    open = true;
    to_come.clear();
    return started;
  }
  bool give(std::string_view bytes) override {
    if (!takes) return false;
    std::array<char, msg::kLengthsBytes> begin{};
    REQUIRE(bytes.size() >= begin.size());
    std::copy_n(bytes.begin(), begin.size(), begin.begin());
    const auto lengths = msg::question_lengths(begin);
    REQUIRE(lengths.has_value());
    auto question = msg::read_question(bytes.substr(begin.size(), lengths->head),
                                       bytes.substr(begin.size() + lengths->head, lengths->body));
    REQUIRE(question.has_value());  // the reader would take it
    asked.push_back(std::move(*question));
    return true;
  }
  bool take(std::string& into) override {
    into += std::exchange(to_come, {});
    return open;
  }
  std::optional<std::uint32_t> end() override {
    ++ends;
    return code;
  }
  void say(const msg::Answer& a) { to_come += msg::bytes_of(a); }
};

struct Rig {
  Scripted process;
  TalkScripts scripts{process, "9.9.9", kGame};
  std::uint64_t now = 1'000'000;

  void step(std::uint64_t ms = 100, bool wanted = true) {
    now += ms;
    scripts.step(wanted, now);
  }
  void ready(const char* label = "9.9.9") {
    msg::Ready r;
    r.label = label;
    r.oodle = msg::Outcome::Ok;
    process.say(r);
  }
  void opened() {
    step();
    ready();
    step();
    REQUIRE(scripts.open());
    (void)scripts.take_notes();
  }
  std::vector<std::pair<What, std::string>> notes() {
    std::vector<std::pair<What, std::string>> out;
    for (const auto& n : scripts.take_notes()) out.emplace_back(n.what, n.how);
    return out;
  }
};

using Notes = std::vector<std::pair<What, std::string>>;

TalkQuestion question(std::uint32_t ref = 7) {
  return {ref, {11'000'700, 0x0B0A0000, 81100}, {{7040, true}, {7001, false}, {7002, true}, {7040, true}}, {1, 2}};
}

msg::LinesFound found(std::uint32_t id, Why why = Why::Choice) {
  msg::LinesFound f;
  f.id = id;
  f.of = Of::Talk;
  f.talk = 123;
  f.lines = {100, 101};
  f.why = why;
  if (why == Why::Asks || why == Why::Flag) f.asks = 15;
  if (why == Why::Choice) f.behind = {{1, 50, Why::Over, std::nullopt, {110}}, {-2, std::nullopt, Why::Waits, std::nullopt, {}}};
  return f;
}

}  // namespace

TEST_CASE("talk scripts: the reader runs while it is wanted, and is asked one question at a time") {
  Rig r;
  r.step(100, false);
  CHECK(r.process.starts == 0);
  r.step();
  CHECK(r.process.starts == 1);
  REQUIRE(r.process.asked.size() == 1);
  CHECK(r.process.asked[0] == msg::Question{msg::Open{kGame}});
  r.scripts.ask(question());
  r.step();
  CHECK(r.process.asked.size() == 1);  // not before it is open
  r.ready();
  r.step();
  CHECK(r.scripts.open());
  REQUIRE(r.process.asked.size() == 2);
  msg::Lines q;
  q.id = 1;
  q.map = 0x0B0A0000;
  q.entity = 11'000'700;
  q.row = 81100;
  q.on = {7002, 7040};
  q.off = {7001};
  q.chosen = {1, 2};
  CHECK(r.process.asked[1] == msg::Question{q});
  // Two more wants while it works: the newest alone waits.
  r.scripts.ask(question(8));
  r.scripts.ask(question(9));
  r.step();
  CHECK(r.process.asked.size() == 2);
  r.process.say(found(1));
  r.step(30);
  auto heard = r.scripts.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 7);
  REQUIRE(heard[0].road);
  CHECK(heard[0].road->known);
  CHECK(heard[0].road->lines == std::vector<std::uint32_t>{100, 101});
  REQUIRE(heard[0].road->answers.size() == 2);
  CHECK(heard[0].road->answers[0].answer == 1);
  CHECK(heard[0].road->answers[0].text == 50);
  CHECK(heard[0].road->answers[0].lines == std::vector<std::uint32_t>{110});
  CHECK(heard[0].road->answers[1].answer == -2);
  CHECK_FALSE(heard[0].road->answers[1].text);
  r.step(TalkScripts::kBetweenMs - 1);
  CHECK(r.process.asked.size() == 2);  // never two at once
  r.step(1);
  REQUIRE(r.process.asked.size() == 3);
  CHECK(msg::id_of(r.process.asked[2]) == 2);
  r.process.say(found(2));
  r.step();
  heard = r.scripts.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK(heard[0].ref == 9);
  CHECK(r.notes() == Notes{{What::Started, "ok"}, {What::Opened, "ok"}, {What::Road, "choice"}, {What::Road, "choice"}});
  // Not wanted: it ends, and begins anew when it is, as often as that goes.
  for (int i = 0; i < 5; ++i) {
    r.step(100, false);
    CHECK_FALSE(r.scripts.runs());
    r.opened();
  }
  CHECK(r.process.starts == 6);
}

TEST_CASE("talk scripts: what the halt says of the road") {
  Rig r;
  r.opened();
  std::uint32_t id = 0;
  const auto tell = [&](msg::LinesFound f) {
    r.scripts.ask(question());
    r.step();
    f.id = ++id;
    r.process.say(f);
    r.step();
    const auto heard = r.scripts.take_heard();
    REQUIRE(heard.size() == 1);
    REQUIRE(heard[0].road);
    return *heard[0].road;
  };
  for (const Why why : {Why::Over, Why::Again, Why::Round, Why::Waits, Why::Choice}) CHECK(tell(found(0, why)).known);
  for (const Why why : {Why::Asks, Why::Flag, Why::Unclear, Why::Odd, Why::TooLong}) {
    const TalkRoad road = tell(found(0, why));
    CHECK_FALSE(road.known);
    CHECK(road.lines.size() == 2);  // what was said up to there holds
  }
  auto notes = r.scripts.take_notes();
  REQUIRE(notes.size() == 10);
  CHECK(notes[5].how == "asks");
  CHECK(notes[5].asks == 15);
  CHECK(notes[6].how == "flag");
  CHECK_FALSE(notes[6].asks);  // a flag's number is the game's
  for (const Of of : {Of::Unknown, Of::Silent}) {
    msg::LinesFound f;
    f.of = of;
    const TalkRoad road = tell(f);
    CHECK_FALSE(road.known);
    CHECK(road.lines.empty());
  }
  CHECK(r.notes() == Notes{{What::Road, "nobody"}, {What::Road, "silent"}});
  msg::LinesFound f = found(0, Why::Flag);
  f.needs = {7001, 7003};
  f.more = true;
  CHECK(tell(f).needs == std::vector<std::uint32_t>{7001, 7003});
  notes = r.scripts.take_notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].needs == 2);
  CHECK(notes[0].more);
}

TEST_CASE("talk scripts: a question that the reader would refuse is never sent, and one it can't answer is answered") {
  Rig r;
  r.opened();
  std::vector<TalkQuestion> bad(5, question());
  bad[0].whose.map = 0;
  bad[1].whose = {0, 0x0B0A0000, 0};
  bad[2].chosen = {std::int64_t{1} << 40};
  bad[3].chosen.assign(17, 1);
  bad[4].flags.clear();
  for (std::uint32_t i = 1; i <= 513; ++i) bad[4].flags.emplace_back(i, true);
  for (std::size_t i = 0; i < bad.size(); ++i) {
    CAPTURE(i);
    r.scripts.ask(bad[i]);
    r.step();
    const auto heard = r.scripts.take_heard();
    REQUIRE(heard.size() == 1);
    CHECK_FALSE(heard[0].road);
  }
  CHECK(r.process.asked.size() == 1);
  CHECK(r.scripts.open());
  // This version of the reader knows no answer yet.
  r.scripts.ask(question());
  r.step();
  msg::Fault f;
  f.id = msg::id_of(r.process.asked.back());
  f.why = msg::Outcome::Unsupported;
  r.process.say(f);
  r.step();
  const auto heard = r.scripts.take_heard();
  REQUIRE(heard.size() == 1);
  CHECK_FALSE(heard[0].road);
  CHECK(r.notes() == Notes{{What::Road, "unsupported"}});
  CHECK(r.scripts.open());
}

TEST_CASE("talk scripts: a reader that stops is started again a few times, and one that can't work never") {
  Rig r;
  SUBCASE("it ends by itself, says nothing, says nonsense or answers another question") {
    for (std::uint32_t i = 0; i < TalkScripts::kMostStarts; ++i) {
      CAPTURE(i);
      r.opened();
      r.scripts.ask(question());
      r.step();
      std::string why;
      if (i == 0) {
        r.process.open = false;
        r.process.code = 5;
        why = "ended";
      } else if (i == 1) {
        r.now += TalkScripts::kAnswerMs;
        why = "no_answer";
      } else {
        r.process.say(found(99));
        why = "broken";
      }
      r.step();
      const auto heard = r.scripts.take_heard();
      REQUIRE(heard.size() == 1);
      CHECK_FALSE(heard[0].road);
      CHECK(r.notes() == Notes{{What::Stopped, why}});
      // Until it runs again, whoever asks is told so at once.
      r.scripts.ask(question());
      r.step();
      CHECK(r.scripts.take_heard().size() == 1);
      CHECK(r.process.starts == static_cast<int>(i + 1));
      r.now += TalkScripts::kAgainMs;
    }
    r.step();
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == static_cast<int>(TalkScripts::kMostStarts));
  }
  SUBCASE("there is no such program") {
    r.process.started = ReaderProcess::Started::NoProgram;
    r.step();
    CHECK(r.notes() == Notes{{What::Stopped, "no_program"}});
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == 1);
  }
  SUBCASE("it is another build's") {
    r.step();
    r.ready("9.9.8");
    r.step();
    CHECK(r.notes() == Notes{{What::Started, "ok"}, {What::Stopped, "release"}});
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == 1);
  }
  SUBCASE("it can't read the game") {
    r.step();
    r.process.say(msg::Fault{0, msg::Outcome::NoKey});
    r.step();
    CHECK(r.notes().back() == std::pair<What, std::string>{What::Stopped, "no_key"});
    r.step(10 * TalkScripts::kAgainMs);
    CHECK(r.process.starts == 1);
  }
  SUBCASE("the game is still being written") {
    r.step();
    r.process.say(msg::Fault{0, msg::Outcome::Busy});
    r.step();
    r.step(TalkScripts::kAgainMs);
    CHECK(r.process.starts == 2);
  }
}
