// A job file's questions and their answers (jobcheck.hpp).
#include <doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "en/shell/jobcheck.hpp"

using namespace en::shell;
namespace job = en::gal::job;
namespace w = en::proto::watch;

namespace {

job::JobFile file(const std::string& steps, const std::string& seek = "") {
  auto f = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n" + seek +
                         "[[watch]]\nobject = \"menus\"\nspan = 0x40\n[[watch]]\nobject = \"hud\"\nspan = 0x40\n" + steps);
  REQUIRE(f.has_value());
  return std::move(*f);
}
std::string press(const std::string& expect) {
  return "[[step]]\ndo = \"Do it\"\ndetail = \"Then press.\"\nbutton = \"Done\"\n" +
         (expect.empty() ? "" : "expect = [" + expect + "]\n");
}
std::string wait(int s, bool mark = false) {
  return "[[step]]\nwait = " + std::to_string(s) + "\ntitle = \"Stand still\"\n" + (mark ? "mark = true\n" : "");
}

}  // namespace

TEST_CASE("job check: the round takes only the file the launcher named, by the same reader") {
  const std::string good = "schema = 1\nid = \"t\"\nwhat = \"a test\"\n" + press("");
  w::Job told;
  told.id = "t";
  told.sum = w::job_sum(good);
  const JobCopy copy = take_job(good, told);
  REQUIRE(copy.job.has_value());
  CHECK(std::string(copy.why) == "none");
  CHECK(copy.job->marks() == 1);
  const auto why = [](const std::optional<std::string>& text, const w::Job& t) {
    const JobCopy c = take_job(text, t);
    CHECK_FALSE(c.job.has_value());
    return std::string(c.why);
  };
  CHECK(why(std::nullopt, told) == "file");
  CHECK(why(good + "\n", told) == "sum");
  CHECK(why(good, w::Job{}) == "id");
  w::Job other = told;
  other.id = "u";
  CHECK(why(good, other) == "id");
  other.id = "../t";
  CHECK(why(good, other) == "id");
  // Named rightly and refused by the reader all the same: a file the launcher would have refused starts nothing here.
  const auto refused = [&](const std::string& text) {
    w::Job t = told;
    t.sum = w::job_sum(text);
    return why(text, t);
  };
  CHECK(refused(good + "address = 1\n") == "refused");
  CHECK(refused(good + "[[watch]]\nobject = \"stack\"\nspan = 0x40\n") == "refused");
  const std::string sheet = good + "[[watch]]\nobject = \"sheet\"\nspan = 0x40\n";
  CHECK(refused(sheet) == "refused");  // without the owner's word in the block
  w::Job word = told;
  word.sheet = true;
  word.sum = w::job_sum(sheet);
  CHECK(take_job(sheet, word).job.has_value());
}

TEST_CASE("job check: a trial's step runs from the end of the one before it to its own end (O268)") {
  const std::string trial = "trial = \"look\"\n", row = "trial = \"row\"\nsave = \"changed\"\n";
  const std::string text = "schema = 1\nid = \"t\"\nwhat = \"a test\"\n" + press("") + "save = \"first\"\n" + wait(15) +
                           wait(10) + trial + wait(5) + press("") + press("") + row;
  w::Job told;
  told.id = "t";
  told.sum = w::job_sum(text);
  CHECK(std::string_view(take_job(text, told).why) == "refused");  // without the word in the block
  told.write = true;
  const JobCopy copy = take_job(text, told);
  REQUIRE(copy.job.has_value());
  const std::vector<JobTrial> t = job_trials(*copy.job);
  REQUIRE(t.size() == 2);
  CHECK(t[0] == JobTrial{job::Trial::Look, 1, 15'000, 25'000});
  CHECK(t[1] == JobTrial{job::Trial::Row, 2, 0, kUntilPress});
}

TEST_CASE("job check: a question stays open for the waits after its step, and two seconds") {
  const auto late = job_late_ms(file(wait(20) + press("") + wait(15) + wait(5) + press("") + press("") +
                                     wait(30, true) + wait(4)));
  CHECK(late[0] == 22'000);  // the waits after it, up to the next step of the tester's
  CHECK(late[1] == 2'000);
  CHECK(late[2] == 2'000);   // a wait with a mark of its own is a step of its own
  CHECK(late[3] == 6'000);
  CHECK(late[4] == 0);
}

TEST_CASE("job check: a line and a bar count in their span, and in the one before while it is open") {
  JobSigns s;
  std::array<std::uint32_t, kJobSpans> late{};
  late[0] = 2'000;
  late[1] = 5'000;
  s.late(late);
  s.look(0, 1'000, false, false);
  CHECK(s.lines() == 0);
  s.look(0, 2'000, true, false);
  CHECK(s.lines() == 0b1);
  CHECK(s.bars() == 0);
  s.look(1, 10'000, false, false);  // the press
  s.look(1, 12'000, false, true);
  CHECK(s.bars() == 0b11);
  s.look(2, 20'000, false, false);
  s.look(2, 25'001, true, true);    // too late for the one before
  CHECK(s.lines() == 0b101);
  CHECK(s.bars() == 0b111);
  CHECK(s.blows() == 0);
  s.look(2, 26'000, false, false, true);
  CHECK(s.blows() == 0b100);
  CHECK(s.fewer() == 0);
  s.look(2, 26'500, false, false, false, true);
  CHECK(s.fewer() == 0b100);
  s.points(2, 26'600, true, false);  // a body's points are followed: the player's, then somebody's who can speak
  CHECK(s.players() == 0b100);
  CHECK(s.talkers() == 0);
  s.points(3, 40'000, false, true);
  CHECK(s.players() == 0b100);
  CHECK(s.talkers() == 0b1100);      // the press itself counts for the step before it
  CHECK(s.stages() == JobSigns::Stages{});
  s.turned(3, 40'000, 2);            // the search has come to its second stage: the first is behind it
  CHECK(s.stages() == JobSigns::Stages{0b1100, 0b1100, 0, 0, 0});
  s.turned(4, 60'000, 5);
  s.turned(4, 70'000, 5);
  CHECK(s.stages() == JobSigns::Stages{0b11100, 0b11100, 0b11000, 0b11000, 0b11000});
  s.look(40, 41'000, true, false);  // more marks than there are spans: the last, and nothing past it
  CHECK((s.lines() >> 15) == 1);
}

TEST_CASE("job check: each question by its own reading, and a step answered only when all are") {
  const job::JobFile f = file(press("\"looks\"") + press("\"looks\", \"changed:2\"") + press("\"line\"") +
                              press("\"bar\", \"changed:1\"") + press("") + press("\"struck\""));
  const std::vector<std::uint32_t> looks{4, 4, 0, 4, 4};
  std::vector<std::uint32_t> moved{0b1000, 0b0010};
  JobFacts x;
  x.looks_by = looks;
  x.moved = moved;
  x.lines = 0b0100;
  x.bars = 0b1000;
  CHECK(job_verdicts(f, x) == 0);  // no mark yet
  x.marks = 5;
  x.blows = 0b10'0000;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(f, x), mark); };
  for (std::uint32_t m = 1; m <= 5; ++m) CHECK(of(m) == w::kGathered);
  CHECK(of(6) == w::kGatherUntold);
  x.marks = 6;
  CHECK(of(6) == w::kGathered);  // someone near was struck
  x.blows = 0b01'1111;
  CHECK(of(6) == w::kNotGathered);
  x.marks = 3;
  CHECK(of(4) == w::kGatherUntold);  // not pressed yet
  x.marks = 5;
  moved[1] = 0b1101;
  CHECK(of(2) == w::kNotGathered);
  CHECK(of(3) == w::kGathered);
  x.lines = 0b1011;
  CHECK(of(3) == w::kNotGathered);
  x.bars = 0b0111;
  CHECK(of(4) == w::kNotGathered);
  x.moved = {};
  x.looks_by = {};  // no tape at all
  for (std::uint32_t m = 1; m <= 5; ++m) CHECK(of(m) == w::kNotGathered);
}

TEST_CASE("job check: a field read through the table: its own looks, and its own changes") {
  const job::JobFile f = [&] {
    auto r = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n[seek]\nfields = [\"hud.hud_state\", "
                           "\"menus.screen_state\"]\n" + press("\"field:2\"") + press("\"looks\", \"field:1\"") + press(""));
    REQUIRE(r.has_value());
    return std::move(*r);
  }();
  const std::vector<std::uint32_t> changed{0b010, 0b101}, by{9, 9, 0};
  JobFacts x;
  x.marks = 3;
  x.fields = changed;
  x.fields_by = by;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(f, x), mark); };
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kGathered);
  CHECK(of(3) == w::kNotGathered);  // no look in its span
  x.fields = {};
  x.fields_by = {};  // the reader was never made
  for (std::uint32_t m = 1; m <= 3; ++m) CHECK(of(m) == w::kNotGathered);
}

TEST_CASE("job check: what turns with the view: a stage reached counts for its step and those after it") {
  const job::JobFile f = [&] {
    auto r = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n[seek]\nturns = true\n" + press("\"turned:1\"") +
                           press("\"turned:2\"") + press("\"turned:5\""));
    REQUIRE(r.has_value());
    return std::move(*r);
  }();
  JobFacts x;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(f, x), mark); };
  x.marks = 1;
  x.open = 0b1;
  CHECK(of(1) == w::kGatherUntold);  // the search may still come to it
  x.open = 0;
  CHECK(of(1) == w::kNotGathered);
  x.stages = {0b111, 0b010, 0, 0, 0};
  x.marks = 3;
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kGathered);
  CHECK(of(3) == w::kNotGathered);
}

TEST_CASE("job check: a switch after the view: its stages come after the view's five") {
  auto r = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n[seek]\nturns = true\n[seek.marker]\nfrom = 2\nat = [1, 2, 1, 2]\n" +
                         press("\"turned:5\"") + press("\"marker:1\"") + press("\"marker:2\"") + press("\"marker:4\"") + press("\"marker:5\""));
  REQUIRE(r.has_value());
  JobSigns signs;
  JobFacts x;
  x.marks = 5;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(*r, x), mark); };
  signs.turned(1, 1000, 5);  // the view's search alone
  x.stages = signs.stages();
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kNotGathered);
  signs.turned(2, 9000, 6);
  signs.turned(3, 19000, 7);
  signs.turned(4, 29000, 9);
  x.stages = signs.stages();
  for (std::uint32_t m = 1; m <= 4; ++m) CHECK(of(m) == w::kGathered);
  CHECK(of(5) == w::kNotGathered);
  signs.turned(5, 39000, 10);
  x.stages = signs.stages();
  CHECK(of(5) == w::kGathered);
}

TEST_CASE("job check: a list's marker: its stages are told as the view's are") {
  auto r = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n[seek]\n[seek.marker]\nfrom = 2\nat = [1, 2, 3, 1]\n" + press("\"looks\"") +
                         press("\"marker:1\"") + press("\"marker:2\"") + press("\"marker:3\"") + press("\"marker:4\"") +
                         press("\"marker:5\""));
  REQUIRE(r.has_value());
  const std::vector<std::uint32_t> looks(6, 9);
  JobFacts x;
  x.looks_by = looks;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(*r, x), mark); };
  x.marks = 2;
  x.open = 0b10;
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kGatherUntold);  // the first walk may still end
  x.open = 0;
  CHECK(of(2) == w::kNotGathered);
  x.marks = 6;
  x.stages = {0b111110, 0b111100, 0b111000, 0, 0};
  for (std::uint32_t m = 2; m <= 4; ++m) CHECK(of(m) == w::kGathered);
  CHECK(of(5) == w::kNotGathered);  // the fourth line's pass was not done
  CHECK(of(6) == w::kNotGathered);
}

TEST_CASE("job check: a second marker's search: its stages come after the first's, whose unfinished ones stay so") {
  std::string text = "schema = 1\nid = \"t\"\nwhat = \"a test\"\n[[seek.marker]]\nfrom = 1\nat = [1, 2, 3, 1]\n"
                     "[[seek.marker]]\nfrom = 5\nat = [1, 2, 3, 1]\n";
  for (const char* asked : {"1", "2", "3", "4", "6", "7", "8", "9"}) text += press("\"marker:" + std::string(asked) + "\"");
  auto r = job::read_job(text);
  REQUIRE(r.has_value());
  JobSigns signs;
  JobFacts x;
  x.marks = 8;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(*r, x), mark); };
  std::array<std::uint32_t, kJobSpans> late{};
  late.fill(30'000);  // each press is followed by a wait, which counts for its step
  signs.late(late);
  signs.turned(1, 1000, 1);
  signs.turned(2, 20'000, 2);
  signs.turned(4, 60'000, 3);  // the third line's pass came too late, and the fourth's never
  signs.turned(5, 80'000, 5);  // the second search begins: none of its stages is there yet
  x.stages = signs.stages();
  for (const std::uint32_t m : {1u, 2u}) CHECK(of(m) == w::kGathered);
  for (const std::uint32_t m : {3u, 4u, 5u, 6u}) CHECK(of(m) == w::kNotGathered);
  signs.turned(5, 90'000, 6);
  signs.turned(6, 99'000, 7);
  x.stages = signs.stages();
  CHECK(of(4) == w::kNotGathered);
  for (const std::uint32_t m : {5u, 6u}) CHECK(of(m) == w::kGathered);
  CHECK(of(7) == w::kNotGathered);
}

TEST_CASE("job check: a body's points: untold while the walk may still end, then yes or no") {
  const job::JobFile f = [&] {
    auto r = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n[seek]\npoints = true\n[[watch]]\nobject = \"near\"\nspan = 0x40\n" +
                           press("\"looks\", \"points:player\"") + press("\"points:talker\"") + press("\"looks\", \"line\""));
    REQUIRE(r.has_value());
    return std::move(*r);
  }();
  const std::vector<std::uint32_t> looks{9, 9, 9};
  JobFacts x;
  x.looks_by = looks;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(f, x), mark); };
  x.marks = 1;
  x.open = 0b1;
  CHECK(of(1) == w::kGatherUntold);
  x.players = 0b1;
  CHECK(of(1) == w::kGathered);  // a yes is told at once
  x.players = 0;
  x.open = 0;
  CHECK(of(1) == w::kNotGathered);
  x.marks = 3;
  x.players = 0b111;
  x.open = 0b100;
  CHECK(of(2) == w::kNotGathered);  // the player's are not a talker's
  CHECK(of(3) == w::kNotGathered);  // no walk is asked for here: told as before
  x.talkers = 0b010;
  CHECK(of(2) == w::kGathered);
}

TEST_CASE("job check: a first press made before the reader woke is answered by its first looks, and until then by nothing") {
  // (Package 57d: the tester's press at the load came a third of a second before the reader's first look.)
  const auto job_of = [](const std::string& seek, const std::string& steps) {
    auto r = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n" + seek + steps);
    REQUIRE(r.has_value());
    return std::move(*r);
  };
  const std::string steps = press("\"looks\"") + press("\"looks\"") + press("\"looks\", \"line\"");
  const job::JobFile f = job_of("[seek]\nfields = [\"hud.hud_state\"]\n[[watch]]\nobject = \"menus\"\nspan = 0x40\n", steps);
  JobFacts x;
  const auto of = [&](std::uint32_t mark) { return w::gathered_of(job_verdicts(f, x), mark); };
  x.marks = 1;
  CHECK(of(1) == w::kGatherUntold);  // neither the tape nor the fields yet
  std::vector<std::uint32_t> tape, by;  // the facts only point at them, so each new pair is given anew
  const auto looked = [&](std::vector<std::uint32_t> of_tape, std::vector<std::uint32_t> of_fields) {
    tape = std::move(of_tape);
    by = std::move(of_fields);
    x.looks_by = tape;
    x.fields_by = by;
  };
  looked({0, 1}, {0, 0});
  CHECK(of(1) == w::kGatherUntold);  // the tape alone
  looked({0, 1}, {0, 1});
  CHECK(of(1) == w::kGathered);
  // The next press came and there was still no look: nothing reads, and the tester is told.
  looked({0, 0, 0}, {0, 0, 0});
  x.marks = 2;
  CHECK(of(1) == w::kNotGathered);
  CHECK(of(2) == w::kNotGathered);
  // Of the first press alone: a later span without a look is not answered by the one after it.
  looked({4, 0, 4}, {4, 0, 4});
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kNotGathered);
  // A first step that asks for more than looks is judged as before.
  const job::JobFile g = job_of("[[watch]]\nobject = \"menus\"\nspan = 0x40\n", press("\"looks\", \"line\""));
  x.marks = 1;
  looked({0, 5}, {});
  CHECK(w::gathered_of(job_verdicts(g, x), 1) == w::kNotGathered);
  x.lines = 1;
  CHECK(w::gathered_of(job_verdicts(g, x), 1) == w::kGathered);
}

TEST_CASE("job check: a tables job's look asks nothing of the survey, whose result is not the step's") {
  auto f = job::read_job("schema = 1\nid = \"t\"\nwhat = \"a test\"\n[seek]\ntables = true\n" + press("") +
                         press("\"line\""));
  REQUIRE(f.has_value());
  JobFacts x;
  x.marks = 2;
  x.lines = 0b10;
  CHECK(job_verdicts(*f, x) == w::with_gathered(w::with_gathered(0, 1, w::kGathered), 2, w::kGathered));
}

TEST_CASE("job check: a trial's step that changed nothing is not gathered, whatever else it read (round 69)") {
  const job::JobFile f = file(press("") + wait(10, true) + press(""));
  const std::vector<std::uint32_t> looks(4, 9);
  JobFacts facts;
  facts.marks = 3;
  facts.looks_by = looks;
  const auto of = [&](std::uint32_t mark) { return (job_verdicts(f, facts) >> (2 * (mark - 1))) & 3u; };
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kGathered);
  facts.idle = 1u << 1;  // the span after the first press, which the second mark ends
  CHECK(of(1) == w::kGathered);
  CHECK(of(2) == w::kNotGathered);
  CHECK(of(3) == w::kGathered);
}
