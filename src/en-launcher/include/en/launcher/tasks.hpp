#pragma once
// The tester's task list (the owner's request, 2026-11-22): what a round asks of the person at the game, in order,
// each task with its timer, the done ones greyed, and one key to confirm a task. The launcher shows it in a window
// of its own beside the game (win/panel.cpp) and stamps a Mark at each confirmation that the round is to know of.
// This file is the list itself: no window, no clock of its own, no key.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "en/gal/job_file.hpp"

namespace en::launcher {

enum class TaskKind : std::uint8_t {
  Round,  // done when the round itself reaches its next step (the launcher's read step)
  Wait,   // done when its time is up
  Do,     // done when the tester presses the key
  End,    // the last thing to do, which ends the round itself (quit the game): nothing confirms it, and the panel
          // offers no button for it; it is done when the round's watch ends
};

struct Task {
  TaskKind kind = TaskKind::Do;
  std::string title;
  std::string detail;
  std::uint32_t seconds = 0;  // Wait: how long. Round and Do: 0
  bool mark = false;          // Do: its confirmation is a Mark for the round. Wait: the end of its time is one
  // Do: what the panel's button says for this task before ": press Pause, or click here" (the owner, 2026-11-22: the
  // button is to know the task). "Done" where none is given.
  std::string button;
};

enum class TaskState : std::uint8_t { Later, Now, Done };

// What the tester said of a task of theirs as they ended it (answers.hpp): None for every other kind. A skipped one
// still stamps its mark, since the round tells the steps apart by the count of the marks.
enum class Answer : std::uint8_t { None, AsExpected, Wrong, Skipped };

struct TaskRow {
  std::string title;
  std::string detail;
  TaskKind kind = TaskKind::Do;
  TaskState state = TaskState::Later;
  std::uint32_t elapsed_s = 0;  // Now: since it began. Done: how long it took
  std::uint32_t seconds = 0;    // a Wait's length
  std::string button;           // a Do task's word for the panel's button; empty for every other kind
  std::uint32_t mark = 0;       // the mark its end stamps, 1 the first; 0 for a task that stamps none
  std::uint32_t gathered = 0;   // Done, with a mark: what the round said of it (watch.hpp's kGather*)
  Answer answer = Answer::None;  // Done, a Do task: what the tester said of it
  bool before = false;           // Done in an earlier start (TaskList::go_on): no time is known of it
};

class TaskList {
 public:
  // What a call changed: whether another task is under way now, and whether a Mark is to be stamped for it.
  struct Change {
    bool changed = false;
    bool mark = false;
    std::size_t task = 0;  // the task that was done
  };

  explicit TaskList(std::vector<Task> tasks);

  // The tests' pace: every Wait lasts `pace_s`, and a Do task confirms itself `pace_s` after it began. 0: none.
  // Paced tasks keep to one schedule: each counts from when the one before was due, not from when `tick` saw it
  // (unless `tick` came more than half a pace late: then the schedule slips, and no two tasks end together).
  // `more_ms` lengthens every paced task by so many milliseconds: the tenth of a second that the cases written
  // against the launcher's loop of five turns a second were timed with (the harness's PACE_MS).
  void set_pace(std::uint32_t pace_s, std::uint32_t more_ms = 0) noexcept {
    pace_s_ = pace_s;
    pace_more_ms_ = pace_s != 0 ? more_ms : 0;
  }

  // Before `start`: the first tasks were done in an earlier start of the same list, with these answers. The first task
  // to do is then the one after them; marks count on from theirs.
  void go_on(const std::vector<Answer>& before);
  void start(std::uint64_t now_ms) noexcept;         // the first task to do begins
  Change round_step(std::uint64_t now_ms) noexcept;  // the round reached its next step: a Round task under way is done
  Change tick(std::uint64_t now_ms) noexcept;        // a Wait whose time is up is done (and, paced, a Do)
  // The tester's key: a Do task under way is done, and this is what they say of it.
  Change confirm(std::uint64_t now_ms, Answer answer = Answer::AsExpected) noexcept;
  Change end(std::uint64_t now_ms) noexcept;         // the round's watch ended: an End task under way is done

  // When the task under way ends by the tests' pace, or 0 where no pace ends it (no pace; the round's own task;
  // the last). The launcher's loop wakes at that time, not at its next turn up to a fifth of a second later, so
  // the time between two paced marks is the pace to within the system's timer and never shorter by a turn (a case
  // that counts a second's readings between two marks needs every span whole).
  [[nodiscard]] std::uint64_t paced_due_ms() const noexcept;

  [[nodiscard]] bool started() const noexcept { return started_; }
  [[nodiscard]] bool finished() const noexcept { return started_ && current_ >= tasks_.size(); }
  [[nodiscard]] std::size_t current() const noexcept { return current_; }
  [[nodiscard]] std::size_t size() const noexcept { return tasks_.size(); }
  [[nodiscard]] std::vector<TaskRow> rows(std::uint64_t now_ms) const;
  // What the round says it gathered, task by task (the watch block's probe_gathered, two bits a mark): the rows of
  // done tasks carry it from then on.
  void set_gathered(std::uint32_t word) noexcept { gathered_ = word; }

 private:
  Change next(std::uint64_t now_ms, bool mark) noexcept;
  [[nodiscard]] std::uint32_t length(const Task& t) const noexcept;

  std::vector<Task> tasks_;
  std::vector<std::uint32_t> took_s_;  // by task, once done
  std::vector<Answer> answers_;        // likewise
  std::size_t current_ = 0;
  std::size_t before_ = 0;             // the tasks done in an earlier start
  std::uint64_t began_ms_ = 0;         // the task under way
  std::uint32_t pace_s_ = 0;
  std::uint32_t pace_more_ms_ = 0;
  std::uint32_t gathered_ = 0;
  bool started_ = false;
};

// Seconds as a clock reads them: "0:07", "3:05", "61:00".
[[nodiscard]] std::string clock_text(std::uint32_t seconds);

// What the panel's button says for the row under way, or nothing where there is no button: only a task of the
// tester's has one. `key_works`: the Pause key confirms; else only the click does.
[[nodiscard]] std::string button_text(const TaskRow& row, bool key_works);

// A row's timer as the panel shows it: a Wait under way counts down ("2:41 left"), anything else under way counts up
// ("0:12"); a done row says how long it took; a later Wait says how long it will be; a later Do or Round nothing.
[[nodiscard]] std::string timer_text(const TaskRow& row);
// What the panel says under a done task the round has judged: "Got it." or "Not gathered."; nothing otherwise.
[[nodiscard]] std::string gathered_text(const TaskRow& row);
// The line for the run as a whole, once every task with a mark is done and the round has judged them all: that the
// run is usable, or which tasks were not gathered. Empty until then, and for a round that judges nothing.
// A task the tester skipped is not counted as missed.
// `report_failed`: the round says it could not write its report (the word's kGatherReportFailed). That line comes
// at once, whatever the tasks' verdicts are.
[[nodiscard]] std::string gathered_footer(const std::vector<TaskRow>& rows, bool report_failed = false);

// The read-only round's tasks (--read), in the order the tester does them.
// `plan`: watch.hpp's kPlan*. 0: the rounds up to the seventeenth; 1: the character survey.
[[nodiscard]] std::vector<Task> read_tasks(std::uint32_t plan = 0);

// A focused job's tasks from its file (en-gal's one reader; handover-2026-11-21, JOB-FILES.md): the wait at the title,
// the file's steps, the closing step.
[[nodiscard]] std::vector<Task> job_tasks(const en::gal::job::JobFile& job);

}  // namespace en::launcher
