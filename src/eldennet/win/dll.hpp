#pragma once
// eldennet.dll's own parts (win/), shared between its files: the process-wide state T1 makes once and never destroys
// (R14: the DLL holds no object with a destructor that runs at detach, and no static with a dynamic initialiser), the
// log, the paths, and the threads' entries. Windows and clang-cl only.
//
// Threads (ARCH §1.2): T1 init (boot.cpp), T2 the reader (boot.cpp: a thread of our own that steps the task; the game's
// own thread never runs our code in v1, O101), T6 the core
// (shell.cpp), T10 the watcher (watcher.cpp: the anti-cheat and ersc.dll checks) and T11 the log writer
// (logger.cpp). No other thread is made. T1 connects to GraceUI (overlay.cpp, en-overlay) and T6 alone calls it after.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/calls.hpp"
#include "en/core/content_again.hpp"
#include "en/core/core.hpp"
#include "en/llm/edit.hpp"
#include "en/llm/secret.hpp"
#include "en/logs/pack.hpp"
#include "en/overlay/beside.hpp"
#include "en/overlay/pictures.hpp"
#include "en/overlay/space.hpp"
#include "en/overlay/voice.hpp"
#include "en/gal/discovery.hpp"
#include "en/gal/native_sys.hpp"
#include "en/gal/task.hpp"
#include "en/proto/command.hpp"
#include "en/proto/content_view.hpp"
#include "en/proto/lifecycle.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/offgame.hpp"
#include "en/proto/ui.hpp"
#include "en/proto/watch.hpp"
#include "en/proto/workshop.hpp"
#include "en/shell/c4.hpp"
#include "en/shell/callfiles.hpp"
#include "en/shell/goods_deal.hpp"
#include "en/shell/logline.hpp"
#include "en/shell/payloads.hpp"
#include "en/shell/recordings.hpp"
#include "en/shell/rings.hpp"
#include "en/shell/settings.hpp"
#include "en/shell/spikerun.hpp"
#include "en/shell/talk_scripts.hpp"
#include "en/shell/wares.hpp"
#include "files.hpp"

namespace en::overlay {
class Overlay;  // overlay.hpp: en-overlay's connection, for devkit_tiles
class Space;
struct SampleFacts;
}

namespace eldennet {

inline constexpr std::array<std::uint16_t, 3> kVersion = {EN_DLL_VERSION_NUMBERS};  // CMake's project version
#ifdef EN_DLL_VERSION_LABEL
inline constexpr std::string_view kVersionLabel = EN_DLL_VERSION_LABEL;  // EN_VERSION_LABEL: "0.1.0-spike.1"
#else
inline constexpr std::string_view kVersionLabel = "dev";
#endif
#if EN_PROBE
inline constexpr bool kProbeBuild = true;
#else
inline constexpr bool kProbeBuild = false;
#endif
#ifdef EN_GAME_TALK
inline constexpr std::string_view kGameTalk = EN_GAME_TALK;  // a test build's debug.game_talk where the file says nothing
#else
inline constexpr std::string_view kGameTalk = "off";
#endif

// ---- Time: QPC, the snapshots' own clock ----
[[nodiscard]] std::uint64_t mono_ms() noexcept;   // since the machine's start, as the snapshots and the Marks
[[nodiscard]] std::uint64_t since_ms() noexcept;  // since T1's start (the log's t=)
[[nodiscard]] std::uint64_t mono_us() noexcept;   // the same clock in µs: a step's time (System › Performance)
void set_start() noexcept;

// ---- The log (logger.cpp): any thread pushes, T11 writes. Lines before Safety are kept and written once the
// logger starts, so a second copy never writes to the shared log (ARCH §3.2). ----
void log(const en::shell::Line& line, en::shell::LogLevel level = en::shell::LogLevel::Info) noexcept;
void set_log_level(en::shell::LogLevel level) noexcept;
// Starts T11 on `folder`\`name`.log (moved aside past 1 MiB, a test build's past 8, one older kept): eldennet in the
// game, dashboard off game.
bool start_logger(const std::wstring& folder, const wchar_t* name) noexcept;
// Whether T11 has something left to write: a line, a setting, a key or a profile's layer.
[[nodiscard]] bool logger_busy() noexcept;
[[nodiscard]] std::uint64_t log_dropped() noexcept;
// T6: the next line T11 wrote, for the pages' logs stream (System › Logs); false when none waits.
bool take_log_tail(en::shell::LogEntry& out) noexcept;
// T6: one entry for requests.log or replies.log beside the log (en-shell's callfiles.hpp; O240), for T11 to write; the
// first of a run moves the last run's file aside. Past kCallFileWaiting bytes waiting it is left out, and that is
// logged.
void post_call_entry(en::shell::CallFile file, std::string text) noexcept;
// T6, a forget: T11 deletes both files, the last run's too, in the game's names and the dashboard's.
void post_call_files_forget() noexcept;
// The PC's own date and time, as an entry's header gives them: 2026-12-24 21:04:05.123.
[[nodiscard]] std::string local_time_text();
// T1, before the core starts: where the pages' settings edits go (settings.toml), and whether `probe` is allowed there.
void set_settings_file(const std::wstring& path, bool probe_build) noexcept;
// T6: every edit the pages made this session, for T11 to write to settings.toml (an older batch not yet written goes).
void post_settings_write(std::vector<en::shell::SettingsEdit> edits) noexcept;
// T6: which of the config folder's files hold less than the pages show, for the pages to say: T11 could not write them
// (another program holds the file, it is read-only, the disk is full), keeps the change and tries again every
// kTryAgainMs until it is written or the game ends.
// While one waits, and up to `saved_ms` (since_ms, the last time one that had waited was written), the files read again
// are older than what is in use, and are not taken.
struct Unsaved {
  bool settings = false, providers = false, secrets = false;
  std::uint64_t saved_ms = 0;
};
[[nodiscard]] Unsaved unsaved() noexcept;
// One change of the AI pages to providers.toml or secrets.toml, for T11 to make on the file as it is then (read again,
// edited by en-llm's edit.hpp, written beside it and renamed over; secrets.toml with an access list for this user
// alone, ARCH §11.5). A key travels as a Secret and is never logged.
struct AiWrite {
  enum class File : std::uint8_t { Providers, Secrets };
  File file = File::Providers;
  en::llm::ProvidersEdit edit;            // Providers
  std::string name;                       // Secrets: the key's name
  std::optional<en::llm::Secret> key;     // Secrets: the key, or none to remove it
  static AiWrite providers(en::llm::ProvidersEdit edit);
  static AiWrite secret(std::string name, std::optional<en::llm::Secret> key);
};
// T1: the folder providers.toml and secrets.toml live in (%APPDATA%\EldenNet\config).
void set_ai_folder(const std::wstring& config) noexcept;
// T6: queued in order; T11 makes them in that order.
void post_ai_write(AiWrite write) noexcept;
// One of the profile editor's file changes (profiles.cpp; NPC §4.7's save path, C17): T11 writes a player's layer
// beside it and renames it over it, the previous version kept as <file>.bak; removes it (the file becomes the .bak); or
// reads the .bak back. Relative paths under the overrides folder alone, never a link out of it.
struct ProfileWrite {
  enum class Op : std::uint8_t { Write, Remove, ReadBak };
  Op op = Op::Write;
  std::wstring folder;  // the overrides folder
  std::string rel;      // "layers/persona-<id>.toml", "layers/character-<id>.toml" or "layers/card-<id>.toml"
  std::string text;     // Write: the file's new text
  std::uint64_t token = 0;
};
struct ProfileWritten {
  std::uint64_t token = 0;
  bool ok = false;
  std::string text;  // ReadBak: the .bak's text
};
// T6: false when eight wait already (C17's capacity: the command is answered busy).
bool post_profile_write(ProfileWrite& write) noexcept;
// T6: the next write T11 made; false when none waits.
bool take_profile_written(ProfileWritten& out) noexcept;
// The bug report the player saves in game (report.cpp; PAGES §4.6.8): T11 writes it into `folder` under `file`, or
// under the next free name of the day, never over another.
struct ReportWrite {
  std::wstring folder;
  std::string file;  // "eldennet-report-2026-11-25.txt"
  std::string text;
};
struct ReportWritten {
  std::string file;  // the name it took; empty: it could not be written
};
// T6: false while one waits.
bool post_report_write(ReportWrite write) noexcept;
// T6: the one T11 made; false when none waits.
bool take_report_written(ReportWritten& out) noexcept;
// T6: a folder of EldenNet's, for T11 to open in the PC's Explorer, a process of its own (none of the shell's own code comes
// into the game); false while one waits. And how it went, once: nothing while it is on its way. `below`: a folder in it.
bool post_folder(en::overlay::Folder which, std::wstring below = {});
std::optional<bool> take_folder_opened() noexcept;
// T6: every log in one .7z (logpack.cpp; O258), packed on a thread of its own: into memory for the browser (`browser`),
// which gets it with the answer, or beside the logs, whose folder it then opens. `grace` is the folder of GraceUI's own
// logs, or empty. False while one is under way.
struct Shell;
using LogsPacked = en::logs::Packed;
bool start_logs_pack(const Shell& s, std::wstring grace, bool browser) noexcept;
bool take_logs_packed(LogsPacked& out) noexcept;
// T11, with the calls' files at a forget: the archive that stands in `logs`, and one being made comes to nothing.
void forget_logs_pack(const std::wstring& logs) noexcept;

// ---- Paths and the process (platform.cpp) ----
struct Paths {
  std::wstring dll;       // the DLL's own file
  std::wstring dll_dir;   // its folder: gal\ lies beside it (ARCH §3.1)
  std::wstring gal;
  std::wstring data;      // %APPDATA%\EldenNet, or ELDENNET_APPDATA\EldenNet in development and tests
  bool data_overridden = false;
  std::wstring data_root;  // what `data` was made from (the launcher's --appdata for the watcher)
};
[[nodiscard]] Paths find_paths(HMODULE module);
// A text of Windows' as UTF-8; empty for one that is no valid UTF-16.
[[nodiscard]] std::string utf8_of(std::wstring_view w);
// A visible top-level window of this process (ARCH §3.2's WaitWindow).
[[nodiscard]] bool main_window() noexcept;
// The thread that owns that window (the game's main thread), or 0 (spike.10, WHY§289).
[[nodiscard]] DWORD main_window_thread() noexcept;
// The process's modules' file names, none where Windows gave no list however often it was asked: whoever looks for a
// module there must take that as no answer, never as its absence. And whether one is ours by its marker (another module
// exporting eldennet_instance_marker: R16's second copy).
[[nodiscard]] std::optional<std::vector<std::wstring>> module_names();
[[nodiscard]] std::size_t other_copies(HMODULE ours);
[[nodiscard]] std::wstring parent_name();
// The dashboard's program (O76; proposal 0014 §4), when the process is one: what its executable exports for us
// (offgame.hpp). Null in the game, and in every other program.
[[nodiscard]] en::proto::offgame::Host* off_game_host() noexcept;
bool start_process(const std::wstring& exe, std::wstring command_line);
// A folder of EldenNet's own in the PC's Explorer, Windows' own copy of it by its full path.
bool open_folder(const std::wstring& folder);

// ---- The watch block (block.cpp): the launcher's crash watcher and its dev console (O71, O90) ----
namespace block {
bool attach() noexcept;                // the launcher's block for this process, if any
bool start_watcher(const Paths& paths) noexcept;  // under another loader: eldennet-launcher.exe --watch <pid>
[[nodiscard]] bool attached() noexcept;
void install_filter() noexcept;        // once the game has started (WHY§172)
void state(en::proto::watch::InitState s) noexcept;
void ready_ms(std::uint32_t ms) noexcept;
void items(std::uint32_t resolved, std::uint32_t total, std::uint32_t passes) noexcept;
void counts(std::uint64_t snapshots, std::uint64_t faults, std::uint64_t tripped, std::uint32_t p99) noexcept;
void core(std::uint32_t phase, std::uint32_t level, std::uint32_t banner, std::uint32_t flags) noexcept;
void game_thread(std::uint32_t tid) noexcept;    // the game's own: its window's
void reader_thread(std::uint32_t tid) noexcept;  // T2, EldenNet's reader
void dashboard(std::uint32_t port, std::uint32_t tabs) noexcept;  // the browser view as GraceUI serves it (O76)
void init_thread(std::uint32_t tid) noexcept;
[[nodiscard]] en::proto::watch::Spike spike() noexcept;
[[nodiscard]] bool crash_requested() noexcept;
// The launcher's --read: what it asked (before it loaded us), and EldenNet's answer in the same field.
[[nodiscard]] en::proto::watch::ProbeRequest probe_request() noexcept;
void probe_answer(en::proto::watch::ProbeRequest answer) noexcept;
// The read round's plan as the launcher wrote it (watch.hpp's kPlan*); 0 with no block. The round reads it once.
[[nodiscard]] std::uint32_t probe_plan() noexcept;
// The job of a job file's round (plan kPlanJobFile), as the launcher named it; its id lies in the block. Empty with
// no block.
[[nodiscard]] en::proto::watch::Job probe_job() noexcept;
// What the round gathered, task by task, for the launcher's panel (watch.hpp's kGather*); nothing with no block.
void probe_gathered(std::uint32_t word) noexcept;
// A job of the trials (O268): whether a row of the game's own list stands changed at this look (watch.hpp's
// change_stamp), so that the launcher knows what a save it compares was written with. Nothing with no block.
void probe_change(bool stands, bool stopped) noexcept;
// The foes watch's moments (plan 19; O221, K264): the round says that a picture of the game's window is asked for
// (watch.hpp's kMoment*, and the round's own time); the launcher, outside the game, takes it or counts why not.
// Nothing with no block. And the launcher's counts of its pictures, for the round's report.
void probe_moment(std::uint32_t kind, std::uint64_t at_ms) noexcept;
struct Shots {
  bool read = false;  // a block is there
  std::uint32_t state = 0, taken = 0, rate = 0, cap = 0, away = 0, failed = 0, covered = 0, kib = 0;
  // K279: kept back for the system page, and the picture path's own cost (watch.hpp's shots_*).
  std::uint32_t system_page = 0, timed = 0, copy_most_us = 0, encode_most_us = 0;
  std::uint64_t copy_us = 0, encode_us = 0;
};
[[nodiscard]] Shots shots() noexcept;
// K279: a look of the round's and what it read (watch.hpp's kLook*), written before the look's moment, so that the
// launcher takes no picture under the main menu's system page; and the launcher's last picture's cost, for the
// moment's row. Nothing, and a count of nothing, with no block.
void probe_look(std::uint32_t looks, std::uint32_t bits) noexcept;
[[nodiscard]] en::proto::watch::ShotCost shot_cost() noexcept;
[[nodiscard]] bool shots_on() noexcept;  // the launcher takes pictures (its state says a copy)
// The Marks: the block's ring, or EldenNet's own with no block. The launcher's Pause stamps them until EldenNet's own
// Mark, a GraceUI hotkey on the same key, takes the ring over (watch.hpp's MarkSource).
[[nodiscard]] std::uint32_t marks() noexcept;
[[nodiscard]] std::uint64_t mark_ms(std::uint32_t n) noexcept;  // mark n (from 1), while the ring holds it
[[nodiscard]] en::proto::watch::MarkSource mark_source() noexcept;
// EldenNet's GraceUI Mark is registered: asks for the ring; true once it is EldenNet's (at once when nobody held the
// key; after the launcher's hand-over otherwise).
bool take_marks() noexcept;
// A Mark of EldenNet's own: its number, or 0 while the ring is not EldenNet's.
std::uint32_t add_own_mark(std::uint64_t at_ms) noexcept;
// What T1 last reported (kept with no block too).
[[nodiscard]] en::proto::watch::InitState init_state() noexcept;
struct Items {
  std::uint32_t resolved = 0;
  std::uint32_t total = 0;
  std::uint32_t passes = 0;
};
[[nodiscard]] Items items_seen() noexcept;
}  // namespace block

// ---- The task's channels (shell.cpp): C1 to C5, and the core thread ----
class Io;
struct OverlayLink;  // overlay.cpp: en-overlay's connection and what T6 last showed through it
struct ConfigAgain;  // below: settings.toml, providers.toml and secrets.toml as T10 read them again
struct AiFilesRead;  // ai.cpp: providers.toml, models.toml and secrets.toml as T1 read them, and the transport
struct ContentRead;  // conversation.cpp: the overrides folder and the realm, as T1 read them
struct VoicesRead;   // voice.cpp: the player's recordings as T10 read them
struct SamplesRead;  // samples.cpp: the samples out of the player's game, as T10 read what was kept
struct SamplesOut;   // samples.cpp: those to keep
struct OwnRead;      // own_voices.cpp: the player's own voice files, as T10 read or judged them
struct OwnWork;      // own_voices.cpp: what T10 is to write, to read and to judge
struct PutRead;      // voice_folder.cpp: what stands in a character's folder, or what is in a file there
struct PutWork;
struct ContentNext;  // watcher.cpp: the overrides folder read again on T10, made into the content's parts
struct SpikeState;   // spike.cpp: an S0 run's report, made by T1 at Safety in such a run
inline constexpr std::size_t kTalkAsks = 16;
struct Shell {
  // Off game (O76; proposal 0014 §4): the program that loaded EldenNet to serve its dashboard with the game closed;
  // null in the game. Set by T1 before any other thread starts.
  en::proto::offgame::Host* host = nullptr;
  std::optional<en::core::CoreInput::Browse> browse_asked;  // T6's: the saved character to show, for the core's next step
  en::shell::Settings settings;
  Paths paths;
  HMODULE module = nullptr;
  en::gal::NativeSys* sys = nullptr;
  en::gal::GalTask* task = nullptr;  // set once registered
  std::atomic<bool> task_set{false};
  Io* io = nullptr;
  en::proto::Latest<en::proto::RenderFeed> heads;  // the render feed again, for the present thread (Floating Text, O257)
  en::overlay::beside::Stand stand;  // the screen beside somebody, given its place by the reader's thread (0024 §4)
  HANDLE wake = nullptr;              // the core's one wake signal
  std::atomic<bool> anticheat{false};  // C14
  std::atomic<bool> ersc{false};
  en::shell::SpscRing<en::core::BootBanner, 4> banners;  // T1 → T6
  std::array<std::uint16_t, 4> game_version{};
  bool game_version_known = false;  // from the gate, or the fingerprint of a build the gate refused
  std::string_view region = "none";
  bool build_supported = false;     // gal/builds.toml knows the build (the gate passed)
  std::string build_key;            // ... and its key there ("2.7.2.0-ww"), which chooses the checks record (v0.4)
  bool settings_refused = false;    // settings.toml was refused at Settings: the defaults are in use
  bool logger_started = false;      // T11
  std::atomic<bool> watcher_started{false};  // T10, set by T1 once it is made
#if EN_PROBE
  // A read round has left (probe_read.cpp, plan 13): the game's window went, and the round's files are written.
  // From then on T10 only sleeps, and T11 closes the log once its ring is empty and only sleeps.
  std::atomic<bool> round_left{false};
#endif
  std::atomic<bool> recording{false};          // T6's recorder writes (debug.record_sessions)
  std::atomic<std::uint64_t> recorded{0};      // its lines
  bool no_reading = false;  // T6's: the task runs, and no reading of the game has stood for kWaitsLongMs
  // T6's: the recorder's state for Tools › Workshop (why it is on or off, its file, lines and bytes), kept by core_main
  // each wake; and Workshop's Record this session (recording.set), asked by the space for core_main's next look.
  en::proto::WorkshopRecording record;
  std::optional<bool> record_asked;
  std::atomic<OverlayLink*> overlay{nullptr};  // T1 publishes it once connected; T6 alone uses it after
  std::atomic<AiFilesRead*> ai_files{nullptr};  // T1 publishes it on the main path; T6 alone uses it after
  std::atomic<ContentRead*> content{nullptr};   // T1 publishes it on the main path; T6 takes it once
  // The overrides folder while the game runs (ARCH §11.6): what T1 read of it, which starts T10's watch; T10's signal;
  // T6 asks for one more read; and the newest made, T10 to T6, which holds it until no conversation is open.
  std::atomic<ContentRead*> watch_from{nullptr};
  HANDLE watch_wake = nullptr;
  std::atomic<bool> watch_ask{false};
  std::atomic<ContentNext*> content_next{nullptr};
  std::unique_ptr<ContentNext> content_waiting;  // T6's
  std::atomic<VoicesRead*> voices_next{nullptr};  // the voices folder's recordings, the newest alone, T10 to T6
  std::atomic<SamplesRead*> samples_next{nullptr};  // what its `game` folder kept, once, T10 to T6
  std::atomic<SamplesOut*> samples_out{nullptr};    // and what goes there, T6 to T10: the next waits until it is taken
  std::atomic<OwnRead*> own_next{nullptr};          // the same of its `custom` folder (O277)
  std::atomic<OwnWork*> own_work{nullptr};
  std::atomic<PutRead*> put_next{nullptr};          // and of what the player puts into a folder there by hand
  std::atomic<PutWork*> put_work{nullptr};
  // The config folder's files read again by T10 once a change in it has settled, the newest alone (ARCH §11.6): T6
  // takes what the player changed in them by hand.
  std::atomic<ConfigAgain*> config_next{nullptr};
  std::atomic<en::core::NameTables*> names{nullptr};  // T1 publishes it after discovery; T6 takes it once
  std::string content_notice;                    // T6's: the content's first problem in words, for one notice
  std::string content_said;                      // T6's: the last such notice's words, never said twice in a row
  en::proto::ContentView content_view;           // T6's: Content packs' projection, each load recorded (en-core's)
  std::atomic<SpikeState*> spike{nullptr};       // an S0 run's (spike.cpp); null in every other start
  // T6's: the pages' changes of a behaviour key (features.*, range.*; WHY§476), for the core after overlay_tick.
  std::vector<en::shell::SettingsEdit> behaviour_edits;
  // T6's: the model calls' record (en-core's calls.hpp; PAGES §4.6.2's Requests, Home's Model calls), 20 rows kept or
  // 200 with debug.panel; and Pause AI for this session (D15): what was asked, for the core's next step, and what the
  // core holds, for the DLL's own refusals. Never stored: every start has it off.
  en::core::CallRecord calls;
  // T6's: AI › Payloads (en-shell's payloads.hpp; O183 to O187): each kept row's requests as sent and answers as they
  // came, always, in memory alone; fed by ai_pump, emptied at a forget (shell.cpp), gone when the game closes.
  en::shell::Payloads payloads;
  std::optional<bool> pause_asked;
  bool ai_paused = false;
  // T6's: AI › Models and servers' "Write lines now" (the space's pools.prebake, PAGES §4.6.2), for the core's next
  // step.
  bool prebake_asked = false;
  // T6's: each step of the core, timed in µs (System › Performance's; en-gal's C13 histogram), T6 alone writing it.
  en::gal::Histogram core_us;
  // T6's: the memory pages' forgets the space took (memory.cpp), for the core after overlay_tick.
  std::vector<en::core::CoreInput::Forget> forgets_asked;
  std::vector<en::core::CoreInput::ChangeMemory> memory_changes_asked;  // one memory worded anew or taken away (O282)
  std::vector<en::core::Outputs::Forgot> forgets_ended;  // for the pages' answers (memory_requests)
  // T6's: the journey's pictures (en-overlay's pictures.hpp; S14.3.e, WHY§1129): the moments that asked a capture, each
  // journey's count against journey.pictures (the memory pages' read gives the store's), and the pictures GraceUI
  // took, for the core after overlay_tick, which records them.
  en::overlay::Pictures pictures;
  std::vector<en::core::CoreInput::Picture> pictures_taken;
  // T6's: the portraits of those without a body near (O243): the one waiting, and those taken, for the core likewise.
  en::overlay::Portraits portraits;
  std::vector<en::core::CoreInput::PortraitTaken> portraits_taken;
  // T6's: the core's gate and dormancy after its last step, and the own-initiative lines' requests the DLL let through
  // or refused for them (C4, widened to bark_live and bark_pool at v0.4; c4.hpp).
  bool gate_open = false;
  bool dormant = true;
  en::shell::BarkRequests bark_requests;
  // The words of the game's own talk and the flags its script asks about (O267; game_lines.cpp): T6 asks, the game's
  // thread answers, one ask at a time. Never in a snapshot, which is recorded.
  en::shell::SpscRing<en::proto::TalkAsk, kTalkAsks> talk_asks;
  en::shell::SpscRing<en::proto::TalkTold, 32> talk_tolds;
  // Likewise a merchant's goods (O285; wares.cpp).
  en::shell::SpscRing<en::proto::WaresAsk, 4> wares_asks;
  en::shell::SpscRing<en::proto::WaresTold, 16> wares_tolds;
};
// The one Shell, made on T1 (never destroyed), or null before.
[[nodiscard]] Shell* shell() noexcept;
Shell& make_shell();

// The task's IO over C1 to C5 (TaskIo), made on T1.
Io* make_io(Shell& s);
en::gal::TaskIo& task_io(Io& io) noexcept;
bool start_core(Shell& s) noexcept;     // T6
bool start_watcher_thread(Shell& s) noexcept;  // T10
void push_banner(Shell& s, en::core::BannerReason reason, std::string_view detail) noexcept;

// ---- The spoken voices (voice.cpp; en-voice; O260) ----
[[nodiscard]] std::wstring voices_folder(const Shell& s);
// T10: the player's recordings, read whole; `last` is what stood in their folder then, and nothing is read while it does.
void read_voices(Shell& s, std::wstring& last) noexcept;
void read_samples(Shell& s) noexcept;   // T10, once: the samples kept out of the player's game (samples.cpp)
void write_samples(Shell& s) noexcept;  // T10: the new ones
void read_own(Shell& s) noexcept;       // T10, once: the list of the player's own voice files (own_voices.cpp)
void work_own(Shell& s) noexcept;       // T10: writes, reads and judges them
void work_put(Shell& s) noexcept;       // T10: what the player puts into a character's folder by hand (voice_folder.cpp)
// T6: one of the `voice.*` settings changed; false when it is refused.
bool voice_change(Shell& s, const en::shell::SettingsEdit& e) noexcept;
// T6: the core's orders, in the step that gave them; and a core that is gone, with every voice of its own.
void voice_orders(Shell& s, const en::core::Core& core, const std::vector<en::proto::SpeechOrder>& orders) noexcept;
void voice_core_gone(Shell& s) noexcept;
// T6, each wake: what the server and the mixer have done since, for the core when it changed, or null.
[[nodiscard]] const en::proto::SpeechNow* voice_tick(Shell& s, en::core::Core& core,
                                                     const en::proto::WorldSnapshot* latest, std::uint64_t now) noexcept;
void voice_try(Shell& s, const en::overlay::VoiceTry& what) noexcept;  // T6: Try it, and Say it
[[nodiscard]] const en::overlay::VoiceFacts* voice_facts(Shell& s) noexcept;  // T6: that page's
// T6: Voice › Voice samples: what it shows, and what the player asked for there.
[[nodiscard]] const en::overlay::SampleFacts* voice_samples(Shell& s) noexcept;
void voice_samples_asked(Shell& s, en::overlay::Space& space) noexcept;
// T6, for the log: whether an answer of this persona is asked for aloud, and if not, why.
[[nodiscard]] const char* voice_word(Shell& s, std::string_view persona) noexcept;
[[nodiscard]] std::string voice_own_host(Shell& s) noexcept;  // T6: the speech server's, never in a report

// ---- GraceUI (overlay.cpp; en-overlay): the connect on T1, then each wake of T6 ----
// Connect or ConnectB (ARCH §3.2): find GraceUI, connect, and, connected, publish the link for T6. One log line; a
// failed connect leaves EldenNet headless (ARCH §10.3). `banner_path`: ConnectB, after a refused gate or anti-cheat.
void connect_overlay(Shell& s, bool banner_path) noexcept;
// T6, after each step: the banner and the badge as notices, the world-state claims, the Mark's hotkey and its
// presses, the F11 view, and what the player did on the conversation's surfaces (the talk key, Tab, the box's input),
// appended to `ui` for the core. `latest` is the newest snapshot the core judged, or null before the first.
void overlay_tick(Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* latest, std::uint64_t tripped,
                  std::uint64_t now, std::vector<en::proto::UiEvent>& ui) noexcept;
// T6, after the core took those events: the newest model drawn by the conversation's surfaces and the own-initiative
// lines' (with the newest render feed for the labels, or null, and whether the camera group reads in the newest
// snapshot), and the events that raised (PageShown, Close, BarkShown, BarkDropped) for the core; nothing without
// GraceUI. Each line's BarkShown and BarkDropped is logged by its id, its surface and its reason, never its text.
// The browser view's port and tabs, for the launcher's block, or, with the game closed, for the program (O76): T6, at
// most once a second.
void overlay_served(Shell& s, std::uint64_t now) noexcept;
// T6: what EldenNet's own work costs this session (System › Performance, and the log's `cost`).
[[nodiscard]] en::proto::PerfView perf_view(const Shell& s, const en::core::Core& core) noexcept;
// The dashboard's end with the game closed: what the pages changed handed to T11, then GraceUI's server stopped, its
// port free. No command comes after it. T6, once.
void overlay_stop(Shell& s, std::uint64_t now) noexcept;
std::vector<en::proto::UiEvent> overlay_show(Shell& s, const en::proto::UiModel& model, std::uint64_t now,
                                             const en::proto::RenderFeed* feed, bool camera_up) noexcept;
// T6, after each step of the core, before its store requests go (S14.3.e; WHY§1129): a capture of the frame asked for
// each moment the Journey draws (pictures.hpp's rules), against the newest snapshot's play time (none without a
// player: none asked), dropped when GraceUI answers anything but ok (busy included: a later frame would stand for it);
// and a journey's forget deleting its pictures by `j<journey>.`, once the store has done it (`forgot`). Nothing is
// asked without GraceUI's pictures. Logged as counts and statuses alone, never a key.
// A sighting or a stage change asks one only for the step its stage's Journey lines stand at it (stage_line).
// A moment's character is framed by a crop of its box (pictures.hpp's crop_of, from the core's framing and the
// display's aspect), the whole frame where any of them is missing; each capture asked is logged with whether it was
// cropped.
void overlay_pictures(Shell& s, const en::core::Core& core, const std::vector<en::proto::DbRequest>& db,
                      const std::vector<en::core::Outputs::Forgot>& forgot,
                      std::optional<std::uint64_t> play_ms) noexcept;
// T6: GraceUI's wait handle for EldenNet's events (ABI 1.5), or null before the connect or without it.
[[nodiscard]] HANDLE overlay_wake(Shell& s) noexcept;
// T6: one of the core's changes, by its words (static ones: an enum's name), for the view's list.
void overlay_change(const char* what, const char* to, std::uint64_t at_ms) noexcept;
// T6: one of Augur's events of the step, for the view's list, as Augur's words write it (no name, no handle).
void overlay_event(const en::augur::Event& ev) noexcept;
// T6: how many of Augur's events the view's list has taken, for the status line.
std::uint64_t overlay_events_seen() noexcept;

// ---- Tools › Workshop (workshop.cpp; PAGES §4.6.8, SP8): T6's keeping while Developer views are on ----
// T6, from ai_submit: a chat request about to be sent (the conversation's or the profile editor's).
void workshop_sent(Shell& s, const en::proto::LlmRequest& request, en::proto::CallPurpose purpose) noexcept;
// T6, from ai_pump: an event of the model client's for one of those requests.
void workshop_llm(Shell& s, const en::proto::LlmEvent& event) noexcept;
// T6, after each step of the core: its events, for Workshop's stream.
void workshop_events(Shell& s, const std::vector<en::augur::Event>& events) noexcept;
// T6, once the core took a forget: the newest exchange, gone.
void workshop_forget(Shell& s) noexcept;
// T6, each wake before the space's step: Workshop's facts, or null while Developer views are off (the keeping emptied
// the moment they go off); the world view, the known sets and the kinds built while watched, at most once a second.
const en::proto::WorkshopView* workshop_tick(Shell& s, const en::core::Core& core,
                                             const en::proto::WorldSnapshot* latest, en::overlay::Space& space,
                                             std::uint64_t now) noexcept;

// ---- Tools › Bug report (report.cpp; PAGES §4.6.8) ----
// T6, each wake before the space's step: today's date and what the DLL keeps out of a report.
void report_facts(Shell& s, const en::core::Core& core, en::overlay::SpaceFacts& facts) noexcept;
// T6, each wake after it: a report the player saved handed to T11, and T11's answer to the space.
// `grace_logs`: the folder of GraceUI's logs, for the archive of all of them.
void report_tick(const Shell& s, en::overlay::Space& space, const std::wstring& grace_logs) noexcept;

// The game's own executable as UTF-8, which every reader is asked to open first: this process's, or the one that the
// dashboard was started for. Empty when it isn't known, or no UTF-8 can write it.
[[nodiscard]] std::string game_path(const Shell& s);
// The same, for the reader that is asked beside the game; in a probe build the invented game of a test, if there is one
// (ELDENNET_TEST_RECORDINGS; recordings.cpp).
[[nodiscard]] std::string reader_game(const Shell& s);

// ---- Tools › Devkit (devkit.cpp; proposal 0013 §13): the devkit's reader, for the dashboard with the game closed ----
// T6, each wake before the space's step: the reader started, asked or ended as the page and the player's agreement say
// (en-shell's devkit.hpp), and its facts; null in the game, where it never runs.
const en::overlay::DevkitFacts* devkit_tick(Shell& s, en::overlay::Space& space, std::uint64_t now) noexcept;
// T6, once, at the dashboard's end: the reader ended.
void devkit_stop(std::uint64_t now) noexcept;
// Game map: the tiles the views asked for in this tick's step, asked of the reader; and those it has drawn, answered.
void devkit_tiles(en::overlay::Space& space, en::overlay::Overlay& overlay, std::uint64_t now) noexcept;

// ---- The config folder while the game runs (ARCH §11.6) ----
// Its files as they were at `at_ms`; none for a file that is not there, or could not be read then.
struct ConfigAgain {
  std::uint64_t at_ms = 0;
  std::optional<std::string> settings;
  std::optional<std::string> providers;
  std::optional<en::llm::Secret> secrets;
};
// T6: providers.toml and secrets.toml changed by hand, taken at once and used from the next request; the last good ones
// stay in use for a text that is refused, which the pages say. A reading older than the pages' own last write is passed
// over: that write brings another.
void ai_files_again(ConfigAgain& again, Shell& s) noexcept;

// ---- The AI pages (ai.cpp; PAGES §4.6.2) ----
// T1, on the main path after Safety: providers.toml and secrets.toml from the config folder, models.toml from the
// DLL's content\eldenring, settings.toml's text (its budget), and the WinHTTP transport, handed to T6.
void read_ai_files(Shell& s, const std::optional<std::string>& settings_text) noexcept;
// T6, each wake before the space's step: the handle's events taken, the runs advanced, the AI pages' facts (null
// until T1 has read the files, and on the banner path).
const en::overlay::AiFacts* ai_tick(Shell& s, bool gate_open, en::overlay::Space& space) noexcept;
// T6, each wake and each step of the core's: whether the handle may send (C15; may_call). A step that opens the gate
// may ask the model in the same step, so the handle hears of it before the request does (WHY§1823).
void ai_gate(Shell& s, bool allowed) noexcept;
// T6, each wake: the handle's gate, its events taken, the self-test's and the model list's runs advanced, and
// the conversation's events (its ids from en-core's kConversationRequests) appended to `conversation` for the core.
void ai_pump(Shell& s, bool allowed, std::vector<en::proto::LlmEvent>& conversation) noexcept;
// T6: a request of the core's to the handle (made at the first that needs it); false if it was not accepted (the
// core's own timers then end the reply). Logged by its id and the answer alone.
bool ai_submit(Shell& s, en::proto::LlmRequest request) noexcept;
void ai_cancel(Shell& s, en::proto::RequestId id) noexcept;
// T6: the provider a slot's first model is on (a slot that borrows, its lender's), or empty with none: the draft
// helper's, which its button names (NPC §4.7).
[[nodiscard]] std::string ai_slot_provider(Shell& s, std::string_view slot) noexcept;
// T6: the model client's health as the core's ladder reads it (L3 and L4 need the dialogue slot usable).
[[nodiscard]] en::proto::NetHealth ai_health(Shell& s) noexcept;
// T6: a change of the space's `ai.where` or a job's model (`slots.<slot>.model`), made and written to providers.toml.
void ai_change(Shell& s, en::overlay::Space& space, en::overlay::Space::Change& change) noexcept;
// T6: a request the space took (selftest.run, models.list, providers.add, providers.remove, providers.key, and
// ai.pause, handed to ai_pause); a key's value is taken out of the request and the request's copy overwritten. While AI
// is paused the self-test and the model list are refused (logged; the space refuses them first, in en-proto's
// kAiPausedSelfTest and kAiPausedModelList).
void ai_request(Shell& s, en::overlay::AiRequest& request) noexcept;
// T6: a text for Tools › Workshop with each configured key's value (a provider's key, a secret header's value) and
// anything shaped like a key (en-llm's redact_credentials) replaced; its spaces and line breaks kept.
[[nodiscard]] std::string ai_redact(Shell& s, std::string_view text) noexcept;
// T6: a text for AI › Payloads with each configured key's value replaced by en-proto's kKeyMask, and nothing else
// changed: a payload is shown as it was sent and as it came (O183), the Tarnished's name included.
[[nodiscard]] std::string ai_mask_keys(Shell& s, std::string_view text) noexcept;
// T6: the hosts of the providers' base addresses that no preset EldenNet ships names, this PC's own aside: the player's
// own servers, which a bug report never holds (PV5).
[[nodiscard]] std::vector<std::string> ai_own_hosts(Shell& s) noexcept;

// ---- Pause AI and the model calls' record (ai.cpp; PAGES §4.6.1, §4.6.2; D15, D18): what the pages bind ----
// T6: Pause AI for this session, as the space's `ai.pause` with {"on": bool} asks: the core takes it in the same wake
// (shell.cpp, after overlay_tick): on, the ladder stands at L2 for the reason "AI paused", every model call EldenNet
// would start is refused before it leaves (the core's requests, a draft, the self-test, the model list), and a
// self-test or model list running is stopped; off, the ladder climbs back to what the rest of the state gives.
void ai_pause(Shell& s, bool on) noexcept;
// T6: whether AI is paused now, as the core holds it (State::ai_paused): the space's `status.ai_paused`.
[[nodiscard]] bool ai_paused(const Shell& s) noexcept;
// Whether a model may be called: the core's gate is open; or the game is closed, where nothing but the player's own
// press sends a call (the self-test, the model list, a profile's draft) and there is no session to keep apart.
[[nodiscard]] inline bool may_call(const Shell& s, const en::core::Core& core) noexcept {
  return s.host != nullptr || core.state().gate_open;
}
// T6: the model calls' record and the session's usage (en-proto's calls.hpp): the space's `calls` and `usage`.
[[nodiscard]] const en::proto::CallsView& ai_calls(const Shell& s) noexcept;
// T6: the kept rows' payloads (en-proto's payloads.hpp), joined to the record as it stands now: the space's
// `payloads` and `payload/<row>`.
[[nodiscard]] const en::proto::PayloadsView& ai_payloads(Shell& s) noexcept;
// T6: the lines among the record's rows and the session's lines summed up (en-proto's traces.hpp): `traces`.
[[nodiscard]] const en::proto::TracesView& ai_traces(const Shell& s) noexcept;
// T6, once the core took a pause: the flag kept for the refusals, the self-test and the model list stopped when it
// turned on, one log line (`ai_pause on=… changed=… selftest_stopped=… list_stopped=…`).
void ai_pause_taken(Shell& s, bool on) noexcept;
// T6 at its start: the tests' switch, ELDENNET_TEST_PAUSE=on in the environment, which a probe build alone takes (the
// release DLL logs that it was asked and refuses): AI paused from the start.
void ai_test_pause(Shell& s) noexcept;

// ---- The conversation (conversation.cpp; WHY§364, part C) ----
struct ContentRead {
  std::vector<en::core::ContentFile> overrides;
  bool folder = false;         // the overrides folder exists
  std::uint32_t refused = 0;   // its files left out: too large, too deep, unreadable, or past the count
  std::vector<en::core::ContentError> left_out;  // the first of them, by relative path, in fixed words (Content packs)
  en::core::Realm realm = en::core::Realm::Game;
};
struct ContentNext {
  en::core::ContentAgain again;
  en::core::LastLoaded last;  // the versions of the player's own files these parts hold, for T6's loads after a write
  std::vector<en::core::ContentError> left_out;
  std::uint64_t read_at = 0;  // when the folder was looked at (since_ms)
  en::core::Realm realm = en::core::Realm::Game;
};
// T1, on the main path: the overrides folder (%APPDATA%\EldenNet\overrides\) and the realm (the game's, or the
// tests' Eval in a probe build alone), handed to T6, and to T10, which watches the folder from then on.
void read_content(Shell& s) noexcept;
[[nodiscard]] std::wstring overrides_folder(const Shell& s);  // empty without a data folder
// T1 and T10: the folder's files into `out`, those past the limits named in it.
void read_overrides(const Shell& s, ContentRead& out);
// T6, each wake: the content loaded into the core once T1 has read it, and the folder's changes since, as T10 made
// them, taken while no conversation is open; true on a wake that took any.
bool content_tick(Shell& s, en::core::Core& core) noexcept;
// T6, after each step of the core: its requests submitted, its cancels made, its commits and its ending logged as
// words and numbers.
void conversation_out(Shell& s, const en::core::Core& core, en::core::Outputs& out) noexcept;

// ---- The game's own lines for the talk at hand (game_lines.cpp; O267) ----
// T6, after each step of the core: what it wants to know of the talk; asked for once, whenever it changes.
void lines_want(Shell& s, const std::optional<en::core::TalkWant>& want) noexcept;
// T6, each wake, with the newest snapshot or none: the reader of the game's talk scripts beside the game while
// debug.game_talk is on and the Tarnished in the world, and the answer, for the core, once it is there.
[[nodiscard]] std::optional<en::core::CoreInput::GameLines> lines_tick(Shell& s, const en::core::Core& core,
                                                                       const en::proto::WorldSnapshot* snapshot,
                                                                       std::uint64_t now) noexcept;
// Likewise what the list of the person at hand holds (O285), while features.offers or features.game_answers is on.
void rows_want(Shell& s, const std::optional<en::proto::ChrHandle>& body) noexcept;
[[nodiscard]] std::optional<en::core::CoreInput::Rows> rows_tick(Shell& s, const en::core::Core& core,
                                                                 const en::proto::WorldSnapshot* snapshot,
                                                                 std::uint64_t now) noexcept;
// And, after it, which list or question of theirs waits for an answer on the game's screen (O286), when that is another
// than at the last call, or more is known of it; nobody's once none does.
[[nodiscard]] std::optional<en::core::CoreInput::Question> question_news() noexcept;

// And the answer that the Tarnished's own words gave, lit and chosen in the game's window by single taps of its keys,
// which GraceUI gives the game (line_taps.cpp; only with EN_ANSWERS). All of T6: what the core asks for and the chat box
// that it shows, after each of its steps; each wake, after overlay_tick and with the newest snapshot or none, a step of it, and how it ended, for the
// core; and a tap's end as GraceUI tells it (GRACEUI_TAP_END_*).
void answer_want(const std::optional<en::core::ChosenAnswer>& answer, const en::proto::ChatBox& chat) noexcept;
[[nodiscard]] std::optional<en::core::CoreInput::Chosen> answer_tick(Shell& s, const en::core::Core& core,
                                                                     const en::proto::WorldSnapshot* snapshot,
                                                                     std::uint64_t now) noexcept;
void answer_over(std::uint64_t ticket, std::uint32_t end) noexcept;
[[nodiscard]] bool answer_busy() noexcept;  // one is asked for, or on its way
// Likewise the game's own talk with somebody, opened by one tap of its talk key: what the core asks for and the screens it
// shows, after each of its steps, and each wake a step of it, with how it ended.
void open_want(const std::optional<en::core::OpenTalk>& talk, const en::proto::UiModel& ui) noexcept;
[[nodiscard]] std::optional<en::core::CoreInput::TalkOpened> open_tick(Shell& s, const en::core::Core& core,
                                                                       const en::proto::WorldSnapshot* snapshot,
                                                                       std::uint64_t now) noexcept;
// And one good bought, or one piece of a thing of theirs sold, on the game's own page (goods_taps.cpp; goods_deal.hpp),
// with a switch of its own: the core's order, once; each wake a step of it, with how it ended, always told; and a tap's
// end, true where that tap was one of these.
void goods_want(const std::optional<en::core::BuyGood>& good) noexcept;
[[nodiscard]] std::optional<en::core::CoreInput::BuyOver> goods_tick(Shell& s, const en::core::Core& core,
                                                                     const en::proto::WorldSnapshot* snapshot,
                                                                     std::uint64_t now) noexcept;
[[nodiscard]] bool goods_over(std::uint64_t ticket, std::uint32_t end) noexcept;
// Asked of GraceUI (overlay.cpp): one tap (GRACEUI_TAP_*, a Windows virtual key) and its answer, GRACEUI_TAP_* too or
// kNoTaps where GraceUI takes none of ours; the player's input held back from the game for a moment, and its answer; and
// whether the chat box, or the screen of a merchant's goods, holds the player's keyboard and pad, and the mouse as well.
inline constexpr std::uint32_t kNoTaps = 0xFFFF'FFFFu;
struct TapSaid {
  std::uint32_t answer = kNoTaps;
  std::uint64_t ticket = 0;
};
[[nodiscard]] TapSaid overlay_tap(const Shell& s, std::uint32_t action, std::uint32_t key,
                                  bool on_goods = false) noexcept;
[[nodiscard]] std::uint32_t overlay_hold_back(const Shell& s) noexcept;
struct Holds {
  bool keys = false;  // and the pad
  bool all = false;   // and the mouse
  bool turns = false;  // the mouse is the game's for a while, to turn the camera under our box
};
[[nodiscard]] Holds overlay_holds(const Shell& s) noexcept;

// The goods behind an entry of that list, while it holds; of the first that leads to any without one. For no log.
[[nodiscard]] std::optional<en::shell::ShopRows> rows_shop(std::optional<std::int64_t> entry = std::nullopt) noexcept;
// Whether that entry, or any without one, opens the page on which the player sells, while it holds.
[[nodiscard]] bool rows_sell(std::optional<std::int64_t> entry = std::nullopt) noexcept;

// The devkit's reader beside the game, which these two keep, for the pictures of a merchant's goods; null while none is.
[[nodiscard]] en::shell::TalkScripts* talk_reader() noexcept;

// ---- A merchant's goods, to look at (wares.cpp; O285, proposal 0024 §6) ----
// All of T6. A shop is opened by the two numbers that the game's own script would open it with: the first on the list of
// the person at hand, whose goods are read from then on, or the one whose goods the player asked to see, which is shown
// too (PersonMenu::open). It is closed when that list goes. It only shows. Where the one at hand buys from the player, the
// player's own goods are read ahead likewise, and stand in the shop's place when they asked to see them (own_goods.hpp).
void wares_turn(std::string_view tab) noexcept;  // to another of its tabs
void wares_pressed(std::uint32_t ware) noexcept;  // "Buy" or "Sell" on one of them
// What is new for the screen beside them: the pictures first (none in it: take those before away), then the grid's body
// ("": there is none any more).
struct WaresNew {
  std::optional<en::shell::WareSheet> sheet;
  std::optional<std::string> body;
  // What the shop has, and what of the player's own may be sold for them, for the core (for_sale.hpp).
  std::optional<std::vector<en::core::WareNow>> wares, own_wares;
};
// Each wake, after rows_tick, with the newest snapshot or none, out of the world the shop is closed; and the person at
// hand as the core last had them for the screens, or none.
[[nodiscard]] WaresNew wares_tick(Shell& s, const en::proto::WorldSnapshot* snapshot, const en::proto::PersonMenu* person,
                                  std::uint64_t now) noexcept;
// How long T6 may wait for its next step: 100 ms, and 10 while pictures of theirs are on their way to the screen.
[[nodiscard]] unsigned long wares_wait() noexcept;
// For one that the core asks to buy or to sell (goods_taps.cpp): what it is, by what we last had for sale; the player's
// own list kept being read while one of theirs is sold, though their goods are on no screen, and begun anew when
// `again`; and the newest of it, with the time at which its reading began, or null as long as there is none.
[[nodiscard]] std::optional<en::shell::GoodsDeal::What> ware_of(const en::core::BuyGood& good) noexcept;
void own_keep(bool keep, bool again) noexcept;
struct OwnListRead {
  std::vector<en::proto::OwnThing> things;
  std::uint64_t begun_ms = 0;
};
[[nodiscard]] const OwnListRead* own_read() noexcept;
// And that given to the screen (overlay.cpp), before the model that shows it.
void overlay_goods(Shell& s, WaresNew news) noexcept;

#if EN_HAND
// ---- The game's own lines hidden while EldenNet says them (hand.cpp; O267): in no package before the owner's yes ----
// T6, after each step of the core: the lines to hide now, the whole list.
void hand_want(const std::vector<en::core::Hush>& lines) noexcept;
// T6, each wake: the list goes to the reading thread, and what is hidden in truth to the core, when it changes.
[[nodiscard]] std::optional<en::core::HushNow> hand_tick(const Shell& s, const en::core::Core& core,
                                                         const en::proto::WorldSnapshot* snapshot,
                                                         std::uint64_t now) noexcept;
// The reading thread, at the end of each of its steps.
void hand_step(const en::proto::GameThread& gt, en::gal::ErBackend& backend, std::uint64_t now_us) noexcept;
#endif

#if EN_HAND_TURN
// ---- The person one talks with turned to the player (turned.cpp; O261): in a build that has the file for it ----
// T6, after each step of the core: whom it names now, or nobody.
void turn_want(const en::core::TurnOrder& order) noexcept;
// T6, each wake: the order goes to the reading thread with where the player stands, and the log hears how turns went.
void turn_tick(const Shell& s, const en::core::Core& core, const en::proto::WorldSnapshot* snapshot) noexcept;
// The reading thread, at the end of each of its steps.
void turn_step(const en::proto::GameThread& gt, en::gal::ErBackend& backend, std::uint64_t now_us) noexcept;
#endif

// ---- The recordings of the game's people (recordings.cpp; en-shell's recordings.hpp; O270) ----
// T6 alone: who has some, what each says and the sound of one, asked for in the background. With the game closed too,
// of the game the dashboard was started for.
[[nodiscard]] en::shell::Recordings& recordings(const Shell& s);
// Each wake, once everybody who asks has asked. While somebody is spoken to, or there is danger, only what somebody
// waits for is asked.
void recordings_tick(const Shell& s, const en::core::Core& core, std::uint64_t now) noexcept;
void recordings_stop(std::uint64_t now) noexcept;  // the dashboard ends
// How long T6 may wait for its next step: 100 ms, and 10 while a file of the player's goes over in pieces.
[[nodiscard]] unsigned long recordings_wait() noexcept;

// ---- The store (store.cpp; ARCH §1.2's T9, §1.3's C8; MEM §8.2, §8.6) ----
// T6 at its start: T9 started on <data>\saves (kept for the process, R14), and the account looked for (store_account).
void store_start(Shell& s, std::vector<en::core::CoreInput>& to_core) noexcept;
// T6, at its start and at each PlaythroughReady: MEM §8.2's account, for the core when it changed (never logged).
void store_account(Shell& s, std::vector<en::core::CoreInput>& to_core) noexcept;
// T6, each wake: T9's answers in order, each logged by its kind and numbers, for the core.
void store_poll(Shell& s, std::vector<en::proto::DbResult>& out) noexcept;
// T6, after each step: the core's requests (Outputs::db) through the spill ring; `requests` is emptied.
void store_send(Shell& s, std::vector<en::proto::DbRequest>& requests) noexcept;
// T6, each wake: the spill ring drained into C8, and its state for the core when it changed.
[[nodiscard]] std::optional<en::core::CoreInput::StoreBacklog> store_backlog(Shell& s) noexcept;
// T6, off game: the account the core was told (0: none), and whether every request sent has been answered or taken.
[[nodiscard]] std::uint64_t store_account_id() noexcept;
[[nodiscard]] bool store_idle() noexcept;
// T6, every 10 s: the store's counts in one log line.
void store_status() noexcept;

// ---- The memory pages (memory.cpp; S12.2.a, S12.2.b; PAGES §4.6.1, §4.6.4, §4.6.5) ----
// The game's file version as the banner and the log say it, or "unknown".
[[nodiscard]] std::string build_word(const Shell& s);
// T6, each wake before the space's step: the pages' facts from the core, and the store read again when due.
void memory_tick(Shell& s, en::core::Core& core, std::uint64_t now,
                 std::optional<std::int64_t> play_time) noexcept;
// T6, off game, each wake: the account's saved characters asked of the store once, and the one played last asked of the
// core (Shell::browse_asked) when the list is here, or the next when it does not open (proposal 0014 §6).
void saved_tick(Shell& s, const en::core::Core& core) noexcept;
// T6: one of T9's answers to the pages' own queries (kPageSeq up), taken into the facts; false for the core's.
bool memory_result(Shell& s, const en::core::Core& core, en::proto::DbResult& r) noexcept;
// T6, after the space's step: how its last forgets ended (Shell::forgets_ended), the new ones for the core
// (Shell::forgets_asked), and its transcripts for T9.
void memory_requests(Shell& s, en::overlay::Space& space) noexcept;
// T6: the pages' facts, or null before the first tick.
[[nodiscard]] const en::overlay::MemoryFacts* memory_facts() noexcept;
// T6: the saved characters off game; null in the game.
[[nodiscard]] const en::overlay::SavedFacts* saved_facts(const Shell& s) noexcept;
// A stage's Journey lines as the content gives them (S14.3.d; K72), for the graph and the pictures; none for a persona
// or a stage the content does not hold, or a stage with neither its line nor its fell line.
[[nodiscard]] std::optional<en::overlay::StageLine> stage_line(const en::core::Core& core, std::string_view persona,
                                                               std::string_view stage);

// ---- The profile editor (profiles.cpp; S7.2.b, NPC §4.7) ----
// The draft helper's request ids, below the conversation's (en-core's kConversationRequests): ai_pump hands their
// events to profiles_llm_event.
inline constexpr en::proto::RequestId kDraftRequests = en::proto::RequestId{1} << 44;
// T6, once the content is loaded (content_tick): the files it was loaded from, the shipped pack's then the overrides
// folder's, and the realm, kept for the editor's checks and the loads after a write.
// `last`: the versions of the player's own files in use, where some are not as the files stand now.
void profiles_loaded(Shell& s, const en::core::Core& core, std::vector<en::core::ContentFile> files,
                     en::core::Realm realm, std::optional<en::core::LastLoaded> last = std::nullopt) noexcept;
// T6: how a read of the folder made at `read_at` stands to the files in use. Wait: a write of the editor's or its load
// is on its way. Older: made before the editor's last write was taken, so the folder is to be read once more.
enum class FolderRead : std::uint8_t { Wait, Older, Same, New };
[[nodiscard]] FolderRead profiles_standing(const std::vector<en::core::ContentFile>& files, std::uint64_t read_at) noexcept;
// T6, each wake before the space's step: the Characters pages' facts (null before the content is loaded).
const en::overlay::CharacterFacts* profiles_facts(Shell& s, const en::core::Core& core, bool gate_open) noexcept;
// Characters › NPC types' facts, from the loaded content's types and named characters and the player's `[allow]`; null
// before the content is loaded. Call it after profiles_facts, whose rows name the characters.
const en::overlay::TypeFacts* types_facts(const en::core::Core& core) noexcept;
// T6: a command of the editor's the space took: made (a check answered at once, a write or a draft later).
void profiles_request(Shell& s, const en::core::Core& core, en::overlay::Space& space,
                      en::overlay::ProfileRequest request) noexcept;
// T6 (ai_pump): an event of a draft's request.
void profiles_llm_event(Shell& s, en::proto::LlmEvent event) noexcept;
// T6, each wake after the overlay's: T11's writes answered, a draft whose page was left cancelled, and the content
// loaded again after a write once no conversation is open.
void profiles_tick(Shell& s, en::core::Core& core) noexcept;
// T6: EldenNet's space (overlay.cpp's), or null before its first wake.
[[nodiscard]] en::overlay::Space* overlay_space() noexcept;

// ---- The S0 runs (spike.cpp; DESIGN §16.1's S0-A to S0-D, roadmap S10.1.b) ----
// The report of an S0 run, eldennet-spike.json in the run's folder (en_shell's spikerun.hpp), and what T1 measures for
// it. Each does nothing outside an S0 run whose folder the launcher named.
// T1 at Safety: the run's folder (ELDENNET_SPIKE_DIR, only the launcher's folder for this spike in our spikes folder).
void spike_begin(Shell& s) noexcept;
// T1 after Discover: its counts and the build's table as it checked it; `d` null when gal/'s files were refused.
void spike_discovered(Shell& s, const en::gal::Discovery* d, std::uint32_t passes) noexcept;
// T1, S0-D in a probe build, before the reader or where the start stops short of it: guarded copies forced to fault,
// by each copy primitive (the SEH copy at a page of our own with no access, ReadProcessMemory at the null page).
void spike_trial(Shell& s) noexcept;
// T1, S0-D in a probe build, before the reader: the group the reader's faults are injected into (settings.toml's,
// else the first optional group this start reads).
void spike_inject(Shell& s, const en::gal::Discovery& d) noexcept;
// T1 at the reader's first reading.
void spike_reading(Shell& s) noexcept;
// T1 at its terminal state, before it publishes it: the table checked again, then the report written.
void spike_stopped(Shell& s, en::proto::watch::InitState state, std::optional<en::core::BannerReason> banner,
                   en::shell::SpikeWaits waits) noexcept;
// T6, every 10 s once T1 has stopped: the reader's counts, and the report again.
void spike_tick(Shell& s, std::uint64_t tripped) noexcept;

// ---- T1 (boot.cpp) and the read-only round (probe_read.cpp) ----
unsigned long init_main(void* module) noexcept;
// The read-only round (probe_read.cpp; Lodestar's step L5): on T1 after Connect, in a probe build with
// `probe = { round = "read" }`. It calls nothing of the game and registers nothing; T1 stays as its reporter. A release
// build has none.
void run_read(Shell& s, const en::proto::Expected<en::gal::Gated, en::gal::GateFailure>* gated) noexcept;

// The file a log, a record or a report may name: the file name only, made a word (anything else is "redacted").
[[nodiscard]] std::string word_of(std::wstring_view name);

}  // namespace eldennet
