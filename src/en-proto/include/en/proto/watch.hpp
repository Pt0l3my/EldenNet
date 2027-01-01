#pragma once
// The watch block: the one page of shared memory between EldenNet in the game and the launcher outside it, the crash
// watcher (O71) and its development console with the Mark (O90). Plain data, laid out the same by every compiler (the
// launcher builds with MinGW-w64 and clang-cl, the DLL with clang-cl), with fixed offsets checked below.
//
// - Its creator is whoever comes first: the launcher, before it injects, or EldenNet, started by another loader, which
//   then starts the watcher (`eldennet-launcher --watch <pid>`). Both name it by the game's process id
//   (`Local\EldenNet.Watch.<pid>`); the creator constructs it and writes the header, the magic last.
// - EldenNet writes its status (the dev console shows it; a spike's run reads its outcome there) and, once, from its
//   crash filter, the crash record: allocation-free, then it signals `Local\EldenNet.Crash.<pid>` and waits at most
//   2 s for the watcher's `Local\EldenNet.CrashAck.<pid>`, while the watcher lists the game's modules.
// - The launcher writes its requests (the spike under way; a crash on request in a probe build, for S0-D; the
//   read-only round in a probe build, which EldenNet answers in the same field) and the
//   Marks: each press of the hotkey, stamped in mono milliseconds (QPC, the recording's clock), which EldenNet's
//   recorder writes into the recording. Once EldenNet's own Mark is bound, a GraceUI hotkey on the same key (part 12),
//   the launcher hands the ring over (`Marks::source`): one writer at a time, EldenNet's after the hand-over.
// Numbers only, and one file name with no folder: nothing personal, no path, no text from the game.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>

namespace en::proto::watch {

inline constexpr std::uint32_t kMagic = 0x42574E45u;  // "ENWB"
// 2: probe_plan appended; 3: probe_gathered (both 2026-11-24); 4: the round's moments for a picture and the
// launcher's counts of them (2026-12-19); 5: the round's looks and their bits, and the launcher's pictures kept
// back and their cost (2026-12-20). 6: a job file's job (2026-12-21); 7: the game's dashboard (2026-12-23);
// 8: the calls that led to a crash (2026-12-26).
inline constexpr std::uint32_t kVersion = 8;
// The read round's plans (Block::probe_plan): which tasks the launcher's panel lists, and so what the tester's marks
// mean to the round. 0: the rounds up to the seventeenth (two characters; a stand, a walk, a hit, a heal). 1: the
// character survey (one character; a stand, a look around, a kill). 2: the sheet (one character; a stand, a ride
// or a run, the tester's own death). 3: the stay (one character; a stand, the tester's own death, then some minutes
// in the world as the tester likes). 4: the tour (one character; the game's menu open and closed, sprints and a
// spell, mounted and on foot, a travel to another grace and back, a lock on an enemy, the tester's own death, two
// minutes in the world). 5: the states twice (one character; a level gained, the menu open twice, mounted twice, two
// graces visited twice each, locked on twice, the tester's own death). 6: the menus (one character; two levels
// gained, three of the game's menus open in turn, mounted twice, a travel and back, a fight locked on, the tester's
// own death). 7: the camera (one character; three menus open in turn, mounted twice, four steps of the camera, a
// spirit summoned, an NPC invader met). 8: the sets (one character; the camera's four steps again, a spirit summoned
// and sent away at one grace, mounted once, two talks with an NPC, an NPC invader met). 9: the talk (one character;
// three talks with two NPCs, the last with the subtitles off, a spirit and an NPC invader each set against a stand
// at its own spot). 10: the voice (one character; five talks with two NPCs from one spot, each marked where it
// begins and where it ends, the last two with the subtitles off; a spirit summoned and sent away at one spot).
// 11: the tape (the voice's tasks again, the tester walking to each NPC and standing where the talk ended; the
// round keeps a tape of what changed).
// 12 and 13: the tape narrowed to the leads, then with the character at hand held through the talks. 14: the
// lines (four talks, two with the subtitles off, and the spirits; the tape with the game's talk record in it and its
// fields watched). 15: the body (a run of its own on another character: two short tasks, by a body the game left
// and beside a living NPC; plan 14's reading). 16: the reader (three talks, the last with the subtitles off;
// plan 14's reading, and EldenNet's own reader reading the talk record through the layout). 17: the events (the
// reader's three talks, the subtitles left alone; Augur stepped on the reader's thread over each of its frames, and
// the leads beside the talk record read through the layout). 18: the families (the game's menus by family: one talk,
// the NPC's own menu held open, a page of it, a shop, the main menu and the map, fifteen marks; plan 17's reading,
// the leads for the menus read through the layout, and the talk's second end told at the offer's return).
// 19: the foes watch (no task and no mark: the tester plays as they like; the round watches who is named where and
// asks the launcher for pictures of the game's window at its moments).
// 20 to 23: retired. They were package 50's focused jobs (the owner's words of 2026-12-20; Engine's K301 and K303),
// each compiled with its tasks and roots; a focused job is a file since (plan 24; Engine's K315), and those four are
// among the files (tools/spikepkg/jobs). Their numbers are never used again: a plan of theirs is one not known.
// The DLL takes a number it does not know for a refusal of the round, never for plan 0.
inline constexpr std::uint32_t kPlanRounds = 0;
inline constexpr std::uint32_t kPlanSurvey = 1;
inline constexpr std::uint32_t kPlanSheet = 2;
inline constexpr std::uint32_t kPlanStay = 3;
inline constexpr std::uint32_t kPlanTour = 4;
inline constexpr std::uint32_t kPlanTwice = 5;
inline constexpr std::uint32_t kPlanMenus = 6;
inline constexpr std::uint32_t kPlanCamera = 7;
inline constexpr std::uint32_t kPlanSets = 8;
inline constexpr std::uint32_t kPlanTalk = 9;
inline constexpr std::uint32_t kPlanVoice = 10;
inline constexpr std::uint32_t kPlanTape = 11;
inline constexpr std::uint32_t kPlanNarrow = 12;
inline constexpr std::uint32_t kPlanSpeaker = 13;
inline constexpr std::uint32_t kPlanLines = 14;
inline constexpr std::uint32_t kPlanBody = 15;
inline constexpr std::uint32_t kPlanReader = 16;
inline constexpr std::uint32_t kPlanEvents = 17;
inline constexpr std::uint32_t kPlanFamilies = 18;
inline constexpr std::uint32_t kPlanFoes = 19;
// A focused job from its file (en-gal's job_file.hpp): the launcher names the job in the block (probe_job*), and
// EldenNet reads the copy the launcher put into the run's folder, by the same reader.
inline constexpr std::uint32_t kPlanJobFile = 24;
inline constexpr std::uint32_t kPlanCount = 25;
// Whether this build runs the plan: a number it does not know, or one retired, is refused and never taken for plan 0.
[[nodiscard]] constexpr bool is_plan(std::uint32_t plan) noexcept { return plan <= kPlanFoes || plan == kPlanJobFile; }
// The plans in which the launcher takes pictures: the foes watch runs in each.
[[nodiscard]] constexpr bool is_pictured(std::uint32_t plan) noexcept {
  return plan == kPlanFoes || plan == kPlanJobFile;
}
// What the round says of a task that ended with a mark (Block::probe_gathered, the owner's wish of 2026-11-24: "a
// per task feedback that what was needed did gather"): two bits a mark, the first mark's the lowest.
inline constexpr std::uint32_t kGatherUntold = 0;  // the round has not said (or cannot tell)
inline constexpr std::uint32_t kGathered = 1;      // what the task was for was read
inline constexpr std::uint32_t kNotGathered = 2;   // it was not
inline constexpr std::uint32_t kGatherMarks = 15;  // marks the word has room for
// The word's highest bit: the round could not write its report at its last try (too large, or the file refused).
// Whatever the tasks' verdicts say, the files then do not hold the run (the twentieth round's two runs: the panel
// said "usable" while the report stood still).
inline constexpr std::uint32_t kGatherReportFailed = 1u << 31;
// Bit 30, set by plan 13 alone (the thirty-first round): the round has left. The game's window went, the round's
// files are written, and EldenNet's threads only sleep. The round takes the bit off again if a call of its own
// operator new is counted after that. The marks' bits end below it.
inline constexpr std::uint32_t kGatherLeft = 1u << 30;
static_assert(kGatherMarks * 2 <= 30);
// Whether a trial's change stands in the game now (Block::probe_change): the DLL writes the low half of the shared
// clock's milliseconds at each of its looks, about twenty a second, and 0 once the change is back. A look that is not
// followed by another tells nothing any more: the file that writes puts its places back when it is not heard.
// kChangeStopped in its place: the tester's key was struck, and nothing is changed any more before another start. (Round
// 69: struck before the first change, it was told nowhere, and the list went on as if the changes came.)
inline constexpr std::int32_t kChangeFreshMs = 1000;
inline constexpr std::uint32_t kChangeStopped = 0xFFFFFFFF;
[[nodiscard]] constexpr std::uint32_t change_stamp(std::uint64_t now_ms) noexcept {
  const auto stamp = static_cast<std::uint32_t>(now_ms);
  return stamp == 0 ? 1 : stamp == kChangeStopped ? kChangeStopped - 1 : stamp;
}
[[nodiscard]] constexpr bool change_stands(std::uint32_t stamp, std::uint64_t now_ms) noexcept {
  if (stamp == 0 || stamp == kChangeStopped) return false;
  // The other program's clock is read a little before or after this one's.
  const auto since = static_cast<std::int32_t>(static_cast<std::uint32_t>(now_ms) - stamp);
  return since <= kChangeFreshMs && since >= -kChangeFreshMs;
}
// The moments of the foes watch (plan 19) that ask for a picture of the game's window (the owner's O221, Engine's
// K264): the round says which kind and when by its own clock; the launcher, outside the game, takes the picture or
// counts why it did not. These numbers are the kinds; a file's name carries the label.
inline constexpr std::uint32_t kMomentNone = 0;
inline constexpr std::uint32_t kMomentTest = 1;          // the launcher's own, at the title: no moment of the round's
inline constexpr std::uint32_t kMomentFlag = 2;          // a watched flag changed
inline constexpr std::uint32_t kMomentEpisodeOpen = 3;   // a place began to name a character
inline constexpr std::uint32_t kMomentEpisodeClose = 4;  // a place stopped naming one
inline constexpr std::uint32_t kMomentHealthZero = 5;    // the main player's health read nothing
inline constexpr std::uint32_t kMomentEpisode = 6;       // ten seconds on inside an open episode of falling health
inline constexpr std::uint32_t kMomentMenu = 7;          // the menus' number changed (its subtitle bit apart)
inline constexpr std::uint32_t kMomentLead = 8;          // one of the three kept leads of the menus changed
// Engine's K279 (the owner's O222): two seconds on from a watched flag's change or an episode's end, for what
// follows the moment; and half a minute with no picture of any kind while a save is loaded.
inline constexpr std::uint32_t kMomentAfter = 9;
inline constexpr std::uint32_t kMomentSteady = 10;
// A focused job's (Engine's K303, 4): the tester's press that ended a task, as the round saw the mark. Told on the
// round's next look, after that look's bits, so that the system page's rule holds for it as for any moment.
inline constexpr std::uint32_t kMomentPress = 11;
inline constexpr std::uint32_t kMomentKinds = 12;
// The launcher's own, past the round's kinds: the picture taken as the tester opened the note box (notes.hpp). The
// round never tells it and no row of a report counts it; its file's time is the launcher's log's, as the note's is.
inline constexpr std::uint32_t kMomentNote = kMomentKinds;
// Our own label for a kind, as a picture's name carries it; "moment" for a number that is no kind.
[[nodiscard]] constexpr std::string_view moment_label(std::uint32_t kind) noexcept {
  constexpr std::string_view labels[kMomentKinds] = {"moment",        "test",        "flag",    "episode_open",
                                                     "episode_close", "health_zero", "episode", "menu",
                                                     "lead",          "after",       "steady",  "press"};
  return kind < kMomentKinds ? labels[kind] : kind == kMomentNote ? std::string_view("note") : labels[0];
}
// A picture's file name: the round's time in milliseconds (nine digits or more) and our own label for the moment's
// kind, nothing else: "shot-000012345-flag.jpg". One rule for whoever writes, clears or links a picture: the
// launcher (its folder's clearing), and the contact sheet of the command-line tool (K289), which links no other name.
struct ShotParts {
  std::uint64_t ms = 0;
  std::uint32_t kind = kMomentNone;
};
[[nodiscard]] std::string shot_name(std::uint64_t round_ms, std::uint32_t kind);
// The name's two parts if it is one of ours: no separator, no dot but the ending's, nothing else can pass.
[[nodiscard]] std::optional<ShotParts> shot_parts(std::string_view name) noexcept;
[[nodiscard]] inline bool is_shot_name(std::string_view name) noexcept { return shot_parts(name).has_value(); }
// What a look of the round's read that the launcher's pictures go by (Block::probe_look_bits). kLookSystem: the
// menus' number has the bit of the main menu's system page, which shows the Tarnished's name: no picture (K279).
inline constexpr std::uint32_t kLookSystem = 1u << 0;
// kLookBlind, beside kLookSystem: the layout names no bit for that page, so the round cannot tell when it is up and
// says that it is at every look (no picture at all in such a run). The launcher tells the tester which of the two
// it is (Engine's K296, 6).
inline constexpr std::uint32_t kLookBlind = 1u << 1;
// How the launcher's pictures stand (Block::shots_state).
inline constexpr std::uint32_t kShotsNone = 0;     // none asked for, or the launcher takes none
inline constexpr std::uint32_t kShotsCopy = 1;     // the test picture was taken: the copy that sends nothing
inline constexpr std::uint32_t kShotsFailed = 2;   // the copy gave no picture at the title: the run takes none

// The verdict for the mark `n` (1 the first) in the word; kGatherUntold past the word's room.
[[nodiscard]] constexpr std::uint32_t gathered_of(std::uint32_t word, std::uint32_t n) noexcept {
  return n == 0 || n > kGatherMarks ? kGatherUntold : (word >> ((n - 1) * 2)) & 3u;
}
[[nodiscard]] constexpr std::uint32_t with_gathered(std::uint32_t word, std::uint32_t n, std::uint32_t verdict) noexcept {
  if (n == 0 || n > kGatherMarks) return word;
  const std::uint32_t shift = (n - 1) * 2;
  return (word & ~(3u << shift)) | ((verdict & 3u) << shift);
}
inline constexpr std::size_t kBlockSize = 4096;      // one page: what the creator maps
inline constexpr std::size_t kModuleNameBytes = 64;  // a module's file name, ASCII, NUL-padded
inline constexpr std::size_t kMarkRing = 32;         // the newest marks the block keeps
inline constexpr std::size_t kCrashCalls = 16;        // the calls kept of those that led to a crash, the last first
inline constexpr std::uint32_t kCrashWaitMs = 2000;  // the crash filter waits at most this long for the watcher

// The objects' names, each followed by the game's process id in decimal.
inline constexpr std::wstring_view kBlockPrefix = L"Local\\EldenNet.Watch.";
inline constexpr std::wstring_view kCrashEventPrefix = L"Local\\EldenNet.Crash.";
inline constexpr std::wstring_view kAckEventPrefix = L"Local\\EldenNet.CrashAck.";

// T1's states (ARCH §3.2), as EldenNet reports them; None until it has attached.
enum class InitState : std::uint32_t {
  None,
  Pin,
  Gate,
  Safety,
  Settings,
  WaitWindow,
  Connect,
  ReadyScan,
  WaitEngine,
  Discover,
  Register,   // the game's task: the call that registers it (not a v1 start, O101; R1, retired 2026-11-22, O106)
  FirstTick,  // the game's task: its first call from the game (as Register: nothing enters it now)
  Ready,   // DataReady sent: the reading runs and phase A passed
  Inert,   // the first reading's checks failed, or none came in 30 s
  Banner,  // stopped at a banner (the status's `banner` says which)
  Exit,    // a second copy, or Off
  // Appended (the numbers above never change): a start that reads on a thread of EldenNet's own (O101).
  Reader,        // the reader thread is being started; nothing of the game is called
  FirstReading,  // waiting for its first reading
};
inline constexpr std::uint32_t kInitStateCount = 18;
[[nodiscard]] const char* to_string(InitState s) noexcept;  // "none", "pin", ..., "ready", "inert", "banner", "exit"
// Where T1 stops: a spike's run ends there.
[[nodiscard]] constexpr bool terminal(InitState s) noexcept {
  return s == InitState::Ready || s == InitState::Inert || s == InitState::Banner || s == InitState::Exit;
}

// The spikes (DESIGN §16.1) the launcher runs, told to EldenNet so it can do its part: S0-A to S0-D, then S0-E's
// present-hook half and S4 (input), whose measurements are GraceUI's observer's (roadmap S10.1.g, S11.1.a). Append
// only: the words are numbers in the block.
enum class Spike : std::uint32_t { None, S0a, S0b, S0c, S0d, S0dCrash, S0e, S0eAlone, S4 };
inline constexpr std::uint32_t kSpikeCount = 9;
// "none", "s0a", "s0b", "s0c", "s0d", "s0d-crash", "s0e", "s0e_alone", "s4"
[[nodiscard]] const char* to_string(Spike s) noexcept;
// S0-E and S4: GraceUI's observer measures, the launcher gives the run a folder of its own for the observer's report
// (ELDENNET_SPIKE_DIR), and EldenNet makes no call into the game (it stops at Register). With s0e_alone the launcher
// loads no eldennet.dll at all, only the --also DLLs.
[[nodiscard]] constexpr bool observer_run(Spike s) noexcept {
  return s == Spike::S0e || s == Spike::S0eAlone || s == Spike::S4;
}

// The launcher's --read (Lodestar's read-only round, step L5): `Read` is asked by the launcher before it loads
// anything, and answered by EldenNet at Settings. Only a probe build of eldennet.dll accepts it, and it calls nothing
// of the game at all; a release build, or EldenNet turned off in settings.toml, refuses it.
// Append only: the numbers never change, and a retired word keeps its number. Nothing writes or accepts a retired one.
enum class ProbeRequest : std::uint32_t {
  None,
  RetiredR1,  // retired with R1, 2026-11-22 (O106)
  Accepted,
  Refused,
  RetiredAbsent,  // retired with R1, 2026-11-22 (O106)
  Read,
};
// "none", "retired", "accepted", "refused", "retired", "read"
[[nodiscard]] const char* to_string(ProbeRequest p) noexcept;

enum class CrashState : std::uint32_t { None, Writing, Written, Taken };

// Who stamps the Marks (O90; part 12), one writer at a time: the launcher, with its Pause registered as a system hotkey
// (`--console`), until EldenNet's own Mark, a GraceUI hotkey on the same key, is bound; EldenNet then asks, the launcher
// lets its key go and hands the ring over, and from then on EldenNet alone adds Marks. With nobody holding the key
// (no console), EldenNet takes the ring at once.
enum class MarkSource : std::uint32_t {
  None,      // nobody stamps Marks yet
  Launcher,  // the launcher's Pause, a system hotkey (RegisterHotKey), stamps them
  Asked,     // EldenNet's GraceUI Mark is bound and asks for the ring: the launcher is to let its key go
  EldenNet,  // the launcher let its key go (or never held it): EldenNet's GraceUI Mark stamps them
};
inline constexpr std::uint32_t kMarkSourceCount = 4;
[[nodiscard]] const char* to_string(MarkSource s) noexcept;  // "none", "launcher", "asked", "eldennet"

// The thread that crashed, as EldenNet knows its threads. Game is the game's own thread as far as EldenNet knows it:
// the thread of the game's window. Reader (appended) is EldenNet's own reading thread (O101).
enum class ThreadKind : std::uint32_t { Unknown, Game, Init, Other, Reader };
[[nodiscard]] const char* to_string(ThreadKind t) noexcept;  // "unknown", "game", "init", "other", "reader"

// Status flags (Status::flags).
inline constexpr std::uint32_t kFlagGateOpen = 1u << 0;
inline constexpr std::uint32_t kFlagDormant = 1u << 1;
inline constexpr std::uint32_t kFlagBadge = 1u << 2;
inline constexpr std::uint32_t kFlagCore = 1u << 3;  // phase, level and the gate's flags are the core's

struct Header {
  std::atomic<std::uint32_t> magic;  // kMagic, written last by the creator
  std::uint32_t version;
  std::uint32_t size;
  std::uint32_t game_pid;
};

// The launcher's requests (development).
struct Control {
  std::atomic<std::uint32_t> spike;          // Spike
  std::atomic<std::uint32_t> crash_request;  // 1: crash now (s0d-crash; honoured by probe builds only)
  std::atomic<std::uint32_t> watcher_pid;    // the watcher's process id while it watches, else 0
  std::atomic<std::uint32_t> probe;          // ProbeRequest: the launcher writes Read, EldenNet its answer
};

// EldenNet's status, field by field (a reader may see one update half done; each field is whole).
struct Status {
  std::atomic<std::uint32_t> init;              // InitState
  std::atomic<std::uint32_t> phase;             // en-core's Phase + 1; 0 before the core
  std::atomic<std::uint32_t> level;             // en-core's Level + 1; 0 before the core
  std::atomic<std::uint32_t> banner;            // en-core's BannerReason + 1; 0 none
  std::atomic<std::uint32_t> flags;             // kFlag*
  std::atomic<std::uint32_t> items_resolved;    // discovery's items resolved
  std::atomic<std::uint32_t> items_total;       // and asked for
  std::atomic<std::uint32_t> discovery_passes;  // 1 to 4 (the retries at +5, +15, +30 s)
  std::atomic<std::uint32_t> ready_ms;          // from T1's start to its terminal state
  std::atomic<std::uint32_t> task_us_p99;       // C13
  std::atomic<std::uint64_t> snapshots;         // built by the task
  std::atomic<std::uint64_t> faults;            // guarded reads that faulted, all groups
  std::atomic<std::uint64_t> tripped;           // the groups tripped, bit per proto::Group
  std::atomic<std::uint64_t> updated_ms;        // mono ms of the last update
};

// Written once, by EldenNet's crash filter, with no allocation; published by `state` = Written.
struct Crash {
  std::atomic<std::uint32_t> state;           // CrashState
  std::uint32_t code;                         // the exception's code
  std::uint32_t thread;                       // ThreadKind
  std::uint32_t chained;                      // 1: a filter installed before EldenNet's was called after it
  std::uint64_t offset;                       // the faulting address's offset in its module; 0 outside every module
  std::uint64_t at_ms;                        // mono ms
  std::array<char, kModuleNameBytes> module;  // that module's file name, no folder: ASCII, '?' for anything else
};

// One of the calls that led to a crash: where it returns to, in which module (as Crash's place). No other word of the
// stack is kept: an offset in a program tells nothing of the player.
struct CrashCall {
  std::uint64_t offset;  // 0 with no name: outside every module
  std::array<char, kModuleNameBytes> module;
};

// The Marks (O90): mark n (from 1) is at mono_ms[(n - 1) % kMarkRing]; `count` is written after it, by the one writer
// `source` names (MarkSource).
struct Marks {
  std::atomic<std::uint32_t> count;
  std::atomic<std::uint32_t> source;  // MarkSource
  std::array<std::atomic<std::uint64_t>, kMarkRing> mono_ms;
};

struct Block {
  Header header;
  Control control;
  Status status;
  Crash crash;
  Marks marks;
  // Appended (version 2): the read round's plan (kPlan*), written by the launcher with its --read request before the
  // game starts, read once by the round.
  std::atomic<std::uint32_t> probe_plan;
  // Appended (version 3): what the round gathered, task by task (kGather*, two bits a mark). Written by the DLL as
  // the round judges each mark's task, read by the launcher's panel. Nothing else crosses here.
  std::atomic<std::uint32_t> probe_gathered;
  // Appended (version 4): the round's moments for a picture (plan 19 alone; kMoment*). The DLL writes the last
  // moment's kind and its time by the round's own clock, then the count (add_moment); the launcher reads the count,
  // the two, and the count again (last_moment). Moments between two of the launcher's turns show as a count that
  // rose by more than one: only the last is told.
  std::atomic<std::uint32_t> probe_moments;
  std::atomic<std::uint32_t> probe_moment_kind;
  std::atomic<std::uint64_t> probe_moment_ms;
  // The launcher's answer, for the round's report: pictures taken, moments with none by their reason (the rate, the
  // run's cap, the game's window not in front or minimised, a failed capture, another window over the game's),
  // their size together in KiB, and kShots*. Nothing else crosses here.
  std::atomic<std::uint32_t> shots_taken;
  std::atomic<std::uint32_t> shots_rate;
  std::atomic<std::uint32_t> shots_cap;
  std::atomic<std::uint32_t> shots_away;
  std::atomic<std::uint32_t> shots_failed;
  std::atomic<std::uint32_t> shots_covered;
  std::atomic<std::uint32_t> shots_kib;
  std::atomic<std::uint32_t> shots_state;
  // Appended (version 5; K279). The DLL's: the round's looks so far and what the last one read (kLook*), written
  // bits first (set_look). The launcher's: pictures it took and deleted again because the next look read the system
  // page; and the picture path's own cost, so that a stutter can be laid against the pictures: how many pictures'
  // cost was written, the last one's moment (its time by the round's clock and its kind) with its copy and its
  // encode in microseconds (add_shot_cost; the round reads it at each look, last_shot_cost), and both summed, with
  // the longest of each.
  std::atomic<std::uint32_t> probe_looks;
  std::atomic<std::uint32_t> probe_look_bits;
  std::atomic<std::uint32_t> shots_private;
  std::atomic<std::uint32_t> shots_costs;
  std::atomic<std::uint64_t> shots_cost_ms;
  std::atomic<std::uint32_t> shots_cost_kind;
  std::atomic<std::uint32_t> shots_cost_copy_us;
  std::atomic<std::uint32_t> shots_cost_encode_us;
  std::atomic<std::uint32_t> shots_copy_most_us;
  std::atomic<std::uint64_t> shots_copy_us;
  std::atomic<std::uint64_t> shots_encode_us;
  std::atomic<std::uint32_t> shots_encode_most_us;
  // The DLL's, of a job of the trials alone (O268; version 5's spare word before, so 0 from any other): the time of the
  // look (change_stamp) at which a row of the game's own list still stood changed; 0 as soon as none does, and
  // kChangeStopped once the tester's key was struck and all is back.
  std::atomic<std::uint32_t> probe_change;
  // Appended (version 6): the job of a job file's round (plan 24). The launcher's, written once before its request
  // and never after: which run of the job this is (0 the first, N the folder again-N), whether the start file carries
  // the owner's word for the sheet, a sum of the file's bytes (job_sum) that EldenNet compares with the copy it reads,
  // so that both have read the same file, the job's id (NUL-padded) and the file's SHA-256 for the report.
  std::atomic<std::uint32_t> probe_job_again;
  std::atomic<std::uint32_t> probe_job_sheet;  // the owner's words: bit 0 the sheet, bit 1 the trials that write
  std::atomic<std::uint64_t> probe_job_sum;
  std::array<char, 32> probe_job_id;
  std::array<std::uint8_t, 32> probe_job_sha256;
  // Appended (version 7): the game's dashboard (proposal 0014 §3). EldenNet's, once a second: the port GraceUI serves
  // it at, 0 while it is not served, and how many browser tabs are on it (for the tests). The dashboard's own program
  // opens the browser here while the game runs.
  std::atomic<std::uint32_t> dash_port;
  std::atomic<std::uint32_t> dash_tabs;
  // Appended (version 8): the calls that led to the crash, written after the record itself, so that the record stands
  // even where the stack can't be followed; `crash_calls` counts those that are whole.
  std::atomic<std::uint32_t> crash_calls;
  std::uint32_t crash_calls_spare;
  std::array<CrashCall, kCrashCalls> crash_call;
};

static_assert(std::atomic<std::uint32_t>::is_always_lock_free && std::atomic<std::uint64_t>::is_always_lock_free,
              "the block's atomics must be lock-free: they live in memory two processes share");
static_assert(sizeof(std::atomic<std::uint64_t>) == 8 && alignof(std::atomic<std::uint64_t>) == 8);
static_assert(std::is_standard_layout_v<Block>);
static_assert(offsetof(Block, control) == 16);
static_assert(offsetof(Block, status) == 32);
static_assert(offsetof(Block, crash) == 104);
static_assert(offsetof(Block, marks) == 200);
static_assert(offsetof(Block, probe_plan) == 464);
static_assert(offsetof(Block, probe_gathered) == 468);
static_assert(offsetof(Block, probe_moments) == 472);
static_assert(offsetof(Block, probe_moment_ms) == 480);
static_assert(offsetof(Block, shots_taken) == 488);
static_assert(offsetof(Block, shots_state) == 516);
static_assert(offsetof(Block, probe_looks) == 520);
static_assert(offsetof(Block, shots_private) == 528);
static_assert(offsetof(Block, shots_cost_ms) == 536);
static_assert(offsetof(Block, shots_copy_us) == 560);
static_assert(offsetof(Block, shots_encode_most_us) == 576);
static_assert(offsetof(Block, probe_change) == 580);
static_assert(offsetof(Block, probe_job_again) == 584);
static_assert(offsetof(Block, probe_job_sum) == 592);
static_assert(offsetof(Block, probe_job_id) == 600);
static_assert(offsetof(Block, probe_job_sha256) == 632);
static_assert(offsetof(Block, dash_port) == 664);
static_assert(offsetof(Block, crash_calls) == 672);
static_assert(offsetof(Block, crash_call) == 680);
static_assert(sizeof(Block) == 1832);
static_assert(sizeof(Block) <= kBlockSize);

// The creator's part, on memory it has just mapped (zero-filled): every field zero, then the header, magic last.
void initialise(Block& b, std::uint32_t game_pid) noexcept;
// The magic, version and size agree: what an opener checks before it reads or writes anything else.
[[nodiscard]] bool valid(const Block& b) noexcept;

// A job file's bytes as one number (FNV-1a, 64 bits): whether two programs of ours read the same file, nothing more.
[[nodiscard]] constexpr std::uint64_t job_sum(std::string_view text) noexcept {
  std::uint64_t h = 0xCBF2'9CE4'8422'2325ull;
  for (const char c : text) h = (h ^ static_cast<std::uint8_t>(c)) * 0x100'0000'01B3ull;
  return h;
}
// The job in the block: the launcher's to write, before its request. The id is cut to what the field holds; the
// reader of the file has already held it to less.
struct Job {
  std::string_view id;
  std::uint32_t again = 0;
  bool sheet = false;  // the owner's word for the character's sheet
  std::uint64_t sum = 0;
  std::array<std::uint8_t, 32> sha256{};
  bool write = false;  // the owner's word for the trials that write (O268)
};
void set_job(Block& b, const Job& job) noexcept;
[[nodiscard]] Job job_of(const Block& b) noexcept;  // `id` lies in the block

// A module's file name (no folder) into the record's fixed field: ASCII letters, digits and `._-+ ` kept, anything
// else '?', cut at kModuleNameBytes - 1. Allocation-free, for a crash filter.
void set_module_name(Crash& c, const wchar_t* name, std::size_t length) noexcept;
[[nodiscard]] std::string_view module_name(const Crash& c) noexcept;
// The next of the calls that led to it; a full list takes no more. Allocation-free too.
void add_crash_call(Block& b, const wchar_t* name, std::size_t length, std::uint64_t offset) noexcept;
[[nodiscard]] std::string_view module_name(const CrashCall& c) noexcept;

// Mono milliseconds from a performance counter and its frequency, without overflow: the snapshots' clock.
[[nodiscard]] constexpr std::uint64_t mono_ms(std::uint64_t counter, std::uint64_t frequency) noexcept {
  return frequency == 0 ? 0 : (counter / frequency) * 1000 + (counter % frequency) * 1000 / frequency;
}

// A moment for a picture: the DLL's alone. Answers the count.
std::uint32_t add_moment(Block& b, std::uint32_t kind, std::uint64_t at_ms) noexcept;
// The launcher's reading of it: the count, and the last moment's kind and time as they stood with that count.
struct Moment {
  std::uint32_t count = 0;
  std::uint32_t kind = kMomentNone;
  std::uint64_t ms = 0;
};
[[nodiscard]] Moment last_moment(const Block& b) noexcept;

// A look of the round's: the DLL's alone. `bits`: kLook*.
void set_look(Block& b, std::uint32_t looks, std::uint32_t bits) noexcept;
// The launcher's reading of it: the count and the bits as they stood with that count.
struct Look {
  std::uint32_t looks = 0;
  std::uint32_t bits = 0;
};
[[nodiscard]] Look last_look(const Block& b) noexcept;

// A picture's cost: the launcher's alone. Its moment (the round's time and the kind) and the two times.
void add_shot_cost(Block& b, std::uint64_t moment_ms, std::uint32_t kind, std::uint32_t copy_us,
                   std::uint32_t encode_us) noexcept;
// The round's reading of the last one: how many were written, and that one as it stood with that count.
struct ShotCost {
  std::uint32_t count = 0;
  std::uint64_t moment_ms = 0;
  std::uint32_t kind = kMomentNone;
  std::uint32_t copy_us = 0;
  std::uint32_t encode_us = 0;
};
[[nodiscard]] ShotCost last_shot_cost(const Block& b) noexcept;

// Adds a Mark; answers its number (from 1). Only the writer `source` names calls it.
std::uint32_t add_mark(Marks& m, std::uint64_t at_ms) noexcept;

// The hand-over (MarkSource). The launcher, once its hotkey is registered: `launcher_holds`. EldenNet, once its own
// Mark is bound: `eldennet_asks`, which answers true when the ring is EldenNet's at once (nobody held the key), and
// false when the launcher must first let its key go (Asked) or when there is nothing to ask (already Asked or
// EldenNet's). The launcher, seeing Asked: unregister its key, take the presses already queued, then `launcher_hands_over`.
[[nodiscard]] MarkSource mark_source(const Marks& m) noexcept;
void launcher_holds(Marks& m) noexcept;
[[nodiscard]] bool eldennet_asks(Marks& m) noexcept;
void launcher_hands_over(Marks& m) noexcept;

}  // namespace en::proto::watch
