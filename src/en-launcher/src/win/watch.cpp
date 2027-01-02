// The crash watcher (O71) and the development console with the Mark (O90): the watch block's mapping and events, and
// the loop that watches the game until it ends (win.hpp).
#include <algorithm>
#include <array>
#include <new>
#include <string>
#include <vector>

#include <fstream>

#include "en/launcher/appid.hpp"
#include "en/launcher/observer_tasks.hpp"
#include "en/launcher/s0.hpp"
#include "en/launcher/save_compare.hpp"
#include "en/launcher/steps_place.hpp"
#include "win.hpp"

namespace en::launcher::win {

namespace w = proto::watch;
namespace st = proto::steps;

namespace {

// How the game's window stands, as two flags (the twenty-second read-only round: GraceUI's question, with the
// owner's word, O151). Asked of Windows from here, outside the game, by ordinary queries of the window: whether it
// has a frame (0), fills its monitor with none (1: borderless or fullscreen, which only the swap chain could
// tell apart) or is another kind (2); and whether a display scale above 100% is on, for that monitor or for the
// window. No size is kept or written.
struct GameWindow {
  unsigned mode = 0;
  bool scaled = false;
};
GameWindow game_window_flags(HWND game) noexcept {
  GameWindow out;
  const auto style = static_cast<DWORD>(GetWindowLongPtrW(game, GWL_STYLE));
  RECT window{};
  MONITORINFOEXW monitor{};
  monitor.cbSize = sizeof monitor;
  const bool placed = GetWindowRect(game, &window) != FALSE &&
                      GetMonitorInfoW(MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST), &monitor) != FALSE;
  const bool fills = placed && window.left <= monitor.rcMonitor.left && window.top <= monitor.rcMonitor.top &&
                     window.right >= monitor.rcMonitor.right && window.bottom >= monitor.rcMonitor.bottom;
  out.mode = (style & WS_CAPTION) == WS_CAPTION ? 0u : fills ? 1u : 2u;
  // A scale shows in one of three ways, by how this process and the game's stand to it: the window's own DPI, the
  // system's, or a monitor that has more pixels than the width Windows tells a process that knows of no scale.
  DEVMODEW mode{};
  mode.dmSize = sizeof mode;
  const bool wider = placed && EnumDisplaySettingsW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode) != FALSE &&
                     static_cast<long>(mode.dmPelsWidth) > monitor.rcMonitor.right - monitor.rcMonitor.left;
  out.scaled = GetDpiForWindow(game) > 96 || GetDpiForSystem() > 96 || wider;
  return out;
}

constexpr int kMarkHotkey = 0x454E;  // the Mark's hotkey id ("EN")
#if defined(EN_LAUNCHER_SHOTS)
constexpr int kNoteHotkey = 0x454F;  // and the note box's
constexpr int kPictureHotkey = 0x4552;  // and the tester's own picture's
#endif
constexpr int kWrongHotkey = 0x4550, kSkipHotkey = 0x4551;  // "it went wrong" and "skip" (answers.hpp)
constexpr int kWrongHotkey1 = 0x4554;  // the first by the number block's own key too, where NumLock makes it a 1
constexpr int kMoveHotkey = 0x4553;  // the list to the screen's other side, where the game's own picture has it

#if defined(EN_LAUNCHER_SHOTS)
constexpr std::uint64_t kSaidMs = 4000;  // what a key has just done stands in the list for so long

// The list out of the game's own picture for as long as a picture of the game is taken, as the panel's window is left
// out of it: EldenNet draws nothing in its place once asked, and counts each frame without it. Three such frames have
// taken the last one with it off the screen; where none come, a sixth of a second is enough.
class ListAway {
 public:
  explicit ListAway(proto::steps::Share* share) : share_(share) {
    if (share_ == nullptr || !proto::steps::in_picture(*share_, mono_ms())) {
      share_ = nullptr;
      return;
    }
    const std::uint32_t before = share_->gone.load(std::memory_order_acquire);
    share_->away.store(1, std::memory_order_release);
    for (const std::uint64_t at = mono_ms();
         share_->gone.load(std::memory_order_acquire) - before < 3 && mono_ms() - at < 160;) {
      Sleep(4);
    }
  }
  ~ListAway() {
    if (share_ != nullptr) share_->away.store(0, std::memory_order_release);
  }
  ListAway(const ListAway&) = delete;
  ListAway& operator=(const ListAway&) = delete;

 private:
  proto::steps::Share* share_;
};
#endif

std::wstring object_name(std::wstring_view prefix, DWORD pid) { return std::wstring(prefix) + std::to_wstring(pid); }

// eldennet.dll's report of an S0 run, from the run's folder (s0.hpp), or nothing.
std::optional<S0Facts> read_report(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::string text(kMaxSpikeReportBytes + 1, '\0');
  in.read(text.data(), static_cast<std::streamsize>(text.size()));
  text.resize(static_cast<std::size_t>(in.gcount()));
  return read_s0_facts(text);
}

}  // namespace

std::optional<WatchBlock> WatchBlock::open(DWORD pid) {
  WatchBlock wb;
  wb.mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(w::kBlockSize),
                                   object_name(w::kBlockPrefix, pid).c_str());
  if (wb.mapping_ == nullptr) return std::nullopt;
  wb.created_ = GetLastError() != ERROR_ALREADY_EXISTS;
  void* view = MapViewOfFile(wb.mapping_, FILE_MAP_ALL_ACCESS, 0, 0, w::kBlockSize);
  if (view == nullptr) return std::nullopt;
  if (wb.created_) {
    wb.block_ = ::new (view) w::Block();  // the creator constructs it in the zeroed page
    w::initialise(*wb.block_, pid);
  } else {
    // SAFETY: EldenNet created the block in this page (watch.hpp); its magic, version and size are checked first.
    wb.block_ = static_cast<w::Block*>(view);
    for (int i = 0; i < 50 && !w::valid(*wb.block_); ++i) Sleep(20);
    if (!w::valid(*wb.block_)) {
      UnmapViewOfFile(view);
      wb.block_ = nullptr;
      return std::nullopt;
    }
  }
  wb.crash_ = CreateEventW(nullptr, FALSE, FALSE, object_name(w::kCrashEventPrefix, pid).c_str());
  wb.ack_ = CreateEventW(nullptr, FALSE, FALSE, object_name(w::kAckEventPrefix, pid).c_str());
  if (wb.crash_ == nullptr || wb.ack_ == nullptr) return std::nullopt;
  return std::optional<WatchBlock>(std::move(wb));
}

WatchBlock::WatchBlock(WatchBlock&& o) noexcept
    : mapping_(std::exchange(o.mapping_, nullptr)),
      crash_(std::exchange(o.crash_, nullptr)),
      ack_(std::exchange(o.ack_, nullptr)),
      block_(std::exchange(o.block_, nullptr)),
      created_(o.created_) {}

WatchBlock::~WatchBlock() {
  if (block_ != nullptr) UnmapViewOfFile(block_);
  for (HANDLE h : {crash_, ack_, mapping_}) {
    if (h != nullptr) CloseHandle(h);
  }
}

std::optional<StepsShare> StepsShare::make(DWORD pid) {
  StepsShare s;
  s.mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                  static_cast<DWORD>(st::kShareSize), object_name(st::kSharePrefix, pid).c_str());
  if (s.mapping_ == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) return std::nullopt;
  void* view = MapViewOfFile(s.mapping_, FILE_MAP_ALL_ACCESS, 0, 0, st::kShareSize);
  if (view == nullptr) return std::nullopt;
  s.share_ = ::new (view) st::Share();  // constructed in the zeroed pages, as the block is
  st::prepare(*s.share_, pid);
  return std::optional<StepsShare>(std::move(s));
}

StepsShare::StepsShare(StepsShare&& o) noexcept
    : mapping_(std::exchange(o.mapping_, nullptr)), share_(std::exchange(o.share_, nullptr)) {}

StepsShare::~StepsShare() {
  if (share_ != nullptr) UnmapViewOfFile(share_);
  if (mapping_ != nullptr) CloseHandle(mapping_);
}

void WatchBlock::ack_crash() const {
  block_->crash.state.store(static_cast<std::uint32_t>(w::CrashState::Taken), std::memory_order_release);
  SetEvent(ack_);
}

void close_game(HANDLE process, DWORD pid, DWORD grace_ms) {
  if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) return;
  if (close_windows(pid) > 0 && WaitForSingleObject(process, grace_ms) == WAIT_OBJECT_0) return;
  TerminateProcess(process, kClosedByLauncher);
  WaitForSingleObject(process, 10000);
}

WatchResult watch_game(HANDLE process, DWORD pid, const WatchBlock& wb, const WatchPlan& plan) {
  WatchResult r;
  w::Block& b = wb.block();
  b.control.spike.store(static_cast<std::uint32_t>(plan.spike), std::memory_order_relaxed);
  b.control.watcher_pid.store(GetCurrentProcessId(), std::memory_order_release);
  bool hotkey = false;
  bool ring = false;  // the launcher stamps the Marks: by its hotkey, and in the read-only round by the tasks
  // Beside a package's list of steps; one without a step says only that the list could not be read (win/main.cpp).
  const bool listed = plan.steps != nullptr && !plan.steps->steps.empty();
  if (plan.console || listed) {
    hotkey = RegisterHotKey(nullptr, kMarkHotkey, MOD_NOREPEAT, VK_PAUSE) != 0;
    say("mark hotkey=pause registered=%d", hotkey ? 1 : 0);
    // A list's Pause stays the launcher's: GraceUI's hotkeys rest while its menu is open, and a step may ask for that
    // menu (WHY§1984). EldenNet then asks GraceUI for none; said before the ring is, which it would ask for one by.
    const auto keep_pause = [&] {
      if (plan.steps_share != nullptr) plan.steps_share->pause_held.store(hotkey ? 1 : 0, std::memory_order_release);
    };
    keep_pause();
    if (hotkey || plan.read) {
      w::launcher_holds(b.marks);
      ring = true;
      if (w::mark_source(b.marks) != w::MarkSource::Launcher) {
        // EldenNet's own Mark took the ring first (GraceUI's hotkey on Pause): the key is its.
        if (hotkey) UnregisterHotKey(nullptr, kMarkHotkey);
        hotkey = false;
        ring = false;
        say("mark hotkey=pause released=1 source=%s", w::to_string(w::mark_source(b.marks)));
      }
    }
    keep_pause();
  }
  std::uint32_t marks_seen = b.marks.count.load(std::memory_order_acquire);
  const auto own_mark = [&](std::uint64_t at) {
    const std::uint32_t n = w::add_mark(b.marks, at);
    marks_seen = n;
    r.record.marks.push_back(at);
    say("mark n=%u mono_ms=%llu", n, static_cast<unsigned long long>(at));
  };
  const std::uint64_t t0 = mono_ms();
  // The counter that every program on the PC shares, beside this log's own time: whatever another of EldenNet's files
  // times by it (a kept request, a reply) can be laid beside this run's marks, notes and pictures.
  say("clock mono_ms=%llu", static_cast<unsigned long long>(t0));
  std::uint64_t modules_at = 0;
  std::uint64_t last_print = 0;
  std::uint64_t last_connections = 0;
  bool window_seen = false;
  std::uint64_t window_last = 0;  // the last poll that found the game's window (O115)
  bool appid_done = !plan.remove_appid || *plan.remove_appid != RemoveAfter::Window || !plan.appid;
  bool crash_requested = false;
  std::uint64_t crash_deadline = 0;
  bool closing = false;
  DllStatus printed;
  w::InitState seen = w::InitState::None;
  // The read-only round's steps (--read), each told once as it changes.
  std::optional<ReadStep> read_said;
  const auto read_tell = [&](ReadStep step, std::uint32_t named, std::uint32_t of) {
    read_said = step;
    say("read step=%s named=%u of=%u", read_word(step), named, of);
    console_line(read_text(step, named, of, !w::is_pictured(plan.read_plan)), "EldenNet read: ");
  };
  if (plan.read) read_tell(ReadStep::Asked, 0, 0);
  // The tester's tasks (--read; an S0 run's, s0.hpp; a run of GraceUI's observer, observer_tasks.hpp): the list, its
  // panel beside the game, and a line for each task as it is done. The Pause key (or a click on the panel's button)
  // confirms the task under way; a marked task's confirmation stamps a Mark, which the round reads and a spike's files
  // keep. Once the ring is EldenNet's (its own Mark on Pause, a GraceUI hotkey), the launcher has no key: in a spike's
  // run each new Mark in the ring confirms the task under way instead, and the launcher stamps none.
  const bool s0 = s0_run(plan.spike) && plan.s0_report.has_value();
  const bool observer = w::observer_run(plan.spike) && plan.run_dir.has_value();
  const std::string who = plan.read ? std::string("EldenNet read: ")
                          : plan.steps != nullptr ? std::string("EldenNet steps: ")
                          : s0      ? s0_who(plan.spike)
                                    : observer_who(plan.spike);
  std::optional<TaskList> tasks;
  TaskPanel panel;
  std::uint64_t stands_at = 0;  // how the panel stands on the screen: looked at once a second, told when it changes
  std::optional<std::pair<TaskPanel::Stands, unsigned>> stands_told;
  bool panel_placed = false;
  std::uint64_t placed_at = 0;
  std::string panel_footer;
  bool trial_stopped = false;       // a job of the trials: the tester's key was struck, and nothing is changed any more
  std::string gathered_line;        // the round's own line for the run, once it has judged every marked task
  std::uint32_t gathered_seen = 0;  // the block's probe_gathered as last read
  bool window_said = false;         // the tour's plan: the game's window's two flags are in the log
  bool left_seen = false;           // the block's kGatherLeft as last read (plan 13: the round has left)
  // The round's word that it has left, and that it stirred after: a line each, with the log's own time.
  const auto tell_left = [&](std::uint32_t word) {
    const bool left = (word & w::kGatherLeft) != 0;
    if (left == left_seen) return;
    left_seen = left;
    say(left ? "round left" : "round stirred");
  };
  std::string share_said;         // the list's words as last written for the game's picture
  bool in_front = true;           // the game's window is, or one of the launcher's own (the note box)
  StepsPlace steps_place;         // whether the list stands in the game's picture or in the panel's window
  std::optional<bool> in_game;    // the picture has the list: as last told
  bool list_left = false;         // the tester has put it at the screen's left
  std::string said;               // what a key has just done, in the list for kSaidMs
  std::uint64_t said_until = 0;
#if defined(EN_LAUNCHER_SHOTS)
  bool writing = false;           // the list shows the note the tester writes: no picture is to have that in it
  const auto tell_said = [&](std::string text) {
    said = std::move(text);
    said_until = mono_ms() + kSaidMs;
  };
#endif
  const auto tell_task = [&](std::uint64_t at) {
    if (tasks->finished()) return;
    TaskRow row = tasks->rows(at)[tasks->current()];
    std::ranges::replace(row.detail, '\n', ' ');
    console_line("Task " + std::to_string(tasks->current() + 1) + " of " + std::to_string(tasks->size()) + ": " +
                     row.title + ". " + row.detail,
                 who);
  };
  // The tester's answers (answers.hpp): a line at once, so that a crash loses none.
  bool answers_failed = false;
  const auto answers_add = [&](const std::string& line) {
    if (!plan.answers_file || answers_failed) return;
    std::ofstream out(*plan.answers_file, std::ios::binary | std::ios::app);
    out.write(line.data(), static_cast<std::streamsize>(line.size()));
    out.close();
    if (!out.fail()) return;
    answers_failed = true;
    say("answers wrote=0");
    console_line("Your answers could not be written to their file.", who);
  };
  std::optional<StepSaves> saves;  // a job of the trials: what the game's saves say, step by step (O268)
  if (plan.job != nullptr && plan.compare_saves) saves.emplace(*plan.compare_saves, *plan.job);
  const auto task_done = [&](const TaskList::Change& c, const char* by, std::uint64_t at) {
    if (!c.changed) return;
    const std::string_view save = saves ? saves->ends(c.task, at) : std::string_view{};
    if (!save.empty()) {
      say("task save=\"%s\"", std::string(save).c_str());
      const SaveFacts& f = saves->facts();
      say("save_facts files=%u wrote=%d read=%d first=%d sealed_kb=%zu twice=%d moved=%d stood=%d", f.files,
          f.wrote ? 1 : 0, f.read ? 1 : 0, f.first ? 1 : 0, f.sealed_kb, f.twice ? 1 : 0, f.moved ? 1 : 0,
          saves->stood_then() ? 1 : 0);
      say("save_blocks sealed=%zu apart=%zu apart_sealed=%zu unseen=%d failed=%u", f.blocks.sealed, f.blocks.apart,
          f.blocks.apart_sealed, f.unseen ? 1 : 0, f.failed);
    }
    const TaskRow row = tasks->rows(at)[c.task];
    if (row.answer == Answer::Wrong || row.answer == Answer::Skipped) {
      say("task n=%zu of=%zu by=%s mark=%d answer=%s", c.task + 1, tasks->size(), by, c.mark ? 1 : 0,
          to_string(row.answer));
    } else {
      say("task n=%zu of=%zu by=%s mark=%d", c.task + 1, tasks->size(), by, c.mark ? 1 : 0);
    }
    answers_add(answer_line(row, c.task + 1, tasks->size(), by, log_ms(), save));
    if (c.mark && ring) own_mark(at);
    tell_task(at);
  };
  if (plan.read) {
    tasks.emplace(plan.job != nullptr ? job_tasks(*plan.job) : read_tasks(plan.read_plan));
    tasks->set_pace(plan.read_pace_s, plan.read_pace_ms);
    tasks->start(mono_ms());
    const bool opened = panel.open(nullptr);
    say("tasks count=%zu panel=%d pace_s=%u plan=%u pace_ms=%u", tasks->size(), opened ? 1 : 0, plan.read_pace_s,
        plan.read_plan, plan.read_pace_ms);
  } else if (s0 || observer) {
    // The S0 kind's own list (s0.hpp), or the observer's runs' (observer_tasks.hpp); Lodestar's read round keeps its
    // list.
    if (s0) console_line(s0_begin_text(plan.spike, plan.run, plan.runs), who);
    tasks.emplace(s0 ? s0_tasks(plan.spike, plan.run, plan.runs) : observer_tasks(plan.spike));
    tasks->set_pace(plan.spike_pace_s);
    tasks->start(mono_ms());
    const bool opened = panel.open(nullptr);
    say("tasks count=%zu panel=%d pace_s=%u spike=%s run=%u of=%u", tasks->size(), opened ? 1 : 0, plan.spike_pace_s,
        w::to_string(plan.spike), plan.run, plan.runs);
    tell_task(mono_ms());
  } else if (plan.steps != nullptr) {
    tasks.emplace(steps_tasks(*plan.steps));
    tasks->set_pace(plan.steps_pace_s);
    tasks->go_on(plan.steps_start.before);
    tasks->start(mono_ms());
    const bool opened = panel.open(nullptr);
    say("tasks count=%zu panel=%d pace_s=%u steps=%s from=%zu", tasks->size(), opened ? 1 : 0, plan.steps_pace_s,
        plan.steps->id.c_str(), tasks->current() + 1);
    tell_task(mono_ms());
  }
  r.panel_shown = panel.is_open();
  // What else the tester can say of a step, in a job's run and beside a package's list of steps: two keys more, and
  // the panel's small buttons.
  MoreKeys more;
  // The key that says "it went wrong", taken or given back. Of End either of its two keys is enough.
  const auto hold_wrong = [&](bool on) {
    if (!on) {
      UnregisterHotKey(nullptr, kWrongHotkey);
      if (more.wrong_end) UnregisterHotKey(nullptr, kWrongHotkey1);
      return false;
    }
    const bool one = RegisterHotKey(nullptr, kWrongHotkey, MOD_NOREPEAT, more.wrong_end ? VK_END : VK_F10) != 0;
    const bool two = more.wrong_end && RegisterHotKey(nullptr, kWrongHotkey1, MOD_NOREPEAT, VK_NUMPAD1) != 0;
    return one || two;
  };
  std::vector<AnswerHook> answer_hooks;
  if (tasks && (plan.job != nullptr || listed)) {
    more.answers = true;
    more.wrong_end = plan.job != nullptr && !plan.job->writes();
    more.wrong_key = hold_wrong(true);
    more.skip_key = RegisterHotKey(nullptr, kSkipHotkey, MOD_NOREPEAT, VK_F8) != 0;
    say("answers on=1 wrong_key=%d end=%d skip_key=%d file=%d", more.wrong_key ? 1 : 0, more.wrong_end ? 1 : 0,
        more.skip_key ? 1 : 0, plan.answers_file ? 1 : 0);
    answers_add(answers_begin_line(plan.job != nullptr ? plan.job->id : plan.steps->id, tasks->size(), log_ms(),
                                   plan.steps_start));
    wchar_t hook[256] = {};
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_ANSWERS", hook, 256);
    if (n > 0 && n < 256) answer_hooks = parse_answer_hook(narrow(std::wstring_view(hook, n)));
    more.packs = plan.packs;
    if (plan.steps_share != nullptr || plan.packs) {
      const bool f7 = RegisterHotKey(nullptr, kMoveHotkey, MOD_NOREPEAT, VK_F7) != 0;
      more.move_key = f7 && plan.steps_share != nullptr;
      more.pack_key = f7 && plan.packs;
      say("list move_key=%d pack_key=%d", more.move_key ? 1 : 0, more.pack_key ? 1 : 0);
    }
  }
  bool s0_stopped = false;  // T1's start has stopped, and eldennet.dll's report of it was looked for
  const auto take_modules = [&](bool at_crash) {
    auto list = list_modules(pid);
    if (list.empty()) return;
    r.record.modules = std::move(list);
    r.record.modules_at_crash = at_crash;
    modules_at = mono_ms();
  };
  const auto close_now = [&](const char* why) {
    say("close why=%s", why);
    closing = true;
    r.closed_by_us = true;
    close_game(process, pid, 10000);
  };

#if defined(EN_LAUNCHER_SHOTS)
  // The foes watch's pictures (plan 19; O221, O222, K264, K268, K279): the round, in the game, says when a moment
  // asks for one; this loop, outside the game, takes it or counts why not, and writes its counts and each
  // picture's cost into the block for the round's report. First a test picture at the title, which the tester
  // opens before playing. A picture is taken only while the game's window is in front, not minimised, not covered
  // by a plain window of another program, and not while the round's last look read the main menu's system page;
  // one taken just before that page came up is deleted again when the next look reads it (ShotHold).
  // Beside a package's list of steps there is no round and no moment: the tester's own presses alone ask for a picture,
  // and the looks are EldenNet's own. Until the first, or once the last is two seconds old, nobody knows whether that
  // page is up: no picture then, the test's included. That one is deleted as soon as it has shown that the copy works.
  struct Shots {
    ShotPlan plan;
    fs::path dir;
    std::uint32_t seen = 0;   // the round's moments this loop has answered
    std::uint32_t state = w::kShotsNone;
    bool tested = false;
    std::uint64_t test_at = 0;
    std::uint32_t tries = 0;
    HWND panel_asked = nullptr;  // the panel's window that was last asked out of the pictures
    HWND panel_out = nullptr;    // and, where the system agreed, that window: out while a picture is taken
    bool covered_said = false;   // the tester was told once that something lies over the game's window
    bool layered_said = false;
    bool kept_back_said = false;
    ShotHold hold;               // pictures written since the round's last look
    struct HeldFile {
      std::uint32_t id = 0;
      std::uint32_t look = 0;
      fs::path file;
    };
    std::vector<HeldFile> held_files;
    std::uint32_t next_id = 0;
    std::uint32_t looks = 0;     // the block's count of looks as last seen, and when it last rose
    std::uint64_t look_at = 0;
  };
  std::optional<Shots> shots;
  if (((plan.read && w::is_pictured(plan.read_plan)) || listed) && plan.shots_dir) {
    shots.emplace();
    shots->dir = *plan.shots_dir;
    const std::uint32_t cleared = clear_shots(shots->dir);
    say("shots on=1 cleared=%u most=%u side=%u floor_ms=%u", cleared, shots->plan.limits().most,
        shots->plan.limits().side, shots->plan.limits().gap_ms);
    // A deletion is never silent (K270): the tester is told how many pictures of an earlier run went.
    if (cleared != 0) {
      console_line(std::to_string(cleared) + (cleared == 1 ? " picture" : " pictures") +
                       " of an earlier run deleted from the pictures' folder.",
                   who);
    }
  }
  const auto shots_tell = [&] {
    const ShotCounts& c = shots->plan.counts();
    b.shots_taken.store(c.taken, std::memory_order_relaxed);
    b.shots_rate.store(c.rate, std::memory_order_relaxed);
    b.shots_cap.store(c.cap, std::memory_order_relaxed);
    b.shots_away.store(c.away, std::memory_order_relaxed);
    b.shots_failed.store(c.failed, std::memory_order_relaxed);
    b.shots_covered.store(c.covered, std::memory_order_relaxed);
    b.shots_private.store(c.kept_back, std::memory_order_relaxed);
    b.shots_kib.store(static_cast<std::uint32_t>(std::min<std::uint64_t>(c.bytes / 1024, 0xFFFF'FFFFu)),
                      std::memory_order_relaxed);
    b.shots_state.store(shots->state, std::memory_order_release);
  };
  // A list's run: whether the last look is too old to go by.
  const auto unlooked = [&](Shots& s, const w::Look& look, std::uint64_t now) {
    if (look.looks != s.looks) {
      s.looks = look.looks;
      s.look_at = now;
    }
    return listed && (look.looks == 0 || now - s.look_at > 2000);
  };
  // Said once: why a picture was kept back.
  const auto kept_back_say = [&](Shots& s, bool blind) {
    if (s.kept_back_said) return;
    s.kept_back_said = true;
    say("shot kept_back=1 said=1 blind=%d", blind ? 1 : 0);
    console_line(listed ? shot_list_none_text(blind)
                 : blind               ? shot_blind_text()
                                       : shot_kept_back_text(),
                 who);
  };
  // One picture for a moment, the round's or the note box's own: taken where the plan, the cover and the round's last
  // look allow it, counted by its reason where not.
  const auto picture = [&](Shots& s, HWND game, std::uint32_t kind, std::uint64_t ms, std::uint64_t now,
                           const w::Look& look) {
    const bool stale = unlooked(s, look, now);
    const bool system_page = stale || (look.bits & w::kLookSystem) != 0;
    const ShotVerdict verdict = s.plan.ask(kind, now, window_in_front(game), system_page);
    if (verdict == ShotVerdict::Private) kept_back_say(s, stale || (look.bits & w::kLookBlind) != 0);
    if (verdict != ShotVerdict::Take) return verdict;
    const OutOfPictures out(s.panel_out);
    const ShotCover cover = window_cover(game, out.window());
    const fs::path file = s.dir / widen(shot_name(ms, kind));
    if (cover == ShotCover::Covered) {
      s.plan.covered();
      if (!s.covered_said) {
        s.covered_said = true;
        say("shot covered=1");
        console_line(shot_covered_text(), who);
      }
      return ShotVerdict::Covered;
    }
    // The list leaves the picture for one that the tester asked for or ends a step with, and the note's words for any.
    // The round's own come every few seconds (Lodestar's 431), and the list would blink with each: its words may be in
    // those.
    const bool leaves = writing || kind == w::kMomentPress || kind == w::kMomentNote;
    const ListAway away(leaves ? plan.steps_share : nullptr);  // a covered window gets none, and the list stays
    const ShotTaken t = take_shot(game, file, s.plan.limits().side, false);
    if (!t.ok) {
      s.plan.failed();
      return ShotVerdict::Failed;
    }
    s.plan.took(now, t.bytes);
    if (kind != w::kMomentNote) w::add_shot_cost(b, ms, kind, t.copy_us, t.encode_us);  // the round's own rows
    const std::uint32_t id = ++s.next_id;
    if (s.hold.add(id, look.looks, t.bytes)) s.held_files.push_back({id, look.looks, file});
    const std::string label(w::moment_label(kind));
    say("shot n=%u kind=%s ms=%llu bytes=%llu blank=%d layered=%d copy_us=%u encode_us=%u", s.plan.counts().taken,
        label.c_str(), static_cast<unsigned long long>(ms), static_cast<unsigned long long>(t.bytes), t.blank ? 1 : 0,
        cover == ShotCover::Layered ? 1 : 0, t.copy_us, t.encode_us);
    return ShotVerdict::Take;
  };
  const auto shots_turn = [&](std::uint64_t now, bool window_shown) {
    Shots& s = *shots;
    const HWND game = main_window(pid);
    const std::uint32_t side = s.plan.limits().side;
    // The launcher's own panel lies over the game's window: the system is asked to leave it out of copies of the
    // screen, for as long as a picture takes. Where it will not, the panel covers the game's window like any other.
    if (panel.window() != nullptr && panel.window() != s.panel_asked) {
      s.panel_asked = panel.window();
      s.panel_out = OutOfPictures(s.panel_asked).window();
      say("shots panel_out=%d", s.panel_out != nullptr ? 1 : 0);
    }
    if (panel.window() == nullptr) s.panel_asked = s.panel_out = nullptr;
    const w::Moment m = w::last_moment(b);
    const w::Look look = w::last_look(b);
    const bool stale = unlooked(s, look, now);
    if (!s.tested) {
      // Every three seconds while the game's window is in front and nothing covers it, until a picture that is not
      // blank is got; twenty blank tries end it, and the run then takes none. A moment that comes before the test
      // picture gets none, and is counted by what the test picture is waiting for.
      ShotVerdict waits = ShotVerdict::Failed;
      if (!window_shown || game == nullptr || !window_in_front(game)) {
        waits = ShotVerdict::Away;
      } else if (listed && (stale || (look.bits & w::kLookSystem) != 0)) {
        waits = ShotVerdict::Private;
      } else if (now >= s.test_at) {
        s.test_at = now + 3000;
        const OutOfPictures out(s.panel_out);
        const ShotCover cover = window_cover(game, out.window());
        // Asked for a picture alone: a covered window is tried again for as long as it is covered, and the list would
        // go out every three seconds.
        std::optional<ListAway> away;
        if (cover != ShotCover::Covered) away.emplace(plan.steps_share);
        if (cover == ShotCover::Covered) {
          waits = ShotVerdict::Covered;
          if (!s.covered_said) {
            s.covered_said = true;
            say("shot test=0 covered=1");
            console_line(shot_covered_text(), who);
          }
        } else if (const ShotTaken t = take_shot(game, s.dir / widen(shot_name(0, w::kMomentTest)), side, true);
                   t.ok) {
          s.tested = true;
          s.state = w::kShotsCopy;
          s.plan.took(now, t.bytes);
          s.layered_said = cover == ShotCover::Layered;
          say("shot test=1 way=copy bytes=%llu tries=%u layered=%d cut=%d copy_us=%u encode_us=%u",
              static_cast<unsigned long long>(t.bytes), s.tries + 1, cover == ShotCover::Layered ? 1 : 0,
              t.cut ? 1 : 0, t.copy_us, t.encode_us);
          if (listed) {
            const bool removed = remove_shot(s.dir / widen(shot_name(0, w::kMomentTest)));
            s.plan.untook(t.bytes);
            say("shot test=1 removed=%d", removed ? 1 : 0);
            console_line(shot_ready_text(plan.shots_where), who);
          } else {
            console_line(shot_test_text(cover == ShotCover::Layered, plan.shots_where), who);
          }
        } else if (++s.tries >= 20) {
          s.tested = true;
          s.state = w::kShotsFailed;
          say("shot test=0 tries=%u", s.tries);
          console_line(shot_none_text(), who);
        }
      } else if (s.covered_said && s.tries == 0) {
        waits = ShotVerdict::Covered;  // between two tries of a covered window
      }
      if (m.count != s.seen) {
        s.plan.waited(m.count - s.seen, waits);
        s.seen = m.count;
      }
      shots_tell();
      return;
    }
    // What the round's last look read. Pictures written since an earlier look are settled by it: deleted again if
    // it read the system page, let go otherwise.
    const bool system_page = (look.bits & w::kLookSystem) != 0;
    {
      std::array<ShotHeld, ShotHold::kMost> gone{};
      // Beside a list, looks that stopped settle nothing: what they left open is deleted.
      const std::size_t n = s.hold.settle(stale ? look.looks + 1 : look.looks, stale || system_page, gone);
      for (std::size_t i = 0; i < n; ++i) {
        for (const Shots::HeldFile& f : s.held_files) {
          if (f.id != gone[i].id) continue;
          const bool removed = remove_shot(f.file);
          s.plan.untook(gone[i].bytes);
          say("shot kept_back=1 removed=%d", removed ? 1 : 0);
        }
      }
      std::erase_if(s.held_files, [&](const Shots::HeldFile& f) { return stale || f.look != look.looks; });
      if (n != 0) {
        kept_back_say(s, stale || (look.bits & w::kLookBlind) != 0);
        shots_tell();
      }
    }
    if (m.count == s.seen) return;
    const std::uint32_t more = m.count - s.seen - 1;
    s.seen = m.count;
    if (more != 0) s.plan.missed(more);
    if (s.state == w::kShotsFailed) {
      s.plan.failed();
    } else {
      (void)picture(s, game, m.kind, m.ms, now, look);
    }
    shots_tell();
  };
#endif

#if defined(EN_LAUNCHER_SHOTS)
  // The tester's notes (notes.hpp; the owner's request, 2026-12-23), in a job's run alone: the book, its box, and the
  // file beside the run's others. The words go into that file and nowhere else; the log has the counts.
  struct Notes {
    NoteBook book;
    NoteBox box;
    fs::path file;
    bool key = false;
    Note open;  // what the box was opened for
    std::uint64_t opened = 0;  // when; and whether the picture has had the box since
    bool drawn = false;
    std::vector<NoteHook> hooks;
    std::uint64_t hold_ms = 0;  // the tests' hand leaves the box open for so long
    std::uint64_t ends_at = 0;  // then it ends it, with Enter or Escape
    bool keeps = false;
    void hand(const std::string& words, std::uint64_t now) {
      box.put(words);
      keeps = !words.empty();
      ends_at = now + hold_ms;
    }
  };
  std::optional<Notes> notes;
  if (((plan.read && plan.job != nullptr) || listed) && plan.shots_dir && tasks) {
    notes.emplace();
    notes->file = plan.shots_dir->parent_path() / kNotesFile;
    notes->key = (plan.console || listed) &&
                 RegisterHotKey(nullptr, kNoteHotkey, MOD_NOREPEAT, VK_SCROLL) != 0;
    wchar_t hook[512] = {};
    const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_NOTE", hook, 512);
    if (n > 0 && n < 512) notes->hooks = parse_note_hook(narrow(std::wstring_view(hook, n)));
    const DWORD h = GetEnvironmentVariableW(L"ELDENNET_TEST_NOTE_HOLD_MS", hook, 16);
    if (h > 0 && h < 6) notes->hold_ms = static_cast<std::uint64_t>(std::wcstoul(hook, nullptr, 10));
    say("notes on=1 key=%d", notes->key ? 1 : 0);
  }
  const auto note_write = [&] {
    std::ofstream out(notes->file, std::ios::binary | std::ios::trunc);
    const std::string text = notes->book.text();
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    return !out.fail();
  };
  // `wrong`: the tester has just said that the step under way went wrong; the box is about it.
  const auto note_open = [&](std::uint64_t now, bool wrong = false) {
    if (notes->box.is_open()) {
      const bool front = notes->box.to_front();
      say("note again=1 front=%d", front ? 1 : 0);
      return;
    }
    const HWND game = main_window(pid);
    notes->open = Note{};
    notes->open.ms = log_ms();
    notes->open.during = tasks->finished() ? 0 : tasks->current() + 1;
    notes->open.about = wrong ? notes->open.during : notes->book.asking();
    // The picture first, while the game's window is still the one in front.
    if (shots && shots->tested && shots->state == w::kShotsCopy && game != nullptr) {
      (void)picture(*shots, game, w::kMomentNote, notes->open.ms, now, w::last_look(b));
      shots_tell();
    }
    const RECT beside = panel.place();
    // Where the picture has the list, the list shows the box too, and its window isn't seen.
    const bool unseen = plan.steps_share != nullptr && in_game == true && !steps_place.given_up() &&
                        (panel.resting() || !panel.is_open());
    if (unseen) plan.steps_share->elsewhere.store(1, std::memory_order_release);  // before the menu says it is shut
    const bool made =
        notes->box.open(panel.is_open() ? &beside : nullptr, game, note_heading(notes->open.about, wrong), unseen);
    const bool front = made && notes->box.to_front();
    // End goes to the end of the line and the number block's 1 is a 1 while a note is being written.
    if (made && more.wrong_key && more.wrong_end) hold_wrong(false);
    notes->opened = now;
    notes->drawn = false;
    notes->ends_at = 0;
    say("note open=%d front=%d step=%zu about=%zu in_list=%d", made ? 1 : 0, front ? 1 : 0, notes->open.during,
        notes->open.about, unseen ? 1 : 0);
  };
  const auto note_close = [&](bool keep) {
    Note note = std::move(notes->open);
    note.words = keep ? notes->box.words() : std::string();
    notes->box.close(main_window(pid));
    if (more.wrong_key && more.wrong_end) {
      more.wrong_key = hold_wrong(true);
      say("note keys_back=%d", more.wrong_key ? 1 : 0);
    }
    std::error_code ec;
    // A picture that the round's next look had deleted again is none (ShotHold).
    note.pictured = shots && fs::exists(shots->dir / widen(shot_name(note.ms, w::kMomentNote)), ec);
    const std::size_t during = note.during, about = note.about;
    const bool pictured = note.pictured;
    if (!keep || !notes->book.keep(std::move(note))) {
      say("note kept=0 step=%zu", during);
      tell_said("No note was kept.");
      return;
    }
    const bool wrote = note_write();
    tell_said(wrote ? "Your note is kept." : "Your note could not be written to its folder.");
    say("note kept=1 n=%zu step=%zu about=%zu picture=%d wrote=%d", notes->book.notes().size(), during, about,
        pictured ? 1 : 0, wrote ? 1 : 0);
    if (!wrote) console_line("Your note could not be written to its folder.", who);
  };
  // The tests' hand: a step under way, or the first question, opens the box and types.
  const auto note_hooks = [&](std::uint64_t now) {
    if (notes->hooks.empty() || notes->box.is_open()) return;
    const NoteHook& h = notes->hooks.front();
    if (h.step != 0 ? tasks->current() + 1 != h.step : notes->book.asking() == 0) return;
    note_open(now);
    notes->hand(h.words, now);
    notes->hooks.erase(notes->hooks.begin());
  };
  if (shots && more.answers) {
    more.picture = true;
    more.picture_key = RegisterHotKey(nullptr, kPictureHotkey, MOD_NOREPEAT, VK_F9) != 0;
    say("answers picture_key=%d", more.picture_key ? 1 : 0);
  }
  // A picture because the tester wants one, or ends a step of a list: it follows every rule the others do. One the
  // tester asked for is named as a note's is, the other as a round's at a press.
  const auto own_picture = [&](const char* by, std::uint64_t now, std::uint32_t kind = w::kMomentNote) {
    const HWND game = main_window(pid);
    ShotVerdict v = ShotVerdict::Failed;
    const w::Look look = w::last_look(b);
    if (shots->tested && shots->state == w::kShotsCopy && game != nullptr) {
      v = picture(*shots, game, kind, log_ms(), now, look);
      shots_tell();
    } else if (!shots->tested && unlooked(*shots, look, now)) {
      kept_back_say(*shots, true);
    }
    say("answers picture=%d by=%s", v == ShotVerdict::Take ? 1 : 0, by);
    if (kind == w::kMomentNote) {  // asked for: the key says what came of it
      tell_said(shots->tested ? shot_said_text(v) : "No picture yet: a test picture comes first. Try again soon.");
    }
  };
#endif
  // The tester is about to end a step of a list (a job's round asks for its own picture at the mark).
  const auto step_picture = [&](const char* by, std::uint64_t now) {
#if defined(EN_LAUNCHER_SHOTS)
    if (!listed || !shots || tasks->finished()) return;
    if (tasks->rows(now)[tasks->current()].kind == TaskKind::Do) own_picture(by, now, w::kMomentPress);
#else
    (void)by;
    (void)now;
#endif
  };
  // The step under way went wrong, or is skipped: it ends as with the Pause key, and its answer says which.
  const auto tell_answer = [&](Answer a, const char* by, std::uint64_t now) {
    const bool theirs = !tasks->finished() && tasks->rows(now)[tasks->current()].kind == TaskKind::Do;
#if defined(EN_LAUNCHER_SHOTS)
    // The box first: its picture is of the moment itself.
    if (theirs && a == Answer::Wrong && notes && !notes->box.is_open()) {
      note_open(now, true);
      if (!notes->hooks.empty() && notes->hooks.front().step == notes->open.during) {  // the tests' hand types here too
        notes->hand(notes->hooks.front().words, now);
        notes->hooks.erase(notes->hooks.begin());
      }
    } else {
      step_picture(by, now);
    }
#endif
    const TaskList::Change c = tasks->confirm(now, a);
    if (c.changed) {
      task_done(c, by, now);
    } else {
      say("task answer=%s confirmed=0 current=%zu theirs=%d", to_string(a), tasks->current() + 1, theirs ? 1 : 0);
    }
  };
  const auto tell_more = [&](More what, const char* by, std::uint64_t now) {
    if (!more.answers) return;
    if (what == More::Wrong) tell_answer(Answer::Wrong, by, now);
    if (what == More::Skip) tell_answer(Answer::Skipped, by, now);
    if (what == More::Pack && more.packs && !more.pack_asked && at_end(tasks->rows(now))) {
      more.pack_asked = r.pack_asked = true;
      say("pack asked=1 by=%s", by);
#if defined(EN_LAUNCHER_SHOTS)
      if (!panel.is_open()) tell_said(std::string(kPackAsked));  // else it stands at the list's foot
#endif
    }
#if defined(EN_LAUNCHER_SHOTS)
    if (what == More::Picture && more.picture) own_picture(by, now);
#endif
  };

  for (;;) {
    const HANDLE handles[2] = {process, wb.crash_event()};
    // Five turns a second; under the tests' pace the turn ends when the task under way is due, so a paced mark
    // comes at its time and not up to a turn late (tasks.hpp).
    DWORD turn_ms = 200;
    if (tasks) {
      if (const std::uint64_t due = tasks->paced_due_ms()) {
        const std::uint64_t at = mono_ms();
        if (due <= at) {
          turn_ms = 0;
        } else if (due - at < turn_ms) {
          turn_ms = static_cast<DWORD>(due - at);
        }
      }
    }
#if defined(EN_LAUNCHER_SHOTS)
    // With pictures on, the loop turns four times as often: the round tells one moment a look, five looks a
    // second, and each is to have its picture while what it is about is still on screen (K279: no limit by the
    // second).
    if (shots && turn_ms > 50) turn_ms = 50;
#endif
    const DWORD woke = MsgWaitForMultipleObjects(2, handles, FALSE, turn_ms, QS_ALLINPUT);
    if (woke == WAIT_OBJECT_0) {
      // The round's last word, where it came within this loop's last wait.
      if (plan.read) tell_left(b.probe_gathered.load(std::memory_order_acquire));
      break;
    }
    const std::uint64_t now = mono_ms();
    if (woke == WAIT_OBJECT_0 + 1) {
      // EldenNet's crash filter wrote its record and waits (at most 2 s) while the modules are listed.
      r.crash_signalled = true;
      take_modules(true);
      if (const auto c = copy_crash(b)) {
        say("crash code=0x%08X thread=%s module=%s offset=0x%llX chained=%d", c->code, w::to_string(c->thread),
            c->module.c_str(), static_cast<unsigned long long>(c->offset), c->chained ? 1 : 0);
        for (std::size_t i = 0; i < c->calls.size(); ++i) {
          say("crash_call n=%zu module=%s offset=0x%llX", i + 1,
              c->calls[i].module.empty() ? "none" : c->calls[i].module.c_str(),
              static_cast<unsigned long long>(c->calls[i].offset));
        }
      }
      wb.ack_crash();
    }
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
#if defined(EN_LAUNCHER_SHOTS)
      if (notes) {
        if ((msg.message == WM_HOTKEY && msg.wParam == kNoteHotkey) ||
            (msg.message == kPanelNote && msg.hwnd == nullptr)) {
          note_open(now);
          continue;
        }
        const NoteBox::Said said = notes->box.handle(msg);
        if (said == NoteBox::Said::Keep || said == NoteBox::Said::Drop) note_close(said == NoteBox::Said::Keep);
        if (said != NoteBox::Said::NotMine) continue;
      }
#endif
      if (msg.message == WM_HOTKEY && (msg.wParam == kWrongHotkey || msg.wParam == kWrongHotkey1 || msg.wParam == kSkipHotkey)) {
        tell_more(msg.wParam == kSkipHotkey ? More::Skip : More::Wrong, "key", now);
        continue;
      }
#if defined(EN_LAUNCHER_SHOTS)
      if (msg.message == WM_HOTKEY && msg.wParam == kPictureHotkey) {
        tell_more(More::Picture, "key", now);
        continue;
      }
#endif
      if (msg.message == WM_HOTKEY && msg.wParam == kMoveHotkey) {
        if (more.packs && at_end(tasks->rows(now))) {
          tell_more(More::Pack, "key", now);
        } else if (more.move_key) {
          list_left = !list_left;
          say("list left=%d", list_left ? 1 : 0);
        }
        continue;
      }
      if (msg.message == kPanelMore && msg.hwnd == nullptr) {
        tell_more(static_cast<More>(msg.wParam), "click", now);
        continue;
      }
      const bool key = msg.message == WM_HOTKEY && msg.wParam == kMarkHotkey && hotkey;
      const bool click = msg.message == kPanelConfirm && msg.hwnd == nullptr;
      if (tasks && (key || click)) {
        // The tester's confirmation: it does something only for a task that is theirs to confirm.
        step_picture(key ? "key" : "click", now);
        const TaskList::Change c = tasks->confirm(now);
        if (c.changed) {
          task_done(c, key ? "key" : "click", now);
        } else {
          say("task key=1 confirmed=0 current=%zu", tasks->current() + 1);
        }
      } else if (key) {
        own_mark(now);
      } else if (msg.hwnd != nullptr) {
        DispatchMessageW(&msg);  // the panel's own messages
      }
    }
    if (tasks) {
      task_done(tasks->tick(now), "time", now);
      if (saves) {
        saves->now(tasks->current(), now);
        saves->change(w::change_stands(b.probe_change.load(std::memory_order_acquire), now), now);
        saves->poll(now);
      }
      if (!trial_stopped && b.probe_change.load(std::memory_order_acquire) == w::kChangeStopped) {
        trial_stopped = true;
        say("trial stopped=1 by=key current=%zu", tasks->current() + 1);
        console_line(kTrialStopped, "EldenNet read: ");
      }
      if (!panel_placed && panel.is_open()) {
        // Once the game's window shows, the panel moves to its monitor.
        if (const HWND game = main_window(pid)) {
          panel_placed = true;
          placed_at = now;
          panel.close();
          r.panel_shown = panel.open(game) || r.panel_shown;
        }
      }
      if (plan.read) {
        // What the round says it gathered, task by task (the owner's wish, 2026-11-24): the done rows carry it, and
        // once every task with a mark is judged its line for the whole run stands under them and in the console.
        const std::uint32_t word = b.probe_gathered.load(std::memory_order_acquire);
        tell_left(word);
        const std::uint32_t gathered = word & ~w::kGatherLeft;  // the tasks' verdicts and the report's bit
        // The tour's plan: once the round has judged the load (the tester stands in the world), how the game's
        // window stands, as two flags, into the log.
        if (!window_said && gathered != 0 && b.probe_plan.load(std::memory_order_relaxed) == w::kPlanTour) {
          if (const HWND game = main_window(pid)) {
            window_said = true;
            const GameWindow gw = game_window_flags(game);
            say("window mode=%u dpi_scaled=%d", gw.mode, gw.scaled ? 1 : 0);
          }
        }
        if (gathered != gathered_seen) {
          gathered_seen = gathered;
          tasks->set_gathered(gathered);
          say("gathered word=%u", gathered);
        }
#if defined(EN_LAUNCHER_SHOTS)
        if (notes && notes->book.judged(tasks->rows(now))) {
          say("note asks=%zu about=%zu", notes->book.waiting(), notes->book.asking());
          console_line(note_line(notes->book, notes->key), "EldenNet read: ");
        }
#endif
        const bool failed = (gathered & w::kGatherReportFailed) != 0;
        std::string line = gathered_footer(tasks->rows(now), failed);
        if (line != gathered_line) {
          gathered_line = std::move(line);
          if (!gathered_line.empty()) {
            console_line(gathered_line, "EldenNet read: ");
            say("gathered line=1 usable=%d report_failed=%d",
                gathered_line.rfind("This run is usable", 0) == 0 ? 1 : 0, failed ? 1 : 0);
          }
        }
      }
      if (!answer_hooks.empty() && tasks->current() + 1 == answer_hooks.front().step) {
        const More what = answer_hooks.front().what;
        answer_hooks.erase(answer_hooks.begin());
        tell_more(what, "test", now);
      }
      std::string note;
      bool asks = false;
#if defined(EN_LAUNCHER_SHOTS)
      if (notes) {
        note_hooks(now);
        if (notes->ends_at != 0 && now >= notes->ends_at && notes->box.is_open()) {
          notes->ends_at = 0;
          notes->box.end(notes->keeps);
        }
        note = note_line(notes->book, notes->key);
        // Said once, beside the first step: where what the tester writes and pictures goes.
        if (listed && tasks->current() == plan.steps_start.before.size()) note += list_note_text();
        asks = notes->book.asking() != 0;
      }
#endif
      const std::vector<TaskRow> rows = tasks->rows(now);
      // Where EldenNet's own Mark holds the key, a press still confirms the step, by the Mark it leaves.
      const bool key_works = hotkey || (listed && w::mark_source(b.marks) == w::MarkSource::EldenNet);
      // The foot: the list's own word, else how the compare of the saves stands.
      std::string foot = panel_footer.empty() && saves ? std::string(saves->line()) : panel_footer;
      if (foot.empty()) foot = gathered_line;
      if (trial_stopped) foot = kTrialStopped;  // before all else: what the steps say of a change isn't so any more
      if (more.pack_asked) foot += (foot.empty() ? "" : " ") + std::string(kPackAsked);
      panel.show(rows, foot, key_works, note, asks, more_buttons(more, rows));
      if (st::Share* const sh = plan.steps_share) {
        // The same words in the game's own picture, over GraceUI's menu too, whichever window is in front. The panel's
        // own window stands in only until the picture has them (steps_place.hpp).
#if defined(EN_LAUNCHER_SHOTS)
        if (const DWORD front = process_in_front(); front != 0) {
          in_front = front == pid || front == GetCurrentProcessId();
          sh->elsewhere.store(front == pid ? 0 : 1, std::memory_order_release);
        }
#endif
        std::string text;
        if (!steps_place.given_up()) {
          // Past the list's end only a note, and what a key has just done, come back into the picture for as long.
          const bool over = !panel.is_open();
          st::View view;
          if (!over) view = steps_view(rows, foot, hotkey, more, {});
          const bool there = over || !view.rows.empty();  // else the window has the list, and the picture nothing
          view.left = list_left;
          if (there && now < said_until) view.said = said;
#if defined(EN_LAUNCHER_SHOTS)
          if (notes && there && !over) {
            std::string line = note_line(notes->book, notes->key, false);
            if (listed && !line.empty() && tasks->current() == plan.steps_start.before.size()) line += list_note_text();
            (asks ? view.question : view.note) = std::move(line);
          }
          if (notes && notes->box.unseen()) view.typing = notes->box.typing();
#endif
          if (over && (view.typing || !view.said.empty())) view.heading = "EldenNet";
          if (!view.empty()) text = st::to_text(view);
        }
#if defined(EN_LAUNCHER_SHOTS)
        writing = !text.empty() && notes && notes->box.unseen();
#endif
        if (text != share_said) {
          st::put(*sh, text);
          share_said = text;
        }
        sh->beat_ms.store(now, std::memory_order_relaxed);
        const HWND game = main_window(pid);
        const StepsPlace::Seen seen{.in_picture = !text.empty() && st::in_picture(*sh, now),
                                    .minimised = game != nullptr && IsIconic(game) != 0, .in_front = in_front};
        const bool window = (panel.is_open() || !text.empty()) && steps_place.window(seen, now);
        panel.rest(!window);
#if defined(EN_LAUNCHER_SHOTS)
        // A box nobody would see shows itself: the picture has the list no longer, or never drew the box, or another
        // window has the keys and there is none to come back with.
        if (notes && notes->box.unseen()) {
          if (sh->box.load(std::memory_order_acquire) != 0) notes->drawn = true;
          const bool late = !notes->drawn && now >= notes->opened + 1500;
          const bool lost = !notes->key && !notes->box.has_keys() && now >= notes->opened + 1500;
          if (window || late || lost) {
            notes->box.show();
            say("note shown=1 window=%d late=%d", window ? 1 : 0, late ? 1 : 0);
          }
        }
#endif
        if (panel.is_open() && in_game != !window) {
          in_game = !window;
          say("panel in_game=%d minimised=%d given_up=%d windows=%d", window ? 0 : 1, seen.minimised ? 1 : 0,
              steps_place.given_up() ? 1 : 0, TaskPanel::count());
        }
      }
      if (panel.is_open() && !panel.resting() && now - stands_at >= 1000) {
        stands_at = now;
        const TaskPanel::Stands stands = panel.stands(pid);
        if (!stands.there || !stands.on_top || stands.over != '-') panel.raise();
        const HWND game = main_window(pid);
        const unsigned mode = game != nullptr ? game_window_flags(game).mode : 9u;
        if (!stands_told || *stands_told != std::pair{stands, mode}) {
          stands_told = std::pair{stands, mode};
          say("panel there=%d on_top=%d over=%s full_screen=%d window_mode=%u", stands.there ? 1 : 0,
              stands.on_top ? 1 : 0, stands.over == 'g' ? "game" : stands.over == 'o' ? "other" : "none",
              stands.full_screen ? 1 : 0, mode);
        }
      }
      // A list's tester plays on after its last step: a minute later the panel is out of their way. The keys stay.
      const std::uint32_t stays_s = plan.steps_pace_s != 0 ? plan.steps_pace_s : kListStaysS;
      if (plan.steps != nullptr && panel.is_open() && panel_placed && rows.back().state == TaskState::Now &&
          rows.back().elapsed_s >= stays_s && now - placed_at >= std::uint64_t{stays_s} * 1000) {
        panel.close();
        say("panel closed=1");
      }
    }
    // EldenNet's own Mark, GraceUI's hotkey on Pause (part 12), asks for the ring: the key goes, the presses already
    // queued are the launcher's last, and the ring is handed over (watch.hpp's MarkSource). From then on EldenNet alone
    // stamps Marks, and the session's record takes them from the ring.
    if (w::mark_source(b.marks) == w::MarkSource::Asked) {
      if (hotkey) {
        UnregisterHotKey(nullptr, kMarkHotkey);
        hotkey = false;
        while (PeekMessageW(&msg, nullptr, WM_HOTKEY, WM_HOTKEY, PM_REMOVE)) {
          if (msg.wParam != kMarkHotkey) continue;
          if (tasks && !plan.read) {
            // A spike's tasks: the press confirms the task under way, as any press of the key does.
            const TaskList::Change c = tasks->confirm(now);
            if (c.changed) {
              task_done(c, "key", now);
            } else {
              say("task key=1 confirmed=0 current=%zu", tasks->current() + 1);
            }
          } else {
            own_mark(now);
          }
        }
      }
      w::launcher_hands_over(b.marks);
      ring = false;
      say("mark hotkey=pause released=1 source=%s", w::to_string(w::mark_source(b.marks)));
    }
    if (w::mark_source(b.marks) == w::MarkSource::EldenNet) {
      for (const std::uint32_t n = b.marks.count.load(std::memory_order_acquire); marks_seen < n;) {
        ++marks_seen;
        const std::uint64_t at = b.marks.mono_ms[(marks_seen - 1) % w::kMarkRing].load(std::memory_order_relaxed);
        r.record.marks.push_back(at);
        say("mark n=%u mono_ms=%llu source=eldennet", marks_seen, static_cast<unsigned long long>(at));
        if (tasks && !plan.read) {
          // The owner's Pause, now EldenNet's Mark: it confirms the task under way (the ring already holds the Mark).
          step_picture("mark", now);
          const TaskList::Change c = tasks->confirm(now);
          if (c.changed) {
            task_done(c, "mark", now);
          } else {
            say("task mark=%u confirmed=0 current=%zu", marks_seen, tasks->current() + 1);
          }
        }
      }
    }
    if (!window_seen && main_window(pid) != nullptr) {
      window_seen = true;
      window_last = now;
      say("window after_ms=%llu", static_cast<unsigned long long>(now - t0));
      if (plan.on_window) plan.on_window();
      take_modules(false);
    } else if (window_seen && main_window(pid) != nullptr) {
      window_last = now;
    }
#if defined(EN_LAUNCHER_SHOTS)
    if (shots) shots_turn(now, window_seen);
#endif
    if (!appid_done && (window_seen || now - t0 >= 120000)) {
      appid_done = true;
      say("appid removal=%s at=window", to_string(remove_if_ours(*plan.appid, plan.appid_value)));
    }
    if (!r.crash_signalled && now >= modules_at && now - modules_at >= 5000) take_modules(false);
    if (plan.count_connections && now - last_connections >= 2000) {
      last_connections = now;
      if (const auto n = remote_connections(pid)) r.record.connections_max = std::max(r.record.connections_max, *n);
    }
    const DllStatus st = copy_status(b);
    if (st.init != seen) {
      seen = st.init;
      say("init state=%s after_ms=%llu", w::to_string(st.init), static_cast<unsigned long long>(now - t0));
    }
    if (plan.read) {
      const auto answer = static_cast<w::ProbeRequest>(b.control.probe.load(std::memory_order_acquire));
      const auto step = read_step(answer, st.init, st.items_resolved, st.items_total, st.discovery_passes);
      if (step && step != read_said) {
        read_tell(*step, st.items_resolved, st.items_total);
        // The round's own task ends when the round says to load the save (or has everything already); a round
        // that will read nothing says so on the panel.
        if (*step == ReadStep::LoadSave || *step == ReadStep::Done) task_done(tasks->round_step(now), "round", now);
        if (*step == ReadStep::Refused || *step == ReadStep::Stopped) panel_footer = read_text(*step);
      }
    }
    if (s0 && !s0_stopped && w::terminal(st.init)) {
      // The start has stopped (Ready, a banner, inert): eldennet.dll wrote its report before it said so. What it did,
      // in plain words, and what waits when it stopped short of its reading for want of something; S0-B's list then
      // ends with quitting the game, every other spike's steps stay. The run's own task (the title's wait) is done.
      s0_stopped = true;
      r.s0 = read_report(*plan.s0_report);
      if (!r.s0) {
        say("s0 report=missing");
        console_line(s0_missing_text(plan.spike), who);
      } else {
        const S0Facts& f = *r.s0;
        say("s0 report=read state=%s waits=%s table=%u refused=%u rechecked=%d again_refused=%u changed=%u "
            "getter_calls=%u forced=%u caught=%u inject=%s",
            f.state.c_str(), f.waits.c_str(), f.table_items, f.table_refused, f.table_rechecked ? 1 : 0,
            f.table_again_refused, f.table_changed, f.getter_calls, f.forced, f.caught, f.inject_group.c_str());
        console_line(s0_stopped_text(plan.spike, f), who);
        if (f.waits != "none") {
          panel_footer = s0_waits_text(plan.spike, f);
          console_line(panel_footer, who);
          if (auto rest = s0_waiting_tasks(plan.spike, f); !rest.empty() && tasks) {
            tasks.emplace(std::move(rest));
            tasks->set_pace(plan.spike_pace_s);
            tasks->start(now);
            say("tasks count=%zu waits=%s", tasks->size(), f.waits.c_str());
            tell_task(now);
          }
        }
      }
      if (tasks) task_done(tasks->round_step(now), "round", now);
    }
    if (plan.console && now - last_print >= 1000 &&
        (st.snapshots != printed.snapshots || st.init != printed.init || st.flags != printed.flags ||
         st.faults != printed.faults || now - last_print >= 5000)) {
      last_print = now;
      printed = st;
      say("status init=%s phase=%u level=%u banner=%u flags=0x%X items=%u/%u passes=%u snapshots=%llu faults=%llu "
          "tripped=0x%llX task_p99_us=%u marks=%u",
          w::to_string(st.init), st.phase, st.level, st.banner, st.flags, st.items_resolved, st.items_total,
          st.discovery_passes, static_cast<unsigned long long>(st.snapshots),
          static_cast<unsigned long long>(st.faults), static_cast<unsigned long long>(st.tripped), st.task_us_p99,
          b.marks.count.load(std::memory_order_relaxed));
    }
    if (plan.run_timeout_s > 0 && !closing) {
      if (crash_requested) {
        if (now > crash_deadline) close_now("no_crash");
      } else if (w::terminal(st.init)) {
        // S0-D's crash once T1 has stopped where T6, which honours it, runs: at Ready, or at a banner or inert when
        // the start stopped short of its reading (the start's layout not complete yet).
        if (plan.crash_when_ready && st.init != w::InitState::Exit) {
          b.control.crash_request.store(1, std::memory_order_release);
          crash_requested = true;
          crash_deadline = now + 30000;
          say("crash request=1");
        } else {
          close_now("reported");
        }
      } else if (now - t0 >= std::uint64_t{plan.run_timeout_s} * 1000) {
        r.timed_out = true;
        close_now("timeout");
      }
    }
  }
  const std::uint64_t end = mono_ms();
  DWORD code = 0;
  GetExitCodeProcess(process, &code);
  r.exit_code = code;
#if defined(EN_LAUNCHER_SHOTS)
  if (notes) {
    // What was being typed when the game went is kept; the steps still asked about are named in the file, so that the
    // tester can write beside them before sending it.
    if (notes->box.is_open()) note_close(true);
    const std::size_t kept = notes->book.notes().size(), waiting = notes->book.waiting();
    const bool wrote = kept + waiting != 0 && note_write();
    say("notes kept=%zu unanswered=%zu wrote=%d", kept, waiting, wrote ? 1 : 0);
    if (notes->key) UnregisterHotKey(nullptr, kNoteHotkey);
  }
  if (shots) {
    const ShotCounts& c = shots->plan.counts();
    say("shots taken=%u rate=%u cap=%u away=%u failed=%u covered=%u kept_back=%u kib=%llu state=%u moments=%u "
        "costs=%u copy_us=%llu encode_us=%llu copy_most_us=%u encode_most_us=%u",
        c.taken, c.rate, c.cap, c.away, c.failed, c.covered, c.kept_back,
        static_cast<unsigned long long>(c.bytes / 1024), shots->state,
        b.probe_moments.load(std::memory_order_acquire), b.shots_costs.load(std::memory_order_acquire),
        static_cast<unsigned long long>(b.shots_copy_us.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(b.shots_encode_us.load(std::memory_order_relaxed)),
        b.shots_copy_most_us.load(std::memory_order_relaxed), b.shots_encode_most_us.load(std::memory_order_relaxed));
  }
#endif
  r.ms = end - t0;
  if (hotkey) UnregisterHotKey(nullptr, kMarkHotkey);
  if (more.wrong_key) hold_wrong(false);
  if (more.skip_key) UnregisterHotKey(nullptr, kSkipHotkey);
  if (more.move_key || more.pack_key) UnregisterHotKey(nullptr, kMoveHotkey);
#if defined(EN_LAUNCHER_SHOTS)
  if (more.picture_key) UnregisterHotKey(nullptr, kPictureHotkey);
#endif
  panel.close();
  if (tasks) {
    const std::size_t done = tasks->current();
    task_done(tasks->end(end), "end", end);  // the last task is the game's end itself
    if (more.answers) answers_add(answers_end_line(done, tasks->size(), r.crash_signalled, log_ms()));
    say("tasks done=%zu of=%zu finished=%d", tasks->current(), tasks->size(), tasks->finished() ? 1 : 0);
  }
  r.record.panel = r.panel_shown;
  if (plan.run_dir) {
    // The run's folder says whether the panel was shown, a window always on top of the game's, so that the spike's
    // frame counts are read knowing it; how far the tasks went; and the game's modules as last listed (names only, no
    // path, as a crash record keeps them), so that another program's overlay in the chain is known (WHY§515).
    const nlohmann::json j{{"launcher_run", 1},
                           {"spike", w::to_string(plan.spike)},
                           {"panel", r.panel_shown},
                           {"tasks", tasks ? tasks->size() : 0},
                           {"tasks_done", tasks ? tasks->current() : 0},
                           {"marks", r.record.marks.size()},
                           {"modules", r.record.modules}};
    std::ofstream(*plan.run_dir / L"launcher-run.json", std::ios::binary | std::ios::trunc) << j.dump(1) << "\n";
  }
  if (s0) {
    // The report as T6 last wrote it, with the reader's counts (every 10 s), in place of T1's.
    if (auto f = read_report(*plan.s0_report)) r.s0 = std::move(f);
    if (r.s0) {
      say("s0 end state=%s waits=%s reading=%d reading_ms=%llu", r.s0->state.c_str(), r.s0->waits.c_str(),
          r.s0->reading ? 1 : 0, static_cast<unsigned long long>(r.s0->reading_ms));
    }
  }
  b.control.watcher_pid.store(0, std::memory_order_release);
  r.last_init = copy_status(b).init;
  if (!r.crash_signalled && copy_crash(b)) r.crash_signalled = true;  // written, but the event came too late
  r.record.crash = copy_crash(b);
  r.record.status = copy_status(b);
  r.record.dll_attached = r.record.status.init != w::InitState::None;
  r.record.exit_code = code;
  r.record.kind = classify_end(code, r.crash_signalled);
  r.record.session_ms = r.ms;
  r.record.modules_age_ms = modules_at == 0 ? r.ms : end - modules_at;
  // The game's window gone for two polls or more before the end: the player had quit and the game was closing (O115).
  r.window_seen = window_seen;
  r.record.after_window = window_seen && end > window_last && end - window_last >= 400;
  if (!appid_done) say("appid removal=%s at=end", to_string(remove_if_ours(*plan.appid, plan.appid_value)));
  if (plan.remove_appid && *plan.remove_appid == RemoveAfter::Exit && plan.appid) {
    say("appid removal=%s at=exit", to_string(remove_if_ours(*plan.appid, plan.appid_value)));
  }
  say("end exit_code=0x%08X kind=%s crash_filter=%d closed=%d timed_out=%d init=%s modules=%zu at_crash=%d marks=%zu "
      "session_ms=%llu connections_max=%u after_window=%d",
      code, to_string(r.record.kind), r.record.crash ? 1 : 0, r.closed_by_us ? 1 : 0, r.timed_out ? 1 : 0,
      w::to_string(r.last_init), r.record.modules.size(), r.record.modules_at_crash ? 1 : 0, r.record.marks.size(),
      static_cast<unsigned long long>(r.ms), r.record.connections_max, r.record.after_window ? 1 : 0);
  return r;
}

}  // namespace en::launcher::win
