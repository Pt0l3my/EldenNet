#pragma once
// eldennet-launcher's Windows part: what its files share. The portable logic lives in en_launcher_core; here are the
// processes, the injection, the watch block's mapping, the dialogs and the program's flow (ARCH §4).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/answers.hpp"
#include "en/launcher/config.hpp"
#include "en/launcher/join.hpp"
#include "en/launcher/notes.hpp"
#include "en/launcher/options.hpp"
#include "en/launcher/record.hpp"
#include "en/launcher/s0.hpp"
#include "en/launcher/shots.hpp"
#include "en/launcher/spikes.hpp"
#include "en/launcher/steam.hpp"
#include "en/launcher/tasks.hpp"
#include "en/launcher/texts.hpp"
#include "en/proto/steps_view.hpp"
#include "en/proto/watch.hpp"

namespace en::launcher::win {

namespace fs = std::filesystem;

// ---- Text and time (out.cpp) ----

[[nodiscard]] std::wstring widen(std::string_view utf8);
[[nodiscard]] std::string narrow(std::wstring_view wide);
[[nodiscard]] std::uint64_t mono_ms();    // QPC in ms: the snapshots' clock (watch.hpp's mono_ms)
[[nodiscard]] std::uint64_t log_ms();     // ms since the launcher began: the `t=` of its lines
[[nodiscard]] std::string local_stamp();  // YYYYMMDD-HHMMSS, local time

// The launcher's lines: "LAUNCHER <event> key=value … t=<ms>", to standard output when there is one (a console, or a
// pipe as under the tests) and to launcher.log, where each opens with its date and time (log_stamp.hpp). They hold
// numbers and fixed words only: never a path, a user name or an id (PV rules).
// Since spike.10 (WHY§290) launcher.log is written first and the console by a thread of its own, through a bounded
// queue that drops lines rather than wait (lines.hpp), with QuickEdit off for the launcher's console; close_output, at
// the end, waits a second at most for the console, notes in the log how many lines it was given and dropped, and
// restores the console's mode.
void open_output(bool console);
void open_log(const fs::path& logs_dir);
// Another program's lines and log (the dashboard's, O232), before the first line: `who` in place of LAUNCHER, and
// `file`.log in place of launcher.log.
void name_lines(const char* who, const char* file);
void close_output();
void say(const char* fmt, ...);
// A plain sentence for the owner, on the console only (the read-only round's steps, --read), after who says it
// ("EldenNet read: "): never in the log, which keeps to say()'s numbers and words.
void console_line(std::string_view text, std::string_view who);
// The next key pressed in the launcher's console, by its virtual-key code; one pressed before the call does not count,
// nor Shift, Ctrl and the like alone. 0: there is no console to press one in.
[[nodiscard]] unsigned wait_key();

#if defined(EN_LAUNCHER_SHOTS)
// ---- The foes watch's pictures (probe/shots.cpp; only where the probe option is on) ----

// A picture is a copy of the composed desktop where the game's drawn image lies within its window's own client
// rectangle (shot_image): the window is sent nothing.
struct ShotTaken {
  bool ok = false;     // a file was written
  bool blank = false;  // the picture was of one colour throughout
  bool cut = false;    // the window is wider than the game's image: its empty sides were left out
  std::uint64_t bytes = 0;
  std::uint32_t copy_us = 0;    // the copy of the screen, timed
  std::uint32_t encode_us = 0;  // the encode and the file's writing
};
// The game's window is the one in front and not minimised: the only time a picture is taken.
[[nodiscard]] bool window_in_front(HWND game);
// The program whose window is in front; 0 where Windows names none at the moment.
[[nodiscard]] DWORD process_in_front();
// Whether another window lies over the inside of the game's (shot_cover, on every top-level window above the game's
// in the system's order). `left_out`: the launcher's own panel, where the system agreed to leave it out of copies
// of the screen; null where it did not. A game's window that cannot be found in that order counts as covered.
[[nodiscard]] ShotCover window_cover(HWND game, HWND left_out);
// One picture of the game's window into `file`, its longer side at most `side`. `refuse_blank`: a picture of one
// colour is not written (the test picture's rule).
[[nodiscard]] ShotTaken take_shot(HWND game, const fs::path& file, std::uint32_t side, bool refuse_blank);
// Deletes one picture of this run again (ShotHold: the round's next look read the system page).
bool remove_shot(const fs::path& file);
// Makes the pictures' folder and removes the pictures of an earlier run from it (files with our own names only);
// answers how many went.
std::uint32_t clear_shots(const fs::path& folder);
// While it lives, the system leaves a window of the launcher's own (its panel) out of every copy of the screen, so
// that the panel is not in a picture of the game's window it lies over. It is made for one picture and no longer: the
// system does so for every program, and the tester's own screenshots are to show the panel (the owner, 2026-12-23).
// Null where the system does not know how (before Windows 10's 2004): the README then has the tester drag the panel
// aside.
class OutOfPictures {
 public:
  explicit OutOfPictures(HWND own);
  ~OutOfPictures();
  OutOfPictures(const OutOfPictures&) = delete;
  OutOfPictures& operator=(const OutOfPictures&) = delete;
  [[nodiscard]] HWND window() const { return own_; }

 private:
  HWND own_ = nullptr;
};
#endif

// ---- The context of one launcher run (main.cpp) ----

struct Paths {
  fs::path exe_dir;  // the program's own folder
  fs::path home;     // where eldennet.dll, gal\ and the rest lie (place.hpp): Game\EldenNet, or the program's own folder
  fs::path appdata;  // %APPDATA%, or --appdata
  fs::path en;       // %APPDATA%\EldenNet: the player's own files
  fs::path config;   // …\config
  fs::path logs;     // …\logs
  fs::path crashes;  // …\crashes
  fs::path spikes;   // …\spikes
  fs::path backups;  // …\save-backups
  fs::path saves;    // %APPDATA%\EldenRing
  fs::path gal;      // home\gal, or --gal
  fs::path downloads;  // the player's Downloads folder; one of that name in --appdata's; empty: Windows didn't say
};

// ---- The folders, launcher.toml and the game (game.cpp), shared with the dashboard's program ----

// The folders of a run; nothing without an AppData folder. `appdata`: --appdata's, in place of %APPDATA%.
[[nodiscard]] std::optional<Paths> find_paths(const std::optional<std::string>& appdata);
// Whether the program lies in the game's folder, where a player's start belongs (O269; place.hpp). False: E15 was told,
// nothing goes on and no file is left. A start whose --game or --steam points it elsewhere isn't asked.
[[nodiscard]] bool in_its_place(const Paths& p, const GameSpec& game);
bool write_text(const fs::path& file, const std::string& text);  // beside it first, then renamed over it
[[nodiscard]] LauncherConfig load_config(const Paths& p);
bool save_config(const Paths& p, LauncherConfig& c);  // false: it isn't kept

struct GameAsk {
  std::optional<std::string> game;   // --game: the executable, or a folder holding it
  std::optional<std::string> steam;  // --steam: Steam's folder (else the registry's)
};
struct Found {
  std::optional<fs::path> exe;
  const char* how = "none";
  std::size_t libraries = 0, manifests = 0;
};
// The option's game, else the one EldenNet lies with (place.hpp), else the remembered one, else Steam's; `remember` keeps
// the option's in launcher.toml.
[[nodiscard]] Found find_game(const GameAsk& ask, const Paths& p, LauncherConfig& cfg, const GameSpec& game,
                              bool remember);
// E01, and the player's pick, which launcher.toml then remembers.
[[nodiscard]] std::optional<fs::path> ask_for_game(const Paths& p, LauncherConfig& cfg, const GameSpec& game);
// The GraceUI that EldenNet carries put into the game's folder where it may be (graceui_install.hpp), and told.
void put_graceui(const fs::path& carried, const fs::path& into, bool tells = true);
// The copies of the game known without a search: Steam's, the one EldenNet lies in, and those launcher.toml keeps.
[[nodiscard]] std::vector<Copy> known_copies(const std::optional<std::string>& steam, const Paths& p,
                                             const LauncherConfig& cfg, const GameSpec& game);
// Whether this very folder is the game's own, its program in it.
[[nodiscard]] bool holds_game(const fs::path& folder, const GameSpec& game);
// The game's executable name, for the list of processes.
[[nodiscard]] std::string game_exe_name(const std::optional<std::string>& game_option, const LauncherConfig& cfg,
                                        const GameSpec& game);

// ---- The system (sys.cpp) ----

[[nodiscard]] std::optional<fs::path> appdata_folder();
// Where Windows keeps this player's downloads, wherever they moved it. Its path holds the account's name: it goes into
// no log and on no console line.
[[nodiscard]] std::optional<fs::path> downloads_folder();
[[nodiscard]] std::optional<fs::path> steam_folder();  // the registry's Steam path
[[nodiscard]] bool steam_running(const std::vector<ProcessEntry>& processes);
[[nodiscard]] std::vector<ProcessEntry> list_processes();
// The file a process runs, where Windows tells it: a process of an administrator's tells nobody else.
[[nodiscard]] std::optional<fs::path> file_of(DWORD pid);
// The game's modules by file name; empty when the process cannot be listed (yet).
[[nodiscard]] std::vector<std::string> list_modules(DWORD pid);
[[nodiscard]] bool module_loaded(DWORD pid, const fs::path& dll);
// A visible top-level window of the process (its main window), or null.
[[nodiscard]] HWND main_window(DWORD pid);
// WM_CLOSE to each of the process's top-level windows; answers how many there were.
std::size_t close_windows(DWORD pid);
// The game's TCP connections to anywhere but this PC (s0c): a count, no address kept.
[[nodiscard]] std::optional<std::uint32_t> remote_connections(DWORD pid);
[[nodiscard]] std::vector<std::string> files_in(const fs::path& dir);
[[nodiscard]] std::vector<fs::path> fixed_drives();  // the PC's own drives, for the search

// ---- Processes (inject.cpp) ----

struct Started {
  PROCESS_INFORMATION pi{};
  DWORD error = 0;
  bool as_invoker = false;  // Windows wanted an administrator for this copy, and it was started without one
  [[nodiscard]] bool ok() const { return pi.hProcess != nullptr; }
};
// `args` as one line that the C runtime's parser takes apart again the same way.
[[nodiscard]] std::wstring command_line(const std::vector<std::string>& args);
// This program once more, as administrator and with the same `args`: Windows asks the player. False when they said no, or
// it could not be started.
[[nodiscard]] bool start_again_as_admin(const std::vector<std::string>& args);
// The tick "Run this program as an administrator" for `exe`, where this Windows user set it: whether it is there, and
// taking it off. One set for every user of the PC, or asked for by the program itself, is neither.
[[nodiscard]] bool admin_tick(const fs::path& exe);
[[nodiscard]] bool remove_admin_tick(const fs::path& exe);
// Whether this program runs as administrator already.
[[nodiscard]] bool is_admin();
// Whether we have an administrator's rights and the desktop hasn't: nothing can be dragged from it to us by OLE then.
[[nodiscard]] bool above_desktop();
// The game, suspended, in its own folder, with the launcher's environment as `env` edits it (spikes.hpp: the appid for
// the env method, the spike folder in an observer's run). No handles inherited. A copy that Windows starts only as
// administrator (the player's tick on eldenring.exe) is started a second time with the launcher's own rights.
[[nodiscard]] Started start_game(const fs::path& exe, const std::vector<std::string>& args,
                                 const GameEnvironment& env);

// The game's environment as a block (spikes.hpp's game_environment over the launcher's own): SteamAppId and SteamGameId
// for ARCH §4.5's env method, and ELDENNET_SPIKE_DIR in an observer's run, never left over from the launcher's own
// environment otherwise.
[[nodiscard]] std::wstring environment_block(const GameEnvironment& edit);

// A start file or program of the player's own, run as they would, and the game it begins (join.cpp; join.hpp). `process`
// is the caller's to close, and is there only for JoinEnd::Game.
struct Joined {
  JoinEnd end = JoinEnd::NoGame;
  HANDLE process = nullptr;
  DWORD pid = 0;
  DWORD code = 0;       // Windows' number, for NotStarted and Closed
  bool by_job = false;  // the job told of it, before the look through the running processes did
  std::uint64_t found_ms = 0;
};
// `stop`, asked every turn: the player no longer wants it.
[[nodiscard]] Joined join_game(const Starter& starter, const fs::path& exe, const std::function<bool()>& stop = {});
// Until the process has its first libraries, which its own first thread brings: false when it ended or none came.
[[nodiscard]] bool wait_for_libraries(HANDLE process, DWORD pid, DWORD at_most_ms);

struct Injected {
  bool ok = false;
  std::string_view step;  // the step that failed (texts.hpp)
  DWORD code = 0;
};
// LoadLibraryW in the process on a thread of its own, the DLL by its absolute path (ARCH §4.6).
[[nodiscard]] Injected inject(HANDLE process, DWORD pid, const fs::path& dll);

// ---- The dashboard's program, from the launcher (dashboard.cpp; dash.hpp) ----

// Asks it to end, if it runs, and waits for it, kDashAskMs at most.
void end_dashboard();
// Starts it because the player asked for it, in the launcher's window; it ends with this process at the latest. False: it
// isn't there or didn't start.
bool open_dashboard(const Paths& p, const Options& o);
// What a running game's watch block says of its dashboard, read and never written; nothing without a block.
struct GameDashboard {
  std::uint32_t port = 0;  // 0 while it is not served
  bool inactive = false;   // EldenNet has stopped itself in that game
};
[[nodiscard]] std::optional<GameDashboard> game_dashboard(DWORD pid);

// ---- The watch block (watch.cpp) ----

class WatchBlock {
 public:
  // Creates the block for `pid` or opens the one EldenNet created; null on failure.
  static std::optional<WatchBlock> open(DWORD pid);
  WatchBlock(WatchBlock&& o) noexcept;
  WatchBlock& operator=(WatchBlock&&) = delete;
  WatchBlock(const WatchBlock&) = delete;
  ~WatchBlock();
  [[nodiscard]] proto::watch::Block& block() const { return *block_; }
  [[nodiscard]] HANDLE crash_event() const { return crash_; }
  void ack_crash() const;
  [[nodiscard]] bool created() const { return created_; }

 private:
  WatchBlock() = default;
  HANDLE mapping_ = nullptr;
  HANDLE crash_ = nullptr;
  HANDLE ack_ = nullptr;
  proto::watch::Block* block_ = nullptr;
  bool created_ = false;
};

// The section in which a package's steps go into the game's own picture (en-proto's steps_view.hpp; WHY§1984): made
// before EldenNet is put into the game, where this start runs a list, and gone with the launcher.
class StepsShare {
 public:
  static std::optional<StepsShare> make(DWORD pid);
  StepsShare(StepsShare&& o) noexcept;
  StepsShare& operator=(StepsShare&&) = delete;
  StepsShare(const StepsShare&) = delete;
  ~StepsShare();
  [[nodiscard]] proto::steps::Share& share() const { return *share_; }

 private:
  StepsShare() = default;
  HANDLE mapping_ = nullptr;
  proto::steps::Share* share_ = nullptr;
};

// The tester's panel (panel.cpp): a window of the launcher's own that lists a round's tasks, on top of the game's
// window, never taking the keyboard: every step's title with its tick, and the text of the one under way alone. A
// click on its button posts kPanelConfirm to the thread that made it, a click on its line about notes kPanelNote, and
// one on a small button kPanelMore with which it was (answers.hpp's More).
inline constexpr UINT kPanelConfirm = WM_APP + 0x45;
inline constexpr UINT kPanelNote = WM_APP + 0x46;
inline constexpr UINT kPanelMore = WM_APP + 0x47;
[[nodiscard]] HFONT panel_font(int points, int dpi, bool bold);  // the panel's and the note box's
class TaskPanel {
 public:
  TaskPanel() = default;
  ~TaskPanel();
  TaskPanel(const TaskPanel&) = delete;
  TaskPanel& operator=(const TaskPanel&) = delete;

  // Makes the window at the top right of the monitor `beside` is on (the primary one for null). False: no window
  // could be made; the tasks are still told on the console.
  bool open(HWND beside);
  [[nodiscard]] bool is_open() const noexcept { return open_; }  // resting too
  [[nodiscard]] HWND window() const noexcept { return hwnd_; }     // null while it rests: there is none then
  [[nodiscard]] RECT place() const noexcept;                       // where it stands, or stood before it rested
  // What it shows: painted again only when it changes. `key_works`: the Pause key confirms (else only the click).
  // `note`: the line about notes, or nothing where no note can be written; `asks`: it is a question. `more`: the
  // small buttons under the panel's own.
  void show(const std::vector<TaskRow>& rows, std::string_view footer, bool key_works, std::string_view note = {},
            bool asks = false, const std::vector<MoreButton>& more = {});
  void close();
  // How the panel stands on the screen, for the log: it asks to be on top once a second, and a tester saw it gone all
  // the same beside other mods (2026-12-26), with nothing in the log about it.
  struct Stands {
    bool there = false;        // the window exists and is shown
    bool on_top = false;       // still marked to stay on top
    char over = '-';           // who lies over its middle: '-' nobody, 'g' the game's window, 'o' another one
    bool full_screen = false;  // Windows tells of a game with the whole screen to itself: it shows no window over it
    friend bool operator==(const Stands&, const Stands&) = default;
  };
  [[nodiscard]] Stands stands(DWORD game_pid) const noexcept;
  void raise() noexcept;  // on top again, whatever its text does
  // Gone while the game's own picture has the list, and made anew where it has it no more; it goes on taking what it is
  // to show. Hidden alone, the window was left standing on a player's screen, blank, over the picture's own list (the
  // owner, 2026-12-26): one that doesn't exist can't.
  void rest(bool on);
  [[nodiscard]] bool resting() const noexcept { return resting_; }
  // How many windows of this kind there are on this PC, another launcher's as well: for the log, none while it rests.
  [[nodiscard]] static int count() noexcept;

  // For the window's own procedure.
  void paint(HDC dc);
  [[nodiscard]] int header_height() const noexcept;
  [[nodiscard]] bool in_button(int x, int y) const noexcept;
  [[nodiscard]] bool in_note(int x, int y) const noexcept;
  [[nodiscard]] std::optional<More> in_more(int x, int y) const noexcept;

 private:
  int layout(HDC measure, HDC draw);
  bool make(const RECT& at);
  void fit();  // as high as what it holds, and painted

  HWND hwnd_ = nullptr;
  bool open_ = false;
  bool resting_ = false;
  RECT place_{0, 0, 0, 0};
  HFONT title_font_ = nullptr;
  HFONT text_font_ = nullptr;
  int dpi_ = 96;
  std::vector<TaskRow> rows_;
  std::wstring footer_;
  std::string said_;
  bool key_works_ = true;
  RECT button_{0, 0, 0, 0};
  std::wstring note_;
  bool asks_ = false;
  RECT note_at_{0, 0, 0, 0};
  std::vector<MoreButton> more_;
  std::vector<RECT> more_at_;  // by its place in more_
};

#if defined(EN_LAUNCHER_SHOTS)
// The note box (probe/note.cpp; only where the probe option is on): one line of the tester's, typed over the game.
class NoteBox {
 public:
  // What a message meant for the box: not the box's, taken by it, Enter, or Escape.
  enum class Said : std::uint8_t { NotMine, Nothing, Keep, Drop };

  NoteBox() = default;
  ~NoteBox();
  NoteBox(const NoteBox&) = delete;
  NoteBox& operator=(const NoteBox&) = delete;

  // Makes the box under the panel's place (at the top right of `game`'s monitor for null). It does not take the keyboard
  // yet. `unseen`: the list in the game's own picture shows what is typed (typing()), and the window, which still has
  // the keyboard and does the editing, is there without being seen and lets every click through.
  bool open(const RECT* panel, HWND game, std::string_view heading, bool unseen = false);
  // Shows an unseen box after all: the picture has the list no longer.
  void show();
  [[nodiscard]] bool unseen() const noexcept { return hwnd_ != nullptr && unseen_; }
  [[nodiscard]] bool has_keys() const noexcept;
  // The field as it stands, for the list in the picture.
  [[nodiscard]] proto::steps::Typing typing() const;
  // Brings it to the front with the keyboard; false where the system refused: a click into it does the same.
  bool to_front();
  [[nodiscard]] bool is_open() const noexcept { return hwnd_ != nullptr; }
  // A message of the launcher's thread: the box's own are handled here.
  Said handle(const MSG& msg);
  [[nodiscard]] std::string words() const;
  // Closes it, and gives the front to `game` if the box had it.
  void close(HWND game);
  // The tests' hand (NoteHook): the words, then Enter or Escape through the thread's own queue.
  void put(std::string_view words);
  void end(bool keep);

  // For the window's own procedure.
  void paint(HDC dc);
  void take_keys();

 private:
  HWND hwnd_ = nullptr;
  HWND edit_ = nullptr;
  HFONT title_font_ = nullptr;
  HFONT text_font_ = nullptr;
  std::wstring heading_;
  RECT heading_at_{0, 0, 0, 0};
  std::string asked_;    // the heading, as it was given
  bool unseen_ = false;
  int inner_ = 0;        // the field's whole width, for a box that is shown after all
};
#endif

// What the watch loop is asked to do beyond watching (a spike's run).
struct WatchPlan {
  bool console = false;  // status lines and the Mark
  bool read = false;     // --read: the read-only round's steps in plain words (the block's probe request was written
                         // before loading), and the tester's panel with the round's tasks
  std::uint32_t read_pace_s = 0;  // --read-pace-s: the tests' pace for the tasks (tasks.hpp); 0 none
  std::uint32_t read_pace_ms = 0;  // --read-pace-ms: each paced task so much longer
  std::uint32_t read_plan = 0;    // --read-plan: which of the read round's task lists (watch.hpp's kPlan*)
  const gal::job::JobFile* job = nullptr;  // --read-job: the job whose steps the panel shows (plan kPlanJobFile)
  // --steps: a package's list of steps, which the panel shows beside a start as a player's (answers.hpp).
  const gal::job::StepsFile* steps = nullptr;
  std::uint32_t steps_pace_s = 0;  // --steps-pace-s: the tests' pace for them; 0 none
  ListStart steps_start;           // the list's sum, and what an earlier start of it had answered
  proto::steps::Share* steps_share = nullptr;  // the way of its words into the game's picture; none: the panel alone
  bool packs = false;  // the run's files can be packed into one when the game has closed: F7 at the list's end asks
  // Where the tester's answers go, a line as each step ends (kAnswersFile): the job's folder, to which each run adds,
  // or the start's own of a list of steps.
  std::optional<fs::path> answers_file;
  // Where the game's saves are, for a job of the trials whose steps compare them (save_compare.hpp): read there alone.
  std::optional<fs::path> compare_saves;
  proto::watch::Spike spike = proto::watch::Spike::None;
  // A run with a folder of its own (spikes.hpp): the folder, where the launcher says whether the panel was shown. An S0
  // run (s0.hpp): eldennet.dll's report of it there, the S0 kind's tasks for this run of the launcher's runs; a run of
  // GraceUI's observer: its tasks (observer_tasks.hpp); and the tests' pace for them (--spike-pace-s; 0 none).
  std::optional<fs::path> run_dir;
  std::optional<fs::path> s0_report;
  std::uint32_t run = 1, runs = 1;
  std::uint32_t spike_pace_s = 0;
  std::uint32_t run_timeout_s = 0;          // > 0: end the run once T1 stops, or at this limit
  bool crash_when_ready = false;            // s0d-crash: ask for a crash once T1 has stopped (Ready, a banner, inert)
  bool count_connections = false;           // s0c
  // The foes watch's pictures (plan 19; shots.hpp): the folder they go to. Set only by a launcher that holds the
  // capture (EN_LAUNCHER_SHOTS: the probe option's tree); without it no picture is taken.
  std::optional<fs::path> shots_dir;
  std::string shots_where;  // the same folder, from EldenNet's own on, for the tester to find
  std::optional<RemoveAfter> remove_appid;  // Window: remove our appid file once the window shows
  std::optional<AppidRecord> appid;
  std::uint32_t appid_value = 0;
  std::function<void()> on_window;  // called once, as the game's window shows: the launcher's own goes
};

struct WatchResult {
  DWORD exit_code = 0;
  bool crash_signalled = false;
  bool closed_by_us = false;
  bool timed_out = false;
  proto::watch::InitState last_init = proto::watch::InitState::None;
  std::uint64_t ms = 0;
  SessionRecord record;
  std::optional<S0Facts> s0;  // an S0 run: eldennet.dll's report of it, as last written
  bool panel_shown = false;   // the tester's panel was shown beside the game
  bool window_seen = false;   // the game's window showed
  bool pack_asked = false;    // the tester wants the run's files packed (plan.packs)
};

// Watches the game until it ends (O71): the crash event, EldenNet's status, the Marks, the module lists.
[[nodiscard]] WatchResult watch_game(HANDLE process, DWORD pid, const WatchBlock& wb, const WatchPlan& plan);
// Closes the game: WM_CLOSE first, then TerminateProcess with kClosedByLauncher.
void close_game(HANDLE process, DWORD pid, DWORD grace_ms);

// ---- Dialogs (dialogs.cpp) ----

void set_dialogs(bool enabled, bool answer_yes);
void set_owner(HWND owner);  // the window that the dialogs belong to; null: none
// An error with an action (E01, E05, E07, E10): true when the player chose the action.
[[nodiscard]] bool ask(ErrorCode e, const std::string& text, std::uint32_t code = 0);
void tell_error(ErrorCode e, const std::string& text);
void tell(const std::string& title, const std::string& text);
// The first-screen notices; true when "Don't show again" was ticked.
[[nodiscard]] bool show_notices();
// E01's "Open eldenring.exe…".
[[nodiscard]] std::optional<fs::path> pick_game(const std::string& exe_name);

}  // namespace en::launcher::win
