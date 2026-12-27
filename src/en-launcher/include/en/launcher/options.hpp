#pragma once
// The launcher's command line (ARCH §4.1), with the development options of the first in-game build (the plan for
// roadmap S10.1.a, parts 7 and 10): when to inject, a second DLL, the dev console with the Mark (O90), the S0 loops,
// and the folders a test or a spike points elsewhere. Arguments arrive as UTF-8; an argument that is no option (what
// Proton forwards with `%command%`, ARCH §4.9) is set aside and counted, and everything after `--` goes to the game.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/launcher/appid.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/watch.hpp"

namespace en::launcher {

enum class Action : std::uint8_t { Start, BackupOnly, Cleanup, Diagnostics, Watch, Help, CheckJob, CheckSteps, Update,
                                    PackJob };
// When the DLL is loaded: into the suspended process (the default, ARCH §4.6), once the game's window shows, or a
// while after (`title`: `title_wait_s` after the window, about when the title screen shows; a late load, ARCH §3.3).
enum class InjectAt : std::uint8_t { Suspended, Window, Title };
[[nodiscard]] const char* to_string(InjectAt i) noexcept;  // "suspended", "window", "title"

struct Options {
  Action action = Action::Start;
  // The player's options (ARCH §4.1).
  // --window: the launcher's window (home.hpp), which a start without any option shows too, unless the player ticked
  // "start this copy at once"; --no-window: that copy, without it.
  bool window = false;
  bool no_window = false;
  std::optional<std::string> search_root;  // --search-root DIR: "Search this PC" looks through this folder alone
  // --file FILE: the window opens on its Updates page with that file taken, as if it had been dropped there.
  std::optional<std::string> file;
  // --releases-port N: the Updates page asks this PC's port N in place of GitHub, for the tests.
  std::uint32_t releases_port = 0;
  // --update-to DIR --after PID: an unpacked new version puts itself in the place of the one in DIR (update.hpp), once
  // that process has ended. Only the launcher starts this one, from its own folder.
  std::optional<std::string> update_to;
  std::uint32_t after_pid = 0;
  std::optional<std::string> game;  // --game: the executable, or a folder holding it
  std::optional<std::string> dll;   // --dll
  bool no_backup = false;           // --no-backup
  bool vanilla = false;             // --vanilla-offline: start offline without EAC, inject nothing
  // Development and tests.
  std::vector<std::string> also;  // --also DLL: injected before ours, unchecked (a stand-in for another mod)
  // --expect-graceui PATH: a test package's own graceui.toml; the game's GraceUI must be that one, or E13 asks
  std::optional<std::string> expect_graceui;
  // --carried PATH: the GraceUI folder to put into the game's (graceui_install.hpp), else the one beside the launcher.
  std::optional<std::string> carried;
  InjectAt inject_at = InjectAt::Suspended;
  std::uint32_t title_wait_s = 15;          // --title-wait S
  std::optional<AppidMethod> appid_method;  // --appid-method file|env (else launcher.toml's)
  std::optional<RemoveAfter> remove_after;  // --remove-after window|exit|never
  bool console = false;                     // --console: the dev console, its status lines and the Mark on Pause (O90)
  bool read = false;                        // --read: the read-only round in a probe build (Lodestar's L5); --console too
  std::uint32_t read_plan = 0;              // --read-plan N: the read round's plan (watch.hpp's kPlan*), with --read
  bool read_plan_given = false;
  // --read-job FILE: a focused job from its file (job_run.hpp), with --read; the plan is kPlanJobFile then. With it
  // the hash the package names the file by, and the owner's word for the labels that need it (`sheet`, `save_data`).
  std::optional<std::string> read_job;
  std::string read_job_sha256;              // --read-job-sha256 HEX: 64 lower-case digits
  bool allow_sheet = false;                 // --allow-sheet
  bool allow_write = false;                 // --allow-write (O268)
  std::optional<std::string> check_job;     // --check-job FILE: read a job file, say what it holds, and exit
  std::optional<std::string> pack_job;      // --pack-job ID: a job's files into one, for sending (job_run.hpp)
  std::optional<std::string> pack_to;       // --pack-to DIR: the tests' folder for it, in place of the player's Downloads
  // --steps FILE: a package's list of steps for its tester (answers.hpp), beside a plain start; the panel shows it.
  std::optional<std::string> steps;
  std::optional<std::string> check_steps;   // --check-steps FILE: read such a file, say what it holds, and exit
  std::uint32_t steps_pace_s = 0;           // --steps-pace-s S: the tests' pace for them
  bool steps_anew = false;                  // --steps-anew: from the first step, whatever the last start had answered
  std::uint32_t read_pace_s = 0;            // --read-pace-s S: the tests' pace for the round's tasks (tasks.hpp)
  std::uint32_t read_pace_ms = 0;           // --read-pace-ms MS: each paced task so much longer (with --read-pace-s)
  std::uint32_t spike_pace_s = 0;           // --spike-pace-s S: the tests' pace for an S0 run's tasks (s0.hpp)
  bool no_dialogs = false;                  // --no-dialogs: lines instead of dialogs; every question answered no
  bool yes = false;                         // --yes: with --no-dialogs, questions answered yes instead
  bool no_steam_check = false;              // --no-steam-check: the fake game needs no Steam
  std::optional<std::string> gal;           // --gal DIR: the gal/ folder (else beside the launcher)
  std::optional<std::string> steam;         // --steam DIR: Steam's folder (else the registry's)
  std::optional<std::string> appdata;       // --appdata DIR: in place of %APPDATA%
  proto::watch::Spike spike = proto::watch::Spike::None;  // --spike s0a|s0b|s0c|s0d|s0d-crash|s0e|s0e_alone|s4
  std::uint32_t runs = 1;                                 // --runs N (s0a, s0d-crash)
  std::uint32_t run_timeout_s = 180;                      // --run-timeout S: a run's limit to reach a terminal state
  std::uint32_t watch_pid = 0;                            // --watch PID
  std::vector<std::string> game_args;                     // after --
  std::size_t ignored = 0;                                // arguments set aside
};

[[nodiscard]] proto::Expected<Options, std::string> parse_options(const std::vector<std::string>& args);
[[nodiscard]] std::string usage_text();

}  // namespace en::launcher
