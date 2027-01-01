// eldennet-launcher: finds the game, checks before it starts, backs up the saves, starts it without EAC, loads EldenNet
// and stays as the crash watcher until the game ends (ARCH §4, O5, O71); with the development options, the S0 spikes'
// loops and the dev console with the Mark (O90). Its exit codes are options.cpp's usage text's.
#include "win.hpp"  // windows.h first

#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <fstream>
#include <new>
#include <system_error>
#include <thread>

#include "en/launcher/appid.hpp"
#include "en/launcher/backup.hpp"
#include "en/launcher/blake3.hpp"
#include "en/launcher/copies.hpp"
#include "en/launcher/eldennet_install.hpp"
#include "en/launcher/place.hpp"
#include "en/launcher/exe.hpp"
#include "en/launcher/graceui.hpp"
#include "en/launcher/graceui_install.hpp"
#include "en/launcher/job_run.hpp"
#include "en/launcher/share_log.hpp"
#include "en/launcher/spikes.hpp"
#include "en/launcher/steam.hpp"
#include "en/launcher/update.hpp"
#include "home_window.hpp"
#include "en/gal/lodestar.hpp"
#include "en/gal/report.hpp"
#include "en/logs/pack.hpp"
#include "en/proto/ffi_guard.hpp"

#ifndef EN_LAUNCHER_VERSION
#define EN_LAUNCHER_VERSION "0.0.0"
#endif

namespace en::launcher::win {

namespace {

namespace w = proto::watch;

constexpr int kExitDone = 0;
constexpr int kExitSpikeFailed = 1;
constexpr int kExitUsage = 2;
constexpr int kExitCannot = 3;
constexpr int kStopped = -1;  // the player pressed Cancel: back to the window, never the program's exit
constexpr std::size_t kCrashRecordsKept = 20;

struct List {  // --steps: a package's list of steps, and the sum of its bytes
  gal::job::StepsFile file;
  std::string sum;
};

struct Ctx {
  Options o;
  std::vector<std::string> args;  // as given: for a start once more, as administrator (E16)
  Paths p;
  LauncherConfig cfg;
  GameSpec game = elden_ring();
  // --read-job: the job's file once it passed its check, and this run's folder once it was made.
  std::optional<CheckedJob> job;
  std::optional<List> steps;  // --steps: the package's list, once read
  std::optional<JobRun> job_run;
  bool job_list = false;  // the game's GraceUI may draw the job's list in the game's own picture
  // A start from the launcher's window (O271), or of the copy it remembers: which one, and the window while it is open.
  std::optional<fs::path> chosen;
  std::optional<fs::path> carried;  // the GraceUI of the download EldenNet was put there from
  HomeWindow* window = nullptr;
  bool grace_told = false;  // that copy's card said that an older GraceUI lies where a newer one was
  bool crashed = false;  // the game broke off, and not as it was closing
  bool put_right = false;  // an update stopped part way was finished or taken back by this start
  // F7 at the end of a list of steps (the owner, 2026-12-27): the copy that was played, whose tester's files are still
  // to be packed.
  std::optional<fs::path> to_pack;
};

// The line under the window's list while a start goes on, and whether the player wants it stopped.
void now_doing(const Ctx& c, const std::string& doing, float part, bool can_cancel) {
  if (c.window == nullptr) return;
  c.window->change([&](home::Look& l) {
    l.starting = true;
    l.doing = doing;
    l.part = part;
    l.can_cancel = can_cancel;
  });
}
bool wants_stop(const Ctx& c) { return c.window != nullptr && c.window->asked_for(home::Kind::Cancel); }

// ---- Files of the launcher's own ----

void append_line(const fs::path& file, const std::string& line) {
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  std::ofstream(file, std::ios::binary | std::ios::app) << line << "\n";
}

std::optional<AppidRecord> load_state(const Paths& p) {
  const auto text = read_text(p.config / "launcher-state.toml", 64u << 10);
  return text ? read_state(*text) : std::nullopt;
}

void save_state(const Paths& p, const std::optional<AppidRecord>& r) {
  write_text(p.config / "launcher-state.toml", state_text(r));
}

std::vector<fs::path> crash_records(const Paths& p) {
  std::vector<fs::path> out;
  std::error_code ec;
  for (fs::directory_iterator it(p.crashes, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = narrow(it->path().filename().wstring());
    if (name.rfind("crash-", 0) == 0 && it->path().extension() == ".json") out.push_back(it->path());
  }
  std::sort(out.begin(), out.end());
  return out;
}

void keep_record(const Paths& p, const SessionRecord& r, DWORD pid) {
  write_text(p.crashes / widen("crash-" + r.ended + "-" + std::to_string(pid) + ".json"), to_json(r).dump(1) + "\n");
  auto all = crash_records(p);
  std::error_code ec;
  while (all.size() > kCrashRecordsKept) {
    fs::remove(all.front(), ec);
    all.erase(all.begin());
  }
  say("record kept=1 kind=%s", to_string(r.kind));
}

// The next start explains what the watcher kept since the last (O71); every record shown is marked explained.
void explain_last_crash(const Paths& p) {
  std::optional<std::string> newest;
  std::size_t count = 0;
  for (const fs::path& f : crash_records(p)) {
    const auto text = read_text(f, 1u << 20);
    if (!text) continue;
    nlohmann::json j = nlohmann::json::parse(*text, nullptr, false);
    const auto e = explanation(j);
    if (!e) continue;
    newest = e;
    ++count;
    j["explained"] = true;
    write_text(f, j.dump(1) + "\n");
  }
  if (!newest) return;
  say("last_crash explained=%zu", count);
  tell("The last session ended with an error", *newest);
}

// ---- Steps ----

int fail(ErrorCode e, const std::string& shown_detail = {}, std::uint32_t code = 0) {
  tell_error(e, error_text(e, shown_detail, code));
  return exit_code(e);
}

// A steam_appid.txt this launcher created and has not removed yet (a crash of the launcher, a power cut): removed while
// the game is not running, at every start and with --cleanup (ARCH §4.5).
enum class Stale : std::uint8_t { None, Removed, GameRunning, Kept };
Stale clean_stale_appid(const Ctx& c, const std::vector<ProcessEntry>& processes) {
  const auto rec = load_state(c.p);
  if (!rec) return Stale::None;
  if (running(processes, game_exe_name(c.o.game, c.cfg, c.game))) return Stale::GameRunning;
  const AppidRemoval r = remove_if_ours(*rec, c.game.appid);
  say("appid stale=1 removal=%s", to_string(r));
  if (r == AppidRemoval::Failed) return Stale::Kept;
  save_state(c.p, std::nullopt);
  return Stale::Removed;
}

fs::path dll_path(const Ctx& c) {
  return c.o.dll ? fs::absolute(path_from_utf8(*c.o.dll)) : c.p.home / L"eldennet.dll";
}

std::string dll_label(const fs::path& dll) { return safe_module_name(narrow(dll.filename().wstring())); }

struct Gate {
  GateOutcome outcome;
  std::string build = "unknown";
};

Gate gate(const Ctx& c, const fs::path& exe) {
  Gate g;
  g.outcome = gate_game(exe, c.p.gal / L"builds.toml");
  if (g.outcome.kind == GateOutcome::Kind::Passed) g.build = g.outcome.key;
  say("gate result=%s build=%s version=%s why=\"%s\"", to_string(g.outcome.kind), g.build.c_str(),
      g.outcome.version.empty() ? "none" : g.outcome.version.c_str(), g.outcome.why.c_str());
  return g;
}

// ---- The read-only round's files (--read) ----

// After a read-only round (--read): the report by the lint it must pass before it leaves the PC, and the draft table
// by what such a table may hold, each told as a line, and the result to the owner.
// The round's folder: the probe folder, or, of a package's focused job (Engine's K303, 7), the folder in it that
// job_run.hpp made for the run, which the block names to EldenNet by the job's id and the run's number.
fs::path read_folder(const Ctx& c) { return c.job_run ? c.job_run->folder : c.p.en / L"probe"; }

// What a line of a log that is sent back must not hold beside a path (share_log.hpp): the names the PC knows its user
// and itself by. They are compared here and go nowhere.
std::vector<std::string> private_names() {
  std::vector<std::string> names;
  for (const wchar_t* variable : {L"USERNAME", L"COMPUTERNAME", L"USERDOMAIN"}) {
    wchar_t text[256];
    const DWORD n = GetEnvironmentVariableW(variable, text, 256);
    if (n > 0 && n < 256) names.push_back(narrow(std::wstring_view(text, n)));
  }
  wchar_t home[MAX_PATH];
  const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH);
  if (n > 0 && n < MAX_PATH) names.push_back(narrow(fs::path(std::wstring_view(home, n)).filename().wstring()));
  return names;
}

// The most of a log that is sent back.
constexpr std::size_t kMostLog = std::size_t{16} << 20;

// The launcher's log as it stands, checked, in the probe folder itself (O228): what a tester sends back when a job
// ended before it had a folder. A round's start files count on it (tools/spikepkg).
void keep_last_log(const Paths& p) {
  const auto text = read_text(p.logs / "launcher.log", kMostLog);
  if (!text) return;
  std::error_code ec;
  fs::create_directories(p.en / L"probe", ec);
  write_text(p.en / L"probe" / "launcher-last.log", log_to_share(*text, private_names()).text);
}

// A focused job keeps a copy of the two logs beside its report, as they stand when the game has gone: the next job
// of the package writes on in the same two files, and what the tester sends back is one folder a job. A log that grew past
// its size in this run has its first part in a file of its own, which goes with them.
void keep_job_logs(const Paths& p, const fs::path& folder) {
  const std::vector<std::string> names = private_names();
  for (const std::string& name : run_logs(p.logs, folder)) {
    const auto text = read_text(p.logs / name, kMostLog);
    const SharedLog shared = text ? log_to_share(*text, names) : SharedLog{};
    std::error_code ec;
    if (text) write_text(folder / name, shared.text);
    const bool kept = text && fs::file_size(folder / name, ec) == shared.text.size() && !ec;
    say("read job_log=%s kept=%d bytes=%zu withheld=%zu", name.c_str(), kept ? 1 : 0, shared.text.size(), shared.withheld);
  }
}

void check_read_reports(const fs::path& folder) {
  const gal::report::Vocabulary* kinds[] = {&gal::lodestar::vocabulary()};
  bool missing = false;
  bool refused = false;
  if (const auto text = read_text(folder / "lodestar-found.json", gal::lodestar::vocabulary().max_bytes)) {
    const auto result = gal::report::lint(*text, kinds);
    refused = refused || !result;
    say("read report=lodestar-found.json lint=%s problems=%zu bytes=%zu", result ? "clean" : "refused",
        result ? std::size_t{0} : result.error().size(), text->size());
  } else {
    missing = true;
    say("read report=lodestar-found.json lint=missing");
  }
  if (const auto text = read_text(folder / "lodestar-table.toml", gal::report::kMaxReportBytes)) {
    const bool clean = table_text_clean(*text);
    refused = refused || !clean;
    say("read report=lodestar-table.toml lint=%s bytes=%zu", clean ? "clean" : "refused", text->size());
  } else {
    missing = true;
    say("read report=lodestar-table.toml lint=missing");
  }
  const ReadStep step = missing ? ReadStep::ReportsMissing : refused ? ReadStep::ReportsRefused : ReadStep::ReportsClean;
  say("read step=%s", read_word(step));
  console_line(read_text(step), "EldenNet read: ");
}

// ---- A focused job's file (--read-job, --check-job) ----

// The file read, held to the hash its package gave and to the reader's rules. A refusal is told on the console, a line
// a problem, and in the log; nothing is started.
std::optional<CheckedJob> load_job(const std::string& file, const std::string& want, const Options& o) {
  const auto text = read_text(path_from_utf8(file), gal::job::kMaxFileBytes);
  auto checked = text ? check_job(*text, want, gal::job::ReadOptions{o.allow_sheet, o.allow_write})
                      : proto::Expected<CheckedJob, std::string>(proto::Unexpected{
                            std::string("the job file cannot be read, or is larger than a job file may be")});
  if (checked) {
    say("%s", job_line(*checked).c_str());
    return std::move(*checked);
  }
  std::size_t problems = 0;
  for (std::size_t at = 0; at <= checked.error().size();) {
    const std::size_t end = std::min(checked.error().find('\n', at), checked.error().size());
    const std::string line = checked.error().substr(at, end - at);
    say("job ok=0 problem=\"%s\"", line.c_str());
    console_line(line, "EldenNet job: ");
    ++problems;
    at = end + 1;
  }
  console_line("This job was not started: its file is refused (" + std::to_string(problems) +
                   (problems == 1 ? " problem" : " problems") + " above). Nothing was read.",
               "EldenNet job: ");
  return std::nullopt;
}

// A package's list of steps (--steps, --check-steps), or why it is refused, told as a job file's is.
std::optional<List> load_steps(const std::string& file) {
  const auto text = read_text(path_from_utf8(file), gal::job::kMaxFileBytes);
  if (!text) {
    say("steps ok=0 read=0");
    console_line("The list of steps cannot be read, or is larger than it may be.", "EldenNet steps: ");
    return std::nullopt;
  }
  auto read = gal::job::read_steps(*text);
  if (read) {
    say("steps ok=1 id=%s steps=%zu", read->id.c_str(), read->steps.size());
    Blake3 h;
    h.update(*text);
    return List{std::move(*read), to_hex(h.finish())};
  }
  say("steps ok=0 problems=%zu", read.error().size());
  for (const gal::SchemaError& e : read.error()) console_line(gal::describe(e), "EldenNet steps: ");
  return std::nullopt;
}

// ---- One start, watched to its end ----

struct Run {
  RunResult result;
  int error_exit = 0;          // an E-code's exit when the run could not start or load
  bool start_vanilla = false;  // E10's "Start without EldenNet" was chosen
  bool no_window = false;      // the game ended by itself and never showed a window
  bool handed_on = false;      // this program was started once more, as administrator, and goes on there
  bool stopped = false;        // the player pressed Cancel before the game was there
};

// A run with a folder of its own (an observer's, S0-E and S4; an S0 run's): spikes\<word>-<n>, made before the game
// starts, for GraceUI's observer's report or eldennet.dll's (spikes.hpp, s0.hpp). The log names the word and the
// number only.
struct SpikeFolder {
  std::optional<fs::path> path;
  DWORD error = 0;
  std::uint32_t n = 0;
};
SpikeFolder make_spike_folder(const Ctx& c) {
  std::vector<std::string> names;
  std::error_code ec;
  fs::create_directories(c.p.spikes, ec);
  for (fs::directory_iterator it(c.p.spikes, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_directory(ec)) names.push_back(narrow(it->path().filename().wstring()));
  }
  const std::string name = next_spike_folder(c.o.spike, names);
  const fs::path folder = c.p.spikes / widen(name);
  ec.clear();
  const bool made = fs::create_directory(folder, ec) && !ec;
  say("spike_dir spike=%s n=%s made=%d", w::to_string(c.o.spike), name.substr(name.rfind('-') + 1).c_str(),
      made ? 1 : 0);
  if (!made) return SpikeFolder{std::nullopt, ec ? static_cast<DWORD>(ec.value()) : DWORD{ERROR_ALREADY_EXISTS}, 0};
  return SpikeFolder{folder, 0, static_cast<std::uint32_t>(std::stoul(name.substr(name.rfind('-') + 1)))};
}

// A start with a package's list of steps (--steps) gets a folder of its own, steps\<id>-<n>: its answers, and in a
// launcher with the probe option its notes and pictures. The last start's answers say where the list goes on.
struct ListFolder {
  std::optional<fs::path> path;  // nothing where it cannot be made: the panel runs, and no answer is kept
  std::string name;
  ListStart start;
};
ListFolder make_steps_folder(const Ctx& c) {
  ListFolder out;
  out.start.sum = c.steps->sum;
  const std::string& id = c.steps->file.id;
  const fs::path all = c.p.en / L"steps";
  std::error_code ec;
  fs::create_directories(all, ec);
  std::vector<std::string> names;
  for (fs::directory_iterator it(all, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_directory(ec)) names.push_back(narrow(it->path().filename().wstring()));
  }
  const std::uint32_t last = last_numbered(id, names);
  if (last != 0 && !c.o.steps_anew) {
    if (const auto text = read_text(all / widen(id + "-" + std::to_string(last)) / widen(kAnswersFile), 256u << 10)) {
      out.start.before = answers_so_far(*text, out.start.sum, c.steps->file.steps.size());
    }
  }
  out.name = id + "-" + std::to_string(last + 1);
  ec.clear();
  const fs::path folder = all / widen(out.name);
  if (fs::create_directory(folder, ec) && !ec) out.path = folder;
  say("steps folder=%u made=%d answered=%zu", last + 1, out.path ? 1 : 0, out.start.before.size());
  if (!out.path) {
    console_line("The folder for your answers could not be made: write them down yourself, please.", "EldenNet steps: ");
  }
  return out;
}

Run run_once(Ctx& c, std::uint32_t run, std::uint32_t runs, const fs::path& exe, const std::string& build,
             bool inject_dll, AppidMethod method, RemoveAfter remove_after, const Starter* starter) {
  Run out;
  out.result.run = run;
  const std::string started_stamp = local_stamp();
  const std::uint64_t t0 = mono_ms();
  // eldennet.dll among the DLLs: every injecting start but s0e_alone, which loads the --also DLLs alone.
  const bool ours = inject_dll && c.o.spike != w::Spike::S0eAlone;
  GameEnvironment env;
  std::optional<fs::path> run_dir;  // a run with a folder of its own (spikes.hpp, s0.hpp)
  if (inject_dll && run_folder(c.o.spike)) {
    const SpikeFolder folder = make_spike_folder(c);
    if (!folder.path) {
      out.result.outcome = RunOutcome::StartFailed;
      out.error_exit = fail(ErrorCode::E09, "the spike's folder could not be made", folder.error);
      return out;
    }
    env.spike_dir = folder.path->wstring();
    run_dir = folder.path;
    out.result.folder = folder.n;
  }

  // Starting without EAC (ARCH §4.5).
  // A start of the player's own gives the game its number itself.
  bool env_appid = method == AppidMethod::Env && starter == nullptr;
  std::optional<AppidRecord> created;
  if (starter != nullptr) {
    say("appid method=starter");
  } else if (method == AppidMethod::File) {
    const AppidPrepared prep = prepare_appid_file(exe.parent_path(), c.game.appid, started_stamp);
    say("appid method=file step=%s", to_string(prep.step));
    if (prep.step == AppidStep::Unwritable) {
      out.result.outcome = RunOutcome::StartFailed;
      out.error_exit = fail(ErrorCode::E06, narrow(exe.parent_path().wstring()));
      return out;
    }
    if (prep.step == AppidStep::Foreign) env_appid = true;  // someone else's file stays as it is
    if (prep.record) {
      created = prep.record;
      save_state(c.p, created);
    }
  } else {
    say("appid method=env");
  }
  const auto drop_appid = [&] {
    if (!created) return;
    say("appid removal=%s at=failure", to_string(remove_if_ours(*created, c.game.appid)));
    save_state(c.p, std::nullopt);
  };

  if (env_appid) env.appid = c.game.appid;
  Started s;
  if (starter != nullptr) {
    now_doing(c, "Starting " + narrow(starter->file.filename().wstring()) + ", and waiting for the game it brings\u2026",
              0.6f, true);
    const Joined j = join_game(*starter, exe, [&] { return wants_stop(c); });
    say("joined end=%.*s by_job=%d found_ms=%llu code=%lu", static_cast<int>(to_string(j.end).size()),
        to_string(j.end).data(), j.by_job ? 1 : 0, static_cast<unsigned long long>(j.found_ms), j.code);
    if (j.end != JoinEnd::Game) {
      out.result.outcome = RunOutcome::StartFailed;
      if (j.end == JoinEnd::Stopped) {
        out.stopped = true;
        return out;
      }
      out.error_exit = fail(ErrorCode::E17, join_problem(j.end, narrow(starter->file.filename().wstring()), j.code));
      return out;
    }
    s.pi.hProcess = j.process;
    s.pi.dwProcessId = j.pid;
  } else {
    now_doing(c, "Starting Elden Ring\u2026", 0.7f, false);
    s = start_game(exe, c.o.game_args, env);
  }
  if (!s.ok() && s.error == ERROR_ELEVATION_REQUIRED && !is_admin() && admin_tick(exe) &&
      ask(ErrorCode::E16, error_text(ErrorCode::E16, {}, kTickToRemove), kTickToRemove)) {
    const bool gone = remove_admin_tick(exe);
    say("admin_tick removed=%d", gone ? 1 : 0);
    if (gone) s = start_game(exe, c.o.game_args, env);
  }
  if (!s.ok()) {
    say("started ok=0 error=%lu as_invoker=%d", s.error, s.as_invoker ? 1 : 0);
    drop_appid();
    out.result.outcome = RunOutcome::StartFailed;
    const ErrorCode e = is_admin() ? ErrorCode::E09 : start_failure(s.error);
    if (e != ErrorCode::E16) {
      out.error_exit = fail(e, "CreateProcessW", s.error);
      return out;
    }
    // Windows wants an administrator for this copy, whatever start_game tried: that way, if the player says so.
    out.error_exit = exit_code(e);
    if (ask(e, error_text(e))) {
      // The window has the player's word already: that start goes on with the copy it remembers.
      std::vector<std::string> args = c.args;
      if (c.window != nullptr) {
        std::erase(args, "--window");
        args.push_back("--no-window");
      }
      out.handed_on = start_again_as_admin(args);
      say("again as_admin=%d", out.handed_on ? 1 : 0);
    }
    return out;
  }
  const DWORD pid = s.pi.dwProcessId;
  const InjectAt at = inject_dll ? c.o.inject_at : InjectAt::Suspended;
  const char* const mode = !inject_dll ? "vanilla" : starter != nullptr ? "joined" : to_string(at);
  out.result.mode = mode;
  say("started ok=1 run=%u mode=%s inject=%d also=%zu eldennet=%d as_invoker=%d", run,
      mode, inject_dll ? 1 : 0, c.o.also.size(), ours ? 1 : 0, s.as_invoker ? 1 : 0);
  auto wb = WatchBlock::open(pid);
  if (!wb) say("watch_block ok=0 error=%lu", GetLastError());
  // The way of a package's steps, or of a job's, into the game's own picture: made before EldenNet is loaded, which
  // looks for it once.
  const bool shares_steps = wb && ours && (c.job_list || (c.steps && !c.steps->file.steps.empty()));
  const std::optional<StepsShare> steps_share = shares_steps ? StepsShare::make(pid) : std::nullopt;
  if (shares_steps && !steps_share) say("steps share=0 error=%lu", GetLastError());
  if (wb && inject_dll) {
    // What EldenNet reads at its start, before anything is loaded: the spike, and the read-only round (--read), which
    // it answers.
    wb->block().control.spike.store(static_cast<std::uint32_t>(c.o.spike), std::memory_order_release);
    if (c.o.read) {
      // The round's plan first: the round reads it once, after it has seen the request.
      if (c.job && c.job_run) {
        w::Job job;
        job.id = c.job->job.id;
        job.again = c.job_run->again;
        job.sheet = c.o.allow_sheet;
        job.write = c.o.allow_write;
        job.sum = w::job_sum(c.job->text);
        job.sha256 = c.job->sha256_bytes;
        w::set_job(wb->block(), job);
      }
      wb->block().probe_plan.store(c.o.read_plan, std::memory_order_release);
      wb->block().control.probe.store(static_cast<std::uint32_t>(w::ProbeRequest::Read), std::memory_order_release);
    }
  }

  std::vector<fs::path> dlls;
  for (const auto& a : c.o.also) dlls.push_back(fs::absolute(path_from_utf8(a)));
  if (ours) dlls.push_back(dll_path(c));
  const auto load_all = [&]() -> std::optional<Injected> {
    for (const fs::path& d : dlls) {
      if (starter != nullptr && module_loaded(pid, d.filename())) {
        say("inject dll=%s already=1", dll_label(d).c_str());  // the loader's own configuration names it
        continue;
      }
      const Injected inj = inject(s.pi.hProcess, pid, d);
      say("inject dll=%s ok=%d step=\"%.*s\" code=%lu", dll_label(d).c_str(), inj.ok ? 1 : 0,
          static_cast<int>(inj.step.size()), inj.step.data(), inj.code);
      if (!inj.ok) return inj;
    }
    return std::nullopt;
  };
  const auto abandon = [&](std::string_view step, DWORD code) {
    // A half-loaded game never runs on (ARCH §4.6): it is ended, and E10 says which step failed.
    TerminateProcess(s.pi.hProcess, kClosedByLauncher);
    WaitForSingleObject(s.pi.hProcess, 10000);
    if (s.pi.hThread != nullptr) CloseHandle(s.pi.hThread);
    CloseHandle(s.pi.hProcess);
    drop_appid();
    out.result.outcome = RunOutcome::InjectFailed;
    out.result.end = EndKind::Closed;
    out.result.exit_code = kClosedByLauncher;
    out.start_vanilla = ask(ErrorCode::E10, error_text(ErrorCode::E10, step, code));
    out.error_exit = exit_code(ErrorCode::E10);
  };

  if (!wb) {
    abandon("watch block", GetLastError());
    return out;
  }
  if (starter != nullptr) {
    // The block stands from here on, so eldennet.dll begins no watcher of its own where the loader brings it.
    const std::uint64_t t = mono_ms();
    const bool ready = wait_for_libraries(s.pi.hProcess, pid, 60000);
    say("joined ready=%d wait_ms=%llu", ready ? 1 : 0, static_cast<unsigned long long>(mono_ms() - t));
    if (!ready) {
      CloseHandle(s.pi.hProcess);
      out.result.outcome = RunOutcome::StartFailed;
      out.error_exit =
          fail(ErrorCode::E17, join_problem(JoinEnd::NotReady, narrow(starter->file.filename().wstring())));
      return out;
    }
  }
  if (at == InjectAt::Suspended) {
    if (const auto failed = load_all()) {
      abandon(failed->step, failed->code);
      return out;
    }
  }
  if (s.pi.hThread != nullptr && ResumeThread(s.pi.hThread) == static_cast<DWORD>(-1)) {
    abandon(kStepResume, GetLastError());
    return out;
  }
  if (at != InjectAt::Suspended) {
    // A late load (ARCH §3.3): once the window shows, or a while after it, about when the title screen does.
    bool window = false;
    for (int i = 0; i < 1200 && !window && WaitForSingleObject(s.pi.hProcess, 100) == WAIT_TIMEOUT; ++i) {
      window = main_window(pid) != nullptr;
    }
    say("late_load window=%d", window ? 1 : 0);
    if (window && at == InjectAt::Title) WaitForSingleObject(s.pi.hProcess, c.o.title_wait_s * 1000);
    if (WaitForSingleObject(s.pi.hProcess, 0) == WAIT_TIMEOUT) {
      if (!window) {
        abandon("window", WAIT_TIMEOUT);
        return out;
      }
      if (const auto failed = load_all()) {
        abandon(failed->step, failed->code);
        return out;
      }
    }
  }

  now_doing(c, "Elden Ring is starting. This window goes when the game's own shows.", 0.9f, false);
  WatchPlan plan;
  plan.console = c.o.console;
  plan.on_window = [&c] {
    if (c.window == nullptr) return;
    set_owner(nullptr);
    c.window->close();
    say("window closed=1 at=game");
  };
  plan.read = c.o.read && inject_dll;
  plan.read_pace_s = c.o.read_pace_s;
  plan.read_pace_ms = c.o.read_pace_ms;
  plan.read_plan = c.o.read_plan;
  if (c.job) {
    plan.job = &c.job->job;
    plan.answers_file = read_folder(c) / widen(kAnswersFile);
    if (c.o.allow_write) plan.compare_saves = c.p.saves;
    plan.packs = true;
  }
  if (c.steps) {
    plan.steps = &c.steps->file;
    plan.packs = !c.steps->file.steps.empty();
  }
  if (steps_share) plan.steps_share = &steps_share->share();
  if (c.steps && !c.steps->file.steps.empty()) {
    ListFolder folder = make_steps_folder(c);
    plan.steps_pace_s = c.o.steps_pace_s;
    plan.steps_start = std::move(folder.start);
    if (folder.path) plan.answers_file = *folder.path / widen(kAnswersFile);
#if defined(EN_LAUNCHER_SHOTS)
    if (folder.path) {
      plan.shots_dir = *folder.path / L"shots";
      plan.shots_where = "steps\\" + folder.name + "\\shots";
    }
#endif
  }
#if defined(EN_LAUNCHER_SHOTS)
  // The foes watch's pictures (plan 19, and a focused job, which runs that watch too; O221, K303): beside the
  // round's files.
  if (plan.read && w::is_pictured(plan.read_plan)) {
    plan.shots_dir = read_folder(c) / L"shots";
    plan.shots_where = narrow(plan.shots_dir->lexically_relative(c.p.en).wstring());
  }
#endif
  plan.spike = c.o.spike;
  if (c.o.spike == w::Spike::S0a || c.o.spike == w::Spike::S0dCrash) plan.run_timeout_s = c.o.run_timeout_s;
  plan.crash_when_ready = c.o.spike == w::Spike::S0dCrash;
  plan.count_connections = c.o.spike == w::Spike::S0c;
  if (run_dir) {
    plan.run_dir = run_dir;
    plan.run = run;
    plan.runs = runs;
    plan.spike_pace_s = c.o.spike_pace_s;
    if (s0_run(c.o.spike) && ours) plan.s0_report = *run_dir / widen(kSpikeReportFile);
  }
  plan.remove_appid = remove_after;
  plan.appid = created;
  plan.appid_value = c.game.appid;
  WatchResult res = watch_game(s.pi.hProcess, pid, *wb, plan);
  out.no_window = !res.window_seen && !res.closed_by_us && !res.timed_out &&
                  (res.record.kind == EndKind::Clean || res.record.kind == EndKind::Exit);
  if (created && remove_after != RemoveAfter::Never) save_state(c.p, std::nullopt);
  if (plan.read) {
    check_read_reports(read_folder(c));
    if (c.job) {
      keep_job_logs(c.p, read_folder(c));
      // Which run each file came from (K326): beside the runs, for the tester to send back with them.
      say("read job_summary=%d", write_job_summary(c.p.en / L"probe", c.job->job.id) ? 1 : 0);
      if (res.pack_asked) say("pack kept=%d", ask_pack(c.p.en / L"probe", c.job->job.id) ? 1 : 0);
    }
  }

  SessionRecord& rec = res.record;
  rec.launcher_version = EN_LAUNCHER_VERSION;
  rec.build = build;
  rec.started = started_stamp;
  rec.ended = local_stamp();
  rec.mode = mode;
  rec.spike = c.o.spike;
  const bool kept = worth_keeping(rec);
  if (kept) keep_record(c.p, rec, pid);
  c.crashed = rec.kind == EndKind::Crash && !rec.after_window;
  if (plan.steps != nullptr && res.pack_asked) c.to_pack = exe;  // a job's own files: --pack-job
  if (s.pi.hThread != nullptr) CloseHandle(s.pi.hThread);
  CloseHandle(s.pi.hProcess);

  RunResult& r = out.result;
  if (res.timed_out) {
    r.outcome = RunOutcome::Timeout;
  } else if (w::terminal(res.last_init)) {
    r.outcome = outcome_of(res.last_init);
  } else {
    r.outcome = res.last_init == w::InitState::None && ours ? RunOutcome::NoDll : RunOutcome::GameEnded;
  }
  r.status = rec.status;
  r.end = rec.kind;
  r.exit_code = rec.exit_code;
  r.record_kept = kept;
  r.crash_filter = rec.crash.has_value();
  r.run_ms = mono_ms() - t0;
  r.connections_max = rec.connections_max;
  r.panel = res.panel_shown;
  if (res.s0) {
    // eldennet.dll's report of an S0 run (s0.hpp): what its start waited for, and S0-A's rule for its table.
    r.report = true;
    r.waits = res.s0->waits;
    r.table_ok = table_passed(*res.s0);
  }
  return out;
}

// ---- The actions ----

// The saves copied (ARCH §4.4), and the one line on it: for a start, for --backup-only and for the watch.
BackupReport backup_now(const Ctx& c) {
  const BackupReport b = back_up_saves(BackupSpec{c.p.saves, c.p.backups, elden_ring_save_files(), 10, local_stamp()});
  say("backup folders=%zu made=%zu unchanged=%zu empty=%zu removed=%zu problems=%zu", b.folders, b.made, b.unchanged,
      b.empty, b.removed, b.problems.size());
  return b;
}

// The game as Steam starts it by itself, after it sent this launcher's own start away: that takes some seconds, so it
// is looked for once in each, and the launcher's second start doesn't run into it.
std::optional<ErrorCode> steam_started(const std::string& game_exe) {
  constexpr int kLooks = 8;
  for (int second = 1; second <= kLooks; ++second) {
    Sleep(1000);
    const auto now = list_processes();
    const bool guarded = running(now, "start_protected_game.exe");
    if (!guarded && !running(now, game_exe)) continue;
    say("steam_started guarded=%d after_s=%d", guarded ? 1 : 0, second);
    return guarded ? ErrorCode::E04 : ErrorCode::E03;
  }
  return std::nullopt;
}

// The GraceUI this start has found or put there, against the newest that ever lay in that copy (proposal 0020 §5).
// Where it is the older one, the player hears of it once: on the copy's card or, without the window, here.
void note_graceui(Ctx& c, const fs::path& exe, const GraceVersion& there) {
  const auto was = c.cfg.newer_graceui(exe, there);
  const bool told = c.window == nullptr || c.grace_told;
  if (was) say("graceui was=%s now=%s told=%d", to_text(*was).c_str(), to_text(there).c_str(), told ? 1 : 0);
  if (was && c.window == nullptr) tell("GraceUI", graceui_older_text(*was, there));
  const bool news = told ? c.cfg.settle_graceui(exe, there) : c.cfg.see_graceui(exe, there);
  if (news && c.cfg.file == ConfigFile::Good) save_config(c.p, c.cfg);
}

int do_start(Ctx& c) {
  if (c.o.read_job) {
    c.job = load_job(*c.o.read_job, c.o.read_job_sha256, c.o);
    if (!c.job) return kExitUsage;
  }
  if (c.o.steps) {
    c.steps = load_steps(*c.o.steps);
    if (!c.steps) return kExitUsage;
  }
#if defined(EN_LAUNCHER_SHOTS)
  // A play package of a probe tree is started by a double click, with its list beside eldennet.dll.
  if (!c.steps && !c.o.read && !c.o.vanilla && c.o.spike == w::Spike::None) {
    const fs::path beside = c.p.home / widen(kListBeside);
    std::error_code ec;
    if (fs::exists(beside, ec)) {
      c.steps = load_steps(narrow(beside.wstring()));
      if (!c.steps) c.steps = List{unread_list(), {}};
    }
  }
#endif
  explain_last_crash(c.p);
  now_doing(c, "Checking this copy of the game\u2026", 0.2f, true);
  const Found found = c.chosen ? Found{c.chosen, "window", 0, 0}
                               : find_game(GameAsk{c.o.game, c.o.steam}, c.p, c.cfg, c.game, true);
  say("discovery how=%s found=%d libraries=%zu manifests=%zu", found.how, found.exe ? 1 : 0, found.libraries,
      found.manifests);
  const std::optional<fs::path> exe = found.exe ? found.exe : ask_for_game(c.p, c.cfg, c.game);
  if (!exe) return exit_code(ErrorCode::E01);
  const auto processes = list_processes();
  clean_stale_appid(c, processes);
  if (c.cfg.notices_seen < kNoticesVersion && show_notices()) {
    c.cfg.notices_seen = kNoticesVersion;
    save_config(c.p, c.cfg);
  }
  bool inject_dll = !c.o.vanilla;
  const Gate g = gate(c, *exe);
  if (inject_dll && g.outcome.kind != GateOutcome::Kind::Passed) {
    // E05, or E14 for EldenNet's own list: launch anyway, and EldenNet stays inactive (its own gate stops it at L1).
    const bool own = g.outcome.kind == GateOutcome::Kind::NoBuilds;
    const ErrorCode e = own ? ErrorCode::E14 : ErrorCode::E05;
    const std::string what = own ? "the list of game builds in its gal folder is missing or damaged"
                             : g.outcome.version.empty() ? "unknown" : g.outcome.version;
    if (!ask(e, error_text(e, what))) return exit_code(e);
  }

  // Pre-flight (ARCH §4.3).
  PreflightFacts facts;
  facts.steam_running = c.o.no_steam_check || steam_running(processes);
  facts.eac_running = running(processes, "start_protected_game.exe");
  facts.game_running = running(processes, narrow(exe->filename().wstring()));
  const fs::path dll = dll_path(c);
  const bool ours = inject_dll && c.o.spike != w::Spike::S0eAlone;  // s0e_alone: the --also DLLs alone
  facts.dll_ours = !ours || is_ours(dll);
  const auto proxies = proxy_dlls_beside(files_in(exe->parent_path()));
  std::string proxy_list;
  for (const auto& px : proxies) proxy_list += (proxy_list.empty() ? "" : ",") + px;
  say("preflight steam=%d steam_checked=%d eac=%d game_running=%d dll_ours=%d dll=%s other_mods=%s",
      facts.steam_running ? 1 : 0, c.o.no_steam_check ? 0 : 1, facts.eac_running ? 1 : 0, facts.game_running ? 1 : 0,
      facts.dll_ours ? 1 : 0, ours ? dll_label(dll).c_str() : "none",
      proxy_list.empty() ? "none" : proxy_list.c_str());
  if (const auto e = preflight_failure(facts, !c.o.no_steam_check, ours)) return fail(*e);
  // The dashboard's program (O232) ends before the game starts, and before GraceUI's files are replaced: it holds the
  // dashboard's address, the characters' files and graceui.dll.
  end_dashboard();
  if (!proxies.empty() && c.window == nullptr) tell("Other mods detected", "Other mods detected: " + proxy_list + ".");
  // GraceUI (ARCH §4.3; GraceUI D83, D88): Game\GraceUI\graceui.toml readable, every listed file matching its size and
  // SHA-256, the ABI major EldenNet speaks and a version at least its floor. What fails is told in E12, and the game
  // starts all the same: EldenNet runs headless until GraceUI is installed again. A development run (--read, a
  // spike) is headless by design (O90), so it only logs the check.
  // Before the check, a player's start puts the GraceUI that EldenNet carries in place where it may
  // (graceui_install.hpp): never in a development run, and never in a test package's, which E13 looks at instead.
  if (inject_dll) {
    if (!c.o.read && c.o.spike == proto::watch::Spike::None && !c.o.expect_graceui) {
      put_graceui(c.o.carried ? fs::absolute(path_from_utf8(*c.o.carried)) : c.carried.value_or(c.p.home / L"GraceUI"),
                  exe->parent_path() / L"GraceUI", c.window == nullptr);
    }
    const GraceReport gr = check_graceui(exe->parent_path() / L"GraceUI");
    if (!c.o.read && c.o.spike == proto::watch::Spike::None && !c.o.expect_graceui && gr.version != GraceVersion{}) {
      note_graceui(c, *exe, gr.version);
    }
    say("preflight graceui=%s version=%u.%u.%u abi=%u.%u files=%zu checked=%zu", to_string(gr.result), gr.version[0],
        gr.version[1], gr.version[2], gr.abi_major, gr.abi_minor, gr.files, gr.checked);
    if (gr.result != GraceCheck::Ok && !c.o.read && c.o.spike == proto::watch::Spike::None) {
      tell_error(ErrorCode::E12, error_text(ErrorCode::E12, graceui_problem(gr),
                                            gr.result == GraceCheck::NotListed ? kDeleteThatFile : 0));
    }
    // A read round uses GraceUI for one thing, a job's list in the game's own picture (the owner, 2026-12-27), and only
    // one that is whole and new enough; eldennet.dll connects to it only where it finds the list's way (StepsShare).
    // Which it is stands on the console (no dialogue to click away), so that nobody waits for its notices or its keys.
    c.job_list = c.o.read && c.job && gr.result == GraceCheck::Ok;
    if (c.job_list) {
      say("read graceui=installed used=1");
      console_line("GraceUI " + to_text(gr.version) + " draws the job's list in the game's own picture. It is used for "
                   "nothing else: the keys are the launcher's.",
                   "EldenNet read: ");
    } else if (c.o.read && c.job) {
      say("read graceui=%s used=0", gr.result == GraceCheck::NoFolder ? "none" : "installed");
      const std::string why = gr.result == GraceCheck::NoFolder ? "GraceUI is not installed" : graceui_problem(gr);
      console_line("The job's list stands in the launcher's own window, because " + why + ".", "EldenNet read: ");
    } else if (c.o.read && gr.result != GraceCheck::NoFolder) {
      say("read graceui=installed used=0");
      console_line("GraceUI is installed, but the read-only round does not load it: the round's panel and the Pause "
                   "key are the launcher's.",
                   "EldenNet read: ");
    }
  }
  // A test package's run (--expect-graceui, the package's own graceui.toml): the game's GraceUI folder must hold the
  // GraceUI the package carries, or the run tests another one (the owner's request, 2026-11-23). E13 asks whether to
  // start anyway; closing it stops here. Its words name versions and a relative file name, never a path.
  if (c.o.expect_graceui) {
    const auto want = read_graceui_manifest(path_from_utf8(*c.o.expect_graceui));
    if (!want) {
      say("usage error=\"--expect-graceui names no readable graceui.toml\"");
      return kExitUsage;
    }
    const auto have = read_graceui_manifest(exe->parent_path() / L"GraceUI" / L"graceui.toml");
    const std::string differs =
        have ? graceui_differs(*want, *have) : std::string("the game's folder has no GraceUI, or it cannot be read");
    say("expect_graceui match=%d want=%u.%u.%u have=%s", differs.empty() ? 1 : 0, want->version[0], want->version[1],
        want->version[2],
        have ? (std::to_string(have->version[0]) + "." + std::to_string(have->version[1]) + "." +
                std::to_string(have->version[2])).c_str()
             : "none");
    if (!differs.empty() && !ask(ErrorCode::E13, error_text(ErrorCode::E13, differs))) return exit_code(ErrorCode::E13);
  }
  for (const auto& a : c.o.also) {
    std::error_code ec;
    if (!fs::is_regular_file(path_from_utf8(a), ec)) {
      say("usage error=\"an --also DLL does not exist\"");
      return kExitUsage;
    }
  }

  // Save backups (ARCH §4.4).
  if (wants_stop(c)) return kStopped;
  now_doing(c, "Copying your saves\u2026", 0.45f, true);
  if (c.o.no_backup) {
    say("backup skipped=1");
  } else {
    const BackupReport b = backup_now(c);
    // The read-only round (--read) never goes on without a backup: it calls nothing, but a development build in the
    // game goes with a backup.
    const bool development = c.o.read;
    if (!b.ok() && (development || !ask(ErrorCode::E07, error_text(ErrorCode::E07, b.problems.front())))) {
      if (development) say("read backup=failed");
      return development ? fail(ErrorCode::E07, b.problems.front()) : exit_code(ErrorCode::E07);
    }
  }

  if (c.job) {
    // The run's own folder, once nothing else stands in the start's way: a start refused earlier leaves none.
    auto made = make_job_run(c.p.en / L"probe", *c.job);
    if (!made) {
      say("job folder=0 problem=\"%s\"", made.error().c_str());
      console_line("This job was not started: " + made.error() + ". Nothing was read.", "EldenNet job: ");
      return kExitCannot;
    }
    c.job_run = std::move(*made);
    say("job folder=1 id=%s again=%u", c.job->job.id.c_str(), c.job_run->again);
    (void)take_pack(c.p.en / L"probe", c.job->job.id);  // the word of a run whose console was closed before it packed
    if (c.job_run->again != 0) {
      console_line("This job has run before: this run's files go into a folder of their own, again-" +
                       std::to_string(c.job_run->again) + ", and the earlier ones stay as they are.",
                   "EldenNet job: ");
    }
  }

  if (wants_stop(c)) return kStopped;
  // A start of the player's own (O271): what they chose for this copy, in a plain start alone. A research round, a spike
  // and a start with options of its own start the game themselves.
  const CopySetting* const chosen = c.cfg.copy(*exe);
  const bool plain = !c.o.vanilla && !c.o.read && c.o.spike == w::Spike::None && c.o.game_args.empty() &&
                     c.o.inject_at == InjectAt::Suspended;
  const Starter* const starter = plain && chosen != nullptr && chosen->starter ? &*chosen->starter : nullptr;
  std::error_code gone;
  if (starter != nullptr && (!may_start(starter->file, c.game) || !fs::is_regular_file(starter->file, gone))) {
    return fail(ErrorCode::E17, join_problem(JoinEnd::NotStarted, narrow(starter->file.filename().wstring()),
                                             ERROR_FILE_NOT_FOUND));
  }
  const AppidMethod method = c.o.appid_method.value_or(c.cfg.appid_method);
  const RemoveAfter remove_after = c.o.remove_after.value_or(c.cfg.remove_after);
  // A start that the game ends by itself this soon, with no window shown, was refused by Steam's own check.
  constexpr std::uint64_t kNoWindowMs = 60000;
  const bool may_fall_back =
      method == AppidMethod::Env && !c.o.appid_method && c.o.spike == w::Spike::None && starter == nullptr;
  const std::uint32_t runs = (c.o.spike == w::Spike::S0a || c.o.spike == w::Spike::S0dCrash) ? c.o.runs : 1;
  const std::string spike_log = c.o.spike == w::Spike::None
                                    ? std::string{}
                                    : std::string(w::to_string(c.o.spike)) + "-" + local_stamp() + ".jsonl";
  std::vector<RunResult> results;
  for (std::uint32_t run = 1; run <= runs; ++run) {
    Run r = run_once(c, run, runs, *exe, g.build, inject_dll, method, remove_after, starter);
    if (r.handed_on) return kExitDone;
    if (r.stopped) return kStopped;
    if (may_fall_back && r.no_window && r.error_exit == 0 && r.result.run_ms < kNoWindowMs) {
      // The number in the environment did not hold (O269; proposal 0019 §3.4): this start and every later one take the
      // file. Where Steam has started the game its own way meanwhile, the player closes that one first.
      say("appid method=env held=0 run_ms=%llu", static_cast<unsigned long long>(r.result.run_ms));
      c.cfg.appid_method = AppidMethod::File;
      save_config(c.p, c.cfg);
      if (const std::optional<ErrorCode> e = steam_started(narrow(exe->filename().wstring()))) return fail(*e);
      r = run_once(c, run, runs, *exe, g.build, inject_dll, AppidMethod::File, remove_after, nullptr);
    }
    if (r.start_vanilla && c.o.spike == w::Spike::None) {
      say("start_without_eldennet=1");
      r = run_once(c, run, runs, *exe, g.build, false, method, remove_after, starter);
    }
    say("run n=%u outcome=%s end=%s exit_code=0x%08X record=%d crash_filter=%d run_ms=%llu", run,
        to_string(r.result.outcome), to_string(r.result.end), r.result.exit_code, r.result.record_kept ? 1 : 0,
        r.result.crash_filter ? 1 : 0, static_cast<unsigned long long>(r.result.run_ms));
    results.push_back(r.result);
    if (!spike_log.empty()) append_line(c.p.spikes / widen(spike_log), to_json(r.result, c.o.spike).dump());
    if (c.o.spike == w::Spike::None) return r.error_exit != 0 ? r.error_exit : kExitDone;
    if (run < runs) Sleep(2000);  // the game's own processes and files settle between runs
  }
  const Tally t = tally(results);
  const bool ok = passed(c.o.spike, t);
  append_line(c.p.spikes / widen(spike_log), to_json(t, c.o.spike).dump());
  say("tally spike=%s %s passed=%d", w::to_string(c.o.spike), tally_line(t).c_str(), ok ? 1 : 0);
  if (s0_run(c.o.spike)) console_line(s0_end_text(c.o.spike, t, ok), s0_who(c.o.spike));
  return ok ? kExitDone : kExitSpikeFailed;
}

// ---- The launcher's window (O271; proposal 0020) ----

// EldenNet put into the chosen copy where it isn't yet; from there on this start takes everything of EldenNet's from that
// copy. What stands in the way comes back as a sentence, empty when nothing does.
std::string put_eldennet(Ctx& c, const fs::path& exe) {
  end_dashboard();  // it runs from a copy's own folder, open in the browser or not, and Windows won't move that then
  const HomeInstall r = install_eldennet(c.p.exe_dir, exe.parent_path());
  say("eldennet step=%s from=%s to=%s aside=%d at=%s", to_string(r.step), r.from.empty() ? "none" : r.from.c_str(),
      r.to.empty() ? "none" : r.to.c_str(), r.aside.empty() ? 0 : 1, *r.failed_at ? r.failed_at : "none");
  // Around a build's own program there is no download to put anywhere: eldennet.dll beside it serves, as ever.
  if (r.step == HomeStep::Own || r.step == HomeStep::NotCarried) return {};
  if (!in_place(r.step)) return eldennet_install_text(r);
  c.carried = c.p.exe_dir / L"GraceUI";
  c.p.home = exe.parent_path() / kHomeName;
  if (!c.o.gal) c.p.gal = c.p.home / L"gal";
  return {};
}

// Another EldenNet.exe started, which goes on in this one's place; the system's error where it can't be.
DWORD start_program(const fs::path& program, std::vector<std::string> args, const Options& o) {
  if (o.appdata) args.insert(args.end(), {"--appdata", *o.appdata});
  std::wstring line = L"\"" + program.wstring() + L"\" " + command_line(args);
  STARTUPINFOW si{};
  si.cb = sizeof si;
  PROCESS_INFORMATION pi{};
  const BOOL ok = CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr,
                                 program.parent_path().c_str(), &si, &pi);
  if (!ok) return std::max<DWORD>(GetLastError(), 1);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return 0;
}

// A copy with a newer EldenNet than this one: its own program takes over, and starts it.
bool start_newer(const fs::path& exe, const Options& o) {
  const fs::path program = exe.parent_path() / kProgramFile;
  if (!is_ours(program)) return false;
  const DWORD error = start_program(program, {"--no-window"}, o);
  say("newer started=%d error=%lu", error == 0 ? 1 : 0, error);
  return error == 0;
}

// The window's list and its answers, kept in step: what the player chose in it stays chosen as the list is read again.
class Copies {
 public:
  Copies(Ctx& c, HomeWindow& w) : c_(c), w_(w) {}

  void read(const std::vector<Copy>& found) {
    std::vector<CopyFacts> all;
    for (const Copy& f : found) all.push_back(facts(f));
    say("copies found=%zu ready=%zu with_starter=%zu", all.size(),
        static_cast<std::size_t>(std::ranges::count_if(
            all, [](const CopyFacts& f) { return f.has == HasEldenNet::Own || f.has == HasEldenNet::Same; })),
        static_cast<std::size_t>(std::ranges::count_if(all, [](const CopyFacts& f) { return !f.starters.empty(); })));
    for (std::size_t i = 0; i < all.size(); ++i) say_copy(i, all[i]);
    copies_ = std::move(all);
    bool news = false;
    for (const CopyFacts& f : copies_) news = see(f) || news;
    // A look writes over no file it couldn't read.
    if (news && c_.cfg.file == ConfigFile::Good) save_config(c_.p, c_.cfg);
  }
  // One more, found or added: true when it wasn't in the list.
  bool add(const fs::path& exe, FoundBy by) {
    if (find(exe) < copies_.size()) return false;
    copies_.push_back(facts(Copy{exe, by}));
    say_copy(copies_.size() - 1, copies_.back());
    c_.cfg.keep(exe);
    see(copies_.back());
    save_config(c_.p, c_.cfg);
    return true;
  }
  void read_again(std::size_t i) {
    const std::size_t was = copies_[i].chosen;
    copies_[i] = facts(Copy{copies_[i].exe, copies_[i].by});
    copies_[i].chosen = std::min(was, copies_[i].starters.size());
  }
  [[nodiscard]] std::size_t find(const fs::path& exe) const {
    std::size_t i = 0;
    while (i < copies_.size() && !same_copy(copies_[i].exe, exe)) ++i;
    return i;
  }
  [[nodiscard]] std::vector<CopyFacts>& all() { return copies_; }
  [[nodiscard]] const std::vector<CopyFacts>& all() const { return copies_; }

  // The cards made anew, on the window's side of the lock, so that a choice made meanwhile isn't lost.
  void show(const std::function<void(home::Look&)>& more = {}) {
    w_.change([&](home::Look& l) {
      take(l);
      if (more) more(l);
      cards(l);
    });
  }
  void take(const home::Look& l) {
    for (std::size_t i = 0; i < std::min(copies_.size(), l.cards.size()); ++i) copies_[i].chosen = l.cards[i].chosen;
  }
  void cards(home::Look& l) const {
    l.cards.clear();
    for (const CopyFacts& f : copies_) l.cards.push_back(card_of(f));
    l.at = std::min(l.at, l.cards.empty() ? 0 : l.cards.size() - 1);
  }

 private:
  [[nodiscard]] CopyFacts facts(const Copy& f) const {
    return read_copy(f, c_.p.exe_dir, carried_, c_.p.gal / L"builds.toml", c_.cfg.copy(f.exe), c_.game);
  }
  // The GraceUI that lies in it, remembered where it is the newest there so far.
  bool see(const CopyFacts& f) { return f.grace && c_.cfg.see_graceui(f.exe, *f.grace); }
  // Which it is in the list, what it holds, and its mods by our own words for them: never its place.
  static void say_copy(std::size_t i, const CopyFacts& f) {
    const auto back = f.grace_back();
    say("copy n=%zu by=%s has=%s starters=%zu mods=%s graceui=%s build=%s was=%s", i + 1, to_string(f.by),
        to_string(f.has), f.starters.size(), to_log(f.mods).c_str(), f.grace ? to_text(*f.grace).c_str() : "none",
        f.grace_other ? "other" : "same", back ? to_text(back->was).c_str() : "none");
  }

  Ctx& c_;
  HomeWindow& w_;
  // The EldenNet this download holds, by its own word: the one a copy is measured by, and the one Install puts there.
  const std::string carried_ =
      our_version(c_.p.exe_dir / kHomeName / L"eldennet.dll").value_or(EN_LAUNCHER_VERSION);
  std::vector<CopyFacts> copies_;
};

void say_note(Copies& copies, std::string text, home::Tone tone) {
  copies.show([&](home::Look& l) {
    l.starting = false;
    l.note = std::move(text);
    l.note_tone = tone;
  });
}

// "Search this PC", until it is through or the player has enough. False when they closed the window over it.
bool search_pc(Ctx& c, HomeWindow& w, Copies& copies) {
  copies.show([](home::Look& l) {
    l.searching = true;
    l.note = "Looking through your drives for Elden Ring\u2026";
    l.note_tone = home::Tone::Plain;
  });
  bool stopped = false, closed = false;
  std::size_t more = 0;
  const std::uint64_t t0 = mono_ms();
  constexpr unsigned kDepth = 4;
  constexpr std::size_t kMostFolders = 400000;
  const SearchDone done = search_copies(
      c.o.search_root ? std::vector<fs::path>{path_from_utf8(*c.o.search_root)} : fixed_drives(), c.game, kDepth, kMostFolders,
      [&] {
        stopped = stopped || w.asked_for(home::Kind::Search);
        closed = closed || w.asked_for(home::Kind::Close) || !w.is_open();
        return !stopped && !closed;
      },
      [&](const fs::path& exe) {
        if (!copies.add(exe, FoundBy::Search)) return;
        ++more;
        copies.show([&](home::Look& l) { l.note = "Looking through your drives. New so far: " + std::to_string(more) + "."; });
      });
  say("search folders=%zu whole=%d stopped=%d found=%zu ms=%llu", done.folders, done.whole ? 1 : 0, stopped ? 1 : 0, more,
      static_cast<unsigned long long>(mono_ms() - t0));
  copies.show([&](home::Look& l) {
    l.searching = false;
    l.note = more == 0 ? stopped ? "The search was stopped. Nothing new was found."
                                 : "The search found no other copy. \"Add a folder\u2026\" takes one it didn't reach."
                       : more == 1 ? "The search found 1 more copy."
                                   : "The search found " + std::to_string(more) + " more copies.";
  });
  return !closed;
}

void open_place(HWND owner, const fs::path& at, const char* what) {
  std::error_code ec;
  if (fs::path place = at; !fs::exists(place, ec)) fs::create_directories(place, ec);
  const auto r = reinterpret_cast<INT_PTR>(  // SAFETY: ShellExecuteW's answer is a number, as documented
      ShellExecuteW(owner, L"open", at.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  say("open what=%s ok=%d", what, r > 32 ? 1 : 0);
}

// ---- The Logs page (proposal 0020 §9) ----

// The folders a pack takes from: GraceUI's own logs lie in the game's folder.
en::logs::Places log_places(const Ctx& c, const fs::path& exe) {
  return {c.p.logs.wstring(), c.p.crashes.wstring(), (c.p.en / L"steps").wstring(),
          exe.empty() ? std::wstring{} : (exe.parent_path() / L"GraceUI" / L"user").wstring()};
}
// Of the copy that was started last, else of the chosen one.
en::logs::Places log_places(const Ctx& c, const Copies& copies, std::size_t at) {
  if (c.cfg.game) return log_places(c, *c.cfg.game);
  return log_places(c, at < copies.all().size() ? copies.all()[at].exe : fs::path{});
}

void show_logs(HomeWindow& w, const en::logs::Places& places) {
  const en::logs::There there = en::logs::look(places);
  w.change([&](home::Look& l) { l.logs.there = home::logs_there(there.files, there.bytes); });
}

// The folder with the file chosen in it; the folder alone where Windows can't do that.
void show_file(HWND owner, const fs::path& file) {
  if (!show_in_folder(file)) return open_place(owner, file.parent_path(), "logs");
  say("open what=packed ok=1");
}

// One packing, told in the window as it goes where there is one: `doing` over its bar, `what` in the log. Gives what
// became of it.
home::LogsPacked pack_now(HomeWindow* w, en::logs::Ask ask, const char* doing, const char* what) {
  const auto going = [&](float part) {
    if (w == nullptr) return;
    w->change([&](home::Look& l) {
      l.starting = true;
      l.doing = doing;
      l.part = part;
      l.can_cancel = true;
      l.logs.said.clear();
    });
  };
  going(0);
  home::LogsPacked said;
  en::logs::Packed done;
  int shown = 0;  // in hundredths: the window is drawn anew for each
  const ULONGLONG from = GetTickCount64();
  try {
    ask.label = EN_LAUNCHER_VERSION;
    ask.stop = [&] {
      said.stopped = said.stopped || (w != nullptr && (!w->is_open() || w->asked_for(home::Kind::Cancel)));
      return said.stopped;
    };
    ask.tell = [&](std::uint64_t at, std::uint64_t whole) {
      const int now = whole == 0 ? 0 : static_cast<int>(at * 100 / whole);
      if (now != shown) going(static_cast<float>(shown = now) / 100.0f);
    };
    done = en::logs::pack(ask);
  } catch (const std::bad_alloc&) {  // told as any other failure
    done.ok = false;
  }
  said.ok = done.ok;
  said.file = done.file;
  said.files = done.files;
  said.unread = done.unread;
  said.left = done.left;
  said.bytes = done.bytes;
  said.downloads = done.ok && !ask.folder.empty();
  say("%s ok=%d stopped=%d in=%s files=%zu unread=%zu pictures=%zu left=%zu bytes=%llu packed=%llu ms=%llu", what,
      done.ok ? 1 : 0, !done.ok && said.stopped ? 1 : 0, ask.folder.empty() ? "logs" : "downloads", done.files,
      done.unread, done.pictures, done.left,
      static_cast<unsigned long long>(done.unpacked), static_cast<unsigned long long>(done.bytes),
      static_cast<unsigned long long>(GetTickCount64() - from));
  return said;
}

// The window's word on it, and the file shown where it lies.
void tell_packed(HomeWindow& w, const home::LogsPacked& said, const fs::path& folder) {
  if (!w.is_open()) return;
  w.change([&](home::Look& l) {
    l.starting = false;
    l.can_cancel = false;
    l.logs.said = home::logs_said(said);
    l.logs.tone = said.ok ? home::Tone::Good : said.stopped ? home::Tone::Plain : home::Tone::Attention;
  });
  if (said.ok) show_file(w.window(), folder / widen(said.file));
}

void do_pack(HomeWindow& w, const en::logs::Places& places) {
  en::logs::Ask ask;
  ask.places = places;
  tell_packed(w, pack_now(&w, std::move(ask), "Packing the logs\u2026", "logs_pack"), fs::path(places.logs));
}

// A tester's files in one, ready to send: with the logs go every answer, note and picture of the lists' last starts, by
// a name that says what it is and the day, into the folder where a browser puts a download. Where nothing can be put
// there, it stands in the logs' folder.
void pack_steps(Ctx& c, HomeWindow* w) {
  const fs::path exe = *std::exchange(c.to_pack, std::nullopt);
  const std::string name = home::steps_pack_name(EN_LAUNCHER_VERSION, update::day_of(local_stamp()));
  std::error_code ec;
  bool downloads = !c.p.downloads.empty() && fs::is_directory(c.p.downloads, ec);
  const auto pack = [&] {
    en::logs::Ask ask;
    ask.places = log_places(c, exe);
    ask.name = name;
    ask.pictures_most = std::nullopt;
    if (downloads) ask.folder = c.p.downloads.wstring();
    return pack_now(w, std::move(ask), "Packing your files\u2026", "steps_pack");
  };
  home::LogsPacked said = pack();
  if (!said.ok && !said.stopped && downloads) {
    downloads = false;
    said = pack();
  }
  const fs::path folder = downloads ? c.p.downloads : c.p.logs;
  if (w != nullptr) return tell_packed(*w, said, folder);
  console_line(home::logs_said(said), "EldenNet steps: ");
  if (!said.ok) return tell("EldenNet", home::logs_said(said));
  if (!c.o.no_dialogs) show_file(nullptr, folder / widen(said.file));
}

// The button on a copy's card: EldenNet put there with the GraceUI it carries, or taken out again. Nothing of it while
// that copy's game runs, for Windows holds the files then.
void do_act(const fs::path& top, HomeWindow& w, Copies& copies, std::size_t i) {
  const CopyFacts f = copies.all()[i];
  const bool out = card_of(f).act == home::Act::Remove;
  if (running(list_processes(), narrow(f.exe.filename().wstring()))) {
    say("act %s=0 why=game_running", out ? "remove" : "install");
    return say_note(copies, "Elden Ring is running. Close it first, then try again.", home::Tone::Attention);
  }
  w.change([&](home::Look& l) {
    l.note.clear();
    l.starting = true;
    l.doing = out ? "Taking EldenNet out of this copy\u2026" : "Putting EldenNet into this copy\u2026";
    l.part = 0.5f;
    l.can_cancel = false;
  });
  end_dashboard();  // it may run from this very copy, and hold its files
  std::string text;
  bool good = false;
  if (out) {
    const HomeLeave r = remove_eldennet(top, f.exe.parent_path());
    say("eldennet remove=%s", to_string(r));
    good = r == HomeLeave::Gone || r == HomeLeave::YoursLeft || r == HomeLeave::NotThere;
    text = eldennet_remove_text(r);
  } else {
    const HomeInstall r = install_eldennet(top, f.exe.parent_path());
    say("eldennet step=%s from=%s to=%s aside=%d at=%s", to_string(r.step), r.from.empty() ? "none" : r.from.c_str(),
        r.to.empty() ? "none" : r.to.c_str(), r.aside.empty() ? 0 : 1, *r.failed_at ? r.failed_at : "none");
    good = in_place(r.step);
    text = r.step == HomeStep::NotCarried
               ? "This EldenNet.exe has no download around it to install from. Unpack the whole download, and start "
                 "the EldenNet.exe in it."
               : eldennet_install_text(r);
    if (good) put_graceui(top / L"GraceUI", f.exe.parent_path() / L"GraceUI", false);
  }
  copies.read_again(i);
  say_note(copies, text, good ? home::Tone::Good : home::Tone::Attention);
}

int do_start(Ctx& c);

// ---- The Updates page (O274; proposal 0021) ----

// An update of this very EldenNet that was stopped part way, finished or taken back before anything is asked of its
// folder. Not while the new version is at it: that one starts this program when it is through.
void put_right(Ctx& c) {
  const fs::path& top = c.p.exe_dir;
  if (!left_part_way(top)) return;
  std::error_code ec;
  const fs::path updater = top / update::kUnpackFolder / kHomeName / kProgramFile;
  const bool busy = std::ranges::any_of(list_processes(), [&](const ProcessEntry& p) {
    if (p.pid == GetCurrentProcessId()) return false;
    const auto file = file_of(p.pid);
    return file && fs::equivalent(*file, updater, ec);
  });
  const bool ours = !busy && recover_eldennet(top);
  const bool grace = !busy && recover_graceui(top / L"GraceUI");
  say("recover eldennet=%d graceui=%d busy=%d", ours ? 1 : 0, grace ? 1 : 0, busy ? 1 : 0);
  if (!ours && !grace) return;
  c.put_right = true;
  c.p.home = home_of(top);
  if (!c.o.gal) c.p.gal = c.p.home / L"gal";
}

class Updating {
 public:
  Updating(Ctx& c, HomeWindow& w, fs::path home)
      : c_(c), w_(w), home_(std::move(home)), put_right_(c.put_right) {}

  // What the last update came to, told once, and what it left cleared away: its program may still be on its way out.
  void after_one(Copies& copies) {
    const bool put_right = std::exchange(put_right_, false);
    std::error_code ec;
    if (fs::exists(home_ / update::kUnpackFolder, ec)) {
      const auto told = update::told(home_);
      bool gone = false;
      for (int i = 0; i < 40 && !gone; ++i) {
        gone = update::clear(home_);
        if (!gone) Sleep(100);
      }
      say("update told=%s cleared=%d", !told ? "none" : told->good ? "good" : "bad", gone ? 1 : 0);
      if (told) return say_note(copies, told->text, told->good ? home::Tone::Good : home::Tone::Attention);
    }
    if (of_two_versions(home_)) {
      say("update left=two_versions");
      return say_note(copies, "EldenNet.exe and the folder EldenNet beside it are of two versions. Put the zip file of the "
                              "newer one in place on the Updates page, or unpack it into a new folder.",
                      home::Tone::Attention);
    }
    if (!put_right) return;
    say_note(copies, "An update was cut short, and this start put that right. You have EldenNet " EN_LAUNCHER_VERSION ".",
             home::Tone::Good);
  }

  // The window has opened: what an earlier look found is said again, and today's look begins where none has been yet and
  // the player lets the launcher look by itself. The day is written down before anybody is asked: where it can't be kept,
  // nobody is, or every window would ask.
  void opened() {
    const update::Found known = update::seen(c_.cfg.newest_seen, EN_LAUNCHER_VERSION, c_.cfg.looked_on);
    if (!known.title.empty()) {
      page_ = known.page;
      w_.change([&](home::Look& l) {
        show(l, known);
        say_newer(l, c_.cfg.newest_seen);
      });
    }
    if (update::look_is_due(c_.cfg.look_daily, c_.cfg.looked_on, update::day_of(local_stamp())) && note_day()) ask(true);
  }

  // The page's button. It counts as the day's look too.
  void look_now() {
    if (asking_) return;
    (void)note_day();
    ask(false);
  }
  [[nodiscard]] bool asking() const { return asking_ != nullptr; }

  // The answer, once it is there.
  void answered() {
    if (!asking_ || !asking_->there.load(std::memory_order_acquire)) return;
    const std::shared_ptr<Asking> was = std::exchange(asking_, nullptr);
    const Answer& a = was->answer;
    auto list = a.status == 200 ? update::read_releases(a.body) : std::nullopt;
    const update::Release* const r = list ? update::newest(*list) : nullptr;
    say("releases by=%s status=%lu listed=%d newest=%s ms=%llu", was->daily ? "day" : "player", a.status,
        list ? static_cast<int>(list->size()) : -1, r != nullptr ? r->version.c_str() : "none",
        static_cast<unsigned long long>(was->ms));
    const update::Found f = update::text(list, EN_LAUNCHER_VERSION, a.status);
    const bool newer = r != nullptr && compare_versions(r->version, EN_LAUNCHER_VERSION).value_or(0) > 0;
    std::string gone;  // said of a version that isn't the newest any more
    const bool told = list.has_value();
    if (told) {
      list_ = std::move(list);
      const std::string seen = newer ? r->version : std::string{};
      if (seen != c_.cfg.newest_seen) {
        gone = update::is_out(c_.cfg.newest_seen);
        c_.cfg.newest_seen = seen;
        (void)save_config(c_.p, c_.cfg);
      }
    }
    // The launcher's own look that came to nothing says nothing: the player asked for none, and what is known stands.
    const bool quiet = was->daily && !list_;
    if (!quiet) page_ = f.page;
    w_.change([&](home::Look& l) {
      l.updates.looking = false;
      if (!quiet) show(l, f);
      if (told) l.updates.fresh = newer;  // an answer that didn't come changes nothing of what is known
      if (!gone.empty() && l.note == gone) l.note.clear();
      if (newer && was->daily) say_newer(l, c_.cfg.newest_seen);
      if (given_) show_given(l);  // whether that file is one of GitHub's can be said now
    });
  }

  void daily(bool on) {
    c_.cfg.look_daily = on;
    say("updates daily=%d kept=%d", on ? 1 : 0, save_config(c_.p, c_.cfg) ? 1 : 0);
  }

  void open_page() const {
    if (page_.empty()) return;
    const auto r = reinterpret_cast<INT_PTR>(  // SAFETY: ShellExecuteW's answer is a number, as documented
        ShellExecuteW(w_.window(), L"open", widen(page_).c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    say("open what=release ok=%d", r > 32 ? 1 : 0);
  }

  void take(const fs::path& file) {
    w_.change([](home::Look& l) {
      l.page = home::Page::Updates;
      l.updates.file.clear();
      l.updates.go.clear();
      l.starting = true;
      l.doing = "Checking the file\u2026";
      l.part = 0.4f;
      l.can_cancel = false;
    });
    given_ = update::take_in(file, home_, EN_LAUNCHER_VERSION);
    say("update file=%s fault=%s version=%s", update::to_string(given_->verdict), zip::to_string(given_->fault),
        given_->version.empty() ? "none" : given_->version.c_str());
    w_.change([&](home::Look& l) {
      l.starting = false;
      show_given(l);
    });
  }

  // The new program started, which goes on once this one has ended. False: it stays, and the page says why.
  bool put(const Copies& copies) {
    if (!given_ || !update::usable(given_->verdict)) return false;
    const auto stay = [&](const char* why, std::string text) {
      say("update put=0 why=%s", why);
      w_.change([&](home::Look& l) {
        l.updates.file = std::move(text);
        l.updates.file_tone = home::Tone::Attention;
      });
      return false;
    };
    std::error_code ec;
    if (!fs::exists(home_ / kHomeName / kSumsFile, ec)) {
      return stay("no_download", "This EldenNet.exe has no download around it to replace. Unpack the file into a folder "
                                 "of its own, and start the EldenNet.exe in it.");
    }
    if (!is_ours(home_ / kProgramFile)) {  // renamed: the new one would find nothing to take the place of
      return stay("renamed", "This program isn't called EldenNet.exe any more. Close it, give it that name again, then "
                             "start it and give the file once more.");
    }
    if (!fs::exists(given_->top / kProgramFile, ec)) {  // another window of this program has cleared the folder away
      given_.reset();
      w_.change([](home::Look& l) { l.updates.go.clear(); });
      return stay("gone", "What was unpacked from the file is gone: another window of EldenNet may have cleared it away. "
                          "Give the file once more.");
    }
    const auto processes = list_processes();
    for (const CopyFacts& f : copies.all()) {
      if (!running(processes, narrow(f.exe.filename().wstring()))) continue;
      return stay("game_running", "Elden Ring is running. Close it first, then press the button again.");
    }
    for (const ProcessEntry& p : processes) {
      if (p.pid == GetCurrentProcessId()) continue;
      const auto file = file_of(p.pid);
      if (!file || !fs::equivalent(*file, home_ / kProgramFile, ec)) continue;
      return stay("still_running", "EldenNet is still busy with a game that has just ended, or another window of it is "
                                   "open. Close it or wait a moment, then press the button again.");
    }
    end_dashboard();
    const DWORD error = start_program(
        given_->top / kProgramFile,
        {"--update-to", path_to_utf8(home_), "--after", std::to_string(GetCurrentProcessId())}, c_.o);
    if (error != 0) {
      say("update put=0 why=not_started error=%lu", error);
      return stay("not_started", "Windows didn't start the new version. Unpack the file into a folder of its own, and "
                                 "start the EldenNet.exe in it.");
    }
    say("update put=1 to=%s", given_->version.c_str());
    return true;
  }

  // The window closes with a file that was looked at and not put in place: it isn't kept.
  void leave() const {
    if (given_) (void)update::clear(home_);
  }

 private:
  // One question to GitHub, on a thread of its own, which touches nothing but this. The program may end before it does.
  struct Asking {
    bool daily = false;
    Answer answer;
    std::uint64_t ms = 0;
    std::atomic<bool> there{false};
  };
  void ask(bool daily) {
    auto a = std::make_shared<Asking>();
    a->daily = daily;
    asking_ = a;
    w_.change([](home::Look& l) { l.updates.looking = true; });
    std::thread([a = std::move(a), port = c_.o.releases_port] {
      const std::uint64_t t0 = mono_ms();
      a->answer = ask_releases(port);
      a->ms = mono_ms() - t0;
      a->there.store(true, std::memory_order_release);
    }).detach();
  }
  bool note_day() {
    c_.cfg.looked_on = update::day_of(local_stamp());
    return save_config(c_.p, c_.cfg);
  }
  static void show(home::Look& l, const update::Found& f) {
    l.updates.there = f.title;
    l.updates.there_detail = f.detail;
    l.updates.can_open = !f.page.empty();
  }
  // The mark at the page's name, and a sentence over the copies where nothing else is said there.
  static void say_newer(home::Look& l, const std::string& version) {
    l.updates.fresh = true;
    if (!l.note.empty()) return;
    l.note = update::is_out(version);
    l.note_tone = home::Tone::Good;
  }
  void show_given(home::Look& l) const {
    const std::vector<update::Release>* const list = list_ ? &*list_ : nullptr;
    l.updates.file = update::text(*given_, EN_LAUNCHER_VERSION, list);
    l.updates.file_tone = update::usable(given_->verdict) ? home::Tone::Good : home::Tone::Attention;
    l.updates.go = given_->verdict == update::Verdict::Newer  ? "Update"
                   : given_->verdict == update::Verdict::Same ? "Repair"
                                                              : "";
  }

  Ctx& c_;
  HomeWindow& w_;
  fs::path home_;  // the folder this EldenNet.exe lies in
  std::shared_ptr<Asking> asking_;  // while GitHub is asked
  std::optional<std::vector<update::Release>> list_;
  std::string page_;
  std::optional<update::Given> given_;
  bool put_right_;  // still to be said
};

// The new version, in the folder it was unpacked into: it waits for the old program to end, puts itself in its place, and
// starts what stands there then, whose window says how it went.
int do_update(const Ctx& c) {
  const fs::path home = path_from_utf8(*c.o.update_to);
  std::error_code ec;
  if (!fs::equivalent(c.p.exe_dir, home / update::kUnpackFolder / kHomeName, ec) || !is_ours(home / kProgramFile)) {
    say("update ok=0 why=place");
    return kExitUsage;
  }
  bool ended = true;
  if (c.o.after_pid != 0) {
    const auto file = file_of(c.o.after_pid);
    // Its number can have gone to another program by now, which is nothing to wait for.
    if (file && fs::equivalent(*file, home / kProgramFile, ec)) {
      const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, c.o.after_pid);
      ended = h == nullptr || WaitForSingleObject(h, 30000) == WAIT_OBJECT_0;
      if (h != nullptr) CloseHandle(h);
    }
  }
  // Over an old program that still runs nothing is put: its folder would be of another version than it is.
  update::Done d;
  if (ended) {
    d = update::put(c.p.exe_dir, home, holds_game(home, c.game) ? GraceFor::Game : GraceFor::Launcher);
  } else {
    d.eldennet.step = HomeStep::Failed;
    d.eldennet.failed_at = "in_use";
  }
  const std::string text = update::text(d);
  say("update ok=%d ended=%d step=%s from=%s to=%s aside=%d at=%s graceui=%s", d.ok() ? 1 : 0, ended ? 1 : 0,
      to_string(d.eldennet.step), d.eldennet.from.empty() ? "none" : d.eldennet.from.c_str(),
      d.eldennet.to.empty() ? "none" : d.eldennet.to.c_str(), d.eldennet.aside.empty() ? 0 : 1,
      *d.eldennet.failed_at ? d.eldennet.failed_at : "none", to_string(d.graceui.step));
  const bool told = update::tell(home, {d.whole(), text});
  const DWORD error = start_program(home / kProgramFile, {"--window"}, c.o);
  say("update started=%d error=%lu", error == 0 ? 1 : 0, error);
  if (error != 0 || !told) tell("EldenNet", text);
  return d.ok() ? kExitDone : kExitCannot;
}

// The window: the copies, how the chosen one is started, Launch; and again after a start that came to nothing or a game
// that broke off. The program ends when the player closes it, or with the game it started.
int do_home(Ctx& c, std::string note) {
  if (note.empty()) note = config_note(c.cfg.file);
  HomeWindow window;
  Copies copies(c, window);
  const Paths own = c.p;  // as this program was started: a start may take EldenNet's folder from the chosen copy
  copies.read(known_copies(c.o.steam, c.p, c.cfg, c.game));
  Updating updates(c, window, own.exe_dir);
  const auto carried = read_graceui_manifest(own.exe_dir / L"GraceUI" / L"graceui.toml");
  for (;;) {
    home::Look look;
    look.version = EN_LAUNCHER_VERSION;
    if (carried) look.updates.grace = to_text(carried->version);
    look.steam = c.o.no_steam_check || steam_running(list_processes());
    look.at_once = c.cfg.at_once;
    look.updates.daily = c.cfg.look_daily;
    look.updates.looking = updates.asking();
    look.note = note;
    look.note_tone = home::Tone::Attention;
    look.at = first_choice(copies.all(), c.cfg);
    if (c.to_pack) look.page = home::Page::Logs;
    copies.cards(look);
    if (!window.open(look, own.exe_dir / L"GraceUI" / L"fonts")) {
      // No window can be made here: the start goes on as it did before there was one.
      c.window = nullptr;
      const int code = c.to_pack ? kExitDone : do_start(c);
      if (c.to_pack) pack_steps(c, nullptr);
      return code;
    }
    c.window = &window;
    set_owner(window.window());
    explain_last_crash(c.p);
    updates.after_one(copies);
    if (const auto file = std::exchange(c.o.file, std::nullopt)) updates.take(path_from_utf8(*file));
    updates.opened();
    if (c.to_pack) {
      const en::logs::Places places = log_places(c, *c.to_pack);
      pack_steps(c, &window);
      if (!window.is_open()) return kExitDone;
      show_logs(window, places);
    }

    bool again = false;
    while (!again) {
      const auto asked = window.next(updates.asking() ? 100 : 1000);
      if (!window.is_open()) return kExitDone;
      updates.answered();
      const home::Look l = window.look();
      if (!asked) {
        const bool steam = c.o.no_steam_check || steam_running(list_processes());
        if (steam != l.steam) window.change([&](home::Look& x) { x.steam = steam; });
        continue;
      }
      switch (asked->kind) {
        case home::Kind::Close: {
          copies.take(l);
          if (c.cfg.at_once != l.at_once) {
            c.cfg.at_once = l.at_once;
            save_config(c.p, c.cfg);
          }
          updates.leave();
          say("window closed=1 at=player");
          set_owner(nullptr);
          return kExitDone;
        }
        case home::Kind::Copy:
        case home::Kind::Choice: copies.show(); break;
        case home::Kind::Act:
          copies.take(l);
          if (asked->index < copies.all().size()) do_act(own.exe_dir, window, copies, asked->index);
          break;
        case home::Kind::Copies: copies.show(); break;
        case home::Kind::LookNow: updates.look_now(); break;
        case home::Kind::Daily: updates.daily(l.updates.daily); break;
        case home::Kind::OpenRelease: updates.open_page(); break;
        case home::Kind::AddFile:
          if (const auto file = pick_zip(window.window())) updates.take(*file);
          break;
        case home::Kind::Dropped:
          if (const auto file = window.dropped()) updates.take(*file);
          break;
        case home::Kind::PutInPlace:
          if (!updates.put(copies)) break;
          set_owner(nullptr);
          return kExitDone;
        case home::Kind::Search:
          if (!search_pc(c, window, copies)) return kExitDone;
          break;
        case home::Kind::Add: {
          const auto folder = pick_folder(window.window());
          if (!folder) break;
          const auto exe = resolve_game_path(*folder, c.game);
          const bool fresh = exe && copies.add(*exe, FoundBy::Remembered);
          say("add found=%d new=%d", exe ? 1 : 0, fresh ? 1 : 0);
          copies.show([&](home::Look& x) {
            x.note = exe ? "" : "There is no Elden Ring in that folder. Show the one that holds \"Game\", or \"Game\" itself.";
            x.note_tone = home::Tone::Attention;
            if (exe) x.at = copies.find(*exe);
          });
          break;
        }
        case home::Kind::Other: {
          if (l.at >= copies.all().size()) break;
          CopyFacts& f = copies.all()[l.at];
          const auto file = pick_starter(window.window(), f.exe.parent_path());
          if (!file) break;
          const bool ok = may_start(*file, c.game);
          say("starter picked=1 ok=%d", ok ? 1 : 0);
          copies.show([&](home::Look& x) {
            if (ok) take_starter(f, Starter{*file, {}, {}, path_to_utf8(file->filename())});
            x.note = ok ? "" : "EldenNet doesn't start that file. Pick your mod loader, or the start file that came with it.";
            x.note_tone = home::Tone::Attention;
          });
          break;
        }
        case home::Kind::Dashboard: {
          Paths at = own;  // the chosen copy's own EldenNet where it has one, else the one of this program
          if (l.at < copies.all().size() && copies.all()[l.at].has == HasEldenNet::Same) {
            at.home = copies.all()[l.at].exe.parent_path() / kHomeName;
          }
          if (!open_dashboard(at, c.o)) {
            copies.show([](home::Look& x) {
              x.note = "The dashboard's program isn't in this folder, or didn't start.";
              x.note_tone = home::Tone::Attention;
            });
          }
          break;
        }
        case home::Kind::Saves: open_place(window.window(), c.p.backups, "saves"); break;
        case home::Kind::Logs: show_logs(window, log_places(c, copies, l.at)); break;
        case home::Kind::LogsFolder: open_place(window.window(), c.p.logs, "logs"); break;
        case home::Kind::PackLogs: {
          const en::logs::Places places = log_places(c, copies, l.at);
          do_pack(window, places);
          if (!window.is_open()) return kExitDone;
          show_logs(window, places);
          break;
        }
        case home::Kind::Help: {
          std::error_code ec;
          const fs::path readme = own.home / L"README.txt";
          if (fs::exists(readme, ec)) open_place(window.window(), readme, "help");
          break;
        }
        case home::Kind::Launch: {
          copies.take(l);
          if (l.at >= copies.all().size()) break;
          const CopyFacts f = copies.all()[l.at];
          CopySetting& kept = c.cfg.keep(f.exe);
          kept.starter = f.chosen == 0 ? std::nullopt : std::optional<Starter>(f.starters[f.chosen - 1]);
          c.cfg.game = f.exe;
          c.cfg.at_once = l.at_once;
          save_config(c.p, c.cfg);
          say("launch by=window has=%s starter=%d at_once=%d", to_string(f.has), f.chosen == 0 ? 0 : 1, l.at_once ? 1 : 0);
          if (f.has == HasEldenNet::Newer) {
            if (start_newer(f.exe, c.o)) return kExitDone;
            say_note(copies, "The newer EldenNet in that copy didn't start. Start the EldenNet.exe in its Game folder.",
                     home::Tone::Attention);
            break;
          }
          now_doing(c, f.has == HasEldenNet::None ? "Putting EldenNet into this copy\u2026" : "Checking EldenNet\u2026", 0.08f,
                    false);
          if (const std::string problem = put_eldennet(c, f.exe); !problem.empty()) {
            say_note(copies, problem, home::Tone::Attention);
            break;
          }
          c.chosen = f.exe;
          c.crashed = false;
          c.grace_told = f.grace_back().has_value();
          const int code = do_start(c);
          c.p = own;
          c.chosen.reset();
          c.carried.reset();
          // GitHub's answer to a question that was still out as the player pressed Launch: kept for the next window, since
          // nobody asks again today.
          updates.answered();
          const bool still = window.is_open();
          say("home code=%d open=%d crashed=%d", code, still ? 1 : 0, c.crashed ? 1 : 0);
          if (!still && !c.crashed && !c.to_pack) return code;
          window.forget();
          copies.read_again(l.at);
          if (still && !c.to_pack) {
            say_note(copies, code == kStopped ? "The start was stopped." : "Elden Ring was not started, or closed at once.",
                     code == kStopped ? home::Tone::Plain : home::Tone::Attention);
            break;
          }
          // The game broke off, or a tester's files are to be packed: the window comes back and says what is known.
          note = c.crashed ? "Elden Ring broke off. You can start it again from here." : "";
          window.close();
          again = true;
          break;
        }
        default: break;
      }
    }
  }
}

// The copy the player ticked "start this copy at once" for, or handed over with --no-window: no window is shown, unless
// EldenNet can't be put there.
int do_remembered(Ctx& c) {
  const auto exe = resolve_game_path(*c.cfg.game, c.game);
  if (!exe) return do_home(c, "The copy of the game that was started last isn't there any more.");
  // Taken out of it since: nothing goes back in without the player's word. A build's own program has none to put there.
  std::error_code ec;
  if (fs::exists(c.p.exe_dir / kHomeName / kSumsFile, ec) && !has_eldennet(*exe, c.p.exe_dir)) {
    say("home at_once=1 has=none");
    return do_home(c, "EldenNet isn't in the copy that was started last any more. Install it there, then press Launch.");
  }
  if (const std::string problem = put_eldennet(c, *exe); !problem.empty()) return do_home(c, problem);
  c.chosen = *exe;
  const int code = do_start(c);
  if (!c.to_pack) return code;
  c.chosen.reset();
  c.carried.reset();
  return do_home(c, {});
}

int do_watch(const Ctx& c) {
  HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, c.o.watch_pid);
  if (h == nullptr) {
    say("watch ok=0 error=%lu", GetLastError());
    return kExitCannot;
  }
  auto wb = WatchBlock::open(c.o.watch_pid);
  if (!wb) {
    say("watch ok=0 block=0");
    CloseHandle(h);
    return kExitCannot;
  }
  say("watch ok=1 block_created=%d", wb->created() ? 1 : 0);
  // The start was another loader's, so nobody has copied the saves yet (ARCH §4.11). The game is at its beginning and
  // EldenNet has its block already, so neither waits; a copy that fails is a line in the log and stops nothing.
  if (!c.o.no_backup) (void)backup_now(c);
  WatchPlan plan;
  plan.console = c.o.console;
  WatchResult res = watch_game(h, c.o.watch_pid, *wb, plan);
  CloseHandle(h);
  SessionRecord& rec = res.record;
  rec.launcher_version = EN_LAUNCHER_VERSION;
  rec.ended = local_stamp();
  rec.started = rec.ended;
  rec.build = "unknown";
  rec.mode = "watch";
  if (worth_keeping(rec)) keep_record(c.p, rec, c.o.watch_pid);
  return kExitDone;
}

// --check-job: the same reading a round's start does, and nothing else. Without --allow-sheet or --allow-write a job that
// needs the owner's word is refused here as it would be there.
int do_check_job(const Ctx& c) {
  const auto job = load_job(*c.o.check_job, "", c.o);
  if (!job) return kExitUsage;
  console_line(job_line(*job), "EldenNet job: ");
  std::size_t n = 0;
  for (const Task& t : job_tasks(job->job)) {
    console_line(std::to_string(++n) + ". " + t.title + ". " + t.detail, "EldenNet job: ");
  }
  return kExitDone;
}

// --pack-job: a job's files into one for sending (the owner, 2026-12-27). The start file calls it once the game has
// closed and the page of the pictures is written: at once where F7 asked for it at the list's end, else F7 here does.
// The file goes into the player's Downloads folder (their word of that day), or into the probe folder where that can't be.
constexpr std::string_view kPackHead = "EldenNet pack: ";

int do_pack_job(const Ctx& c) {
  const std::string& id = *c.o.pack_job;
  const fs::path probe = c.p.en / L"probe";
  const std::string name = gal::job::folder_of(id);
  std::error_code ec;
  const auto close = [&](int code) {
    if (!c.o.no_dialogs) {
      console_line("Press any key to close this window.", kPackHead);
      (void)wait_key();
    }
    return code;
  };
  if (name.empty() || !fs::is_directory(probe / widen(name), ec)) {
    say("pack_job there=0");
    console_line("This job has no files, so there is nothing to pack.", kPackHead);
    return close(kExitCannot);
  }
  const bool word = take_pack(probe, id);
  bool now = word;
  if (!word && c.o.no_dialogs) now = c.o.yes;
  if (!word && !c.o.no_dialogs) {
    console_line("Press F7 to pack this job's files into one for sending. Any other key closes this window.", kPackHead);
    now = wait_key() == VK_F7;
  }
  say("pack_job there=1 asked=%d now=%d", word ? 1 : 0, now ? 1 : 0);
  if (!now) return kExitDone;

  console_line("Packing this job's files. This can take a minute or two.", kPackHead);
  int shown = 0;  // in tenths
  const ULONGLONG from = GetTickCount64();
  fs::path to = c.o.pack_to ? path_from_utf8(*c.o.pack_to) : c.p.downloads;
  if (to.empty()) to = probe;
  en::logs::Packed done;
  try {
    en::logs::Ask ask;
    ask.folder = to.wstring();
    ask.name = pack_name(id, local_stamp());
    ask.whole = (probe / widen(name)).wstring();
    ask.whole_as = name;
    ask.without = {std::string(kSheetPage)};
    ask.takes = is_job_file;  // by name: whatever else a tester put there stays out
    ask.pictures_most = std::nullopt;  // all of them: the round looks at each
    for (const PackFile& f : pack_files(probe, c.p.crashes, id)) ask.files.push_back({f.file.wstring(), f.name});
    ask.tell = [&](std::uint64_t at, std::uint64_t whole) {
      const int tenth = whole == 0 ? 0 : static_cast<int>(at * 10 / whole);
      if (tenth <= shown || tenth >= 10) return;
      console_line(std::to_string(tenth * 10) + "% packed", kPackHead);
      shown = tenth;
    };
    done = en::logs::pack(ask);
    if (!done.ok && to != probe) {
      say("pack_job downloads=0");
      to = probe;
      ask.folder = to.wstring();
      shown = 0;
      done = en::logs::pack(ask);
    }
  } catch (const std::bad_alloc&) {  // told as any other failure
    done.ok = false;
  }
  const bool in_downloads = to != probe;
  say("pack_job ok=%d in=%s files=%zu unread=%zu left=%zu others=%zu bytes=%llu unpacked=%llu ms=%llu", done.ok ? 1 : 0,
      in_downloads ? "downloads" : "probe", done.files, done.unread, done.left, done.others,
      static_cast<unsigned long long>(done.bytes), static_cast<unsigned long long>(done.unpacked),
      static_cast<unsigned long long>(GetTickCount64() - from));
  if (!done.ok) {
    console_line("The files could not be packed. They are all where they were, in the probe folder's " + name + ".",
                 kPackHead);
    return close(kExitCannot);
  }
  if (done.unread != 0) {
    console_line(std::to_string(done.unread) + " of them could not be read and are not in it.", kPackHead);
  }
  if (done.others != 0) {
    console_line("Not in it: " + std::to_string(done.others) +
                     (done.others == 1 ? " file" : " files") + " in the job's folder that this job did not write. "
                     "If I should have one of them, send it by itself.",
                 kPackHead);
  }
  console_line("Packed: " + done.file + ", " + std::to_string(done.files) + " files, " +
                   std::to_string((done.bytes + (std::uint64_t{1} << 20) - 1) >> 20) + " MB, in " +
                   (in_downloads ? "your Downloads folder." : "the probe folder, since Downloads could not be written."),
               kPackHead);
  console_line("Look through the pictures before you send it: leave out any that shows something of your own.",
               kPackHead);
  if (!c.o.no_dialogs) say("open what=packed ok=%d", show_in_folder(to / widen(done.file)) ? 1 : 0);
  return close(kExitDone);
}

// --check-steps: a package's list of steps, read as a start reads it, and each step as the panel will show it.
int do_check_steps(const Ctx& c) {
  const auto steps = load_steps(*c.o.check_steps);
  if (!steps) return kExitUsage;
  std::size_t n = 0;
  for (Task& t : steps_tasks(steps->file)) {
    std::ranges::replace(t.detail, '\n', ' ');
    console_line(std::to_string(++n) + ". " + t.title + ". " + t.detail, "EldenNet steps: ");
  }
  return kExitDone;
}

int do_backup_only(const Ctx& c) {
  const BackupReport b = backup_now(c);
  if (!b.ok()) return fail(ErrorCode::E07, b.problems.front());
  return kExitDone;
}

int do_cleanup(const Ctx& c) {
  switch (clean_stale_appid(c, list_processes())) {
    case Stale::None:
      say("cleanup appid=none");
      return kExitDone;
    case Stale::GameRunning:
      say("cleanup game_running=1");
      return fail(ErrorCode::E03);
    case Stale::Removed:
      say("cleanup appid=done");
      return kExitDone;
    case Stale::Kept:
      say("cleanup appid=failed");
      return kExitCannot;
  }
  return kExitDone;
}

int do_diagnostics(Ctx& c) {
  const Found found = find_game(GameAsk{c.o.game, c.o.steam}, c.p, c.cfg, c.game, false);
  say("diagnostics discovery how=%s found=%d libraries=%zu manifests=%zu", found.how, found.exe ? 1 : 0,
      found.libraries, found.manifests);
  const auto processes = list_processes();
  if (found.exe) {
    const Gate g = gate(c, *found.exe);
    (void)g;
    const auto content = read_text(found.exe->parent_path() / path_from_utf8(kAppidFileName), 4096);
    const AppidFile f = classify(content, c.game.appid);
    say("diagnostics appid_file=%s", f == AppidFile::Absent ? "absent" : f == AppidFile::Ours ? "appid" : "other");
    std::string proxy_list;
    for (const auto& px : proxy_dlls_beside(files_in(found.exe->parent_path()))) {
      proxy_list += (proxy_list.empty() ? "" : ",") + px;
    }
    say("diagnostics other_mods=%s", proxy_list.empty() ? "none" : proxy_list.c_str());
  }
  const fs::path dll = dll_path(c);
  std::error_code ec;
  say("diagnostics steam=%d eac=%d game_running=%d dll_exists=%d dll_ours=%d state_record=%d",
      steam_running(processes) ? 1 : 0, running(processes, "start_protected_game.exe") ? 1 : 0,
      running(processes, game_exe_name(c.o.game, c.cfg, c.game)) ? 1 : 0, fs::exists(dll, ec) ? 1 : 0, is_ours(dll) ? 1 : 0,
      load_state(c.p) ? 1 : 0);
  std::size_t ids = 0;
  for (fs::directory_iterator it(c.p.saves, ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_directory(ec) && is_steam_id_folder(narrow(it->path().filename().wstring()))) ++ids;
  }
  say("diagnostics save_folders=%zu crash_records=%zu appid_method=%s remove_after=%s", ids, crash_records(c.p).size(),
      to_string(c.cfg.appid_method), to_string(c.cfg.remove_after));
  return kExitDone;
}

int run_launcher() {
  // Beside the game lie other mods' libraries under Windows' own names: this program takes Windows' from its folder alone
  // (with /DEPENDENTLOADFLAG for those it is linked to; CMakeLists.txt).
  SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  std::vector<std::string> args;
  for (int i = 1; argv != nullptr && i < argc; ++i) args.push_back(narrow(argv[i]));
  if (argv != nullptr) LocalFree(argv);
  const auto parsed = parse_options(args);
  if (!parsed) {
    open_output(false);
    say("usage error=\"%s\"", parsed.error().c_str());
    return kExitUsage;
  }
  Ctx c;
  c.o = *parsed;
  c.args = std::move(args);
  open_output(c.o.console);
  set_dialogs(!c.o.no_dialogs, c.o.yes);
  if (c.o.action == Action::Help) {
    const std::string text = usage_text();
    if (GetStdHandle(STD_OUTPUT_HANDLE) != nullptr) {
      DWORD written = 0;
      WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    }
    tell("EldenNet", text);
    return kExitDone;
  }

  auto paths = find_paths(c.o.appdata);
  if (!paths) {
    say("start error=\"no AppData folder\"");
    return kExitCannot;
  }
  c.p = std::move(*paths);
  if (c.o.gal) c.p.gal = fs::absolute(path_from_utf8(*c.o.gal));
  // A research package is one of its own, wherever it was unpacked. Out of its place, a start leaves no file.
  const bool research = c.o.read || c.o.spike != w::Spike::None;
  // The window (O271): a start by a double click, or with --window. Every other option says how to start already.
  const bool home = c.o.action == Action::Start && !research && (c.o.window || c.o.no_window || c.args.empty());
  if (c.o.action == Action::Start && !research && !home && !c.o.game && !c.o.steam && !in_its_place(c.p, c.game)) {
    return exit_code(ErrorCode::E15);
  }
  open_log(c.p.logs);
  static constexpr const char* kActions[] = {"start", "backup_only", "cleanup", "diagnostics", "watch", "help",
                                           "check_job", "check_steps", "update", "pack_job"};
  say("begin version=%s action=%s spike=%s runs=%u console=%d ignored_args=%zu", EN_LAUNCHER_VERSION,
      kActions[static_cast<int>(c.o.action)], w::to_string(c.o.spike), c.o.runs, c.o.console ? 1 : 0, c.o.ignored);
  c.cfg = load_config(c.p);
  if (c.o.action == Action::Start && !research) put_right(c);
  int code = kExitDone;
  switch (c.o.action) {
    case Action::Start:
      if (home) {
        const bool shift = GetAsyncKeyState(VK_SHIFT) < 0;  // held at the start: the window, whatever was ticked
        const bool at_once = c.cfg.game && !c.o.window && (c.o.no_window || (c.cfg.at_once && !shift));
        say("home at_once=%d", at_once ? 1 : 0);
        code = at_once ? do_remembered(c) : do_home(c, {});
      } else {
        code = do_start(c);
        if (c.to_pack) pack_steps(c, nullptr);
      }
      break;
    case Action::BackupOnly:
      code = do_backup_only(c);
      break;
    case Action::Cleanup:
      code = do_cleanup(c);
      break;
    case Action::Diagnostics:
      code = do_diagnostics(c);
      break;
    case Action::Watch:
      code = do_watch(c);
      break;
    case Action::CheckJob:
      code = do_check_job(c);
      break;
    case Action::CheckSteps:
      code = do_check_steps(c);
      break;
    case Action::Update:
      code = do_update(c);
      break;
    case Action::PackJob:
      code = do_pack_job(c);
      break;
    case Action::Help:
      break;
  }
  say("finish exit=%d", code);
  if (c.o.action == Action::Start && c.o.read) keep_last_log(c.p);
  return code;
}

}  // namespace

}  // namespace en::launcher::win

// R3: the entry starts with ffi_guard; an exception that escapes the flow ends the launcher with exit code 3. (The
// SDK declares wWinMain without noexcept, so the definition cannot add it; ffi_guard is noexcept itself.)
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  return en::proto::ffi_guard(en::proto::Component::Launcher, 3, [] {
    const int code = en::launcher::win::run_launcher();
    en::launcher::win::close_output();  // WHY§290: the console's last lines, its mode restored
    return code;
  });
}
