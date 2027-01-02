// The tester's answers and a package's list of steps (answers.hpp).
#include <doctest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "en/launcher/answers.hpp"
#include "en/launcher/notes.hpp"
#include "en/proto/watch.hpp"

using namespace en::launcher;
namespace w = en::proto::watch;

namespace {

constexpr const char* kList =
    "schema = 1\n"
    "id = \"play-9\"\n"
    "what = \"talk of the same thing twice\"\n"
    "[[step]]\n"
    "title = \"Ask the smith about his work\"\n"
    "where = \"the great hall, beside the fire\"\n"
    "do = \"Ask him twice, a minute apart.\"\n"
    "should = \"He does not say the same again.\"\n"
    "minutes = 2\n"
    "[[step]]\n"
    "title = \"Wait beside him\"\n"
    "wait = 30\n"
    "[[step]]\n"
    "title = \"Leave\"\n"
    "do = \"Walk away.\"\n"
    "button = \"I left\"\n"
    "minutes = 1\n";

en::gal::job::StepsFile list_of(const char* text) {
  auto r = en::gal::job::read_steps(text);
  REQUIRE(r);
  return std::move(*r);
}

}  // namespace

TEST_CASE("answers: a package's steps become the panel's: where, what to do, what should happen, how long") {
  const std::vector<Task> tasks = steps_tasks(list_of(kList));
  REQUIRE(tasks.size() == 4);
  CHECK(tasks[0].kind == TaskKind::Do);
  CHECK(tasks[0].mark);
  CHECK(tasks[0].button == "As expected");
  CHECK(tasks[0].detail ==
        "Where: the great hall, beside the fire\nAsk him twice, a minute apart.\n"
        "What should happen: He does not say the same again.\nAbout 2 minutes.");
  CHECK(tasks[1].kind == TaskKind::Wait);
  CHECK(tasks[1].seconds == 30);
  CHECK_FALSE(tasks[1].mark);
  CHECK(tasks[1].detail.empty());
  CHECK(tasks[2].button == "I left");
  CHECK(tasks[2].detail == "Walk away.\nAbout 1 minute.");
  CHECK(tasks[3].kind == TaskKind::End);
  CHECK(tasks[3].title == "That was all");
  const auto own = steps_tasks(list_of((std::string(kList) + "[end]\ntitle = \"Quit\"\ndetail = \"Send the logs.\"\n").c_str()));
  CHECK(own[3].title == "Quit");
  CHECK(own[3].detail == "Send the logs.");
}

TEST_CASE("answers: a list that cannot be read leaves one row that says so, and nothing to answer") {
  TaskList list(steps_tasks(unread_list()));
  list.start(0);
  const auto rows = list.rows(5000);
  REQUIRE(rows.size() == 1);
  CHECK(panel_title(rows) == "EldenNet: the steps");
  CHECK(rows[0].title == "The list of steps can't be read");
  CHECK(row_text(rows[0]).find("The game runs as usual") != std::string::npos);
  MoreKeys keys;
  keys.answers = keys.wrong_key = keys.skip_key = true;
  CHECK(more_buttons(keys, rows).empty());
  CHECK(button_text(rows[0], true).empty());
}

TEST_CASE("answers: each step ends with the tester's word, and the panel shows one step's text at a time") {
  TaskList list(steps_tasks(list_of(kList)));
  list.start(0);
  auto rows = list.rows(1000);
  CHECK(panel_title(rows) == "EldenNet: step 1 of 4");
  CHECK(row_text(rows[0]).rfind("Where: ", 0) == 0);
  CHECK(row_text(rows[2]).empty());  // a later step has its title alone
  MoreKeys keys;
  CHECK(more_buttons(keys, rows).empty());  // a run that takes no answers has none of the small buttons
  keys.answers = keys.wrong_key = keys.skip_key = true;
  auto more = more_buttons(keys, rows);
  REQUIRE(more.size() == 2);
  CHECK(more[0].text == "Went wrong (F10)");
  CHECK(more[1].text == "Skip (F8)");
  keys.wrong_end = true;  // a job that only reads
  CHECK(more_buttons(keys, rows)[0].text == "Went wrong (End)");
  keys.wrong_key = false;
  CHECK(more_buttons(keys, rows)[0].text == "Went wrong");
  keys.wrong_key = true;
  keys.wrong_end = false;
  keys.skip_key = false;  // another program has the key: the click is left
  keys.picture = keys.picture_key = true;
  more = more_buttons(keys, rows);
  REQUIRE(more.size() == 3);
  CHECK(more[1].text == "Skip");
  CHECK(more[2].text == "Picture (F9)");

  CHECK(list.confirm(61'500, Answer::Wrong).changed);
  rows = list.rows(62'000);
  CHECK(rows[0].answer == Answer::Wrong);
  CHECK(row_text(rows[0]) == "Went wrong.");
  more = more_buttons(keys, rows);  // a wait is nobody's to answer; a picture always is
  REQUIRE(more.size() == 1);
  CHECK(more[0].what == More::Picture);
  CHECK_FALSE(list.confirm(62'000, Answer::Skipped).changed);
  CHECK(list.tick(91'500).changed);
  CHECK(list.confirm(92'000, Answer::Skipped).changed);
  rows = list.rows(93'000);
  CHECK(rows[1].answer == Answer::None);
  CHECK(row_text(rows[1]).empty());
  CHECK(row_text(rows[2]) == "Skipped.");
  CHECK(panel_title(rows) == "EldenNet: step 4 of 4");
  CHECK(list.end(94'000).changed);
  CHECK(panel_title(list.rows(94'000)) == "EldenNet: every step is done");
  CHECK(panel_title({}) == "EldenNet: the steps");
}

TEST_CASE("answers: the panel's words for the game's own picture name each key that is ours, and nothing to click") {
  namespace st = en::proto::steps;
  TaskList list(steps_tasks(list_of(kList)));
  list.start(1000);
  MoreKeys more;
  more.answers = more.wrong_key = more.picture = more.picture_key = true;  // F8 is another program's
  st::View v = steps_view(list.rows(13'000), "", true, more, "To write a note: press Scroll Lock.");
  CHECK(v.heading == "EldenNet: step 1 of 4");
  REQUIRE(v.rows.size() == 4);
  CHECK(v.rows[0].sign == st::Sign::Now);
  CHECK(v.rows[0].timer == "0:12");
  CHECK(v.rows[1].sign == st::Sign::Later);
  CHECK(v.words == std::vector<std::string>{"Where: the great hall, beside the fire", "Ask him twice, a minute apart.",
                                            "What should happen: He does not say the same again.", "About 2 minutes."});
  // Over the menu: what to do and what should happen; where it is and how long it takes were read before.
  CHECK(v.brief == "Ask him twice, a minute apart. What should happen: He does not say the same again.");
  CHECK(v.keys == std::vector<std::string>{"As expected: Pause", "Went wrong: F10", "Picture: F9"});
  more.wrong_end = true;
  CHECK(steps_view(list.rows(13'000), "", true, more, "").keys[1] == "Went wrong: End");
  more.wrong_end = false;
  CHECK(st::from_text(st::to_text(v)) == v);
  // Answered as wrong: a wait follows, which no key but the picture's is for.
  CHECK(list.confirm(20'000, Answer::Wrong).changed);
  v = steps_view(list.rows(21'000), "", true, more, "");
  CHECK(v.rows[0].sign == st::Sign::Wrong);
  CHECK(v.rows[1].sign == st::Sign::Now);
  CHECK(v.keys == std::vector<std::string>{"Picture: F9"});
  CHECK(v.words.empty());
  // Without the Pause key only the panel's button confirms: the picture gets nothing, and the panel stays.
  CHECK(steps_view(list.rows(21'000), "", false, more, "").empty());
  CHECK(steps_view({}, "", true, more, "").empty());
  // The key that moves the list is told where it is ours, and what the round gathered stands at each step.
  more.move_key = true;
  std::vector<TaskRow> rows = list.rows(21'000);
  rows[0].gathered = en::proto::watch::kGathered;
  v = steps_view(rows, "", true, more, "");
  CHECK(v.keys == std::vector<std::string>{"Picture: F9", "Move this list: F7"});
  CHECK(v.rows[0].said == gathered_text(rows[0]));
  CHECK_FALSE(v.rows[0].said.empty());
  CHECK(v.rows[1].said.empty());
}

TEST_CASE("answers: once nothing is left but to close the game, F7 packs the run's files and moves the list no longer") {
  namespace st = en::proto::steps;
  TaskList list(steps_tasks(list_of(kList)));
  list.start(0);
  MoreKeys more;
  more.answers = more.wrong_key = more.skip_key = more.move_key = more.packs = more.pack_key = true;
  const auto packs = [&](const std::vector<TaskRow>& rows) {
    return std::ranges::count_if(more_buttons(more, rows), [](const MoreButton& b) { return b.what == More::Pack; });
  };
  const std::string moves = "Move this list: F7", pack = "Pack your files for sending: F7";
  for (int step = 0; step < 3; ++step) {  // a step of theirs, a wait and another step
    const auto rows = list.rows(1000);
    CHECK_FALSE(at_end(rows));
    CHECK(packs(rows) == 0);
    const st::View v = steps_view(rows, "", true, more, "");
    CHECK(std::ranges::count(v.keys, moves) == 1);
    CHECK(std::ranges::count(v.keys, pack) == 0);
    if (!list.confirm(1000).changed) CHECK(list.tick(100'000'000).changed);
  }
  auto rows = list.rows(100'001'000);
  CHECK(at_end(rows));
  auto buttons = more_buttons(more, rows);
  REQUIRE(buttons.size() == 1);
  CHECK(buttons[0].what == More::Pack);
  CHECK(buttons[0].text == "Pack for sending (F7)");
  CHECK(steps_view(rows, "", true, more, "").keys == std::vector<std::string>{pack});
  more.pack_key = false;  // another program has F7: the click in the panel is left, and the picture names no key
  CHECK(more_buttons(more, rows)[0].text == "Pack for sending");
  CHECK(std::ranges::count(steps_view(rows, "", true, more, "").keys, pack) == 0);
  more.pack_key = more.pack_asked = true;  // asked once: neither is offered again
  CHECK(more_buttons(more, rows).empty());
  CHECK(steps_view(rows, std::string(kPackAsked), true, more, "").keys.empty());
  CHECK(steps_view(rows, std::string(kPackAsked), true, more, "").foot == kPackAsked);
  more.pack_asked = more.packs = false;  // a list whose files nobody packs: F7 moves it to the very end
  CHECK(steps_view(rows, "", true, more, "").keys == std::vector<std::string>{moves});
  CHECK(more_buttons(more, rows).empty());
  CHECK(list.end(100'002'000).changed);
  CHECK(at_end(list.rows(100'002'000)));
  CHECK_FALSE(at_end({}));
}

TEST_CASE("answers: what the round gathered stands beside the tester's word; a skipped step is not asked about") {
  TaskList list({{TaskKind::Do, "A", "a", 0, true, "Done"},
                 {TaskKind::Do, "B", "b", 0, true, "Done"},
                 {TaskKind::Do, "C", "c", 0, true, "Done"}});
  list.start(0);
  CHECK(list.confirm(1000, Answer::Wrong).mark);
  CHECK(list.confirm(2000, Answer::Skipped).mark);  // the round counts its marks: a skipped step leaves its own
  CHECK(list.confirm(3000).mark);
  std::uint32_t word = w::with_gathered(0, 1, w::kNotGathered);
  word = w::with_gathered(word, 2, w::kNotGathered);
  word = w::with_gathered(word, 3, w::kGathered);
  list.set_gathered(word);
  const auto rows = list.rows(4000);
  CHECK(row_text(rows[0]) == "Went wrong. Not gathered.");
  CHECK(row_text(rows[1]) == "Skipped.");
  CHECK(row_text(rows[2]) == "Got it.");
  CHECK(rows[2].answer == Answer::AsExpected);
  CHECK(gathered_footer(rows).rfind("Task 1 was not gathered", 0) == 0);

  NoteBook book;
  CHECK(book.judged(rows));
  CHECK(book.waiting() == 1);
  CHECK(book.asking() == 1);
  // Written about as it went wrong, before the round judged it: never asked about again.
  NoteBook told;
  Note note;
  note.during = note.about = 1;
  note.words = "he was not there";
  CHECK(told.keep(note));
  CHECK_FALSE(told.judged(rows));
  CHECK(told.waiting() == 0);
  CHECK(note_heading(3, true).rfind("Step 3 went wrong. ", 0) == 0);
}

TEST_CASE("answers: the file's lines are one JSON object each, in the order the steps ended") {
  TaskList list(steps_tasks(list_of(kList)));
  list.start(0);
  (void)list.confirm(5'400, Answer::Wrong);
  const auto rows = list.rows(6000);
  const std::string text = answers_begin_line("play-9", 4, 12) + answer_line(rows[0], 1, 4, "key", 5412) +
                           answers_end_line(1, 4, true, 6012);
  std::vector<nlohmann::json> lines;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t end = text.find('\n', at);
    REQUIRE(end != std::string::npos);
    lines.push_back(nlohmann::json::parse(text.substr(at, end - at)));
    at = end + 1;
  }
  REQUIRE(lines.size() == 3);
  CHECK(lines[0] == nlohmann::json{{"schema", 1}, {"list", "play-9"}, {"steps", 4}, {"t", 12}});
  CHECK(lines[1] == nlohmann::json{{"step", 1}, {"of", 4}, {"title", "Ask the smith about his work"},
                                   {"answer", "wrong"}, {"by", "key"}, {"t", 5412}, {"took_s", 5}});
  CHECK(lines[2] == nlohmann::json{{"end", "crash"}, {"done", 1}, {"of", 4}, {"t", 6012}});
  // A step of the trials says what became of its save (O268), and no other step says a word of one.
  CHECK_FALSE(lines[1].contains("save"));
  CHECK(nlohmann::json::parse(answer_line(rows[0], 1, 4, "key", 1, "not the same"))["save"] == "not the same");
}

TEST_CASE("answers: a list left with steps to do goes on where its last start stood") {
  const auto file = list_of(kList);
  const auto run = [&](const ListStart& start, const std::vector<Answer>& said) {
    TaskList list(steps_tasks(file));
    list.go_on(start.before);
    list.start(0);
    std::string text = answers_begin_line("play-9", list.size(), 1, start);
    for (const Answer a : said) {
      const std::size_t at = list.current();
      if (list.rows(100)[at].kind == TaskKind::Wait) {
        REQUIRE(list.tick(40'000).changed);
      } else {
        REQUIRE(list.confirm(200, a).changed);
      }
      text += answer_line(list.rows(300)[at], at + 1, list.size(), "key", 300);
    }
    return text;
  };
  const std::vector<Answer> none, first{Answer::Wrong}, two{Answer::Wrong, Answer::None};
  const std::string one = run({"sum", {}}, {Answer::Wrong});
  CHECK(answers_so_far(one, "sum", 3) == first);
  CHECK(answers_so_far(one + answers_end_line(1, 4, true, 9), "sum", 3) == first);
  CHECK(answers_so_far(one + "{\"step\":2,\"of\":4,\"ti", "sum", 3) == first);  // cut short by the crash
  CHECK(answers_so_far(one, "other", 3) == none);                                  // the list was changed since
  // A start that goes on carries what came before it, so the one after needs the last file alone.
  const std::string next = run({"sum", first}, {Answer::None});
  CHECK(nlohmann::json::parse(next.substr(0, next.find('\n')))["before"] == nlohmann::json{"wrong"});
  CHECK(answers_so_far(next, "sum", 3) == two);
  CHECK(answers_so_far(run({"sum", two}, {}), "sum", 3) == two);
  CHECK(answers_so_far(run({"sum", two}, {Answer::Skipped}), "sum", 3) == none);  // all done: from the first again
  for (const char* bad : {"", "\n", "[]", "{}", "{\"sum\":1}", "{\"sum\":\"sum\"}", "{\"sum\":\"sum\",\"before\":[3]}",
                          "{\"sum\":\"sum\",\"before\":[\"no\"]}"}) {
    CAPTURE(bad);
    CHECK(answers_so_far(bad, "sum", 3) == none);
  }
  CHECK(answers_so_far(one + "{\"step\":3,\"answer\":\"expected\"}\n", "sum", 3) == first);  // no step is jumped over
  // The panel of the start that goes on: the earlier steps stand done, with no time of theirs.
  TaskList list(steps_tasks(file));
  list.go_on(two);
  list.start(0);
  const auto rows = list.rows(500);
  CHECK(panel_title(rows) == "EldenNet: step 3 of 4");
  CHECK(row_text(rows[0]) == "Went wrong.");
  CHECK(timer_text(rows[0]).empty());
  CHECK(list.confirm(5000).changed);
  CHECK(timer_text(list.rows(6000)[2]) == "0:05");
}

TEST_CASE("answers: the tests' hand takes its own form and nothing else") {
  const auto h = parse_answer_hook("2=wrong|3=skip|12=picture");
  REQUIRE(h.size() == 3);
  CHECK(h[0].step == 2);
  CHECK(h[0].what == More::Wrong);
  CHECK(h[1].what == More::Skip);
  CHECK(h[2].step == 12);
  CHECK(h[2].what == More::Picture);
  for (const char* bad : {"", "2", "=wrong", "0=wrong", "x=skip", "123=skip", "2=other", "2=wrong|3"}) {
    CAPTURE(bad);
    CHECK(parse_answer_hook(bad).empty());
  }
}
