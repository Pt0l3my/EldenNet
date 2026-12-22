// The tester's task list: see tasks.hpp.
#include "en/launcher/tasks.hpp"

#include "en/proto/watch.hpp"

#include <utility>

namespace en::launcher {

TaskList::TaskList(std::vector<Task> tasks) : tasks_(std::move(tasks)), took_s_(tasks_.size(), 0) {}

std::uint32_t TaskList::length(const Task& t) const noexcept {
  if (t.kind == TaskKind::Round || t.kind == TaskKind::End) return 0;
  if (pace_s_ != 0) return pace_s_;
  return t.kind == TaskKind::Wait ? t.seconds : 0;
}

void TaskList::start(std::uint64_t now_ms) noexcept {
  if (started_) return;
  started_ = true;
  current_ = 0;
  began_ms_ = now_ms;
}

TaskList::Change TaskList::next(std::uint64_t now_ms, bool mark) noexcept {
  Change c;
  c.changed = true;
  c.mark = mark;
  c.task = current_;
  took_s_[current_] = static_cast<std::uint32_t>((now_ms - began_ms_) / 1000);
  ++current_;
  began_ms_ = now_ms;
  return c;
}

TaskList::Change TaskList::round_step(std::uint64_t now_ms) noexcept {
  if (!started_ || finished() || tasks_[current_].kind != TaskKind::Round) return {};
  return next(now_ms, false);
}

std::uint64_t TaskList::paced_due_ms() const noexcept {
  if (!started_ || finished() || pace_s_ == 0) return 0;
  const std::uint32_t wait = length(tasks_[current_]);
  return wait == 0 ? 0 : began_ms_ + std::uint64_t{wait} * 1000 + pace_more_ms_;
}

TaskList::Change TaskList::tick(std::uint64_t now_ms) noexcept {
  if (!started_ || finished()) return {};
  const Task& t = tasks_[current_];
  const std::uint32_t wait = length(t);
  if (t.kind == TaskKind::Round || t.kind == TaskKind::End || wait == 0) return {};
  if (t.kind == TaskKind::Do && pace_s_ == 0) return {};  // a Do task waits for the tester's key
  const std::uint64_t due = began_ms_ + std::uint64_t{wait} * 1000 + pace_more_ms_;
  if (now_ms < due) return {};
  const Change c = next(now_ms, t.mark);  // a marked wait stamps its Mark when its time is up: the next phase begins
  // The tests' pace keeps to its own schedule: the next task counts from when this one was due, not from the turn
  // of the caller's loop that noticed it, so the n-th paced task ends n paces after the first began however long a
  // turn takes. A caller that is more than half a pace late lets the schedule slip instead: no burst of tasks.
  if (pace_s_ != 0 && now_ms - due <= std::uint64_t{wait} * 500) began_ms_ = due;
  return c;
}

TaskList::Change TaskList::confirm(std::uint64_t now_ms) noexcept {
  if (!started_ || finished() || tasks_[current_].kind != TaskKind::Do) return {};
  return next(now_ms, tasks_[current_].mark);
}

TaskList::Change TaskList::end(std::uint64_t now_ms) noexcept {
  if (!started_ || finished() || tasks_[current_].kind != TaskKind::End) return {};
  return next(now_ms, false);
}

std::vector<TaskRow> TaskList::rows(std::uint64_t now_ms) const {
  std::vector<TaskRow> out;
  out.reserve(tasks_.size());
  std::uint32_t marks = 0;
  for (std::size_t i = 0; i < tasks_.size(); ++i) {
    const Task& t = tasks_[i];
    TaskRow r;
    if (t.mark && (t.kind == TaskKind::Do || t.kind == TaskKind::Wait)) r.mark = ++marks;
    r.title = t.title;
    r.detail = t.detail;
    r.kind = t.kind;
    r.seconds = t.kind == TaskKind::Wait ? length(t) : 0;
    if (t.kind == TaskKind::Do) r.button = t.button.empty() ? std::string("Done") : t.button;
    if (!started_ || i > current_) {
      r.state = TaskState::Later;
    } else if (i < current_) {
      r.state = TaskState::Done;
      r.elapsed_s = took_s_[i];
      r.gathered = proto::watch::gathered_of(gathered_, r.mark);
    } else {
      r.state = TaskState::Now;
      r.elapsed_s = static_cast<std::uint32_t>((now_ms - began_ms_) / 1000);
    }
    out.push_back(std::move(r));
  }
  return out;
}

std::string clock_text(std::uint32_t seconds) {
  std::string out = std::to_string(seconds / 60) + ":";
  const std::uint32_t s = seconds % 60;
  if (s < 10) out += "0";
  return out + std::to_string(s);
}

std::string button_text(const TaskRow& row, bool key_works) {
  if (row.state != TaskState::Now || row.kind != TaskKind::Do) return {};
  return (row.button.empty() ? std::string("Done") : row.button) +
         (key_works ? ": press Pause, or click here" : ": click here");
}

std::string timer_text(const TaskRow& row) {
  switch (row.state) {
    case TaskState::Done:
      return clock_text(row.elapsed_s);
    case TaskState::Now:
      if (row.kind == TaskKind::Wait) {
        return clock_text(row.seconds > row.elapsed_s ? row.seconds - row.elapsed_s : 0) + " left";
      }
      return clock_text(row.elapsed_s);
    case TaskState::Later:
      return row.kind == TaskKind::Wait ? clock_text(row.seconds) : std::string();
  }
  return {};
}

std::string gathered_text(const TaskRow& row) {
  if (row.state != TaskState::Done) return {};
  if (row.gathered == proto::watch::kGathered) return "Got it.";
  if (row.gathered == proto::watch::kNotGathered) return "Not gathered.";
  return {};
}

std::string gathered_footer(const std::vector<TaskRow>& rows, bool report_failed) {
  if (report_failed) {
    return "The round cannot write its report: the files will not hold this run. Finish or quit as you like, send "
           "the two logs, and tell us.";
  }
  std::vector<std::size_t> missed;
  std::size_t judged = 0;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (rows[i].mark == 0) continue;
    if (rows[i].state != TaskState::Done || rows[i].gathered == proto::watch::kGatherUntold) return {};
    ++judged;
    if (rows[i].gathered == proto::watch::kNotGathered) missed.push_back(i + 1);
  }
  if (judged == 0) return {};
  if (missed.empty()) return "This run is usable: send it.";
  std::string which = missed.size() == 1 ? "Task " : "Tasks ";
  for (std::size_t k = 0; k < missed.size(); ++k) {
    if (k != 0) which += k + 1 == missed.size() ? " and " : ", ";
    which += std::to_string(missed[k]);
  }
  return which + (missed.size() == 1 ? " was" : " were") +
         " not gathered: send the files all the same; run again only if you have the time.";
}

namespace {

// The eighteenth read-only round, the character survey (the owner agreed to its reading and its tasks on
// 2026-11-24, O117 and O118): one character, near a few weak enemies. Standing, then looking around so that the
// characters near pass on and off the screen, then one of them killed. The waits are marked, so that the round
// knows when each ends; the load and the kill are the tester's to confirm. Five marks.
std::vector<Task> survey_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go to a place with a few weak enemies in sight, at a safe distance. When you stand there, press Pause, "
       "and let go of the controls.",
       0, true, "I stand near enemies"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse: do not move or turn the camera.", 40, true, ""},
      {K::Wait, "Look around slowly",
       "Turn the camera all the way round, slowly, two or three times, so that the enemies pass on and off the "
       "screen. Do not walk.",
       40, true, ""},
      {K::Do, "Kill one weak enemy", "Any one will do. When it is dead, press Pause, and stay near it.", 0, true,
       "It is dead"},
      {K::Wait, "Stand still again", "Stay near the one you killed. Hands off the keyboard and the mouse.", 20,
       true, ""},
      {K::End, "Quit the game", "Quit as you usually do. The round's files are checked when the game has ended.", 0,
       false, ""},
  };
}

// The sheet's plan (the twentieth read-only round; the owner agreed to its tasks, 2026-11-24): one character,
// somewhere quiet and no standing near enemies. A short stand, then a ride or a run in one direction (the position
// moving, and the block as the tester crosses into another), then the tester's own death (a count that rises by
// one, and how the game marks the main player's death), and a short stand once they are back. Five marks.
std::vector<Task> sheet_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go somewhere quiet, with no enemy near, and get off your horse. When you stand there, press Pause, and "
       "let go of the controls.",
       0, true, "I stand somewhere quiet"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 20, true, ""},
      {K::Wait, "Ride or run in one direction",
       "Mount if you like, and keep going one way until the time is up: the further the better. Go round enemies "
       "rather than through them.",
       60, true, ""},
      {K::Do, "Let an enemy kill you, once",
       "Find any enemy and let it kill you. Wait until you are back in the world and can move, then press Pause. "
       "If you died sooner than you meant to, that counts too: carry on.",
       0, true, "I died and I am back"},
      {K::Wait, "Stand still again", "Where you came back. Hands off the keyboard and the mouse.", 20, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The stay's plan (the twenty-first read-only round): one character, somewhere quiet. A short stand; the tester's
// own death (the count of deaths by its rise, and how the game marks the main player's death); then four minutes in
// the world as the tester likes, for the watch to see the clock go round beside EldenNet's own reader. Four marks.
std::vector<Task> stay_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go somewhere quiet, with no enemy near, and get off your horse. When you stand there, press Pause, and "
       "let go of the controls.",
       0, true, "I stand somewhere quiet"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 20, true, ""},
      {K::Do, "Let an enemy kill you, once",
       "Find any enemy and let it kill you. Wait until you are back in the world and can move, then press Pause. "
       "If you died sooner than you meant to, that counts too: carry on.",
       0, true, "I died and I am back"},
      {K::Wait, "Stay in the world",
       "Play as you like, but stay in the world: no quitting, no long stop at a grace. Now and then sprint or "
       "roll, and use a spell or a skill: the round looks for focus and stamina.",
       240, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-second read-only round (plan 4, the tour; the owner agreed to its tasks on 2026-11-28, O151). Twelve
// marks, each a change of state the round's scan by phases sets against the others: the load at a grace; the
// game's menu open and closed; the end of the sprints and the spell (the reader's focus and stamina); mounted and on
// foot; another grace and back (two loading screens, and the place); locked on and released; the tester's own
// death, once; two minutes in the world. The four keys (T, Tab, V, B) are the engine's question of what the game
// does with them (S11.1.a): the tester presses them on foot and with the menu open, and says what happened.
std::vector<Task> tour_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go to a quiet grace of your choice and stand beside it, on foot. Do not sit down. When you stand there, "
       "press Pause, and let go of the controls.",
       0, true, "I stand at the grace"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 20, false, ""},
      {K::Wait, "Press T, Tab, V and B",
       "Press each key three times, slowly: T, then Tab, then V, then B. Watch whether the game does anything at "
       "each. You tell us afterwards.",
       25, false, ""},
      {K::Do, "Open the game's menu",
       "Open the main menu (the one with Equipment and Status) and leave it open. Then press Pause.", 0, true,
       "The menu is open"},
      {K::Wait, "Keep the menu open",
       "With the menu open, press T, Tab, V and B again, three times each. Watch what each does. Leave the menu "
       "open.",
       25, false, ""},
      {K::Do, "Close the menu", "Close the game's menu, so that you stand in the world again. Then press Pause.", 0,
       true, "The menu is closed"},
      {K::Wait, "Sprint, roll and cast",
       "Sprint and roll, and use a spell or a weapon skill a few times, until the time is up.", 30, true, ""},
      {K::Do, "Mount your horse", "Call your horse and get on it. Then press Pause.", 0, true, "I am on my horse"},
      {K::Wait, "Stay mounted", "Ride about or stand, but stay on the horse until the time is up.", 15, false, ""},
      {K::Do, "Dismount", "Get off the horse. When you stand on foot, press Pause.", 0, true, "I am on foot"},
      {K::Do, "Travel to another grace",
       "Open the map and travel to any other grace. When you stand there after the loading screen, press Pause.",
       0, true, "I have arrived"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Travel back",
       "Travel back to the grace you started from. When you stand there after the loading screen, press Pause.", 0,
       true, "I am back"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Lock on to an enemy",
       "Find any enemy and lock on to it. Press Pause while you are locked on.", 0, true, "I am locked on"},
      {K::Wait, "Stay locked on",
       "Keep the lock until the time is up. If you die meanwhile, carry on with the tasks as they come.", 10, false,
       ""},
      {K::Do, "Release the lock", "Let go of the lock. Then press Pause.", 0, true, "The lock is released"},
      {K::Do, "Let an enemy kill you, once",
       "Let it kill you. Wait until you are back in the world and can move, then press Pause. After this, try not "
       "to die again.",
       0, true, "I died and I am back"},
      {K::Wait, "Stay in the world",
       "Play as you like, but stay in the world and try not to die: no quitting, no long stop at a grace.", 120,
       true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-third read-only round (plan 5, the states twice; the owner agreed to its tasks on 2026-11-29). Fifteen
// marks, the most the round's word of verdicts holds: the load at a grace; a level gained; the menu open, closed
// and open again; mounted, on foot and mounted again; the other grace, the first, the other, the first; locked
// on, and locked on again; the tester's own death. A state's second end (the menu closed, the dismount, the lock
// let go) is a timed task with no mark: the scan by phases copies in the seconds after a mark, and by then the
// state it copied is over. Every mark is followed by ten seconds or more in which the state holds.
std::vector<Task> twice_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go to a quiet grace of your choice and stand beside it, on foot. Do not sit down yet. When you stand "
       "there, press Pause.",
       0, true, "I stand at the grace"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 15, false, ""},
      {K::Do, "Gain one level",
       "Note your level. Rest at the grace, raise one attribute by one level, and stand up again. Then press "
       "Pause.",
       0, true, "I gained one level"},
      {K::Wait, "Stand still", "Beside the grace, on foot, until the time is up.", 15, false, ""},
      {K::Do, "Open the game's menu (1 of 2)", "Open the main menu and leave it open. Then press Pause.", 0, true,
       "The menu is open"},
      {K::Wait, "Keep the menu open", "Leave the menu open until the time is up.", 10, false, ""},
      {K::Do, "Close the menu (1 of 2)", "Close the menu, so that you stand in the world again. Then press Pause.", 0,
       true, "The menu is closed"},
      {K::Wait, "Stand still", "Until the time is up.", 10, false, ""},
      {K::Do, "Open the menu (2 of 2)", "Open the main menu once more and leave it open. Then press Pause.", 0, true,
       "The menu is open again"},
      {K::Wait, "Keep the menu open", "Leave the menu open until the time is up.", 10, false, ""},
      {K::Wait, "Close the menu (2 of 2)", "Close the menu now and stand still until the time is up.", 10, false, ""},
      {K::Do, "Mount your horse (1 of 2)", "Call your horse and get on it. Then press Pause.", 0, true,
       "I am on my horse"},
      {K::Wait, "Stay mounted", "Ride about or stand, but stay on the horse until the time is up.", 10, false, ""},
      {K::Do, "Dismount (1 of 2)", "Get off the horse. When you stand on foot, press Pause.", 0, true, "I am on foot"},
      {K::Wait, "Stand still", "On foot, until the time is up.", 10, false, ""},
      {K::Do, "Mount your horse (2 of 2)", "Get on your horse once more. Then press Pause.", 0, true,
       "I am on my horse again"},
      {K::Wait, "Stay mounted", "Stay on the horse until the time is up.", 10, false, ""},
      {K::Wait, "Dismount (2 of 2)", "Get off the horse now and stand still, on foot, until the time is up.", 10, false,
       ""},
      {K::Do, "Travel to another grace (1 of 4)",
       "Open the map and travel to any other grace. When you stand there after the loading screen, press Pause.",
       0, true, "I have arrived"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Travel back (2 of 4)",
       "Travel back to the grace you started from. When you stand there after the loading screen, press Pause.", 0,
       true, "I am back"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Travel there again (3 of 4)",
       "Travel once more to the same other grace as before. When you stand there, press Pause.", 0, true,
       "I have arrived again"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Travel back again (4 of 4)",
       "Travel back to the grace you started from, once more. When you stand there, press Pause.", 0, true,
       "I am back again"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Lock on to an enemy (1 of 2)",
       "Find any enemy and lock on to it. Press Pause while you are locked on.", 0, true, "I am locked on"},
      {K::Wait, "Stay locked on", "Keep the lock until the time is up. If you die, carry on with the tasks.", 10,
       false, ""},
      {K::Wait, "Release the lock (1 of 2)", "Let go of the lock now, and stay unlocked until the time is up.", 10,
       false, ""},
      {K::Do, "Lock on to an enemy (2 of 2)", "Lock on to an enemy once more. Press Pause while you are locked on.", 0,
       true, "I am locked on again"},
      // The owner, 2026-11-29: "probably we would need to try certain things in and out of combat to know." The
      // first lock is held in quiet; this one is a fight, so that the reader's spans set the two side by side.
      {K::Wait, "Fight it, locked on",
       "Attack, roll and sprint around the enemy, keeping the lock, until the time is up. If you die, carry on.",
       15, false, ""},
      {K::Do, "Let an enemy kill you, once",
       "Release the lock and let an enemy kill you. Wait until you are back in the world and can move, then "
       "press Pause.",
       0, true, "I died and I am back"},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-fourth read-only round (plan 6, "the menus"; the owner's yes of 2026-11-29): two levels gained, three
// of the game's menus held open in turn, mounted twice, a travel and back, a fight that spends the focus and the
// stamina, and one death. Fifteen marks; each of the tester's tasks but the last is followed by a timed one in
// which the state still holds.
std::vector<Task> menus_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go to a quiet grace of your choice and stand beside it, on foot. Do not sit down yet. When you stand "
       "there, press Pause.",
       0, true, "I stand at the grace"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 15, false, ""},
      {K::Do, "Gain two levels",
       "Note your level. Rest at the grace, raise Mind by one and Endurance by one, confirm, and stand up again. "
       "Then press Pause.",
       0, true, "I gained two levels"},
      {K::Wait, "Stand still", "Beside the grace, on foot, until the time is up.", 15, false, ""},
      {K::Do, "Open the main menu", "Open the game's main menu and leave it open. Then press Pause.", 0, true,
       "The main menu is open"},
      {K::Wait, "Keep the main menu open", "Leave the menu open until the time is up.", 12, false, ""},
      {K::Do, "Close the main menu", "Close it, so that you stand in the world again. Then press Pause.", 0, true,
       "The menu is closed"},
      {K::Wait, "Stand still", "Until the time is up.", 12, false, ""},
      {K::Do, "Open the map", "Open the map and leave it open. Then press Pause.", 0, true, "The map is open"},
      {K::Wait, "Keep the map open", "Leave the map open, without moving it, until the time is up.", 12, false, ""},
      {K::Do, "Close the map", "Close the map, so that you stand in the world again. Then press Pause.", 0, true,
       "The map is closed"},
      {K::Wait, "Stand still", "Until the time is up.", 12, false, ""},
      {K::Do, "Sit at the grace", "Rest at the grace and leave its menu open. Then press Pause.", 0, true,
       "I sit at the grace"},
      {K::Wait, "Stay seated", "Leave the grace's menu open, without choosing anything, until the time is up.", 12,
       false, ""},
      {K::Do, "Stand up", "Leave the grace's menu and stand up. When you stand on foot, press Pause.", 0, true,
       "I stand again"},
      {K::Wait, "Stand still", "Until the time is up.", 12, false, ""},
      {K::Do, "Mount your horse (1 of 2)", "Call your horse and get on it. Then press Pause.", 0, true,
       "I am on my horse"},
      {K::Wait, "Stay mounted", "Ride about or stand, but stay on the horse until the time is up.", 12, false, ""},
      {K::Do, "Dismount (1 of 2)", "Get off the horse. When you stand on foot, press Pause.", 0, true, "I am on foot"},
      {K::Wait, "Stand still", "On foot, until the time is up.", 12, false, ""},
      {K::Do, "Mount your horse (2 of 2)", "Get on your horse once more. Then press Pause.", 0, true,
       "I am on my horse again"},
      {K::Wait, "Stay mounted", "Stay on the horse until the time is up.", 12, false, ""},
      {K::Wait, "Dismount (2 of 2)", "Get off the horse now and stand still, on foot, until the time is up.", 10, false,
       ""},
      {K::Do, "Travel to another grace",
       "Open the map and travel to any other grace. When you stand there after the loading screen, press Pause.",
       0, true, "I have arrived"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Travel back",
       "Travel back to the grace you started from. When you stand there after the loading screen, press Pause.", 0,
       true, "I am back"},
      {K::Wait, "Stand still", "Stay where you arrived until the time is up.", 15, false, ""},
      {K::Do, "Lock on to an enemy",
       "Find an enemy that fights back and lock on to it. Press Pause while you are locked on.", 0, true,
       "I am locked on"},
      // Engine, 2026-11-29: ask for a fight that spends both, in so many words, so that it is not left to chance.
      {K::Wait, "Fight: spend focus and stamina",
       "Use a spell or a weapon skill at least twice, and attack and roll until the green bar visibly drops. Keep "
       "at it until the time is up.",
       30, false, ""},
      {K::Do, "Let an enemy kill you, once",
       "Let an enemy kill you. Wait until you are back in the world and can move, then press Pause.", 0, true,
       "I died and I am back"},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-fifth read-only round (plan 7, "the camera"; the owner's yes of 2026-12-04): three menus held open in
// turn, mounted twice, four steps of the camera, a spirit summoned and an NPC invader met. Thirteen marks; the
// camera's four steps are timed and each ends with a mark, so that each has a span to itself.
std::vector<Task> camera_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go to the grace you chose and stand beside it, on foot. Do not sit down. When you stand there, press "
       "Pause.",
       0, true, "I stand at the grace"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 15, false, ""},
      {K::Do, "Open the main menu", "Open the game's main menu and leave it open. Then press Pause.", 0, true,
       "The main menu is open"},
      {K::Wait, "Keep the main menu open", "Leave the menu open until the time is up.", 12, false, ""},
      {K::Wait, "Close the main menu", "Close it now and stand still until the time is up.", 8, false, ""},
      {K::Do, "Open the map", "Open the map and leave it open. Then press Pause.", 0, true, "The map is open"},
      {K::Wait, "Keep the map open", "Leave the map open, without moving it, until the time is up.", 12, false, ""},
      {K::Wait, "Close the map", "Close it now and stand still until the time is up.", 8, false, ""},
      {K::Do, "Open the Equipment page", "Open the main menu, go into Equipment and stay there. Then press Pause.", 0,
       true, "Equipment is open"},
      {K::Wait, "Keep Equipment open", "Leave the page open, without changing anything, until the time is up.", 12,
       false, ""},
      {K::Wait, "Close the menu", "Close everything now and stand still until the time is up.", 8, false, ""},
      {K::Do, "Mount your horse (1 of 2)", "Call your horse and get on it. Then press Pause.", 0, true,
       "I am on my horse"},
      {K::Wait, "Stay mounted", "Ride about or stand, but stay on the horse until the time is up.", 12, false, ""},
      {K::Wait, "Dismount (1 of 2)", "Get off the horse now and stand still, on foot, until the time is up.", 10, false,
       ""},
      {K::Do, "Mount your horse (2 of 2)", "Get on your horse once more. Then press Pause.", 0, true,
       "I am on my horse again"},
      {K::Wait, "Stay mounted", "Stay on the horse until the time is up.", 12, false, ""},
      {K::Wait, "Dismount (2 of 2)", "Get off the horse now and stand still, on foot, until the time is up.", 10, false,
       ""},
      {K::Do, "Stand in the open",
       "On foot, on level ground, facing where you can walk straight for ten seconds. Let go of the mouse. Then "
       "press Pause.",
       0, true, "I stand in the open"},
      {K::Wait, "Camera 1 of 4: stand still", "Do not touch the mouse or the keyboard until the time is up.", 10, true,
       ""},
      {K::Wait, "Camera 2 of 4: turn right",
       "Turn the camera slowly to the right, one full circle in this time. Do not walk.", 15, true, ""},
      {K::Wait, "Camera 3 of 4: up, then down",
       "Look up as far as the camera goes, then down as far as it goes, then level again. Do not walk.", 12, true, ""},
      {K::Wait, "Camera 4 of 4: walk ahead",
       "Walk straight ahead until the time is up, without touching the camera.", 10, true, ""},
      {K::Do, "Summon a spirit",
       "Use your spirit ashes where the game allows it. When the spirit stands there, press Pause.", 0, true,
       "My spirit is here"},
      {K::Wait, "Stay near your spirit", "Stay within a few steps of it until the time is up.", 15, false, ""},
      {K::Do, "Meet the invader",
       "Go to where the NPC invader appears. When it has appeared and you can see it, press Pause.", 0, true,
       "The invader is here"},
      {K::Wait, "Stay near the invader", "Fight it or keep away, but stay within sight of it until the time is up.", 15,
       false, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-sixth read-only round (plan 8, "the sets"; the owner's yes of 2026-12-04): the camera's four steps
// again; a spirit summoned and sent away at one grace; mounted once; two talks with an NPC; an NPC invader met.
// Fifteen marks. A timed task ends with a mark where a verdict's span is to end with it (Engine, WHY§915): the
// camera's steps, the stay beside the spirit, the stand after it has gone, and the stay near the invader.
std::vector<Task> sets_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Load your usual character",
       "Go to the grace you chose and stand beside it, on foot, with no spirit out. Do not sit down. Then press "
       "Pause.",
       0, true, "I stand at the grace"},
      {K::Wait, "Stand still", "On foot. Hands off the keyboard and the mouse until the time is up.", 15, false, ""},
      {K::Do, "Stand in the open",
       "On foot, on level ground near the grace, facing where you can walk straight for ten seconds. Let go of the "
       "mouse. Then press Pause.",
       0, true, "I stand in the open"},
      {K::Wait, "Camera 1 of 4: stand still", "Do not touch the mouse or the keyboard until the time is up.", 10, true,
       ""},
      {K::Wait, "Camera 2 of 4: turn right",
       "Turn the camera slowly to the right, one full circle in this time. Do not walk.", 15, true, ""},
      {K::Wait, "Camera 3 of 4: up, then down",
       "Look up as far as the camera goes, then down as far as it goes, then level again. Do not walk.", 12, true, ""},
      {K::Wait, "Camera 4 of 4: walk ahead",
       "Walk straight ahead until the time is up, without touching the camera.", 10, true, ""},
      {K::Do, "Summon a spirit",
       "Go back beside the grace and use your spirit ashes there. When the spirit stands there, press Pause.", 0, true,
       "My spirit is here"},
      {K::Wait, "Stay near your spirit",
       "Stand beside the grace, within a few steps of the spirit, until the time is up.", 15, true, ""},
      {K::Do, "Rest at the grace, then stand up",
       "Sit at the grace, which sends the spirit away, and stand up again without choosing anything. When you stand "
       "beside the grace, press Pause.",
       0, true, "I stand again, no spirit"},
      {K::Wait, "Stand still", "Beside the grace, on foot, until the time is up.", 15, true, ""},
      {K::Do, "Mount your horse", "Call your horse and get on it. Then press Pause.", 0, true, "I am on my horse"},
      {K::Wait, "Stay mounted", "Ride about or stand, but stay on the horse until the time is up.", 12, false, ""},
      {K::Wait, "Dismount", "Get off the horse now and stand still, on foot, until the time is up.", 10, false, ""},
      {K::Do, "Talk to the NPC (1 of 2)",
       "Go to the NPC and start talking. Once the conversation is on, press Pause.", 0, true, "We are talking"},
      {K::Wait, "Stay in the conversation",
       "Let them speak. Move on to the next line if you like, but do not leave until the time is up.", 12, false, ""},
      {K::Wait, "Leave the conversation", "End the talk now and stand still until the time is up.", 8, false, ""},
      {K::Do, "Talk to the NPC (2 of 2)", "Start talking to the same NPC once more. Once it is on, press Pause.", 0,
       true, "We are talking again"},
      {K::Wait, "Stay in the conversation", "Do not leave until the time is up.", 12, false, ""},
      {K::Wait, "Leave the conversation", "End the talk now and stand still until the time is up.", 8, false, ""},
      {K::Do, "Meet the invader",
       "Go to where the NPC invader appears. When it has appeared and can move, press Pause.", 0, true,
       "The invader is here"},
      {K::Wait, "Stay near the invader", "Fight it or keep away, but stay within sight of it until the time is up.", 15,
       true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-seventh read-only round (plan 9, "the talk"; the owner's yes of 2026-12-05): three talks in the
// Roundtable Hold (the smith, a second NPC, the smith again with the subtitles off), each compared with a stand
// at the same spot; a spirit at a spot where one can be called, compared with the same spot before and after it;
// an NPC invader, compared with the stand outside its church. Twelve marks. The leave after each of the first two
// talks ends with a mark, so that the stand after it is a phase of its own.
std::vector<Task> talk_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the Roundtable Hold",
       "Load your usual character and go to the Roundtable Hold. Stand near the smith, on foot, without talking "
       "to anyone. Then press Pause.",
       0, true, "I stand near the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 15, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. Once he is speaking, press Pause.", 0, true,
       "We are talking"},
      {K::Wait, "Stay in the conversation",
       "Let him speak. Move on to the next line if you like, but do not leave until the time is up.", 12, false, ""},
      {K::Wait, "Leave the conversation", "End the talk now and stay where you are until the time is up.", 10, true,
       ""},
      {K::Wait, "Stand still", "On the same spot, without talking to anyone, until the time is up.", 10, false, ""},
      {K::Do, "Talk to a second NPC",
       "Go to another NPC in the Hold who speaks, and start talking. Once they are speaking, press Pause.", 0, true,
       "We are talking"},
      {K::Wait, "Stay in the conversation", "Do not leave until the time is up.", 12, false, ""},
      {K::Wait, "Leave the conversation", "End the talk now and stay where you are until the time is up.", 10, true,
       ""},
      {K::Wait, "Stand still", "On the same spot, without talking to anyone, until the time is up.", 10, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings. Go back to the smith and start talking. Once he is "
       "speaking, press Pause.",
       0, true, "Talking, subtitles off"},
      {K::Wait, "Stay in the conversation", "Do not leave until the time is up.", 12, false, ""},
      {K::Wait, "Leave the conversation", "End the talk now and stand still until the time is up.", 10, false, ""},
      {K::Do, "Go where a spirit can be called",
       "Turn the subtitles back on. Travel to a place where the spirit icon shows and stand there, on foot, with "
       "no spirit out. Then press Pause.",
       0, true, "I stand there, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 12, false, ""},
      {K::Do, "Summon a spirit",
       "Use your spirit ashes without leaving the spot. When the spirit stands there, press Pause.", 0, true,
       "My spirit is here"},
      {K::Wait, "Stay on the spot", "Stand where you stood, with the spirit near, until the time is up.", 15, false,
       ""},
      {K::Do, "Walk off until it vanishes",
       "Walk away until the spirit vanishes, then walk back to the same spot. When you stand on it again, press "
       "Pause.",
       0, true, "Back on the spot, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 12, false, ""},
      {K::Do, "Go to the invader's church",
       "Travel to the grace near it and walk up to just outside the church's door, without going in. Then press "
       "Pause.",
       0, true, "I stand outside the door"},
      {K::Wait, "Stand still", "Outside the door, until the time is up.", 12, false, ""},
      {K::Do, "Meet the invader", "Go in. When the invader has appeared and can move, press Pause.", 0, true,
       "The invader is here"},
      {K::Wait, "Stay near the invader", "Fight it or keep away, but stay within sight of it until the time is up.", 15,
       true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-eighth read-only round ("the voice", plan 10): fifteen marks. One spot in the Roundtable Hold from
// which two NPCs can be spoken to; five talks from it, each marked where the NPC begins to speak and where the
// tester has the controls back, with a stand of eight seconds after each (the twenty-seventh round's timed talks
// were overrun by the lines: the tester lets every line finish now, and the round judges by the two marks and by
// what its own watch reads); the last two with the subtitles off. Then a spirit set against two stands on its own
// spot, as before. No invader this time.
std::vector<Task> voice_tasks() {
  using K = TaskKind;
  const char* const stand = "On your spot, without talking to anyone, until the time is up.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Find your spot in the Roundtable Hold",
       "Load your usual character. Find one spot from which you can talk to the smith and to the NPC near him "
       "without walking. Stand on it, then press Pause.",
       0, true, "I stand on my spot"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish",
       "Let every line play to its end: skip nothing, choose nothing. When the talk is over and you can move "
       "again, press Pause.",
       0, true, "I can move again"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Turn to the other NPC, without walking if you can, and start talking. The moment they start speaking, "
       "press Pause.",
       0, true, "They are speaking"},
      {K::Do, "Let them finish",
       "Let every line play to its end. When the talk is over and you can move again, press Pause.", 0, true,
       "I can move again"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the smith again", "From the same spot. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish",
       "Let every line play to its end. When the talk is over and you can move again, press Pause.", 0, true,
       "I can move again"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings. Then talk to the smith from your spot. The moment you "
       "hear him speak, press Pause.",
       0, true, "I hear him speak"},
      {K::Do, "Let him finish",
       "Let him say all he has to say. When the talk is over and you can move again, press Pause.", 0, true,
       "I can move again"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The second NPC, subtitles still off",
       "Turn to the other NPC and start talking. The moment you hear them speak, press Pause.", 0, true,
       "I hear them speak"},
      {K::Do, "Let them finish",
       "Let them say all they have to say. When the talk is over and you can move again, press Pause.", 0, true,
       "I can move again"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Go where a spirit can be called",
       "Turn the subtitles back on. Travel to a place where the spirit icon shows and stand there, on foot, with "
       "no spirit out. Then press Pause.",
       0, true, "I stand there, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 12, false, ""},
      {K::Do, "Summon your spirits",
       "Use your spirit ashes without leaving the spot. When they stand there, press Pause.", 0, true,
       "My spirits are here"},
      {K::Wait, "Stay on the spot", "Stand where you stood, with them near, until the time is up.", 15, false, ""},
      {K::Do, "Walk off until they vanish",
       "Walk away until the spirits vanish, then walk back to the same spot. When you stand on it again, press "
       "Pause.",
       0, true, "Back on the spot, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 12, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The twenty-ninth round's plan ("the tape", plan 11): the voice's tasks and marks again, one for one, with the
// wording the twenty-eighth round's run asked for: the two NPCs cannot be talked to from one spot, so the tester
// walks to each and stands where the talk ended; and a talk ends with the NPC's list closed, since a list left
// open was read as part of the stand after it.
std::vector<Task> tape_tasks() {
  using K = TaskKind;
  const char* const stand = "Where the talk ended, hands off the controls, no menu open, until the time is up.";
  const char* const finish =
      "Let every line play to its end: skip nothing. If a list of choices opens, close it without choosing. When "
      "the list is closed and you can move again, press Pause.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character and walk up to the smith, close enough to talk, but do not talk yet. Once about "
       "a minute has passed since your character loaded, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Walk to the other NPC and start talking. The moment they start speaking, press Pause.", 0, true,
       "They are speaking"},
      {K::Do, "Let them finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the smith again",
       "Walk back to the smith and start talking. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings and close every menu. Then talk to the smith. The moment "
       "you hear him speak, press Pause.",
       0, true, "I hear him speak"},
      {K::Do, "Let him finish",
       "Let him say all he has to say. If a list of choices opens, close it without choosing. When the list is "
       "closed and you can move again, press Pause.",
       0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The second NPC, subtitles still off",
       "Walk to the other NPC and start talking. The moment you hear them speak, press Pause.", 0, true,
       "I hear them speak"},
      {K::Do, "Let them finish",
       "Let them say all they have to say. If a list of choices opens, close it without choosing. When the list "
       "is closed and you can move again, press Pause.",
       0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Go where a spirit can be called",
       "Turn the subtitles back on. Travel to a place where the spirit icon shows and stand there, on foot, with "
       "no spirit out. Then press Pause.",
       0, true, "I stand there, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 12, false, ""},
      {K::Do, "Summon your spirits",
       "Use your spirit ashes without leaving the spot. When they stand there, press Pause.", 0, true,
       "My spirits are here"},
      {K::Wait, "Stay on the spot", "Stand where you stood, with them near, until the time is up.", 15, false, ""},
      {K::Do, "Walk off until they vanish",
       "Walk away until the spirits vanish, then walk back to the same spot. When you stand on it again, press "
       "Pause.",
       0, true, "Back on the spot, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 12, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The thirtieth round's plan ("the narrow tape", plan 12): four talks (the smith and the second NPC, with the
// subtitles on and then off), two stands with the smith half out of the picture (by its side, then by its top or
// bottom, the camera let go), and the spirits: the spot, the summoning, and the walk away until they vanish. The
// tester does not look for the spot again: in the twenty-ninth round it could not be found, since the spirits can
// be called once only. Fifteen marks, and the spirits' three spans where the voice's plan has them.
std::vector<Task> narrow_tasks() {
  using K = TaskKind;
  const char* const stand = "Where the talk ended, hands off the controls, no menu open, until the time is up.";
  const char* const finish =
      "Let every line play to its end: skip nothing. If a list of choices opens, close it without choosing. When "
      "the list is closed and you can move again, press Pause.";
  const char* const hear =
      "Let them say all they have to say. If a list of choices opens, close it without choosing. When the list "
      "is closed and you can move again, press Pause.";
  const char* const still = "Do not touch the camera or move until the time is up.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character, subtitles on, and walk up to the smith, close enough to talk, but do not talk "
       "yet. Once about a minute has passed since the load, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Walk to the other NPC and start talking. The moment they start speaking, press Pause.", 0, true,
       "They are speaking"},
      {K::Do, "Let them finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings and close every menu. Walk back to the smith and talk to "
       "him. The moment you hear him speak, press Pause.",
       0, true, "I hear him speak"},
      {K::Do, "Let him finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The second NPC, subtitles still off",
       "Walk to the other NPC and start talking. The moment you hear them speak, press Pause.", 0, true,
       "I hear them speak"},
      {K::Do, "Let them finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The smith, half out by the side",
       "Turn the subtitles back on. Stand a few steps from the smith and turn the camera until the left or right "
       "edge of the picture cuts him in half. Let go, then press Pause.",
       0, true, "A side edge cuts him in half"},
      {K::Wait, "Hold the picture", still, 10, false, ""},
      {K::Do, "The smith, half out by the top",
       "Now tilt the camera until the top or bottom edge of the picture cuts him in half. Let go of the camera, "
       "then press Pause.",
       0, true, "Top or bottom cuts him in half"},
      {K::Wait, "Hold the picture", still, 10, false, ""},
      {K::Do, "Go where a spirit can be called",
       "Travel to a place where the spirit icon shows and stand there, on foot, with no spirit out. Then press "
       "Pause.",
       0, true, "I stand there, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 10, false, ""},
      {K::Do, "Summon your spirits",
       "Use your spirit ashes without leaving the spot. When they stand there, press Pause.", 0, true,
       "My spirits are here"},
      {K::Wait, "Stay on the spot", "Stand where you stood, with them near, until the time is up.", 15, false, ""},
      {K::Do, "Walk off until they vanish",
       "Walk away slowly. They pulse first: keep walking until they vanish, then stop where you are and press "
       "Pause. There is no need to find the spot again.",
       0, true, "They have vanished"},
      {K::Wait, "Stand still", "Where you stopped, until the time is up.", 10, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The thirty-first round's plan ("the speaker's tape", plan 13): the thirtieth's four talks and its spirits, and
// in place of the two edges of the picture two stands with a prompt to talk showing and no talk (the smith's, then
// the second NPC's): the tape follows the character the prompt is for. Fifteen marks, the spans where plan 12 has
// them.
std::vector<Task> speaker_tasks() {
  using K = TaskKind;
  const char* const stand = "Where the talk ended, hands off the controls, no menu open, until the time is up.";
  const char* const finish =
      "Let every line play to its end: skip nothing. If a list of choices opens, close it without choosing. When "
      "the list is closed and you can move again, press Pause.";
  const char* const hear =
      "Let them say all they have to say. If a list of choices opens, close it without choosing. When the list "
      "is closed and you can move again, press Pause.";
  const char* const hold = "With the prompt showing, hands off the controls until the time is up.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character, subtitles on, and walk up to the smith, close enough to talk, but do not talk "
       "yet. Once about a minute has passed since the load, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Walk to the other NPC and start talking. The moment they start speaking, press Pause.", 0, true,
       "They are speaking"},
      {K::Do, "Let them finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings and close every menu. Walk back to the smith and talk to "
       "him. The moment you hear him speak, press Pause.",
       0, true, "I hear him speak"},
      {K::Do, "Let him finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The second NPC, subtitles still off",
       "Walk to the other NPC and start talking. The moment you hear them speak, press Pause.", 0, true,
       "I hear them speak"},
      {K::Do, "Let them finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The smith's prompt, without talking",
       "Turn the subtitles back on. Walk up to the smith until the prompt to talk shows, and do not talk. Then "
       "press Pause.",
       0, true, "His prompt shows, no talk"},
      {K::Wait, "Hold still", hold, 10, false, ""},
      {K::Do, "The second NPC's prompt",
       "Walk up to the other NPC until the prompt to talk shows, and do not talk. Then press Pause.", 0, true,
       "Their prompt shows, no talk"},
      {K::Wait, "Hold still", hold, 10, false, ""},
      {K::Do, "Go where a spirit can be called",
       "Travel to a place where the spirit icon shows and stand there, on foot, with no spirit out. Then press "
       "Pause.",
       0, true, "I stand there, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 10, false, ""},
      {K::Do, "Summon your spirits",
       "Use your spirit ashes without leaving the spot. When they stand there, press Pause.", 0, true,
       "My spirits are here"},
      {K::Wait, "Stay on the spot", "Stand where you stood, with them near, until the time is up.", 15, false, ""},
      {K::Do, "Walk off until they vanish",
       "Walk away slowly. They pulse first: keep walking until they vanish, then stop where you are and press "
       "Pause. There is no need to find the spot again.",
       0, true, "They have vanished"},
      {K::Wait, "Stand still", "Where you stopped, until the time is up.", 10, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The thirty-second round's plan ("the lines", plan 14): the thirty-first's four talks and its spirits, without the
// two prompts. The tape holds the game's talk record this time, and its fields are watched ten times a second.
// Thirteen marks.
std::vector<Task> lines_tasks() {
  using K = TaskKind;
  const char* const stand = "Where the talk ended, hands off the controls, no menu open, until the time is up.";
  const char* const finish =
      "Let every line play to its end: skip nothing. If a list of choices opens, close it without choosing. When "
      "the list is closed and you can move again, press Pause.";
  const char* const hear =
      "Let them say all they have to say. If a list of choices opens, close it without choosing. When the list "
      "is closed and you can move again, press Pause.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character, subtitles on, and walk up to the smith, close enough to talk, but do not talk "
       "yet. Once about a minute has passed since the load, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Walk to the other NPC and start talking. The moment they start speaking, press Pause.", 0, true,
       "They are speaking"},
      {K::Do, "Let them finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings and close every menu. Walk back to the smith and talk to "
       "him. The moment you hear him speak, press Pause.",
       0, true, "I hear him speak"},
      {K::Do, "Let him finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "The second NPC, subtitles still off",
       "Walk to the other NPC and start talking. The moment you hear them speak, press Pause.", 0, true,
       "I hear them speak"},
      {K::Do, "Let them finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Go where a spirit can be called",
       "Turn the subtitles back on. Travel to a place where the spirit icon shows and stand there, on foot, with "
       "no spirit out. Then press Pause.",
       0, true, "I stand there, no spirit"},
      {K::Wait, "Stand still", "On that spot, until the time is up.", 10, false, ""},
      {K::Do, "Summon your spirits",
       "Use your spirit ashes without leaving the spot. When they stand there, press Pause.", 0, true,
       "My spirits are here"},
      {K::Wait, "Stay on the spot", "Stand where you stood, with them near, until the time is up.", 15, false, ""},
      {K::Do, "Walk off until they vanish",
       "Walk away slowly. They pulse first: keep walking until they vanish, then stop where you are and press "
       "Pause. There is no need to find the spot again.",
       0, true, "They have vanished"},
      {K::Wait, "Stand still", "Where you stopped, until the time is up.", 10, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The thirty-third read-only round (plan 16, "the reader"): the thirty-second round's hold with three talks, the
// third with the subtitles off, and nothing after. EldenNet's own reader reads the game's talk record through the
// build's table while the tape and the watch read it their ways (Engine's K155). Eight marks: the stand by the
// smith, each talk's begin and end, and the last stand's end.
std::vector<Task> reader_tasks() {
  using K = TaskKind;
  const char* const stand = "Where the talk ended, hands off the controls, no menu open, until the time is up.";
  const char* const finish =
      "Let every line play to its end: skip nothing. If a list of choices opens, close it without choosing. When "
      "the list is closed and you can move again, press Pause.";
  const char* const hear =
      "Let him say all he has to say. If a list of choices opens, close it without choosing. When the list is "
      "closed and you can move again, press Pause.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character, subtitles on, and walk up to the smith, close enough to talk, but do not talk "
       "yet. Once about a minute has passed since the load, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Walk to the other NPC and start talking. The moment they start speaking, press Pause.", 0, true,
       "They are speaking"},
      {K::Do, "Let them finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Subtitles off, then the smith",
       "Turn the subtitles off in the game's settings and close every menu. Walk back to the smith and talk to "
       "him. The moment you hear him speak, press Pause.",
       0, true, "I hear him speak"},
      {K::Do, "Let him finish", hear, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, true, ""},
      {K::End, "Quit the game",
       "Turn the subtitles back on if you like, then quit as you usually do. Whatever happened on the way, send "
       "the files: the round's own line below says what it gathered.",
       0, false, ""},
  };
}

// The thirty-fourth read-only round (plan 17, "the talk as events"): the thirty-third round's hold and its eight
// marks, with the subtitles left as they are: the stand by the smith, three talks (the smith, a second NPC, the
// smith again), each with its begin and its end, and the last stand's end. EldenNet's reader puts the talk
// record's speaker and line into its snapshot, and Augur, on the reader's thread, tells each talk and each line as
// an event of its own, which the report holds against the tester's presses (Engine's K192, K196).
std::vector<Task> events_tasks() {
  using K = TaskKind;
  const char* const stand = "Where the talk ended, hands off the controls, no menu open, until the time is up.";
  const char* const finish =
      "Let every line play to its end: skip nothing. If a list of choices opens, close it without choosing. When "
      "the list is closed and you can move again, press Pause.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character and walk up to the smith, close enough to talk, but do not talk yet. Once about "
       "a minute has passed since the load, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the second NPC",
       "Walk to the other NPC and start talking. The moment they start speaking, press Pause.", 0, true,
       "They are speaking"},
      {K::Do, "Let them finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, false, ""},
      {K::Do, "Talk to the smith again",
       "Walk back to the smith and talk to him once more. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish", finish, 0, true, "List closed, I can move"},
      {K::Wait, "Stand still", stand, 8, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

// The thirty-fifth read-only round (plan 18, "the menus by family"; Engine's K211): one talk with the smith, whose
// own menu is then held open, then a page of that menu, the Hold's shop, the main menu and the map, each held ten
// seconds between two marks, so that EldenNet's reader and the tape each read the game's menus by family. Fifteen
// marks: by the smith; he speaks; his menu is open; that hold's end; a page of it is open; that hold's end; closed;
// the shop is open; that hold's end; closed; the main menu is open; that hold's end; the map is open; that hold's
// end; closed. Keyboard and mouse only.
std::vector<Task> families_tasks() {
  using K = TaskKind;
  const char* const hold = "Leave it as it is: choose nothing, close nothing, hands off, until the time is up.";
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character and walk up to the smith, close enough to talk, but do not talk yet. Once about "
       "a minute has passed since the load, press Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish, and leave his menu open",
       "Let every line play to its end: skip nothing. When his own menu opens, choose nothing and do not close it: "
       "press Pause.",
       0, true, "His menu is open"},
      {K::Wait, "Leave his menu open", hold, 10, true, ""},
      {K::Do, "Open a page of his menu",
       "Choose the first entry of his menu, so that its page opens. Change nothing and confirm nothing in it. When "
       "the page shows, press Pause.",
       0, true, "The page is open"},
      {K::Wait, "Leave the page open", hold, 10, true, ""},
      {K::Do, "Close the page and his menu",
       "Close them without changing anything, until you can move again. Then press Pause.", 0, true,
       "Closed, I can move"},
      {K::Wait, "Stand still", "Hands off the keyboard and the mouse until the time is up.", 8, false, ""},
      {K::Do, "Open the shop in the Roundtable Hold",
       "Walk to the Hold's merchant and open the shop, so that the list of goods shows. Buy and sell nothing. When "
       "the list shows, press Pause.",
       0, true, "The shop is open"},
      {K::Wait, "Leave the shop open", hold, 10, true, ""},
      {K::Do, "Close the shop", "Close it without buying anything, until you can move again. Then press Pause.", 0,
       true, "Closed, I can move"},
      {K::Do, "Open the main menu",
       "Open the game's main menu with the keyboard (Esc), and open nothing inside it. When it shows, press Pause.",
       0, true, "The main menu is open"},
      {K::Wait, "Leave the main menu open", hold, 10, true, ""},
      {K::Do, "Close the main menu and open the map",
       "Close the main menu, then open the map with the keyboard. When the map shows, press Pause.", 0, true,
       "The map is open"},
      {K::Wait, "Leave the map open", hold, 10, true, ""},
      {K::Do, "Close the map", "Close the map. When you can move again, press Pause.", 0, true,
       "Closed, I can move"},
      {K::End, "Stand a few seconds, then quit the game",
       "Stand still for about five seconds, then quit as you usually do. Whatever happened on the way, send the "
       "files: the round's own line below says what it gathered.",
       0, false, ""},
  };
}

// The thirty-sixth read-only round (plan 19, "the foes watch"; Engine's K229 and K237, the owner's word of
// 2026-12-19): no tasks and no time limit. The tester plays their own game for as long as they like, and the round
// notes where the HUD names a character near by, and how the flags of the great foes' sheet move. No mark at all.
std::vector<Task> foes_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::End, "Play as you like, then quit the game",
       "Load your character and play your own game, for as long as you like: there is nothing to press and no "
       "time limit. Fight any great foe you meet. When you have had enough, quit as you usually do, then send the "
       "files.",
       0, false, ""},
  };
}

// ---- A package's focused jobs (plans 20 to 23; the owner, 2026-12-20; Engine's K301 and K303) ----
//
// Each is a short run of its own, with its own folder, and each runs the foes watch too: a picture of the game's
// window goes with every press of Pause (while a save is loaded), so a press says what was on the screen. The
// marks of each are proto::watch::job_marks. Keyboard and mouse only.

namespace {

constexpr const char* kStill = "Hands off the keyboard and the mouse until the time is up.";
constexpr const char* kJobEndTitle = "Stand a few seconds, then quit the game";
constexpr const char* kJobEnd =
    "Stand still for about five seconds, then quit the game as you usually do. Whatever happened on the way, this "
    "job's files are kept in its own folder: go on with the next job.";

Task title_wait() {
  return {TaskKind::Round, "Wait at the title screen",
          "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""};
}

}  // namespace

// Job 1, "the tables" (plan 20): the game's two stores of tables (its text and its parameters) walked whole, by
// counts, ids and lengths only: once at the title, at rest, and once more in the world; then one talk with the
// smith, whose lines' ids the walk looks up. Four marks: by the smith; he speaks; his menu is open; closed.
std::vector<Task> tables_tasks() {
  using K = TaskKind;
  return {
      title_wait(),
      {K::Wait, "Stay at the title screen",
       "EldenNet walks the game's tables for the first time. Do not load a save until the time is up.", 60, false,
       ""},
      {K::Do, "Go to the smith in the Roundtable Hold",
       "Load your usual character and walk up to the smith, close enough to talk, but do not talk yet. Then press "
       "Pause.",
       0, true, "I stand by the smith"},
      {K::Wait, "Stand still", "EldenNet walks the tables a second time. Hands off until the time is up.", 60, false,
       ""},
      {K::Do, "Talk to the smith", "Start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish, and leave his menu open",
       "Let every line play to its end: skip nothing. When his own menu opens, choose nothing: press Pause.", 0,
       true, "His menu is open"},
      {K::Do, "Close his menu", "Close it without changing anything. When you can move again, press Pause.", 0,
       true, "Closed, I can move"},
      {K::End, kJobEndTitle, kJobEnd, 0, false, ""},
  };
}

// Job 2, "the place" (plan 21): where the main player is and what screen the game shows, across three travels, one
// talk with the smith and his menu, and the main menu. Eleven marks: in the world; after each of three travels; he
// speaks; his menu is open; that hold's end; closed; the main menu is open; that hold's end; closed. The job ends
// at the title screen, so that the title is read once more after a save was loaded.
std::vector<Task> place_tasks() {
  using K = TaskKind;
  const char* const hold = "Leave it as it is: choose nothing, close nothing, hands off, until the time is up.";
  return {
      title_wait(),
      {K::Wait, "Stay at the title screen", "Do not load a save until the time is up.", 20, false, ""},
      {K::Do, "Load your usual character", "When you stand in the world and can move, press Pause.", 0, true,
       "I am in the world"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Travel to a site of grace out in the open",
       "Open the map and travel to a site of grace under the open sky, in another region than the one you are in. "
       "When you can move again, press Pause.",
       0, true, "I have arrived"},
      {K::Wait, "Stand still", kStill, 40, false, ""},
      {K::Do, "Travel to a site of grace indoors or underground",
       "Travel to a site of grace inside a cave, a catacomb, a castle or below ground. When you can move again, "
       "press Pause.",
       0, true, "I have arrived"},
      {K::Wait, "Stand still", kStill, 40, false, ""},
      {K::Do, "Travel to the Roundtable Hold", "When you can move again, press Pause.", 0, true, "I have arrived"},
      {K::Wait, "Stand still", kStill, 40, false, ""},
      {K::Do, "Talk to the smith",
       "Walk up to the smith and start talking to him. The moment he starts speaking, press Pause.", 0, true,
       "He is speaking"},
      {K::Do, "Let him finish, and leave his menu open",
       "Let every line play to its end: skip nothing. When his own menu opens, choose nothing: press Pause.", 0,
       true, "His menu is open"},
      {K::Wait, "Leave his menu open", hold, 10, true, ""},
      {K::Do, "Close his menu", "Close it without changing anything. When you can move again, press Pause.", 0,
       true, "Closed, I can move"},
      {K::Do, "Open the main menu",
       "Open the game's main menu with the keyboard (Esc), and open nothing inside it. When it shows, press Pause.",
       0, true, "The main menu is open"},
      {K::Wait, "Leave the main menu open", hold, 10, true, ""},
      {K::Do, "Close the main menu", "When you can move again, press Pause.", 0, true, "Closed, I can move"},
      {K::End, "Quit to the title screen, then quit the game",
       "Use the game's own menu to quit to the title screen. Stay at the title for about ten seconds, then quit the "
       "game. This job's files are kept in its own folder: go on with the next job.",
       0, false, ""},
  };
}

// Job 4, "the settings" (plan 22), the last of a sitting since it ends on another character (Engine's K306): the character's sheet and the game's settings, each changed once and put back:
// the subtitles off and on, the first right-hand weapon off and on; then another character of the tester's, so
// that what a character is made with (and never changes) differs once in the run. Seven marks: in the world;
// subtitles off; on; the weapon off; on; the other character in the world; the last stand's end.
std::vector<Task> settings_tasks() {
  using K = TaskKind;
  const std::string closed = "Close every menu. When you can move again, press Pause.";
  return {
      title_wait(),
      {K::Do, "Load your usual character", "When you stand in the world and can move, press Pause.", 0, true,
       "I am in the world"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Turn the subtitles off",
       "In the game's settings, under sound and display, set the subtitles to off. " + closed, 0, true,
       "Subtitles off, menus closed"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Turn the subtitles on again", "Set the subtitles back to on. " + closed, 0, true,
       "Subtitles on, menus closed"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Take off your first right-hand weapon",
       "On the equipment page, empty the first right-hand slot. " + closed, 0, true, "Weapon off, menus closed"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Put the same weapon back", "Put it back into the first right-hand slot. " + closed, 0, true,
       "Weapon on, menus closed"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Load another character",
       "Use the game's own menu to quit to the title screen, not out of the game. There choose Load Game, not "
       "Continue, and take another character than your usual one: if you can, one that began as another class. "
       "(With one character only, this part is not needed: quit the game now instead.) When you stand in the world "
       "and can move, press Pause.",
       0, true, "I am in the world"},
      {K::Wait, "Stand still", kStill, 20, true, ""},
      {K::End, "Stand a few seconds, then quit the game",
       "Stand still for about five seconds, then quit the game as you usually do. That was the last job: send the "
       "files as the package's note says.",
       0, false, ""},
  };
}

// Job 3, "the great foe" (plan 23): what the game keeps of a fight. A critical hit from
// behind, one hit taken, then a great foe, won or lost. Five marks: in the world; the critical hit done; the hit
// taken; before the great foe; the fight over. No press inside a fight: the round reads all the while.
std::vector<Task> great_tasks() {
  using K = TaskKind;
  return {
      title_wait(),
      {K::Do, "Load your usual character",
       "Load it somewhere with no enemy near. When you stand in the world and can move, press Pause.", 0, true,
       "I am in the world"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::Do, "Strike an enemy from behind",
       "Find an ordinary enemy that has not seen you and land a critical hit from behind (a backstab). There is "
       "nothing to press in the fight: when it is over and you are safe, press Pause.",
       0, true, "Done, I am safe"},
      {K::Do, "Take one hit",
       "Let an ordinary enemy hit you once. When you have lost some health and are safe again, press Pause. Heal "
       "as you like afterwards.",
       0, true, "I have been hit"},
      {K::Wait, "Stand still", kStill, 10, false, ""},
      {K::Do, "Go to a great foe",
       "Go to a great foe, one whose health bar shows across the bottom of the screen: any you can reach will do. "
       "Stop before its bar shows, and press Pause.",
       0, true, "I stand before it"},
      {K::Do, "Fight the great foe",
       "Fight it, and win or lose as it comes: there is nothing to press in the fight. When it is over (the foe "
       "has fallen, or you stand in the world again after falling), press Pause.",
       0, true, "The fight is over"},
      {K::Wait, "Stand still", kStill, 15, false, ""},
      {K::End, kJobEndTitle, kJobEnd, 0, false, ""},
  };
}

}  // namespace

// A job file's steps (job_file.hpp), between the wait at the title and the closing step, which are the program's own
// words unless the file has an [end]. A wait with no words of its own is a stand.
std::vector<Task> job_tasks(const en::gal::job::JobFile& job) {
  std::vector<Task> tasks;
  tasks.reserve(job.steps.size() + 2);
  tasks.push_back(title_wait());
  for (const en::gal::job::Step& s : job.steps) {
    if (s.wait) {
      tasks.push_back({TaskKind::Wait, s.title, s.detail.empty() ? std::string(kStill) : s.detail, s.seconds, s.mark, ""});
    } else {
      tasks.push_back({TaskKind::Do, s.title, s.detail, 0, true, s.button});
    }
  }
  tasks.push_back({TaskKind::End, job.end_title.empty() ? std::string(kJobEndTitle) : job.end_title,
                   job.end_detail.empty() ? std::string(kJobEnd) : job.end_detail, 0, false, ""});
  return tasks;
}

namespace {

// The body's run (plan 15), a run of its own beside the thirty-second round, on another character: fifteen seconds
// by a body the game left where a quest's character died, then fifteen beside a living NPC. Plan 14's reading.
// Four marks: by the body, that stand's end, by the living NPC, that stand's end.
std::vector<Task> body_tasks() {
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Do, "Stand by the body",
       "Load the character whose quest left the body, and walk up to the body until you stand right beside it. "
       "Touch nothing. Once about a minute has passed since the load, press Pause.",
       0, true, "I stand beside the body"},
      {K::Wait, "Stay by the body", "Right beside it, hands off the controls, until the time is up.", 15, true, ""},
      {K::Do, "Stand by a living NPC",
       "Walk up to a living NPC, close enough to talk, but do not talk. The nearer to the body the better. Then "
       "press Pause.",
       0, true, "I stand beside a living NPC"},
      {K::Wait, "Stay by the NPC", "Beside them, hands off the controls, until the time is up.", 15, true, ""},
      {K::End, "Quit the game",
       "Quit as you usually do. Whatever happened on the way, send the files: the round's own line below says "
       "what it gathered.",
       0, false, ""},
  };
}

}  // namespace

std::vector<Task> read_tasks(std::uint32_t plan) {
  if (plan == 1) return survey_tasks();
  if (plan == 2) return sheet_tasks();
  if (plan == 3) return stay_tasks();
  if (plan == 4) return tour_tasks();
  if (plan == 5) return twice_tasks();
  if (plan == 6) return menus_tasks();
  if (plan == 7) return camera_tasks();
  if (plan == 8) return sets_tasks();
  if (plan == 9) return talk_tasks();
  if (plan == 10) return voice_tasks();
  if (plan == 11) return tape_tasks();
  if (plan == 12) return narrow_tasks();
  if (plan == 13) return speaker_tasks();
  if (plan == 14) return lines_tasks();
  if (plan == 15) return body_tasks();
  if (plan == 16) return reader_tasks();
  if (plan == 17) return events_tasks();
  if (plan == 18) return families_tasks();
  if (plan == 19) return foes_tasks();
  if (plan == proto::watch::kPlanTables) return tables_tasks();
  if (plan == proto::watch::kPlanPlace) return place_tasks();
  if (plan == proto::watch::kPlanSettings) return settings_tasks();
  if (plan == proto::watch::kPlanGreat) return great_tasks();
  // The fourteenth read-only round. First the save's slot, by the two numbers it must read: the last character of
  // the tester's list is loaded, then the usual one (the owner agreed, 2026-11-23, and the owner's save file gave
  // their slots). Then, with the usual character, the parts watch's phases: standing, walking, standing, one hit,
  // one heal. The waits of those phases are marked, so that the round knows when each ends; the hit and the heal
  // are the tester's to confirm.
  using K = TaskKind;
  return {
      {K::Round, "Wait at the title screen",
       "EldenNet is reading the game. Do not load a save yet: this row turns grey when it is time.", 0, false, ""},
      {K::Wait, "Stay at the title screen", "EldenNet takes its first look at the title. Do not load a save yet.",
       30, false, ""},
      {K::Do, "Load the last character in your list",
       "Choose Load Game, not Continue, and take the character at the bottom of the list. When you stand in the "
       "world, press Pause.",
       0, true, "I am in the world"},
      {K::Wait, "Stay in the world", "Anything will do. Stay in the world until the time is up.", 45, false, ""},
      {K::Do, "Quit to the title screen",
       "Use the game's own menu to quit to the title screen, not out of the game. When the title screen shows, "
       "press Pause.",
       0, true, "The title screen shows"},
      {K::Wait, "Stay at the title screen", "Do not load a save until the time is up.", 20, false, ""},
      {K::Do, "Load your usual character",
       "Choose Load Game and take the character you test with. When you stand in the world, press Pause, and "
       "then let go of the controls.",
       0, true, "I am in the world again"},
      {K::Wait, "Stand still", "Hands off the controls until the time is up: do not move, turn or open a menu.", 90,
       true, ""},
      {K::Wait, "Walk about", "Keep walking until the time is up, on foot: no riding, no fighting.", 30, true, ""},
      {K::Wait, "Stand still again", "Hands off the controls until the time is up.", 20, true, ""},
      {K::Do, "Take one hit",
       "Let an enemy hit you once, or take a small fall. When you have lost some health, press Pause. Do not heal "
       "yet.",
       0, true, "I have been hit"},
      {K::Do, "Heal", "Drink a flask, or heal another way. When your health is back up, press Pause.", 0, true,
       "I have healed"},
      {K::Wait, "Stand still", "A few seconds more, hands off the controls.", 10, false, ""},
      {K::End, "Quit the game", "The round is done: there is nothing more to press. Quit as you usually do.", 0, false,
       ""},
  };
}

}  // namespace en::launcher
