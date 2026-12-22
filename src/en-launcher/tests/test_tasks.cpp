// The tester's task list (tasks.hpp): the order, the timers, the key, the Marks.
#include <doctest.h>

#include "en/gal/job_file.hpp"
#include "en/launcher/tasks.hpp"
#include "en/proto/watch.hpp"
#include "job_files_text.hpp"

using namespace en::launcher;

namespace {
std::vector<Task> sample() {
  return {
      {TaskKind::Round, "wait", "the round reads", 0, false, ""},
      {TaskKind::Do, "load", "press the key in the world", 0, false, ""},
      {TaskKind::Wait, "walk", "", 30, false, ""},
      {TaskKind::Do, "act", "then press the key", 0, true, "I have done it"},
      {TaskKind::End, "quit", "", 0, false, ""},
  };
}
}  // namespace

TEST_CASE("tasks: nothing is under way before the start, and the key does nothing then") {
  TaskList list(sample());
  CHECK_FALSE(list.started());
  CHECK_FALSE(list.finished());
  CHECK_FALSE(list.confirm(1000).changed);
  CHECK_FALSE(list.tick(1000).changed);
  CHECK_FALSE(list.round_step(1000).changed);
  const auto rows = list.rows(1000);
  REQUIRE(rows.size() == 5);
  for (const TaskRow& r : rows) CHECK(r.state == TaskState::Later);
}

TEST_CASE("tasks: each kind of task is done its own way, in order, and only a marked task asks for a Mark") {
  TaskList list(sample());
  list.start(10'000);
  CHECK(list.started());
  CHECK(list.current() == 0);
  // The round's own task: the key and the clock do nothing; the round's step does.
  CHECK_FALSE(list.confirm(11'000).changed);
  CHECK_FALSE(list.tick(500'000).changed);
  auto c = list.round_step(70'000);
  CHECK(c.changed);
  CHECK_FALSE(c.mark);
  CHECK(c.task == 0);
  CHECK(list.current() == 1);
  // The tester's task: the clock and the round do nothing; the key does. No Mark for this one.
  CHECK_FALSE(list.tick(900'000).changed);
  CHECK_FALSE(list.round_step(71'000).changed);
  c = list.confirm(95'000);
  CHECK(c.changed);
  CHECK_FALSE(c.mark);
  // The wait: the key does nothing; it is done when its 30 s are up, not before.
  CHECK_FALSE(list.confirm(100'000).changed);
  CHECK_FALSE(list.tick(124'999).changed);
  c = list.tick(125'000);
  CHECK(c.changed);
  CHECK_FALSE(c.mark);
  CHECK(list.current() == 3);
  // The marked task: its confirmation asks for a Mark.
  c = list.confirm(140'000);
  CHECK(c.changed);
  CHECK(c.mark);
  CHECK(c.task == 3);
  CHECK_FALSE(list.finished());
  // The last task ends the round itself: neither the key, the clock nor the round's step does it; the watch's end
  // does.
  CHECK_FALSE(list.confirm(150'000).changed);
  CHECK_FALSE(list.tick(900'000).changed);
  CHECK_FALSE(list.round_step(150'000).changed);
  CHECK(list.current() == 4);
  c = list.end(160'000);
  CHECK(c.changed);
  CHECK_FALSE(c.mark);
  CHECK(list.finished());
  CHECK_FALSE(list.end(161'000).changed);
  CHECK_FALSE(list.confirm(161'000).changed);
}

TEST_CASE("tasks: the panel's button speaks for the task under way, and only a task of the tester's has one") {
  TaskList list(sample());
  list.start(0);
  // The round's own task: no button.
  CHECK(button_text(list.rows(1'000)[0], true).empty());
  (void)list.round_step(10'000);
  // A task of the tester's with no word of its own: "Done". Without the key, only the click.
  CHECK(button_text(list.rows(11'000)[1], true) == "Done: press Pause, or click here");
  CHECK(button_text(list.rows(11'000)[1], false) == "Done: click here");
  // A row that is not under way has no button, whatever its kind.
  CHECK(button_text(list.rows(11'000)[3], true).empty());
  (void)list.confirm(20'000);
  CHECK(button_text(list.rows(21'000)[2], true).empty());  // a wait
  (void)list.tick(50'000);
  // The task's own word.
  CHECK(button_text(list.rows(51'000)[3], true) == "I have done it: press Pause, or click here");
  (void)list.confirm(60'000);
  // The last task, which is to quit the game: nothing to press, so no button (the owner, 2026-11-22).
  const TaskRow last = list.rows(61'000)[4];
  CHECK(last.state == TaskState::Now);
  CHECK(last.kind == TaskKind::End);
  CHECK(button_text(last, true).empty());
  CHECK(button_text(last, false).empty());
  CHECK(timer_text(last) == "0:01");
}

TEST_CASE("tasks: the rows say what is done, what is under way and for how long") {
  TaskList list(sample());
  list.start(0);
  (void)list.round_step(61'000);
  (void)list.confirm(73'000);
  const auto rows = list.rows(73'000 + 12'400);
  REQUIRE(rows.size() == 5);
  CHECK(rows[0].state == TaskState::Done);
  CHECK(rows[0].elapsed_s == 61);
  CHECK(rows[1].state == TaskState::Done);
  CHECK(rows[1].elapsed_s == 12);
  CHECK(rows[2].state == TaskState::Now);
  CHECK(rows[2].elapsed_s == 12);
  CHECK(rows[2].seconds == 30);
  CHECK(rows[3].state == TaskState::Later);
  CHECK(rows[3].title == "act");
  CHECK(rows[3].detail == "then press the key");
  // The timers, as the panel shows them.
  CHECK(timer_text(rows[0]) == "1:01");
  CHECK(timer_text(rows[2]) == "0:18 left");
  CHECK(timer_text(rows[3]).empty());
  TaskRow later_wait = rows[2];
  later_wait.state = TaskState::Later;
  CHECK(timer_text(later_wait) == "0:30");
  TaskRow doing = rows[3];
  doing.state = TaskState::Now;
  doing.elapsed_s = 7;
  CHECK(timer_text(doing) == "0:07");
  // A wait past its time (the list was not ticked) reads nothing left, never a negative time.
  TaskRow over = rows[2];
  over.elapsed_s = 45;
  CHECK(timer_text(over) == "0:00 left");
  CHECK(clock_text(0) == "0:00");
  CHECK(clock_text(185) == "3:05");
  CHECK(clock_text(3660) == "61:00");
}

TEST_CASE("tasks: with a pace every wait is that long and the tester's tasks confirm themselves, Marks included") {
  TaskList list(sample());
  list.set_pace(5);
  list.start(0);
  CHECK_FALSE(list.tick(100'000).changed);  // the round's task still waits for the round
  (void)list.round_step(10'000);
  CHECK_FALSE(list.tick(14'999).changed);
  auto c = list.tick(15'000);  // "load": itself, no Mark
  CHECK(c.changed);
  CHECK_FALSE(c.mark);
  CHECK(list.rows(15'000)[2].seconds == 5);
  c = list.tick(20'000);  // the wait, five seconds
  CHECK(c.changed);
  c = list.tick(25'000);  // "act": itself, with its Mark
  CHECK(c.changed);
  CHECK(c.mark);
  CHECK(c.task == 3);
  CHECK_FALSE(list.tick(900'000).changed);  // the last task waits for the watch's end, paced or not
  CHECK(list.end(30'000).changed);
  CHECK(list.finished());
}

TEST_CASE("tasks: a pace keeps to its own schedule however late each turn of the loop comes") {
  std::vector<Task> tasks;
  for (int i = 0; i < 6; ++i) tasks.push_back({TaskKind::Wait, "wait", "", 30, true, ""});
  tasks.push_back({TaskKind::End, "quit", "", 0, false, ""});
  TaskList list(tasks);
  list.set_pace(8);
  list.start(1'000);
  // Every turn comes 130 ms after the task was due: the n-th task still ends at n paces from the start, not at
  // n paces and n lates.
  for (std::uint64_t n = 1; n <= 6; ++n) {
    const std::uint64_t due = 1'000 + n * 8'000;
    CHECK_FALSE(list.tick(due - 1).changed);
    const auto c = list.tick(due + 130);
    CHECK(c.changed);
    CHECK(c.mark);
    CHECK(c.task == n - 1);
  }
  CHECK_FALSE(list.tick(900'000).changed);  // the last task waits for the watch's end
}

TEST_CASE("tasks: a pace's milliseconds more lengthen every paced task, on the same schedule") {
  std::vector<Task> tasks;
  for (int i = 0; i < 6; ++i) tasks.push_back({i % 2 == 0 ? TaskKind::Wait : TaskKind::Do, "t", "", 30, true, ""});
  tasks.push_back({TaskKind::End, "quit", "", 0, false, ""});
  TaskList list(tasks);
  list.set_pace(8, 100);
  list.start(1'000);
  // The n-th task ends 8.1 s times n after the start, waits and the tester's tasks alike, however late the turn.
  for (std::uint64_t n = 1; n <= 6; ++n) {
    const std::uint64_t due = 1'000 + n * 8'100;
    CHECK_FALSE(list.tick(due - 1).changed);
    CHECK(list.tick(due + (n % 2 == 0 ? 0 : 190)).changed);
  }
  CHECK(list.rows(60'000).front().seconds == 8);  // the panel's figure stays the pace's whole seconds
  // No pace, no more: the milliseconds count for nothing without one.
  TaskList plain({{TaskKind::Wait, "one", "", 10, false, ""}, {TaskKind::End, "quit", "", 0, false, ""}});
  plain.set_pace(0, 100);
  plain.start(0);
  CHECK_FALSE(plain.tick(9'999).changed);
  CHECK(plain.tick(10'000).changed);
}

TEST_CASE("tasks: a paced task tells when it is due, and nothing is due without a pace or for the round's own") {
  TaskList list({{TaskKind::Round, "round", "", 0, false, ""},
                 {TaskKind::Do, "do", "", 0, true, ""},
                 {TaskKind::Wait, "wait", "", 30, true, ""},
                 {TaskKind::End, "quit", "", 0, false, ""}});
  CHECK(list.paced_due_ms() == 0);  // not started
  list.set_pace(8, 100);
  list.start(1'000);
  CHECK(list.paced_due_ms() == 0);  // the round's own task: the pace does not end it
  CHECK(list.round_step(5'000).changed);
  CHECK(list.paced_due_ms() == 13'100);
  CHECK_FALSE(list.tick(13'099).changed);
  CHECK(list.tick(13'100).changed);  // woken at its time: no lateness
  CHECK(list.paced_due_ms() == 21'200);
  CHECK(list.tick(21'205).changed);
  CHECK(list.paced_due_ms() == 0);  // the last task waits for the watch's end
  TaskList plain({{TaskKind::Wait, "one", "", 10, false, ""}, {TaskKind::End, "quit", "", 0, false, ""}});
  plain.start(0);
  CHECK(plain.paced_due_ms() == 0);  // no pace: the loop keeps its own turns
}

TEST_CASE("tasks: a pace whose turn comes more than half a pace late lets the schedule slip, with no burst") {
  std::vector<Task> tasks;
  for (int i = 0; i < 3; ++i) tasks.push_back({TaskKind::Wait, "wait", "", 30, true, ""});
  tasks.push_back({TaskKind::End, "quit", "", 0, false, ""});
  TaskList list(tasks);
  list.set_pace(8);
  list.start(0);
  CHECK(list.tick(8'000 + 4'000).changed);        // half a pace late, to the millisecond: still on schedule
  CHECK_FALSE(list.tick(15'999).changed);
  CHECK(list.tick(16'000 + 20'000).changed);      // twenty seconds late: the third counts from now
  CHECK_FALSE(list.tick(36'000 + 7'999).changed);
  CHECK(list.tick(36'000 + 8'000).changed);
}

TEST_CASE("tasks: without a pace a wait's next task counts from when the wait was seen to end") {
  TaskList list({{TaskKind::Wait, "one", "", 10, false, ""},
                 {TaskKind::Wait, "two", "", 10, false, ""},
                 {TaskKind::End, "quit", "", 0, false, ""}});
  list.start(0);
  CHECK(list.tick(10'400).changed);
  CHECK_FALSE(list.tick(20'399).changed);
  CHECK(list.tick(20'400).changed);
}

TEST_CASE("tasks: the survey's list (plan 1): one character, a stand, a look around, a kill; five marks") {
  const std::vector<Task> tasks = read_tasks(1);
  REQUIRE(tasks.size() == 7);
  CHECK(tasks[0].kind == TaskKind::Round);
  CHECK(tasks[1].kind == TaskKind::Do);    // the load: the first mark, in the world
  CHECK(tasks[2].kind == TaskKind::Wait);  // standing: marked at its end
  CHECK(tasks[3].kind == TaskKind::Wait);  // looking around: marked at its end
  CHECK(tasks[4].kind == TaskKind::Do);    // the kill
  CHECK(tasks[5].kind == TaskKind::Wait);
  CHECK(tasks[6].kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0;
  for (const Task& t : tasks) {
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) CHECK_FALSE(t.button.empty());
  }
  CHECK(marks == 5);
  CHECK(seconds == 100);
  // A plan the launcher does not know is the rounds' list, as its option refuses any other number first.
  CHECK(read_tasks(0).size() == 14);
  CHECK(read_tasks().size() == 14);
}

TEST_CASE("tasks: the sheet's list (plan 2): a stand, a ride or a run, the tester's own death; five marks") {
  const std::vector<Task> tasks = read_tasks(2);
  REQUIRE(tasks.size() == 7);
  CHECK(tasks[0].kind == TaskKind::Round);
  CHECK(tasks[1].kind == TaskKind::Do);    // the load, somewhere quiet
  CHECK(tasks[2].kind == TaskKind::Wait);  // standing, on foot
  CHECK(tasks[3].kind == TaskKind::Wait);  // the ride or the run
  CHECK(tasks[4].kind == TaskKind::Do);    // the death, confirmed once the tester is back
  CHECK(tasks[5].kind == TaskKind::Wait);
  CHECK(tasks[6].kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0;
  for (const Task& t : tasks) {
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) CHECK_FALSE(t.button.empty());
  }
  CHECK(marks == 5);
  CHECK(seconds == 100);  // no standing within sight of enemies, and little standing at all (the nineteenth's lesson)
  // A run in which the tester is attacked or killed early still counts, and the steps say so themselves.
  CHECK(tasks[4].detail.find("counts too") != std::string::npos);
  CHECK(tasks[6].detail.find("send the files") != std::string::npos);
}

TEST_CASE("tasks: the stay's list (plan 3): a stand, the tester's own death, four minutes in the world; four marks") {
  const std::vector<Task> tasks = read_tasks(3);
  REQUIRE(tasks.size() == 6);
  CHECK(tasks[0].kind == TaskKind::Round);
  CHECK(tasks[1].kind == TaskKind::Do);
  CHECK(tasks[2].kind == TaskKind::Wait);
  CHECK(tasks[3].kind == TaskKind::Do);    // the death, confirmed once the tester is back
  CHECK(tasks[4].kind == TaskKind::Wait);  // the stay
  CHECK(tasks[5].kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0;
  for (const Task& t : tasks) {
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) CHECK_FALSE(t.button.empty());
  }
  CHECK(marks == 4);
  CHECK(seconds == 260);
  CHECK(tasks[4].seconds == 240);  // a clock's minutes go round in some 156 seconds: long enough for one round and more
}

TEST_CASE("tasks: a done task says what the round gathered, and the run's own line comes once all are judged") {
  namespace w = en::proto::watch;
  TaskList list(read_tasks(2));
  list.start(0);
  const auto rows = list.rows(0);
  // The marks number the tasks that stamp one, in order: the load 1, the stand 2, the ride 3, the death 4, the
  // last stand 5; the round's own task and the quit stamp none.
  CHECK(rows[0].mark == 0);
  CHECK(rows[1].mark == 1);
  CHECK(rows[3].mark == 3);
  CHECK(rows[5].mark == 5);
  CHECK(rows[6].mark == 0);
  CHECK(gathered_footer(rows).empty());
  (void)list.round_step(1000);
  (void)list.confirm(2000);     // the load is done
  (void)list.tick(2000 + 20000);  // the stand
  std::uint32_t word = w::with_gathered(0, 1, w::kGathered);
  list.set_gathered(word);
  auto now = list.rows(25000);
  CHECK(now[1].state == TaskState::Done);
  CHECK(now[1].gathered == w::kGathered);
  CHECK(gathered_text(now[1]) == "Got it.");
  CHECK(now[2].state == TaskState::Done);
  CHECK(gathered_text(now[2]).empty());  // done, and the round has not said yet
  CHECK(gathered_text(now[3]).empty());  // under way: nothing, whatever the word holds
  CHECK(gathered_footer(now).empty());   // not every marked task is done and judged
  // All done: one task missed.
  (void)list.tick(22000 + 60000);
  (void)list.confirm(90000);
  (void)list.tick(90000 + 20000);
  word = w::with_gathered(word, 2, w::kGathered);
  word = w::with_gathered(word, 3, w::kNotGathered);
  word = w::with_gathered(word, 4, w::kGathered);
  list.set_gathered(word);
  now = list.rows(110000);
  CHECK(now[5].state == TaskState::Done);
  CHECK(gathered_footer(now).empty());  // the last stand is not judged yet
  word = w::with_gathered(word, 5, w::kGathered);
  list.set_gathered(word);
  now = list.rows(110000);
  CHECK(gathered_text(now[3]) == "Not gathered.");
  CHECK(gathered_footer(now) ==
        "Task 4 was not gathered: send the files all the same; run again only if you have the time.");
  list.set_gathered(w::with_gathered(word, 5, w::kNotGathered));
  CHECK(gathered_footer(list.rows(110000)) ==
        "Tasks 4 and 6 were not gathered: send the files all the same; run again only if you have the time.");
  list.set_gathered(w::with_gathered(word, 3, w::kGathered));
  CHECK(gathered_footer(list.rows(110000)) == "This run is usable: send it.");
  // The round could not write its report: that line comes at once and stands above every verdict.
  CHECK(gathered_footer(list.rows(110000), true).find("cannot write its report") != std::string::npos);
  CHECK(gathered_footer(rows, true).find("cannot write its report") != std::string::npos);
  // A round that judges nothing (the earlier plans) leaves the rows and the line as they were.
  TaskList old(read_tasks(1));
  old.start(0);
  CHECK(gathered_footer(old.rows(0)).empty());
}

TEST_CASE("tasks: the read-only round's list starts with the round's own task and marks each change it asks for") {
  const std::vector<Task> tasks = read_tasks();
  REQUIRE(tasks.size() == 14);
  CHECK(tasks[0].kind == TaskKind::Round);
  CHECK(tasks[1].kind == TaskKind::Wait);  // the first look at the title, before a save is loaded
  std::size_t marks = 0, waits = 0, seconds = 0, marked_waits = 0;
  for (const Task& t : tasks) {
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    if (t.mark) {
      ++marks;
      CHECK((t.kind == TaskKind::Do || t.kind == TaskKind::Wait));
      marked_waits += t.kind == TaskKind::Wait ? 1 : 0;
    }
    if (t.kind == TaskKind::Wait) {
      ++waits;
      seconds += t.seconds;
      CHECK(t.seconds >= 10);
    } else {
      CHECK(t.seconds == 0);
    }
  }
  // Eight marks. Three for the game's states (the first world, the title again, the second world); then the parts
  // watch's phases: the ends of standing, walking and standing again (marked waits), the hit and the heal.
  CHECK(marks == 8);
  CHECK(marked_waits == 3);
  CHECK(waits == 7);
  CHECK(seconds == 245);
  // The two loads are two characters: the last of the list, then the usual one, so that Continue is the usual one's.
  CHECK(tasks[2].title.find("last character") != std::string::npos);
  CHECK(tasks[6].title.find("usual character") != std::string::npos);
  // The second world's phases, in the order the parts watch counts them.
  CHECK(tasks[7].title == "Stand still");
  CHECK(tasks[7].mark);
  CHECK(tasks[7].seconds == 90);  // the character search's look comes first and may take 40 s
  CHECK(tasks[8].title == "Walk about");
  CHECK(tasks[9].title == "Stand still again");
  CHECK(tasks[10].title == "Take one hit");
  CHECK(tasks[11].title == "Heal");
  // The last task is to quit the game: it has no button and nothing confirms it.
  CHECK(tasks.back().kind == TaskKind::End);
  CHECK_FALSE(tasks.back().mark);
  CHECK(tasks.back().detail.find("nothing more to press") != std::string::npos);
  // Each task of the tester's has its own word for the button; no other kind has one.
  for (const Task& t : tasks) CHECK((t.kind == TaskKind::Do) == !t.button.empty());
}

TEST_CASE("tasks: a marked wait stamps its mark when its time is up") {
  TaskList list({{TaskKind::Wait, "stand", "d", 5, true, ""}, {TaskKind::Wait, "rest", "d", 5, false, ""},
                 {TaskKind::End, "quit", "d", 0, false, ""}});
  list.start(0);
  CHECK_FALSE(list.tick(4'000).changed);
  TaskList::Change c = list.tick(5'000);
  CHECK(c.changed);
  CHECK(c.mark);
  c = list.tick(10'000);
  CHECK(c.changed);
  CHECK_FALSE(c.mark);
}

TEST_CASE("tasks: the tour's list (plan 4): twelve marks, each a change of state the round sets against the others") {
  const std::vector<Task> tasks = read_tasks(4);
  REQUIRE(tasks.size() == 21);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, dos = 0;
  for (const Task& t : tasks) {
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    dos += t.kind == TaskKind::Do ? 1 : 0;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);  // every confirmation of the tester's is a change of state, and a mark
    }
  }
  CHECK(marks == 12);
  CHECK(marks <= en::proto::watch::kGatherMarks);  // the round's word has two bits a mark
  CHECK(dos == 10);
  CHECK(seconds == 275);
  // The marks in their order: the load, the menu open, the menu closed, the sprints' end, mounted, on foot, the
  // other grace, back, locked on, released, the death, the stay's end.
  CHECK(tasks[1].mark);
  CHECK(tasks[4].title == "Open the game's menu");
  CHECK(tasks[7].kind == TaskKind::Wait);
  CHECK(tasks[7].mark);
  CHECK(tasks[19].seconds == 120);
  CHECK(tasks[19].mark);
}

TEST_CASE("tasks: the states twice (plan 5): fifteen marks, each followed by ten seconds or more of the same state") {
  const std::vector<Task> tasks = read_tasks(5);
  REQUIRE(tasks.size() == 34);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      // What follows a confirmation, but the last: a timed task of ten seconds or more, with no mark of its own,
      // in which the state the tester confirmed still holds.
      if (i + 2 < tasks.size()) {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 10);
        CHECK_FALSE(tasks[i + 1].mark);
      }
    } else {
      CHECK_FALSE(t.mark);  // no timed task ends with a mark in this plan
    }
  }
  CHECK(marks == 15);
  CHECK(marks == en::proto::watch::kGatherMarks);  // all the round's word of verdicts holds
  CHECK(seconds == 205);
}

TEST_CASE("tasks: the menus (plan 6): fifteen marks, each followed by ten seconds or more of the same state") {
  const std::vector<Task> tasks = read_tasks(6);
  REQUIRE(tasks.size() == 32);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      // What follows a confirmation, but the last: a timed task of ten seconds or more, with no mark of its own,
      // in which the state the tester confirmed still holds.
      if (i + 2 < tasks.size()) {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 10);
        CHECK_FALSE(tasks[i + 1].mark);
      }
    } else {
      CHECK_FALSE(t.mark);  // no timed task ends with a mark in this plan
    }
  }
  CHECK(marks == 15);
  CHECK(marks == en::proto::watch::kGatherMarks);  // all the round's word of verdicts holds
  CHECK(seconds == 208);
}

TEST_CASE("tasks: the camera (plan 7): thirteen marks, the camera's four steps timed and each ending with one") {
  const std::vector<Task> tasks = read_tasks(7);
  REQUIRE(tasks.size() == 28);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      // What follows a confirmation: a timed task of ten seconds or more in which the state still holds.
      REQUIRE(i + 1 < tasks.size());
      CHECK(tasks[i + 1].kind == TaskKind::Wait);
      CHECK(tasks[i + 1].seconds >= 10);
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
      CHECK(t.title.rfind("Camera ", 0) == 0);  // the camera's steps alone end with a mark
      CHECK(t.seconds >= 10);
    }
  }
  CHECK(marks == 13);
  CHECK(marks <= en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 4);
  CHECK(seconds == 196);
}

TEST_CASE("tasks: the sets (plan 8): fifteen marks, and a timed end with a mark wherever a verdict's span ends") {
  const std::vector<Task> tasks = read_tasks(8);
  REQUIRE(tasks.size() == 24);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      CHECK(tasks[i + 1].kind == TaskKind::Wait);  // a timed task of ten seconds or more follows a confirmation
      CHECK(tasks[i + 1].seconds >= 10);
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
      CHECK(t.seconds >= 10);
    }
  }
  CHECK(marks == 15);
  CHECK(marks == en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 7);  // the camera's four, the stay beside the spirit, the stand after it, the invader's stay
  CHECK(seconds == 169);
}

TEST_CASE("tasks: the talk (plan 9): twelve marks, three talks, and each state beside a stand at its own spot") {
  const std::vector<Task> tasks = read_tasks(9);
  REQUIRE(tasks.size() == 25);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0, talks = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    talks += t.title == "Stay in the conversation" ? 1 : 0;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      CHECK(tasks[i + 1].kind == TaskKind::Wait);  // a timed task of ten seconds or more follows a confirmation
      CHECK(tasks[i + 1].seconds >= 10);
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
      CHECK(t.seconds >= 10);
      if (t.title == "Leave the conversation") {
        REQUIRE(i + 1 < tasks.size());
        CHECK(tasks[i + 1].title == "Stand still");  // the stand after a talk is a phase of its own
        CHECK_FALSE(tasks[i + 1].mark);
      }
    }
  }
  CHECK(marks == 12);
  CHECK(marks <= en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 3);  // the leave after each of the first two talks, and the invader's stay
  CHECK(talks == 3);
  CHECK(seconds == 167);
}

TEST_CASE("tasks: the voice (plan 10): fifteen marks, five talks marked where they begin and end, a spirit") {
  const std::vector<Task> tasks = read_tasks(10);
  REQUIRE(tasks.size() == 25);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0, begins = 0, ends = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      const bool end = t.button == "I can move again";
      const bool begin = t.button.find("speak") != std::string::npos;
      begins += begin ? 1 : 0;
      ends += end ? 1 : 0;
      // A talk's begin is followed by its end, with no timed task between: the lines take what they take. Every
      // other confirmation is followed by a stand of eight seconds or more.
      if (begin) {
        CHECK(tasks[i + 1].kind == TaskKind::Do);
        CHECK(tasks[i + 1].button == "I can move again");
      } else {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 8);
      }
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
    }
  }
  CHECK(marks == 15);
  CHECK(marks <= en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 1);  // the last stand's end
  CHECK(begins == 5);
  CHECK(ends == 5);
  CHECK(seconds == 87);
}

TEST_CASE("tasks: the tape (plan 11): the voice's marks again, walking to each NPC, the list closed") {
  const std::vector<Task> tasks = read_tasks(11);
  REQUIRE(tasks.size() == 25);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0, begins = 0, ends = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      const bool end = t.button == "List closed, I can move";
      const bool begin = t.button.find("speak") != std::string::npos;
      begins += begin ? 1 : 0;
      ends += end ? 1 : 0;
      // A talk's begin is followed by its end, with no timed task between: the lines take what they take. Every
      // other confirmation is followed by a stand of eight seconds or more.
      if (begin) {
        CHECK(tasks[i + 1].kind == TaskKind::Do);
        CHECK(tasks[i + 1].button == "List closed, I can move");
      } else {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 8);
      }
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
    }
  }
  CHECK(marks == 15);
  CHECK(marks <= en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 1);  // the last stand's end
  CHECK(begins == 5);
  CHECK(ends == 5);
  CHECK(seconds == 87);
  // One for one with the voice's tasks: the same kinds, marks and times, so the round's spans are the same.
  const std::vector<Task> voice = read_tasks(10);
  REQUIRE(voice.size() == tasks.size());
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    CHECK(tasks[i].kind == voice[i].kind);
    CHECK(tasks[i].mark == voice[i].mark);
    CHECK(tasks[i].seconds == voice[i].seconds);
    CHECK(tasks[i].detail.find("without walking") == std::string::npos);
    CHECK(tasks[i].detail.find("one spot") == std::string::npos);
  }
}

TEST_CASE("tasks: the narrow tape (plan 12): four talks, the smith at two edges of the picture, the spirits") {
  const std::vector<Task> tasks = read_tasks(12);
  REQUIRE(tasks.size() == 26);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0, begins = 0, ends = 0, edges = 0;
  std::vector<std::string> buttons;  // by the mark each gives
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.mark) buttons.push_back(t.button);
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.button.size() <= 30);
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      const bool end = t.button == "List closed, I can move";
      const bool begin = t.button.find("speak") != std::string::npos;
      begins += begin ? 1 : 0;
      ends += end ? 1 : 0;
      edges += t.button.find("cuts him in half") != std::string::npos ? 1 : 0;
      if (begin) {
        CHECK(tasks[i + 1].kind == TaskKind::Do);
        CHECK(tasks[i + 1].button == "List closed, I can move");
      } else {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 8);
      }
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
    }
  }
  CHECK(marks == 15);
  CHECK(marks <= en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 1);  // the last stand's end
  CHECK(begins == 4);
  CHECK(ends == 4);
  CHECK(edges == 2);
  CHECK(seconds == 95);
  // The spans the round's reader counts on: the talks' begins at the marks 2, 4, 6 and 8, the two edges at 10 and
  // 11, and the spirits' three spans where the voice's plan has them (12, 13 and 14).
  REQUIRE(buttons.size() == 15);
  for (const std::size_t mark : {2u, 4u, 6u, 8u}) CHECK(buttons[mark - 1].find("speak") != std::string::npos);
  CHECK(buttons[9] == "A side edge cuts him in half");
  CHECK(buttons[10] == "Top or bottom cuts him in half");
  CHECK(buttons[11] == "I stand there, no spirit");
  CHECK(buttons[12] == "My spirits are here");
  CHECK(buttons[13] == "They have vanished");
  // The subtitles go off before the third talk and back on after the fourth.
  std::size_t off = 0, on = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    if (tasks[i].detail.find("subtitles off") != std::string::npos) off = i;
    if (tasks[i].detail.find("subtitles back on") != std::string::npos) on = i;
  }
  CHECK(off == 9);
  CHECK(on == 15);
}

TEST_CASE("tasks: the speaker's tape (plan 13): four talks, two prompts with no talk, the spirits") {
  const std::vector<Task> tasks = read_tasks(13);
  REQUIRE(tasks.size() == 26);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0, begins = 0, ends = 0, prompts = 0;
  std::vector<std::string> buttons;  // by the mark each gives
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.mark) buttons.push_back(t.button);
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.button.size() <= 30);
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      const bool end = t.button == "List closed, I can move";
      const bool begin = t.button.find("speak") != std::string::npos;
      begins += begin ? 1 : 0;
      ends += end ? 1 : 0;
      prompts += t.button.find("prompt shows, no talk") != std::string::npos ? 1 : 0;
      if (begin) {
        CHECK(tasks[i + 1].kind == TaskKind::Do);
        CHECK(tasks[i + 1].button == "List closed, I can move");
      } else {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 8);
      }
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
    }
  }
  CHECK(marks == 15);
  CHECK(marks <= en::proto::watch::kGatherMarks);
  CHECK(timed_marks == 1);  // the last stand's end
  CHECK(begins == 4);
  CHECK(ends == 4);
  CHECK(prompts == 2);
  CHECK(seconds == 95);
  // The spans the round's reader counts on: the talks' begins at the marks 2, 4, 6 and 8, the two prompts at 10
  // and 11, and the spirits' three spans where the voice's plan has them (12, 13 and 14).
  REQUIRE(buttons.size() == 15);
  for (const std::size_t mark : {2u, 4u, 6u, 8u}) CHECK(buttons[mark - 1].find("speak") != std::string::npos);
  CHECK(buttons[9] == "His prompt shows, no talk");
  CHECK(buttons[10] == "Their prompt shows, no talk");
  CHECK(buttons[11] == "I stand there, no spirit");
  CHECK(buttons[12] == "My spirits are here");
  CHECK(buttons[13] == "They have vanished");
  // The subtitles go off before the third talk and back on after the fourth.
  std::size_t off = 0, on = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    if (tasks[i].detail.find("subtitles off") != std::string::npos) off = i;
    if (tasks[i].detail.find("subtitles back on") != std::string::npos) on = i;
  }
  CHECK(off == 9);
  CHECK(on == 15);
}

TEST_CASE("tasks: the lines (plan 14): four talks and the spirits, thirteen marks, no prompt task") {
  const std::vector<Task> tasks = read_tasks(14);
  REQUIRE(tasks.size() == 22);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0, begins = 0, ends = 0;
  std::vector<std::string> buttons;  // by the mark each gives
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    CHECK(t.button.find("prompt") == std::string::npos);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.mark) buttons.push_back(t.button);
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.button.size() <= 30);
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      const bool begin = t.button.find("speak") != std::string::npos;
      begins += begin ? 1 : 0;
      ends += t.button == "List closed, I can move" ? 1 : 0;
      if (begin) {
        CHECK(tasks[i + 1].kind == TaskKind::Do);
        CHECK(tasks[i + 1].button == "List closed, I can move");
      } else {
        CHECK(tasks[i + 1].kind == TaskKind::Wait);
        CHECK(tasks[i + 1].seconds >= 8);
      }
    } else if (t.kind == TaskKind::Wait && t.mark) {
      ++timed_marks;
    }
  }
  CHECK(marks == 13);
  CHECK(timed_marks == 1);  // the last stand's end
  CHECK(begins == 4);
  CHECK(ends == 4);
  CHECK(seconds == 75);
  // The spans the round's reader counts on: the talks' begins at the marks 2, 4, 6 and 8, and the spirits' three
  // spans from the tenth mark.
  REQUIRE(buttons.size() == 13);
  for (const std::size_t mark : {2u, 4u, 6u, 8u}) CHECK(buttons[mark - 1].find("speak") != std::string::npos);
  CHECK(buttons[9] == "I stand there, no spirit");
  CHECK(buttons[10] == "My spirits are here");
  CHECK(buttons[11] == "They have vanished");
  // The subtitles go off before the third talk and back on after the fourth.
  std::size_t off = 0, on = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    if (tasks[i].detail.find("subtitles off") != std::string::npos) off = i;
    if (tasks[i].detail.find("subtitles back on") != std::string::npos) on = i;
  }
  CHECK(off == 9);
  CHECK(on == 15);
}

TEST_CASE("tasks: the body (plan 15): two stands of fifteen seconds, each ended by a mark, and no talk") {
  const std::vector<Task> tasks = read_tasks(15);
  REQUIRE(tasks.size() == 6);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  std::size_t marks = 0, seconds = 0, timed_marks = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    const Task& t = tasks[i];
    CHECK_FALSE(t.title.empty());
    CHECK_FALSE(t.detail.empty());
    CHECK(t.title.size() <= 40);
    CHECK(t.detail.size() <= 180);
    marks += t.mark ? 1 : 0;
    seconds += t.seconds;
    if (t.kind == TaskKind::Do) {
      CHECK_FALSE(t.button.empty());
      CHECK(t.button.size() <= 30);
      CHECK(t.mark);
      REQUIRE(i + 1 < tasks.size());
      CHECK(tasks[i + 1].kind == TaskKind::Wait);
      CHECK(tasks[i + 1].seconds == 15);
      CHECK(tasks[i + 1].mark);  // the stand's span ends with its time, not with the walk that follows
    } else if (t.kind == TaskKind::Wait) {
      timed_marks += t.mark ? 1 : 0;
    }
  }
  CHECK(marks == 4);
  CHECK(timed_marks == 2);
  CHECK(seconds == 30);
  CHECK(tasks[1].button == "I stand beside the body");
  CHECK(tasks[3].button == "I stand beside a living NPC");
  CHECK(tasks[3].detail.find("do not talk") != std::string::npos);
}

TEST_CASE("tasks: the events (plan 17): the reader's eight marks, three talks, the subtitles left alone") {
  const std::vector<Task> tasks = read_tasks(17);
  const std::vector<Task> reader = read_tasks(16);
  REQUIRE(tasks.size() == reader.size());
  int marks = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    // The same kinds, marks and waits in the same order as the reader's round: the probe counts its spans alike.
    CHECK(tasks[i].kind == reader[i].kind);
    CHECK(tasks[i].mark == reader[i].mark);
    CHECK(tasks[i].seconds == reader[i].seconds);
    if (tasks[i].mark) ++marks;
    CHECK(tasks[i].title.find("ubtitle") == std::string::npos);
    CHECK(tasks[i].detail.find("ubtitle") == std::string::npos);
  }
  CHECK(marks == 8);
  CHECK(tasks[9].title == "Talk to the smith again");
}

TEST_CASE("tasks: the families (plan 18): one talk, then each family of menu held ten seconds between two marks") {
  const std::vector<Task> tasks = read_tasks(18);
  REQUIRE(tasks.size() == 19);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  int marks = 0, holds = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    if (tasks[i].mark) ++marks;
    if (tasks[i].kind == TaskKind::Wait && tasks[i].seconds == 10) {
      // A hold is ten seconds, ends with a mark, and follows a task the tester confirms with one.
      ++holds;
      CHECK(tasks[i].mark);
      REQUIRE(i > 0);
      CHECK(tasks[i - 1].kind == TaskKind::Do);
      CHECK(tasks[i - 1].mark);
    }
    // Keyboard and mouse only, and nothing of the subtitles.
    CHECK(tasks[i].detail.find("ontroller") == std::string::npos);
    CHECK(tasks[i].detail.find("ubtitle") == std::string::npos);
  }
  CHECK(marks == 15);  // the round's spans: before the first mark and after each of fifteen
  CHECK(holds == 5);   // the NPC's menu, a page of it, the shop, the main menu, the map
  CHECK(tasks[3].title == "Talk to the smith");
  CHECK(tasks[4].button == "His menu is open");
}

TEST_CASE("tasks: the foes watch (plan 19): no task but the wait at the title and the end, and no mark") {
  const std::vector<Task> tasks = read_tasks(19);
  REQUIRE(tasks.size() == 2);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  for (const Task& t : tasks) {
    CHECK_FALSE(t.mark);
    CHECK(t.seconds == 0);
  }
  CHECK(tasks.back().detail.find("no time limit") != std::string::npos);
}

TEST_CASE("tasks: a package's focused jobs (plans 20 to 23): each its own list, with the marks the round counts") {
  namespace w = en::proto::watch;
  for (std::uint32_t plan = w::kPlanTables; plan <= w::kPlanGreat; ++plan) {
    CAPTURE(plan);
    REQUIRE(w::is_job(plan));
    const std::vector<Task> tasks = read_tasks(plan);
    REQUIRE(tasks.size() >= 6);
    CHECK(tasks.front().kind == TaskKind::Round);
    CHECK(tasks.back().kind == TaskKind::End);
    std::uint32_t marks = 0;
    for (std::size_t i = 0; i < tasks.size(); ++i) {
      CAPTURE(i);
      if (tasks[i].mark) ++marks;
      // What the tester confirms has a button; a timed task has a time; only the first and the last have neither.
      if (tasks[i].kind == TaskKind::Do) {
        CHECK(tasks[i].mark);
        CHECK_FALSE(tasks[i].button.empty());
        CHECK(tasks[i].seconds == 0);
      }
      if (tasks[i].kind == TaskKind::Wait) CHECK(tasks[i].seconds >= 10);
      if (tasks[i].kind == TaskKind::Round) CHECK(i == 0);
      if (tasks[i].kind == TaskKind::End) CHECK(i + 1 == tasks.size());
      CHECK(tasks[i].detail.find("ontroller") == std::string::npos);
    }
    CHECK(marks == w::job_marks(plan));
    CHECK(marks <= 15);  // the round's spans
  }
  // The tables: two walks, each with its time, and one talk. The place: three travels, each followed by forty
  // seconds. The settings: each change is confirmed with every menu closed (no picture under the system page).
  // The great foe: no press inside a fight.
  const std::vector<Task> tables = read_tasks(w::kPlanTables);
  CHECK(tables[1].seconds == 60);
  CHECK(tables[3].seconds == 60);
  CHECK(tables[4].title == "Talk to the smith");
  const std::vector<Task> place = read_tasks(w::kPlanPlace);
  int travels = 0;
  for (std::size_t i = 0; i + 1 < place.size(); ++i) {
    if (place[i].title.find("Travel to") != 0) continue;
    ++travels;
    CHECK(place[i + 1].kind == TaskKind::Wait);
    CHECK(place[i + 1].seconds == 40);
  }
  CHECK(travels == 3);
  CHECK(place.back().detail.find("title screen") != std::string::npos);
  int changes = 0;
  for (const Task& t : read_tasks(w::kPlanSettings)) {
    if (t.button.find("menus closed") != std::string::npos) ++changes;
  }
  CHECK(changes == 4);
  int fights = 0;
  for (const Task& t : read_tasks(w::kPlanGreat)) {
    if (t.detail.find("nothing to press in the fight") != std::string::npos) ++fights;
  }
  CHECK(fights == 2);
  // Each job has a folder of its own name, and no two share one.
  CHECK((w::job_folder(w::kPlanTables) != w::job_folder(w::kPlanPlace)));
  CHECK(read_tasks(w::kPlanCount).size() == read_tasks(0).size());  // an unknown plan is the first rounds'
}

TEST_CASE("tasks: package 50's four jobs as job files are the compiled lists, word for word") {
  namespace w = en::proto::watch;
  namespace job = en::gal::job;
  const struct {
    std::uint32_t plan;
    std::string_view text;
  } jobs[] = {{w::kPlanTables, kP50Tables}, {w::kPlanPlace, kP50Place}, {w::kPlanGreat, kP50Great},
              {w::kPlanSettings, kP50Settings}};
  for (const auto& j : jobs) {
    CAPTURE(j.plan);
    const auto file = job::read_job(j.text, job::ReadOptions{true});
    REQUIRE(file.has_value());
    CHECK(file->marks() == w::job_marks(j.plan));
    const std::vector<Task> from_file = job_tasks(*file), compiled = read_tasks(j.plan);
    REQUIRE(from_file.size() == compiled.size());
    for (std::size_t i = 0; i < compiled.size(); ++i) {
      CAPTURE(i);
      CHECK(from_file[i].kind == compiled[i].kind);
      CHECK(from_file[i].title == compiled[i].title);
      CHECK(from_file[i].detail == compiled[i].detail);
      CHECK(from_file[i].seconds == compiled[i].seconds);
      CHECK(from_file[i].mark == compiled[i].mark);
      CHECK(from_file[i].button == compiled[i].button);
    }
  }
}

TEST_CASE("tasks: the reader (plan 16): three talks, the third with subtitles off, eight marks, nothing after") {
  const std::vector<Task> tasks = read_tasks(16);
  REQUIRE(tasks.size() == 13);
  CHECK(tasks.front().kind == TaskKind::Round);
  CHECK(tasks.back().kind == TaskKind::End);
  int marks = 0, begins = 0;
  for (std::size_t i = 0; i < tasks.size(); ++i) {
    if (tasks[i].mark) ++marks;
    if (tasks[i].kind == TaskKind::Do && tasks[i].title.find("alk") != std::string::npos &&
        tasks[i].title.find("Go to") == std::string::npos) {
      // A talk's begin is followed by its end, with no timed task between.
      ++begins;
      REQUIRE(i + 1 < tasks.size());
      CHECK(tasks[i + 1].kind == TaskKind::Do);
      CHECK(tasks[i + 1].mark);
    }
  }
  CHECK(marks == 8);
  CHECK(tasks[9].title.find("Subtitles off") != std::string::npos);
  CHECK(tasks[11].kind == TaskKind::Wait);
  CHECK(tasks[11].mark);
  CHECK(begins >= 2);
}
