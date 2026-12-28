// T1, the init thread (dll.hpp; ARCH §1.4, §3.2): EldenNet's start, from Pin to Ready or to a banner, then T1 ends.
// Each state is logged and written to the watch block for the launcher's dev console, and a terminal one names how
// long the start took.
//
//   Pin (and R16's mutex) → Gate → Safety (the anti-cheat check; the log starts here) → Settings (enabled = false: Exit)
//   → T6, T10 and T11 → WaitWindow (≤ 120 s from T1's start) → Connect (GraceUI, overlay.cpp: ≤ 30 s, at once when
//   none is installed; a failed connect goes on headless)
//   → Discover (the build's table, checked; for what it does not hold yet the AOB items, the FD4 singletons and the
//     RTTI sets; retried at +5, +15 and +30 s)
//   → WaitEngine (a static of the game's start non-null, ≤ 120 s) → the crash filter
//   → Reader (T2, a thread of EldenNet's own, started: proposal 0005 §9.4, §10; O101)
//   → FirstReading (≤ 30 s: phase A and the first snapshot, on T2) → Ready (R16's marker scan) → end.
//   A start calls nothing of the game and registers nothing with it: the game's task (en-gal's install_task) is not
//   v1's (O101 (b)), and no round of the probe makes that call (R1, which did, was retired 2026-11-22, O106).
//   An unknown build, or anti-cheat, takes the banner path: WaitWindow, the crash filter, ConnectB (GraceUI's notice-only
//   mode with anti-cheat), the banner, end.
//   A probe build with probe.round = "read" runs the read-only round after WaitWindow instead (probe_read.cpp).
//   A run of GraceUI's observer (the launcher's --spike s0e or s4) stops at Reader with the spike_run banner, before
//   the reader is made; the read-only round is set aside in such a run.
//   An S0 run (--spike s0a, s0b, s0c, s0d or s0d-crash, DESIGN §16.1) is a start like any other, run as far as gal/'s
//   layout allows, with its report beside (spike.cpp): its folder at Safety, discovery's and the table's counts, S0-D's
//   trial and injected group before the reader, the table checked again and the report at the terminal state.
#include <algorithm>
#include <cstring>

#include "dll.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/sys_boot.hpp"
#include "en/proto/ffi_guard.hpp"
#include "en/shell/names.hpp"

#if EN_PROBE
#include "en/gal/probe.hpp"
#endif

namespace eldennet {

namespace w = en::proto::watch;
namespace og = en::proto::offgame;
using en::core::BannerReason;
using en::shell::Line;
using en::shell::LogLevel;

#if EN_PROBE
// The probe build's allocation watch (R6, ARCH §10.1): alloc_count.cpp's counting operator new, armed on the game thread.
void arm_allocation_watch(bool armed) noexcept;
std::uint64_t allocations_watched() noexcept;
#endif

namespace {

constexpr std::uint64_t kStartLimitMs = 120'000;  // WaitWindow and WaitEngine, from T1's start (start_limit_ms)
constexpr std::uint64_t kFirstReadingMs = 30'000;

void enter(w::InitState s) {
  block::state(s);
  log(Line("init").word("state", w::to_string(s)));
}

// Where this build keeps its NPCs' names (en-core's names.hpp), for T6: the layout's text tables of names, and the name
// id's and the height's place among the fields it reads of an NpcParam row. A layout that has not found both gives nothing, and every name
// on screen stays the record's own.
void publish_names(Shell& s, const en::gal::Layout& layout) {
  auto t = std::make_unique<en::core::NameTables>();
  if (const auto& fmg = layout.fmg()) {
    for (const std::uint32_t id : fmg->npc_names) {
      if (id <= 0xFFFF) t->npc.push_back(static_cast<std::uint16_t>(id));
    }
    for (std::size_t k = 0; k < fmg->item_names.size(); ++k) {
      for (const std::uint32_t id : fmg->item_names[k]) {
        if (id <= 0xFFFF) t->items[k].push_back(static_cast<std::uint16_t>(id));
      }
    }
  }
  if (const en::gal::ParamLayout* p = layout.find_param("NpcParam")) {
    for (std::size_t i = 0; i < p->fields.size() && i < 8; ++i) {
      if (p->fields[i].name == "name_id") t->npc_name_id = static_cast<std::uint8_t>(i);
      if (p->fields[i].name == "height") t->npc_height = static_cast<std::uint8_t>(i);
    }
  }
  const std::vector<std::uint32_t>& known = layout.selftest().npc_heights;
  for (std::size_t i = 0; i + 1 < known.size(); i += 2) t->known_heights.emplace_back(known[i], known[i + 1]);
  log(Line("names").num("tables", t->npc.size()).flag("name_id", t->npc_name_id.has_value())
          .flag("height", t->npc_height.has_value()));
  if (t->any()) s.names.store(t.release(), std::memory_order_release);
}

// Why a start that stopped short of its reading stopped, for an S0 run's report (spike.cpp): the spike that needs the
// reading waits for what is missing, and nothing is counted against it.
en::shell::SpikeWaits waits_of(std::optional<BannerReason> reason, std::string_view detail) noexcept {
  using en::shell::SpikeWaits;
  if (!reason) return SpikeWaits::None;
  switch (*reason) {
    case BannerReason::UnknownBuild: return SpikeWaits::Build;
    case BannerReason::AntiCheat: return SpikeWaits::Anticheat;
    case BannerReason::NotStarted: return SpikeWaits::NotStarted;
    case BannerReason::DiscoveryFailed:
      return en::core::own_files_reason(detail) ? SpikeWaits::Files : SpikeWaits::Layout;
    default: return SpikeWaits::None;
  }
}

// T1's terminal state. In an S0 run its report is written first (with S0-D's trial where the start never reached the
// reader), so that the launcher finds it as soon as it sees the state.
void finish(w::InitState s, std::optional<BannerReason> reason = std::nullopt, std::string_view detail = {}) {
  if (Shell* sh = shell()) {
    if (s != w::InitState::Exit) spike_trial(*sh);
    spike_stopped(*sh, s, reason, waits_of(reason, detail));
  }
  block::ready_ms(static_cast<std::uint32_t>(since_ms()));
  enter(s);
}

// The task's body on T2, the reader: the thread named for the crash filter, and in a probe build the allocation watch
// and S0-D's fault injection (part 4's probe option), then the task.
class Body final : public en::gal::TaskBody {
 public:
  Body(en::gal::GalTask& task, Shell& s) : task_(task), s_(s) {}

  void run(const en::proto::GameThread& gt, const en::gal::FrameCtx& frame) override {
    if (!named_) {
      named_ = true;
      block::reader_thread(GetCurrentThreadId());
    }
#if EN_PROBE
    const auto& st = task_.status();
    arm_allocation_watch(st.snapshots.load(std::memory_order_relaxed) >= 3);
    const en::shell::ProbeSettings& p = s_.settings.probe;
    if (p.fault_every != 0 && !injected_ && st.state.load(std::memory_order_relaxed) == en::gal::TaskState::Running) {
      if (task_.backend().last_mode() == en::gal::ReadMode::Full && world_since_us_ == 0) world_since_us_ = frame.qpc_now_us;
      if (world_since_us_ != 0 && frame.qpc_now_us - world_since_us_ >= std::uint64_t{p.fault_after_s} * 1'000'000) {
        injected_ = true;
        const std::uint64_t at = s_.settings.copy == en::shell::CopyMode::Rpm ? 0 : s_.sys->no_access_page();
        task_.backend().reader().inject(en::gal::Injection{p.fault_group, p.fault_every, at});
      }
    }
    if (p.quiet_s != 0 && quiet(p, frame)) return;
#endif
    task_.run(gt, frame);
#if EN_PROBE
    arm_allocation_watch(false);
#endif
  }
  // The camera's looks between the runs are the task's own; under the same watch, and in the same silence.
  [[nodiscard]] std::uint64_t look_us() const noexcept override { return task_.look_us(); }
  void look(const en::proto::GameThread& gt, const en::gal::FrameCtx& frame) override {
#if EN_PROBE
    if (s_.settings.probe.quiet_s != 0 && quiet(s_.settings.probe, frame)) return;
    arm_allocation_watch(task_.status().snapshots.load(std::memory_order_relaxed) >= 3);
#endif
    task_.look(gt, frame);
#if EN_PROBE
    arm_allocation_watch(false);
#endif
  }

 private:
#if EN_PROBE
  // The probe's silence: from `quiet_from_s` seconds after the first world snapshot, no reading for `quiet_s` seconds.
  bool quiet(const en::shell::ProbeSettings& p, const en::gal::FrameCtx& frame) noexcept {
    if (quiet_since_us_ == 0) {
      if (task_.backend().last_mode() != en::gal::ReadMode::Full) return false;
      quiet_since_us_ = frame.qpc_now_us;
    }
    const std::uint64_t in_us = frame.qpc_now_us - quiet_since_us_;
    const std::uint64_t from_us = std::uint64_t{p.quiet_from_s} * 1'000'000;
    return in_us >= from_us && in_us < from_us + std::uint64_t{p.quiet_s} * 1'000'000;
  }
  std::uint64_t quiet_since_us_ = 0;
#endif
  en::gal::GalTask& task_;
  [[maybe_unused]] Shell& s_;  // the probe build's settings
  bool named_ = false;
#if EN_PROBE
  bool injected_ = false;
  std::uint64_t world_since_us_ = 0;
#endif
};

// T2, the reader (proposal 0005 §9.4, §10; O101): a thread of EldenNet's own that steps the task's body about thirty
// times a second, through en-gal's guard (run_task), for as long as the game runs. It calls nothing of the game and
// writes nothing to it; what it reads, it copies through the guarded reader. It never ends (R14: nothing is torn down),
// short of an exception outside the body's own guard, which trips the task's component and ends the thread (R3): the
// task is then inert, and the core's stall detector says so.
struct ReaderStart {
  en::gal::SysLayer* sys = nullptr;
  en::gal::TaskBody* body = nullptr;
};

DWORD WINAPI reader_main(void* arg) noexcept {
  return en::proto::ffi_guard(en::proto::Component::Task, DWORD{1}, [&]() -> DWORD {
    const ReaderStart start = *static_cast<const ReaderStart*>(arg);  // lives for the process
    en::gal::ReaderLoop loop(*start.sys, *start.body);
    for (;;) {
      const std::uint64_t wait_us = loop.step();
      Sleep(static_cast<DWORD>((wait_us + 999) / 1000));
    }
  });
}

std::optional<std::string> gal_text(const Shell& s, const std::string& name) {
  std::wstring wide(name.begin(), name.end());  // gal/'s names are ASCII (builds.toml's layout path is checked)
  for (wchar_t& c : wide) {
    if (c == L'/') c = L'\\';
  }
  return read_text(s.paths.gal + L"\\" + wide, 256u << 10);
}

// kStartLimitMs; in a probe build the tests may shorten it (ELDENNET_TEST_START_LIMIT_MS), so that a start that waits in
// vain is tried without two minutes of it.
std::uint64_t start_limit_ms() {
#if EN_PROBE
  wchar_t text[16];
  const DWORD n = GetEnvironmentVariableW(L"ELDENNET_TEST_START_LIMIT_MS", text, 16);
  if (n > 0 && n < 16) {
    if (const unsigned long asked = std::wcstoul(text, nullptr, 10); asked > 0 && asked < kStartLimitMs) return asked;
  }
#endif
  return kStartLimitMs;
}

bool wait_window(std::uint64_t limit_ms) {
  while (!main_window()) {
    if (since_ms() >= limit_ms) return false;
    Sleep(100);
  }
  return true;
}

// The banner a start that stops shows. A run of GraceUI's observer (S0-E, S4) reads nothing in the game, so a stop of
// the reading's own on the way (a build or files its test package does not carry) shows the test's banner, in plain
// words and not as a warning: the reader's words read as a fault to the tester. The log and the run's report keep the
// real reason. Anti-cheat, the session and a game that did not start are shown as they are.
void show_banner(Shell& s, BannerReason reason, const char* detail) {
  if (w::observer_run(block::spike())) {
    switch (reason) {
      case BannerReason::UnknownBuild:
      case BannerReason::DiscoveryFailed:
      case BannerReason::RegisterFaulted:
      case BannerReason::Inert:
        return push_banner(s, BannerReason::SpikeRun, w::to_string(block::spike()));
      default:
        break;
    }
  }
  push_banner(s, reason, detail);
}

// The banner path (ARCH §3.2's WaitWindow_B and ConnectB): the window waited for, the crash filter, the banner, end.
void banner_path(Shell& s, BannerReason reason, const char* detail) {
  enter(w::InitState::WaitWindow);
  const bool window = wait_window(start_limit_ms());
  log(Line("window").flag("found", window).num("ms", since_ms()));
  if (window) block::install_filter();
  connect_overlay(s, true);  // ConnectB: the banner reaches GraceUI's notice through T6 (overlay.cpp)
  log(Line("banner").word("reason", en::core::to_string(reason)).word("detail", detail), LogLevel::Warn);
  show_banner(s, reason, detail);
  finish(w::InitState::Banner, reason, detail);
}

// Set once the game's window has shown (WaitWindow): from then on a start that stops at a banner installs the crash
// filter, as the banner path does, so that a crash after it is recorded whoever caused it (WHY§484, §510).
bool g_window_seen = false;

void stop_at(Shell& s, BannerReason reason, const char* detail) {
  if (g_window_seen) block::install_filter();
  log(Line("banner").word("reason", en::core::to_string(reason)).word("detail", detail), LogLevel::Warn);
  show_banner(s, reason, detail);
  finish(w::InitState::Banner, reason, detail);
}

// The anti-cheat check (ARCH §5.3) over the process's modules and its parent, for T1's Safety, with whether a co-op mod
// is there before EldenNet; one that comes later is the watcher's to find. Both go to C14's atomics.
struct Guards {
  bool anticheat = false;  // a module or the parent, or no list of the modules at all
  bool parent = false;     // the parent
  bool ersc = false;
  std::size_t modules = 0;  // 0: Windows gave no list
};

Guards look_for_guards(Shell& s) {
  Guards g;
  const auto modules = module_names();
  if (!modules) g.anticheat = true;  // nothing says it is not there: EldenNet stays off, and `modules=0` says why
  for (const std::wstring& m : modules.value_or(std::vector<std::wstring>{})) {
    g.anticheat = g.anticheat || en::shell::anticheat_module(m);
    g.ersc = g.ersc || en::shell::ersc_module(m);
  }
  g.modules = modules ? modules->size() : 0;
  g.parent = en::shell::protected_launcher(parent_name());
  g.anticheat = g.anticheat || g.parent;
  s.anticheat.store(g.anticheat, std::memory_order_relaxed);
  s.ersc.store(g.ersc, std::memory_order_relaxed);
  return g;
}

// settings.toml (ARCH §11.5) into the shell, with its problems logged; the file's text, for the AI files after it.
std::optional<std::string> read_settings(Shell& s) {
  auto [text, held] = read_config(s.paths.data + L"\\config\\settings.toml", en::shell::kMaxSettingsBytes);
  const en::shell::LoadedSettings loaded =
      en::shell::parse_settings(text.value_or(""), kProbeBuild, en::shell::game_talk_of(kGameTalk));
  s.settings = loaded.settings;
  s.settings_refused = loaded.refused;
  set_log_level(s.settings.log_level);
  set_settings_file(s.paths.data.empty() ? std::wstring() : s.paths.data + L"\\config\\settings.toml", kProbeBuild);
  log(Line("settings").flag("file", text.has_value()).flag("held", held).flag("refused", loaded.refused)
          .flag("enabled", s.settings.enabled).flag("record", s.settings.record_sessions)
          .word("copy", en::shell::to_string(s.settings.copy))
          .word("log_level", en::shell::to_string(s.settings.log_level))
          .flag("game_talks", s.settings.behaviour.features.game_talks)
          .word("game_talk", en::shell::word_of(s.settings.behaviour.game_talk))
          .word("probe", en::shell::to_string(s.settings.probe.round)));
  for (const en::shell::SettingsProblem& p : loaded.problems) {
    log(Line("settings_problem").word("where", p.where.empty() ? "file" : p.where), LogLevel::Warn);
  }
  return text;
}

// The start with no game (O76; proposal 0014 §4): a program of EldenNet's own loaded the DLL to serve the dashboard, and
// asked for it by its export (offgame.hpp). Nothing of a game is looked for, so there is no gate, no discovery, no
// reader, no crash filter and no watcher program; the anti-cheat check stands. EldenNet turned off (`enabled = false`)
// starts here all the same: turning it on again is what the player may have come for.
void run_off_game(Shell& s, og::Host& host) {
  s.host = &host;
  const auto fail = [&](og::Why why) {
    log(Line("off_game").word("state", "failed").word("why", og::to_string(why)), LogLevel::Warn);
    host.why.store(static_cast<std::uint32_t>(why), std::memory_order_relaxed);
    host.state.store(static_cast<std::uint32_t>(og::State::Failed), std::memory_order_release);
  };
  const Guards guards = look_for_guards(s);
  const bool logging = !s.paths.data.empty() && start_logger(s.paths.data + L"\\logs", L"dashboard");
  enter(w::InitState::Pin);
  enter(w::InitState::Safety);
  log(Line("safety").flag("off_game", true).flag("anticheat", guards.anticheat).flag("protected_parent", guards.parent)
          .num("modules", guards.modules).flag("logging", logging));
  if (host.size != sizeof(og::Host) || host.version != og::kVersion) return fail(og::Why::Version);
  if (guards.anticheat) return fail(og::Why::Anticheat);
  if (!logging) return fail(og::Why::Folder);

  enter(w::InitState::Settings);
  const std::optional<std::string> text = read_settings(s);
  s.io = make_io(s);
  s.logger_started = logging;
  const bool core = start_core(s);
  const bool watcher = start_watcher_thread(s);
  s.watcher_started.store(watcher, std::memory_order_relaxed);
  log(Line("threads").flag("core", core).flag("watcher", watcher).flag("logger", logging));
  read_ai_files(s, text);
  read_content(s);

  enter(w::InitState::Connect);
  connect_overlay(s, false);
  if (s.overlay.load(std::memory_order_acquire) == nullptr) return fail(og::Why::GraceUi);
  enter(w::InitState::Ready);
  log(Line("off_game").word("state", "open").num("ms", since_ms()));
  host.state.store(static_cast<std::uint32_t>(og::State::Open), std::memory_order_release);
}

void run(HMODULE module) {
  set_start();
  // ---- Pin, and R16's mutex (ARCH §1.6), taken here rather than in Safety so that a second copy loaded a moment
  // later can never overtake the first while it gates ----
  (void)en::gal::sys::boot::pin(module);
  const std::wstring mutex_name = L"Local\\EldenNet.Instance." + std::to_wstring(GetCurrentProcessId());
  HANDLE mutex = CreateMutexW(nullptr, FALSE, mutex_name.c_str());
  if (mutex == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
    if (mutex != nullptr) CloseHandle(mutex);
    OutputDebugStringW(L"EldenNet: a second copy was loaded into this process; it stays idle\n");
    return;  // no log, no block, no thread, no task, no gate (R16)
  }
  // The first copy holds the mutex for the life of the process and never closes it.
  block::init_thread(GetCurrentThreadId());
  Shell& s = make_shell();
  s.module = module;
  s.paths = find_paths(module);
  log(Line("boot").num("pid", GetCurrentProcessId()).word("dll", word_of(en::shell::file_name_of(s.paths.dll)))
          .flag("probe_build", kProbeBuild).num("version_minor", kVersion[1]).word("version", kVersionLabel));

  if (og::Host* host = off_game_host()) return run_off_game(s, *host);

  // ---- Gate (ARCH §3.2): the mapped headers against gal/builds.toml; the result waits for Safety ----
  s.sys = new en::gal::NativeSys(en::gal::CopyKind::Seh);  // lives for the process (R14)
  s.sys->note_own_stack();
  const std::optional<std::string> builds = gal_text(s, "builds.toml");
  auto* gated = new en::proto::Expected<en::gal::Gated, en::gal::GateFailure>(
      builds ? en::gal::gate_image(*s.sys, *builds)
             : en::proto::Expected<en::gal::Gated, en::gal::GateFailure>(en::proto::Unexpected{en::gal::GateFailure{
                   en::gal::GateFailure::What::BuildsFile, "no builds.toml"}}));
  const char* gate_word = "passed";
  if (!*gated) {
    switch (gated->error().what) {
      case en::gal::GateFailure::What::Image: gate_word = "image"; break;
      case en::gal::GateFailure::What::BuildsFile: gate_word = builds ? "builds_file" : "no_builds_file"; break;
      case en::gal::GateFailure::What::Gate: gate_word = "unknown_build"; break;
    }
  } else {
    const en::gal::BuildEntry& e = (*gated)->profile.entry();
    s.game_version = e.file_version;
    s.game_version_known = true;
    s.build_supported = true;
    s.build_key = e.key;
    s.region = e.region == en::gal::Region::Ww ? "ww" : "jp";
  }
  if (!s.game_version_known) {
    // A build the gate refused: its file version all the same, for the banner's "game build 2.x.y.z" (ARCH §10.3).
    if (const auto image = en::gal::read_image(s.sys->image(), en::gal::ImageLayout::Memory)) {
      if (const auto fp = en::gal::fingerprint(*image)) {
        s.game_version = fp->file_version;
        s.game_version_known = true;
      }
    }
  }
  Line gate("gate");
  gate.word("result", gate_word);
  if (s.game_version_known) gate.word("game", build_word(s));  // the dashboard off game reads it (memory.cpp)
  log(gate.num("ms", since_ms()));

  // ---- Safety: the anti-cheat check (ARCH §5.3); R16's mutex was taken at Pin ----
  const Guards guards = look_for_guards(s);
  const bool anticheat = guards.anticheat;
  const bool protected_parent = guards.parent;
  const bool logging = !s.paths.data.empty() && start_logger(s.paths.data + L"\\logs", L"eldennet");
  bool watched = block::attach();
  bool watcher_started = false;
  if (!watched) {
    watcher_started = block::start_watcher(s.paths);  // another loader: EldenNet starts the watcher (O71)
    watched = watcher_started && block::attach();
  }
  enter(w::InitState::Pin);
  enter(w::InitState::Gate);
  enter(w::InitState::Safety);
  log(Line("safety").flag("first_copy", true).flag("anticheat", anticheat).flag("protected_parent", protected_parent)
          .num("modules", guards.modules).flag("ersc", guards.ersc).flag("logging", logging)
          .flag("watched", watched).flag("watcher_started", watcher_started)
          .word("spike", w::to_string(block::spike())));
  spike_begin(s);  // an S0 run: its folder and report (spike.cpp)

  // ---- Settings (ARCH §11.5) ----
  enter(w::InitState::Settings);
  const std::optional<std::string> text = read_settings(s);
  // The launcher's --read (Lodestar's step L5): the read-only round, in a probe build only. It calls nothing. A
  // release build, or EldenNet turned off, refuses.
  if (block::probe_request() == w::ProbeRequest::Read) {
    const bool accept = kProbeBuild && s.settings.enabled;
    if (accept) s.settings.probe.round = en::shell::ProbeRound::Read;
    block::probe_answer(accept ? w::ProbeRequest::Accepted : w::ProbeRequest::Refused);
    log(Line("probe").word("asked", "read").flag("accepted", accept).flag("probe_build", kProbeBuild)
            .flag("enabled", s.settings.enabled),
        accept ? LogLevel::Info : LogLevel::Warn);
    if (!accept) {
      finish(w::InitState::Exit);  // the owner asked for the round alone: no other start
      return;
    }
  }
  if (!s.settings.enabled) {
    finish(w::InitState::Exit);  // Off: nothing more this session (ARCH §1.5)
    return;
  }
  s.sys->set_copy_kind(s.settings.copy == en::shell::CopyMode::Rpm ? en::gal::CopyKind::Rpm : en::gal::CopyKind::Seh);
  s.io = make_io(s);
  s.logger_started = logging;
  const bool core = start_core(s);
  const bool watcher = start_watcher_thread(s);
  s.watcher_started.store(watcher, std::memory_order_relaxed);
  log(Line("threads").flag("core", core).flag("watcher", watcher).flag("logger", logging));

  if (!*gated) {
    // builds.toml missing or damaged is EldenNet's own trouble, not a build it does not know.
    const bool own = gated->error().what == en::gal::GateFailure::What::BuildsFile;
    return banner_path(s, own ? BannerReason::DiscoveryFailed : BannerReason::UnknownBuild, gate_word);
  }
  if (anticheat) return banner_path(s, BannerReason::AntiCheat, protected_parent ? "parent" : "module");

  // The AI pages' files (ai.cpp), on the main path alone: at L1 EldenNet calls no model.
  read_ai_files(s, text);
  // The conversation's content: the overrides folder and the realm (conversation.cpp), on the main path alone.
  read_content(s);

  // ---- WaitWindow, Connect ----
  enter(w::InitState::WaitWindow);
  if (!wait_window(start_limit_ms())) return stop_at(s, BannerReason::NotStarted, "no_window");
  log(Line("window").flag("found", true).num("ms", since_ms()));
  g_window_seen = true;
  // The game's own thread, for the crash filter's record: v1 runs nothing on it (O101), so it is known only as the
  // thread of the game's window.
  block::game_thread(main_window_thread());
  enter(w::InitState::Connect);
  // A read round (not an observer's run) connects to GraceUI for one thing alone, its list of steps in the game's
  // picture (the owner's wish of 2026-12-27), and only where the launcher handed it a list: a connection loads
  // GraceUI's hooks into the game, and the round's own reading hooks nothing. The Pause key stays the launcher's: in
  // the fourteenth round a whole connection took it, and the round lost its marks (WHY§536, §537).
  connect_overlay(s, false);

#if EN_PROBE
  if (s.settings.probe.round == en::shell::ProbeRound::Read) {
    // The read-only round (Lodestar's L5) never joins an observer's run: settings.toml's round is set aside, and the
    // start goes on to its stop at Reader.
    if (!w::observer_run(block::spike())) {
      run_read(s, gated);
      return;
    }
    log(Line("probe").word("round", "read").flag("skipped", true).word("why", "spike"), LogLevel::Warn);
  }
#endif

  // ---- Discover (ARCH §3.2's ReadyScan and Discover; the retries at +5, +15 and +30 s) ----
  enter(w::InitState::Discover);
  const en::gal::Gated& g = **gated;
  // recipes.toml holds the accessor as a shape (proposal 0005 §6; O102); with it, patterns.toml may be absent, and is
  // then read as a file of no pattern. Without either, there is nothing to discover by.
  const std::optional<std::string> recipes = gal_text(s, "recipes.toml");
  std::optional<std::string> patterns = gal_text(s, "patterns.toml");
  if (!patterns && recipes) patterns = "schema = 1\n";
  const std::optional<std::string> layout = gal_text(s, g.profile.entry().layout);
  if (!patterns || !layout) return stop_at(s, BannerReason::DiscoveryFailed, "files");
  en::gal::DiscoveryOptions options;
  if (recipes) options.recipes = *recipes;
  // The catalogue a layout's table is checked against (proposal 0005 §4); a layout that holds a table is refused
  // without it.
  if (const std::optional<std::string> ids = gal_text(s, "ids.toml")) options.ids = *ids;
  // The reading runs on a thread of our own (O101): nothing is registered with the game and nothing of it is called,
  // so the registration, the task hub and the layout's [task] are not asked for.
  options.frame = en::gal::FrameProvider::OwnThread;
  options.mode = kProbeBuild ? en::gal::LayoutMode::Dev : en::gal::LayoutMode::Release;
  const std::uint64_t pass0 = since_ms();
  en::gal::Retried found = en::gal::discover_with_retries(*s.sys, g, *patterns, *layout, options,
                                                          [&](std::uint64_t at_ms) {
                                                            while (since_ms() - pass0 < at_ms) Sleep(100);
                                                          });
  if (!found.last) {
    // A refusal for want of a required static alone (neither a place in the build's table nor a way to find it) is a
    // layout that is not complete yet, as the real game's is until Lodestar places game_state (WHY§459); any other
    // refusal is of gal/'s files.
    const en::gal::SchemaErrors& problems = found.last.error();
    const bool layout_short = !problems.empty() && std::all_of(problems.begin(), problems.end(), [](const auto& e) {
      return e.problem.rfind("lacks the required pattern", 0) == 0;
    });
    log(Line("discovery").flag("refused", true).num("problems", problems.size()).flag("layout_short", layout_short),
        LogLevel::Error);
    // An S0 run checks the build's table all the same (S0-A), with one pass that refuses nothing for such a static
    // (en-gal's DiscoveryOptions::partial): the same checks a start makes, and the start stops here regardless.
    const en::gal::Discovery* checked = nullptr;
    if (layout_short && s.spike.load(std::memory_order_acquire) != nullptr) {
      en::gal::DiscoveryOptions check = options;
      check.partial = true;
      if (auto pass = en::gal::discover(*s.sys, g, *patterns, *layout, check)) {
        checked = new en::gal::Discovery(std::move(*pass));  // lives for the process: the report's recheck reads it
      }
    }
    spike_discovered(s, checked, found.passes);
    return stop_at(s, BannerReason::DiscoveryFailed, layout_short ? "layout" : "gal_files");
  }
  auto* d = new en::gal::Discovery(std::move(*found.last));  // lives for the process
  spike_discovered(s, d, found.passes);
  const en::gal::DiscoveryReport& r = d->report();
  std::uint32_t resolved = 0;
  for (const en::gal::ItemResult& item : r.items) resolved += item.status == en::gal::ItemStatus::Resolved ? 1 : 0;
  block::items(resolved, static_cast<std::uint32_t>(r.items.size()), found.passes);
  log(Line("discovery").num("passes", found.passes).flag("ready", r.ready).num("items", resolved)
          .num("of", r.items.size()).num("table", r.table_items).num("table_refused", r.table_refused)
          .num("fd4_names", r.fd4_names).num("getter_calls", r.getter_calls).num("rtti_classes", r.rtti_classes)
          .num("pass_us", r.pass_us).num("ms", since_ms()));
  if (!r.ready) {
    // Which ones, by our own labels: what a patch day asks of a player's log first (docs/ops/patch-drill.md).
    for (std::size_t i = 0; i < r.items.size(); ++i) {
      const en::gal::ItemStatus status = r.items[i].status;
      if (status == en::gal::ItemStatus::Resolved) continue;
      const en::gal::roles::ItemInfo& item = en::gal::roles::info(static_cast<en::gal::roles::Item>(i));
      log(Line("discovery_item").word("label", item.label).word("status", en::gal::to_string(status))
              .flag("needed", r.items[i].lacking), r.items[i].lacking ? LogLevel::Error : LogLevel::Warn);
    }
    return stop_at(s, BannerReason::DiscoveryFailed, r.failure);
  }
  publish_names(s, d->layout());

  // ---- WaitEngine: a static the game sets as it starts is non-null (ARCH §3.2), ≤ 120 s from T1's start ----
  // The task hub's instance where discovery has it, else the module handle's static; with neither, there is nothing
  // to wait on and the start goes on (the reader's own checks then decide what it may read).
  enter(w::InitState::WaitEngine);
  const char* waited_on = "none";
  std::optional<std::uint64_t> started_at;
  for (const en::gal::roles::Item item : {en::gal::roles::Item::TaskHub, en::gal::roles::Item::ModuleHandle}) {
    if (const auto address = d->address(item); address && !started_at) {
      started_at = *address - d->module_base();
      waited_on = en::gal::roles::info(item).label.data();
    }
  }
  bool engine = !started_at.has_value();
  while (!engine) {
    std::array<std::byte, 8> v{};
    std::uint64_t inst = 0;
    if (s.sys->image().read(static_cast<std::uint32_t>(*started_at), v)) std::memcpy(&inst, v.data(), 8);
    engine = inst != 0;
    if (!engine && since_ms() >= start_limit_ms()) return stop_at(s, BannerReason::NotStarted, "engine");
    if (!engine) Sleep(100);
  }
  log(Line("engine").flag("ready", true).word("by", waited_on).num("ms", since_ms()));
  block::install_filter();  // the game has started: its C runtime's filter is in, ours goes over it (WHY§172)
  // S0-D (a probe build): the trial's forced faults on T1, before the reader exists, and the group the reader's own
  // faults go into. Nothing in any other run.
  spike_trial(s);
  spike_inject(s, *d);

  // ---- Reader: T2, a thread of our own; no call into the game ----
  enter(w::InitState::Reader);
  // A run of GraceUI's observer (S0-E, S4; watch.hpp's observer_run): EldenNet reads nothing. T1 stops here at a
  // banner, as a stopped start does: T6, T10 and T11, the connect to GraceUI with the banner's notice and F11's view,
  // and the recorder stay; nothing waits for the reader, which is never made.
  if (w::observer_run(block::spike())) {
    log(Line("reader").flag("skipped", true).word("why", "spike").word("spike", w::to_string(block::spike())));
    return stop_at(s, BannerReason::SpikeRun, w::to_string(block::spike()));
  }
  const en::gal::TaskOptions task_options = en::gal::own_thread_options();
  en::gal::BackendOptions reading;
#if EN_PROBE
  // Where heads are, by places in the table that no round has confirmed yet: test builds alone, which find out.
  reading.joint_leads = true;
#endif
  auto* task = new en::gal::GalTask(*s.sys, *d, task_io(*s.io), task_options,
                                    en::gal::own_thread_backend(reading));  // lives for the process
  auto* body = new Body(*task, s);
  auto* start = new ReaderStart{s.sys, body};
  // Made suspended, so that the stack table is made again before it reads: with the reader's own stack in it, and
  // without T1's. Threads that ended since the first scan (the launcher's loading thread), and T1 itself once it ends
  // at Ready, leave memory the game reuses for its own objects, which a stale range would refuse as a stack (WHY§190).
  const HANDLE reader = CreateThread(nullptr, 0, &reader_main, start, CREATE_SUSPENDED, nullptr);
  const std::size_t stacks = reader != nullptr ? s.sys->rescan_stacks() : 0;
  const bool started = reader != nullptr && ResumeThread(reader) != static_cast<DWORD>(-1);
  if (reader != nullptr) CloseHandle(reader);
  log(Line("reader").flag("started", started).num("stacks", stacks).num("period_ms", task_options.period_us / 1000));
  if (!started) return stop_at(s, BannerReason::NotStarted, "reader");
  s.task = task;
  s.task_set.store(true, std::memory_order_release);

  // ---- FirstReading (≤ 30 s): phase A and the first snapshot, on T2 ----
  enter(w::InitState::FirstReading);
  const std::uint64_t asked = since_ms();
  for (;;) {
    const en::gal::TaskStatus& st = task->status();
    const en::gal::TaskState ts = st.state.load(std::memory_order_acquire);
    if (ts == en::gal::TaskState::Inert) {
      log(Line("first_reading").word("state", "inert").word("why", en::gal::to_string(st.inert_why.load())),
          LogLevel::Error);
      push_banner(s, BannerReason::Inert, en::gal::to_string(st.inert_why.load()));
      finish(w::InitState::Inert, BannerReason::Inert);
      return;
    }
    if (ts == en::gal::TaskState::Running && st.snapshots.load(std::memory_order_acquire) >= 1) break;
    if (since_ms() - asked >= kFirstReadingMs) {
      log(Line("first_reading").word("state", en::gal::to_string(ts)).word("why", "no_reading"), LogLevel::Error);
      task->backend().make_inert();
      push_banner(s, BannerReason::Inert, "no_reading");
      finish(w::InitState::Inert, BannerReason::Inert);
      return;
    }
    Sleep(50);
  }
  log(Line("first_reading").word("state", "running").num("ms", since_ms() - asked));
  spike_reading(s);

  // ---- Ready (DataReady went to the core on C2 from the task) ----
  finish(w::InitState::Ready);
  const std::size_t others = other_copies(module);
  if (others != 0) log(Line("second_copy").num("idle", others), LogLevel::Warn);  // a toast with GraceUI (§1.6)
}

}  // namespace

unsigned long init_main(void* module) noexcept {
  return en::proto::ffi_guard(en::proto::Component::DllMain, 1ul, [&] {
    run(static_cast<HMODULE>(module));
    return 0ul;
  });
}

}  // namespace eldennet
