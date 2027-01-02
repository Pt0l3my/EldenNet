#pragma once
// EldenNet's space (PAGES §2 and §3; GraceUI's G20, D160, D169 and eldennet-changes §19, §23, §24, §27 to §29): its
// page data and settings description (generated from pages/space.toml into space_data.cpp), the topics its pages read,
// built from what EldenNet knows, and its one validating command path (GraceUI's invariant 3). Portable, on en-proto
// and nlohmann/json: no Win32 and no call to GraceUI. The Overlay (overlay.hpp) hands it the frames poll gave and
// publishes and answers what it returns; the DLL fills its facts on T6 and applies what a command changed. T6 alone
// uses it.
//
// Projections only (PAGES §3 item 1, SP1): every body holds EldenNet's own words and numbers, from the facts below,
// which carry no game text, flag, stage, prompt or model text, no path and no name; Tools › Workshop's are SP1's one
// exception, in the browser alone behind SP8's gate (workshop.hpp), and still hold no key, path or name. Absence is
// silent (item 2): a fact EldenNet does not have is left out, never shown as a placeholder. The logs stream holds the
// log's own lines, which are EldenNet's words and numbers only (en_shell's Line), scrubbed again here of anything
// shaped like a SteamID64 (PV5). Every word a player reads is a draft for the owner's review (the slice's notes list
// them).
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/overlay/characters.hpp"
#include "en/overlay/devkit.hpp"
#include "en/overlay/memory.hpp"
#include "en/overlay/payloads.hpp"
#include "en/overlay/saved.hpp"
#include "en/overlay/setup.hpp"
#include "en/overlay/types_page.hpp"
#include "en/overlay/workshop.hpp"
#include "en/overlay/samples.hpp"
#include "en/overlay/search_model.hpp"
#include "en/overlay/voice.hpp"
#include "en/proto/calls.hpp"
#include "en/proto/content_view.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/payloads.hpp"
#include "en/proto/perf.hpp"
#include "en/proto/pools.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/traces.hpp"
#include "en/proto/watch.hpp"
#include "en/proto/workshop.hpp"

namespace en::overlay {

// The increment eldennet.dll registers, its release's (GraceUI D173): a page of a later one is absent from both views.
inline constexpr std::string_view kIncrement = "0.4";  // Tools › Event monitor's (PAGES §4.6.8)
inline constexpr std::string_view kSpaceId = "eldennet";

// The generated page data and settings description (space_data.cpp, tools/pages/build.py), as the protocol's JSON.
[[nodiscard]] std::string_view space_pages() noexcept;
[[nodiscard]] std::string_view off_game_pages() noexcept;  // the dashboard's with the game closed (pages/off_game.toml)
[[nodiscard]] std::string_view settings_description() noexcept;

// The two as this build registers them (described.cpp): the switch of a thing this build doesn't do is on no page.
// `talk` is what it does with the game's own talk (O267): nothing (proposal 0018 §7); it only tries, and the switch
// says so; or it speaks it. `turns`: it can turn somebody to the Tarnished (O261). `answers`: it can choose a line of
// the game's own list or question for them (O286); and `buys`: it can buy a good on the game's page in one go as well.
enum class GameTalk : std::uint8_t { None, Tries, Speaks };
struct Does {
  GameTalk talk = GameTalk::None;
  bool turns = false;
  bool answers = false;
  bool buys = false;
};
struct Described {
  std::string pages;
  std::string settings;
};
[[nodiscard]] Described described(bool closed, const Does& does);

// What EldenNet knows, mirrored in en-overlay's own enums (it links neither en-core nor en-gal, ARCH §2.3): the DLL
// maps en-core's and en-gal's into these, a switch per enum, on T6.
// en-core's Starting, L1, L2, L3 and L4 (ARCH §6.8); the values only grow, as en-core's do.
enum class Level : std::uint8_t {
  Starting,
  Inactive,        // L1: a banner says why
  Observing,       // L2: no model is ready for Conversation
  SpeakingInPart,  // L3: NPCs speak, and an optional read group, or a part of EldenNet's own, has stopped
  Speaking,        // L4: NPCs speak, every read group up
};
enum class Stop : std::uint8_t {  // en-core's BannerReason, or none
  None,
  UnknownBuild,
  AntiCheat,
  NotStarted,
  DiscoveryFailed,
  RegisterFaulted,
  Inert,
  SessionFailed,
  TaskTripped,
  SpikeRun,
  CoreFault,
};
enum class Where : std::uint8_t { Starting, Title, Loading, World, Stopped };  // en-core's phase, as the player meets it
// The gate's why.
enum class Unclean : std::uint8_t { None, Gap, SessionFailed, AntiCheat, CoopMod, NotSolo, Lobby, Loading, Unread };
enum class Reading : std::uint8_t { None, Registered, PhaseA, Running, Inert };  // en-gal's task, or none yet
// A line's level as the logger gave it (the DLL maps its own into these): the logs stream's `level` on each row, which
// System › Logs' Level filter reads (GraceUI D257), never parsed from the line's text. Trace is the stream's word for
// the most detailed lines; v0.2's logger writes none.
enum class LogLevel : std::uint8_t { Error, Warning, Info, Debug, Trace };

// ---- AI (PAGES §4.6.2): en-llm's configuration, health and runs as the DLL knows them, in en-overlay's own types (it
// links no en-llm, ARCH §2.3; the DLL maps them). Ids are the configuration's (providers.toml's provider ids, its model
// ids); a base URL is shown on AI › Models and servers, and in First light, alone (PV2). Never a key: a key's status
// alone. A server's listed ids reach those pages alone, any that looks like a path left out (PV5); never the model's
// text.
enum class AiFiles : std::uint8_t { Missing, Refused, Ready };  // providers.toml: none, refused (its checks), read
// Why providers.toml was refused, as en-llm names it (its ConfigRefusal, mapped by the DLL): a provider's base URL's
// scheme, a name or password in it, a query or fragment, http:// to a public host, http:// for a cloud provider, a key
// over http:// to another computer, or anything else.
enum class AiRefusal : std::uint8_t { Other, Scheme, Credentials, QueryOrFragment, PlainPublic, PlainCloud, PlainKey };
// A provider's key: none needed (no key's place, and no call refused for want of one; or http:// on another computer,
// which never takes one), one kept, none kept yet, or one refused: its last call was refused for its key, or, with no
// key's place, for want of one (Health's state, and the model list's).
enum class AiKey : std::uint8_t { NotNeeded, Set, Missing, Rejected };
// Where a provider's key is kept (its key_ref): nowhere yet, secrets.toml under a name, or an environment variable.
enum class AiKeyPlace : std::uint8_t { None, Secrets, Env };
// An outcome's class in the player's words (ARCH §11.2's classes, folded).
enum class AiFailure : std::uint8_t {
  None, Unreachable, KeyRefused, RateLimited, TimedOut, BadReply, BadRequest, Refused, GateClosed, Busy, NoProvider,
  Cancelled,
};
enum class AiStep : std::uint8_t { Waiting, Running, Passed, Failed, Skipped };
enum class AiVerdict : std::uint8_t { None, Quick, Acceptable, Slow };
// Where the player has models run (providers.toml's `where`): a service in the cloud, servers of their own, or both.
enum class AiWhere : std::uint8_t { Cloud, Own, Both };

struct AiProvider {
  std::string id;
  std::string name;  // as the player calls it, or as EldenNet's presets call the service; its id where neither does
  bool cloud = true;
  std::string base_url;
  AiKey key = AiKey::NotNeeded;
  AiKeyPlace key_place = AiKeyPlace::None;
  std::string key_name;  // with Secrets: the name secrets.toml keeps it under
  bool plain = false;    // its base URL is http:// to a host that is not this PC's: no key is set on its row
  bool disabled = false;           // its key was rejected (health)
  std::uint32_t cooling_s = 0;     // rate-limited: the seconds left
  std::uint32_t pairs_cooling = 0;  // of its (provider, model) pairs, those cooling after three failures
  std::int64_t answered_ms = -1;   // when it last answered this session (since T1's start); -1: not this session
  std::vector<std::string_view> slots;  // the slots whose model or fallback it serves
  // Its newest model list of this session, asked for by itself or by "Look again":
  AiStep asked = AiStep::Waiting;  // Waiting: not asked yet
  AiFailure why = AiFailure::None;  // Failed: why
  int listed = 0;
  std::int64_t list_ms = -1;        // Passed: how long the list took to come
  std::vector<std::string> loaded;  // the models a server on this PC or at home says it holds loaded
  bool wants_name = false;          // it refused a job asked for by its title alone: it answers to a model's name
  // A service EldenNet's presets know that providers.toml has not: shown with its key's field, and written with the
  // key.
  bool offered = false;
  bool suggests = false;  // a preset of EldenNet's chooses this service's models for every job
};

struct AiSlot {
  std::string_view slot;  // en-proto's slot names
  std::string provider;
  std::string model;
  std::string fallback_provider;
  std::string fallback;
  bool titled = false;          // no model was named for it: `model` is the job's own title (en-llm's job_title)
  std::string_view same_as;     // the slot it borrows its models from, or empty
  bool healthy = true;          // a model of it is usable now
  bool picked = false;          // its [slots.<slot>] table in providers.toml gives a model: not the preset's choice
};

// A job's fixed budgets (ARCH §11.4: en-llm's slot table, the same in every preset), which AI › Models and servers
// shows read-only.
struct AiBudget {
  std::string_view slot;  // en-proto's slot names
  int max_tokens = 0;
  double temperature = 0;
  std::uint32_t first_token_ms = 0;
  std::uint32_t first_token_local_ms = 0;  // on a local provider
  std::uint32_t total_ms = 0;
  int retries = 0;
};

struct AiList {
  std::string provider;
  AiStep state = AiStep::Waiting;
  AiFailure why = AiFailure::None;
  int listed = 0;
  std::vector<std::string_view> missing;  // the slots whose model it does not list
};

// One job as "Try every job" tried it, with a short request of EldenNet's own on the job's model.
struct AiJob {
  std::string_view slot;
  AiStep state = AiStep::Waiting;
  AiFailure why = AiFailure::None;  // Failed: why; None: it answered, but not in the form asked for
  std::string provider;             // the model that answered, or was asked, and its provider's id
  std::string model;
  bool stood_in = false;            // the job's fallback answered, not its model
  std::int64_t first_token_ms = -1;
  std::int64_t total_ms = 0;
  double tokens_per_second = 0;     // Conversation's alone, and the two below
  std::int64_t first_page_ms = 0;
  AiVerdict verdict = AiVerdict::None;
};

struct AiSelfTest {
  bool ran = false;      // a run has started this session
  bool running = false;
  std::uint64_t at_ms = 0;
  std::vector<AiList> lists;
  std::vector<AiJob> jobs;
};

// What one provider listed at the last model list or self-test that it answered: the ids as it sent them, within
// en-llm's limits (EldenNet's space chooses which a picker may show).
struct AiModels {
  std::string provider;
  std::vector<std::string> ids;
};

struct AiFacts {
  AiFiles files = AiFiles::Missing;
  AiRefusal refusal = AiRefusal::Other;  // with files Refused: why
  std::uint32_t refusal_line = 0;        // and the line, 0 when the refusal names none
  bool kept = false;                     // with files Refused: the file as it was before is still in use
  std::uint64_t revision = 0;          // the configuration's: it changes whenever the DLL takes an edited one
  AiWhere where = AiWhere::Cloud;
  std::vector<std::string> keys_set;   // the names secrets.toml holds a key under (for the key rows' status)
  std::vector<AiProvider> providers;   // providers.toml's, in its order
  std::vector<AiProvider> offered;     // the services EldenNet's presets know that providers.toml has not
  std::vector<AiSlot> slots;           // the jobs the pages show, in ARCH §11.4's order
  std::vector<AiBudget> budgets;       // theirs, in the same order, whether or not providers.toml is read
  AiSelfTest selftest;
  bool searching = false;              // EldenNet looks for model servers on this PC
  std::vector<AiModels> models;        // each provider's ids, from its newest answered list (the list or a try-out)
};

class ReportGuard;  // Tools › Bug report's, below

struct SpaceFacts {
  std::array<std::uint16_t, 3> version{};  // EldenNet's
  std::string_view label;                  // the build's label (EN_VERSION_LABEL): Docs' About and the bug report
  std::uint32_t graceui = 0;               // the GraceUI connected (GRACEUI_VERSION_PACK)
  bool files = false;                      // it hands the browser a file with an answer (cap "files", ABI 1.24, D464)
  std::array<std::uint16_t, 3> floor{};    // the oldest GraceUI EldenNet works with
  proto::watch::InitState init = proto::watch::InitState::None;  // T1's start
  Level level = Level::Starting;
  Stop stop = Stop::None;
  std::string_view stop_text;  // en-core's banner text for `stop`: EldenNet's own words for the player
  bool stop_own_files = false;  // DiscoveryFailed for EldenNet's own files, missing or damaged (own_files_reason)
  Where where = Where::Starting;
  bool gate_open = false;
  std::string_view talk_key = "B";  // its words as GraceUI binds it (Surfaces::key_words); empty: it has none
  std::string_view talk_pad;        // the pad's way to it, likewise (Surfaces::pad_words)
  Unclean gate_why = Unclean::Loading;
  bool dormant = true;
  bool waits_long = false;  // a world has stood half a minute with a part of it still not read (en-core's State)
  bool no_reading = false;  // it reads the game, and no reading has come for as long (the game stands still)
  bool badge = false;  // "paused (multiplayer)"
  bool build_known = false;
  std::array<std::uint16_t, 4> build{};  // the game's file version
  bool build_supported = false;          // gal/builds.toml knows it
  Reading reading = Reading::None;
  std::uint64_t snapshots = 0;
  std::uint32_t task_p99_us = 0;
  bool have_health = false;  // a snapshot's read health below
  proto::ReadHealth health{};
  std::uint64_t tripped = 0;  // the groups whose breaker tripped this session, a bit each (proto::Group's value)
  bool watcher = false;       // T10 runs
  bool logger = false;        // T11 writes
  std::uint64_t log_dropped = 0;
  bool recording_asked = false;  // debug.record_sessions was on at the start
  bool recording = false;        // and the recorder is writing
  std::uint64_t recorded = 0;    // its lines
  bool launcher = false;          // started by EldenNet's launcher (its watch block is attached)
  bool settings_refused = false;  // settings.toml was refused: the defaults are in use,
  bool settings_kept = false;     // or, refused after a hand edit while the game runs, the settings as they were
  // What the pages changed and settings.toml, providers.toml or secrets.toml does not hold yet, for it could not be
  // written; it is tried again (dll.hpp's Unsaved).
  bool unsaved_settings = false, unsaved_providers = false, unsaved_keys = false;
  // What is wrong with the playthrough's memory (en-core's MemoryTrouble, in its words); empty when nothing is.
  struct MemoryTrouble {
    std::string words, fix;
    bool off = false;  // nothing is kept or read: the memory pages say so
  };
  std::vector<MemoryTrouble> memory_troubles;
  // The parts of EldenNet's own that are off after internal errors (en-core's part_troubles; ARCH R8), for Problems; and
  // whether conversations are one of them.
  std::vector<MemoryTrouble> part_troubles;
  bool talk_off = false;
  std::uint64_t session_ms = 0;   // since T1's start
  const AiFacts* ai = nullptr;    // the AI pages' facts; null: none yet (their topics publish nothing)
  // The Characters pages' facts (characters.hpp): the profiles of the loaded content and the player's layers; null
  // before the content is loaded (the list is empty, and no member has a body).
  const CharacterFacts* characters = nullptr;
  // Characters › NPC types (types_page.hpp): the catalogue of the loaded content with the player's allowances; null
  // before the content is loaded (the list is empty).
  const TypeFacts* types = nullptr;
  // The memory pages' facts (memory.hpp): the playthrough's file as the DLL read it; null before a playthrough.
  const MemoryFacts* memory = nullptr;
  // The Content packs page's projection (en-proto's content_view.hpp, built by en-core on each load); null before the
  // first load (the topic publishes nothing).
  const proto::ContentView* content = nullptr;
  // The model calls' record and the session's usage (en-proto's calls.hpp, kept by the DLL on T6): AI › Payloads and
  // Home's Model calls card, the topics `calls` and `usage`; null before the DLL keeps one (they publish nothing).
  const proto::CallsView* calls = nullptr;
  // AI › Payloads' (en-proto's payloads.hpp; payloads.hpp): the kept rows' requests as sent and answers as they came,
  // kept by the DLL on T6 with the record, always; null before it keeps them (the master's list is empty).
  const proto::PayloadsView* payloads = nullptr;
  // Pause AI for this session (D15), as the core holds it: `status.ai_paused`, the quick switch's state (GraceUI D252).
  bool ai_paused = false;
  // System › Traces' (en-proto's traces.hpp): the lines among the calls' record's rows and the session's lines summed
  // up, kept by the same record; null before the DLL keeps one (the topic publishes nothing).
  const proto::TracesView* traces = nullptr;
  // Voice › Text-to-speech (voice.hpp): how the voices stand; null before the DLL has any (the topic publishes nothing).
  const VoiceFacts* voice = nullptr;
  // Voice › Voice samples (samples.hpp): the recordings in the player's game; null before the DLL has any.
  const SampleFacts* samples = nullptr;
  // Behaviour › Awareness' bigger search model (search_model.hpp); null before the DLL has looked for its file.
  const SearchFacts* search_model = nullptr;
  // System › Performance's (en-proto's perf.hpp): EldenNet's own steps' times and what it keeps, filled by the DLL each
  // wake; null before it does (the topic publishes nothing).
  const proto::PerfView* perf = nullptr;
  // Tools › Workshop's (en-proto's workshop.hpp; workshop.hpp): what the DLL keeps while Developer views are on; null
  // while they are off (Workshop's topics publish nothing). The space publishes none of it while its own `debug.panel`
  // is off, whatever the facts hold.
  const proto::WorkshopView* workshop = nullptr;
  // AI › Models and servers' Combat lines card (en-proto's pools.hpp, PAGES §4.6.2): the pools' state and counts,
  // filled by the DLL from the core each wake; null before it does (the topic publishes nothing).
  const proto::PoolsView* pools = nullptr;
  // Tools › Bug report's: today as the PC has it, "2026-11-25", for its file's name; empty, nothing can be shared. And
  // what the DLL keeps out of it; null, the shapes alone are looked for.
  std::string_view today;
  const ReportGuard* report = nullptr;
  // The dashboard with the game closed (saved.hpp): the account's saved characters. Null in the game; not null, the
  // game is closed, and the bodies say so and nothing of a start, a reading or a session.
  const SavedFacts* saved = nullptr;
  // Tools › Devkit's (devkit.hpp): the reader of the game's files, as the DLL has it; null in the game, where there is
  // none (the page is off game's alone, the topic publishes nothing and its commands are refused).
  const DevkitFacts* devkit = nullptr;
};

// ---- AI › Models and servers' Combat lines card (PAGES §4.6.2; NPC §9.5): the topic `ai.pools`, {sentence, columns,
// rows}: the pools' state in words and a row per kind of character that may speak, met this session or not (G5: every
// kind listed), then per named character who fights and was met on this journey, with its moments ready and their lines,
// counted; never a line, a key or a prompt (PAGES §4.6.2's rule: pool lines are never listed before they play). And
// "Write lines now", `pools.prebake` (no args): answered at once, at the title or at rest only, for the DLL to hand to
// the core; its progress follows on `ai.pools`. Not sensitive: a paired device may start it as it may run the
// self-test, and it writes nothing of the player's.
inline constexpr std::string_view kPoolsTopic = "ai.pools";
inline constexpr std::string_view kPrebakeCommand = "pools.prebake";

// Behaviour › Pacing (PAGES §4.6.6): which preset holds, in one sentence, and the presets, each writing the five pacing
// keys (GraceUI D20; O167's provisional values, over the window of a minute).
inline constexpr std::string_view kPacingWords = "pacing.words";
struct PacingPreset {
  std::string_view command;
  std::string_view name;
  double gap_s, group_gap_s;
  int fight_max, idle_max, talk_max;
};
inline constexpr std::array<PacingPreset, 3> kPacingPresets = {{
    {"pacing.quiet", "Quiet", 4.0, 12.0, 4, 1, 2},
    {"pacing.default", "Default", 2.5, 8.0, 6, 2, 4},
    {"pacing.lively", "Lively", 2.0, 6.0, 8, 4, 6},
}};

// ---- The session's model calls in figures (PAGES §4.6.1, §4.6.2; O239): the topic `usage`, the tiles and the hour's
// line over AI › Payloads' list, own-initiative calls and every request sent against the bound, and `home`, Home's one
// line: how many calls, and whether any failed; cost only where a provider reported one (D18). Each call's own figures,
// its prompt and its whole answer are AI › Payloads' (payloads.hpp).
inline constexpr std::string_view kUsageTopic = "usage";

// ---- System › Performance and System › Traces (PAGES §4.6.7; DESIGN §1.3's C3 and C5): the topics
// `system.performance` and `traces`, one body each, a member per block that needs its own (GraceUI D185's props.field).
//
// - `system.performance`: tiles of EldenNet's own steps' 99th percentiles (the core's, and the reader's, C3's task);
//   `budgets`, C3's limits for the reader's step beside its figures, a check each (passed within, a warning over);
//   `tasks`, a row per kind of step this session (steps, mean, p99, longest); `storage`, in words, what is kept: the
//   played character's file, by its size, its backups by count and newest time (once it is open, as MemoryFacts has
//   them), and the conversations' log in memory, its entries and those that gave way. Only what EldenNet
//   measured of its own work: no frame cost (it has no callback on GraceUI's frame in this version) and no memory (it
//   counts none), and a row whose kind of step has not run yet is left out. No path, no SteamID.
// - `traces`: tiles of the session's first pages (the median, and the 90th percentile from kTraceP90Lines lines on),
//   the first tokens' median and the lines shown; a sentence that holds them against C5's targets for where
//   Dialogue's model runs (a cloud provider's, or a local one's), with the lines' verdicts counted; and the
//   table, a row per line's call kept (time, kind, job, queue, first token, first page shown, total, verdict), newest
//   first, a time it does not have left out. No text at all: no line, no prompt, no speaker, no provider or model.
inline constexpr std::string_view kPerformanceTopic = "system.performance";
inline constexpr std::string_view kTracesTopic = "traces";

// Pause AI for this session (D15; GraceUI D252's session switch): `{"on": bool}`, answered at once; the DLL hands it to
// the core in the same wake, and `status.ai_paused` follows. Not sensitive: a paired device may pause and resume, as it
// may run the self-test (G9, D221); it writes no file and keeps nothing.
inline constexpr std::string_view kPauseCommand = "ai.pause";
// Settings › Interface's Reset place and size (proposal 0012 §3.6, §3.9): the chat box's size, width and rows back to
// their defaults, as a reset of each key would, and a change of kChatPlace ("home") for the DLL, which keeps where the
// player left the box (chat.x, chat.y, chat.attach_x, chat.attach_y: settings.toml's alone, never a row of the page);
// refused while settings.toml is.
inline constexpr std::string_view kChatReset = "chat.reset";
inline constexpr std::array<std::string_view, 3> kChatResetKeys = {"chat.size", "chat.width", "chat.rows"};
inline constexpr std::string_view kChatPlace = "chat.place";

// ---- Tools › Bug report (PAGES §4.6.8; GraceUI D251, D263): the bundle's preview, the topic `report`, a part a member
// of its `parts`, each {id, label, optional, included, fields: [{label, value, code}]}. What it holds is what EldenNet
// already has in plain data, in our words and numbers: its versions and the build's label, GraceUI's, the game's build;
// the state and the start; the settings with no secret, their values as settings.toml would hold them (a value shaped
// like a path left out, PV5); the content's counts, the player's own notes counted and never shown (NPC §4.7's
// privacy); and the log's newest lines, scrubbed again (a SteamID64's shape, an IPv4 address). Never chat or model
// text, a key, a SteamID, a path, the Windows user name, the character's name or a local address (PV5, PV7). The
// player's words ("What happened", the form's prose field, `report.build` {what}) are kept here, in memory, for the
// report alone: never logged (a command's note names it alone), recorded, published to another topic or written to a
// file but the one the player saves. The optional parts (the settings, the content and the log) are switched by
// `report.part` {id, on}.
//
// Copy and Save (D263) take the report from the body's `share`: {text, file}, the parts that are in as plain text, in
// the preview's order, and the file's name; or {blocked}, a sentence that says why not: nothing typed yet, or a part
// that still holds what a report never does (report_never). Every foreign text (the player's words, a setting's text,
// the log's lines) is masked on its way in, by the DLL's own knowledge of the keys and the names (ReportGuard) and by
// its shape; the look at the whole text comes after that, and is there for a mistake of ours. GraceUI copies it in both
// views and downloads it in the browser, and tells EldenNet nothing of either; in game its Save sends `report.save`,
// which goes to the DLL (take_report_save) and is answered once the file is written (report_saved).
inline constexpr std::string_view kReportTopic = "report";
inline constexpr std::string_view kReportSave = "report.save";
// The two buttons that open a folder in the PC's Explorer (from this PC alone): System › Logs' for the log files, and
// Voice › Text-to-speech's for the player's recordings (voice.hpp's kVoiceFolder), made if it isn't there. The DLL does
// it (take_folder) and says how it went (folder_opened). With kCustomFolder as its id, from Custom voice samples: the
// folder of the voices that the player brought (O277).
inline constexpr std::string_view kLogsOpen = "logs.open";
enum class Folder : std::uint8_t { Logs, Voices };
struct FolderAsk {
  Folder which = Folder::Logs;
  bool custom = false;  // with Voices: the custom voices', inside it
};
// And its button before that one (O258): every log in one .7z, which the DLL packs on a thread of its own
// (take_logs_pack). For a page in the browser of this PC it is handed over with the answer, and the browser saves it as
// any download: nothing of it is written here. For the menu in the game, which can save nothing, it stands in the logs'
// folder, which opens; and so it does with a GraceUI that hands over no file, or an archive past its bound.
inline constexpr std::string_view kLogsPack = "logs.pack";
enum class LogsTo : std::uint8_t { Folder, Browser };
// An answer with a file (GraceUI's answer_file): the Overlay hands it over.
struct FileAnswer {
  std::uint64_t reply = 0;
  std::string frame;    // the result, ok
  std::string refused;  // the answer in its place, where GraceUI takes no such file
  std::string name;
  std::vector<std::uint8_t> bytes;
};
inline constexpr std::string_view kLogsFolder = "%APPDATA%\\EldenNet\\logs";
inline constexpr std::string_view kVoicesFolder = "%APPDATA%\\EldenNet\\voices";
inline constexpr std::size_t kReportWhatMax = 2000;  // characters: the form's prose field's max (D251)
inline constexpr std::size_t kReportLogLines = 30;   // the log's newest lines in the preview
inline constexpr std::string_view kReportFolder = "%APPDATA%\\EldenNet\\reports";  // as the answer names it (PV5)

// What the DLL alone knows of what a report must not hold: the keys, the names the PC knows its user and itself by, the
// playthrough's name and the player's own servers. It gives texts back masked, and never says what it found.
class ReportGuard {
 public:
  ReportGuard() = default;
  ReportGuard(const ReportGuard&) = delete;
  ReportGuard& operator=(const ReportGuard&) = delete;
  // The text with each of those replaced; `typed` for the player's own words, where anything shaped like a key goes
  // too.
  [[nodiscard]] virtual std::string masked(std::string_view text, bool typed) const = 0;
  // Whether a key's value stands in the text.
  [[nodiscard]] virtual bool holds_key(std::string_view text) const = 0;

 protected:
  ~ReportGuard() = default;  // never deleted through this
};

// The report to save, as its preview's `share` had it, for the DLL to write.
struct ReportSave {
  std::string file;  // "eldennet-report-2026-11-25.txt"
  std::string text;
};

// A long command the space took (selftest.run, models.list) or a change of providers.toml or secrets.toml it asked for
// (providers.add, providers.use, providers.remove, providers.key), Pause AI (ai.pause) or Write lines now
// (pools.prebake): answered `ok` at once, for the DLL to make; its progress and its outcome reach the views through the
// facts. A key's value travels in `key` alone, for the DLL to store and overwrite.
struct AiRequest {
  enum class Kind : std::uint8_t {
    SelfTest,   // "Try every job"
    ListModels,  // "Look again": `id`'s models, or every provider's
    AddOwn,     // a provider of the player's own: `base_url`, checked here, and `name`, empty when they gave none
    UseForAll,  // every job on `id`: on a service of the presets, their models; else on the model it holds loaded
    Remove,     // `id`, with its key where no other provider names it; its jobs move to what is left
    SetKey,     // `id`'s key: `key`; `id` may be a service EldenNet offers, which is added with it
    ClearKey,   // `id`'s key, cleared
    Pause,      // Pause AI for this session (kPauseCommand): `on`
    Prebake,    // "Write lines now" (kPrebakeCommand)
  };
  Kind kind = Kind::SelfTest;
  std::string id;
  std::string name;       // AddOwn: as the player calls it
  std::string base_url;   // AddOwn: as en-proto's check_base_url wrote it
  bool local = false;     // AddOwn: http:// to this PC or to a private address of the home network
  bool on = false;        // Pause: on, or off
  std::string key;        // SetKey: the key as typed, spaces round it taken off: never logged, published or kept here

  bool operator==(const AiRequest&) const = default;
};

// What happened at the space on a step, for the DLL's log: our own words only (topic and command names are the space's
// declared ids; a key is a setting's key; never a value).
struct SpaceNote {
  enum class What : std::uint8_t { Watched, Unwatched, Command };
  What what = What::Watched;
  std::string topic;   // Watched, Unwatched: the topic (a family's member: its family); Command: the command's name
  std::string key;     // Command: the setting's key or the reset's target, if any; Watched, Unwatched: a member's key
  std::string result;  // Command: "ok" or the error code
};

// The topic of a frame of ours, as the pages declare it: a family's stands for all its members, whose own words (a
// person's, a journey's) are not for a log. Empty for a text that is no frame.
[[nodiscard]] std::string topic_of(std::string_view frame);

class Space {
 public:
  // Reads the settings description (settings_description()); valid() is false if it fails, a defect en_overlay_tests
  // would have caught. Every value starts at its default.
  Space() : Space(settings_description()) {}
  // The same over another settings description (the tests', for setting types this slice does not have).
  explicit Space(std::string_view description);

  [[nodiscard]] bool valid() const noexcept { return valid_; }

  // ---- The settings it describes, by key, as JSON values. The DLL sets them from settings.toml as read at the start.
  // A secret's is held and published as its status alone, "set" or "" (the AI pages' keys).
  void set_value(std::string_view key, const nlohmann::json& value);
  // One the player wrote into the file by hand while the game runs (ARCH §11.6): shown from now on, and no change of
  // the pages' to write. False, and nothing changed, for a key it has none of, a secret, or a value outside its
  // description.
  bool set_by_hand(std::string_view key, const nlohmann::json& value);
  [[nodiscard]] const nlohmann::json& values() const noexcept { return values_; }
  [[nodiscard]] bool has_setting(std::string_view key) const;

  // ---- GraceUI's events (D169): each frame as poll gave it.
  void watched(std::string_view sub_frame);
  void unwatched(std::string_view unsub_frame);
  [[nodiscard]] bool watching(std::string_view topic) const { return watched_.count(std::string(topic)) != 0; }
  // A view's command, validated here and answered at once, exactly once: the result frame to hand to `answer`. Nothing
  // it does takes long in this slice; a later long command answers at once and publishes its progress (§23 item 4).
  // `facts` says whether settings.toml may be written (not while the file the player wrote was refused).
  [[nodiscard]] std::string command(std::string_view cmd_frame, const SpaceFacts& facts) {
    return command(cmd_frame, facts, 0);
  }
  // The same with GraceUI's reply handle, for the commands answered later (the profile editor's, characters.hpp): an
  // empty result means the command went to the DLL, which answers it through answer_profile, once.
  // `file`: what came with the command, taken by the one that has a use for it (voice.add).
  [[nodiscard]] std::string command(std::string_view cmd_frame, const SpaceFacts& facts, std::uint64_t reply,
                                    std::vector<std::uint8_t>* file = nullptr);
  // AI › Models and servers' two rows of each job (`slots.<slot>.provider` and `.model`) as the facts have them: the
  // job's provider now, the preset's or the one chosen, and its model's name where one was given; and which jobs
  // providers.toml holds a pick for, the rows its `changed` list names (GraceUI D198). collect calls it when the facts' revision changes;
  // the tests and the fixtures call it too.
  void sync(const SpaceFacts& facts);

  // A setting a command changed, for the DLL to apply (its effect) and to write to settings.toml. A job's pick is one
  // change of its model row (`slots.<slot>.model`): the provider, with the model's name where the player typed one, or
  // neither, the job's [slots.<slot>] removed (a reset of either row).
  struct Change {
    std::string key;
    nlohmann::json value;
    std::string provider;  // a job's pick: who does it
  };
  [[nodiscard]] std::vector<Change> take_changes();
  [[nodiscard]] std::vector<AiRequest> take_requests();
  [[nodiscard]] std::vector<SpaceNote> take_notes();
  // The profile editor's commands the space took (characters.hpp), for the DLL to make; its answers, queued for the
  // Overlay to hand to GraceUI with their reply handles.
  [[nodiscard]] std::vector<ProfileRequest> take_profile_requests() { return characters_.take_requests(); }
  void answer_profile(const ProfileRequest& request, const ProfileAnswer& a) { characters_.answer(request, a); }
  [[nodiscard]] std::vector<std::pair<std::uint64_t, std::string>> take_answers();
  // The report the player saves in game, for the DLL to write; and its answer once that is done: the name the file took
  // (another of the day may stand there), or "" when it could not be written. One at a time.
  [[nodiscard]] std::optional<ReportSave> take_report_save() { return std::exchange(report_save_, std::nullopt); }
  void report_saved(std::string_view file);
  // The folder the player asks to see, for the DLL to open; and its answer. One at a time, whichever it is.
  [[nodiscard]] std::optional<FolderAsk> take_folder() { return std::exchange(folder_, std::nullopt); }
  void folder_opened(bool ok);
  // T6: the same for all logs in one file, by its name, how many files it holds and its size; no name: it failed. With
  // the archive itself (`data`) it goes to the browser; without, it stands in the folder.
  // T6: voice.try, for the DLL to make.
  [[nodiscard]] std::optional<VoiceTry> take_voice_try() { return std::exchange(voice_try_, std::nullopt); }
  // Voice samples': what the player asked for, and whose recordings are shown now ("": nobody's, or the list alone).
  [[nodiscard]] std::vector<SampleRequest> take_sample_requests() { return std::exchange(sample_requests_, {}); }
  // T6: a sound file of the player's (voice.add), once, and what became of it: its answer waits for that.
  [[nodiscard]] std::optional<AddedFile> take_voice_file() { return std::exchange(voice_file_, std::nullopt); }
  void voice_file_ended(const FileEnded& how);
  [[nodiscard]] std::string_view sample_person() const;
  // Whether a page that shows the custom voices is open: their folder is looked at then.
  [[nodiscard]] bool custom_shown() const { return watching(kVoiceCustom); }
  [[nodiscard]] bool samples_shown() const {
    return watching(kVoicePeople) || watching(kVoiceLibrary) || custom_shown() || !sample_person().empty();
  }
  // Whether the search at the top of the menu is open (names.hpp): whoever it finds goes by the name shown now.
  [[nodiscard]] bool search_open() const;
  // T6: what the player asked for of the bigger search model.
  [[nodiscard]] std::optional<SearchAsk> take_search_ask() { return std::exchange(search_ask_, std::nullopt); }
  [[nodiscard]] std::optional<LogsTo> take_logs_pack() { return std::exchange(logs_pack_, std::nullopt); }
  // `pictures` of them are a test's (O265), and `left` more had no room.
  void logs_packed(std::string_view file, std::size_t files, std::uint64_t bytes, std::vector<std::uint8_t> data = {},
                   std::size_t pictures = 0, std::size_t left = 0);
  [[nodiscard]] std::optional<FileAnswer> take_file_answer() { return std::exchange(file_answer_, std::nullopt); }
  // The memory pages' forgets and transcripts the space took (memory.hpp), for the DLL to make.
  [[nodiscard]] std::vector<MemoryRequest> take_memory_requests() { return memory_.take_requests(); }
  // How a forget, or one memory's change (O282), ended, by its request's `ask` (MEM §9.5): its answer waits for the
  // store, so that "ok" means done. Gone: they no longer held that memory.
  enum class Forgot : std::uint8_t { Done, Refused, Failed, Gone };
  void forgotten(std::uint64_t ask, Forgot end);
  // The saved character the player chose in a page's header (saved.hpp), by its place in the facts' rows, for the DLL
  // to open.
  [[nodiscard]] std::optional<std::size_t> take_pick() noexcept { return std::exchange(pick_, std::nullopt); }

  // ---- First light, the first-run setup (setup.hpp): whether settings.toml says it was done (set at the start), and
  // true once, when the setup first asks to be shown, for the DLL's invitation.
  void set_setup_done(bool done) noexcept { setup_.set_kept(done); }
  // The Encyclopedia's whole book (encyclopedia.hpp), as settings.toml keeps it; the DLL makes the book by it.
  void set_book_whole(bool whole) noexcept { book_whole_ = whole; }
  [[nodiscard]] bool book_whole() const noexcept { return book_whole_; }
  [[nodiscard]] bool take_setup_invite() noexcept { return std::exchange(setup_invite_, false); }

  // ---- Tools › Workshop (workshop.hpp): whether Developer views are on, as the space publishes `debug.panel` (the
  // page follows it at once, GraceUI D258's shown_with); one of Augur's events for its stream, taken only while they
  // are on; and recording.set's requests, for the DLL.
  [[nodiscard]] bool workshop_on() const;
  void workshop_event(const proto::WorkshopEvent& e);
  [[nodiscard]] std::vector<RecordingRequest> take_recording_requests();
  [[nodiscard]] nlohmann::json workshop_rows() const { return workshop_.rows(); }

  // ---- Tools › Devkit, Game texts, Game map, Game pictures and Game models (devkit.hpp), for the DLL: whether the reader
  // may run at all (Developer views are on and the player has agreed to Safe use, since the dashboard opened), which of its
  // tools is open in a view, and, once each, whether the player asked for a check, and the text, the picture and the model
  // asked for last.
  [[nodiscard]] bool devkit_allowed() const { return devkit_agreed_ && workshop_on(); }
  [[nodiscard]] bool devkit_open() const { return watching(kDevkitTopic); }
  [[nodiscard]] bool devkit_texts_open() const { return watching(kDevkitTexts); }
  [[nodiscard]] bool devkit_map_open() const { return watching(kDevkitMap); }
  [[nodiscard]] bool devkit_pictures_open() const { return watching(kDevkitPictures); }
  [[nodiscard]] bool devkit_models_open() const { return watching(kDevkitModels); }
  [[nodiscard]] bool take_devkit_check() noexcept { return std::exchange(devkit_check_, false); }
  [[nodiscard]] std::optional<DevkitAsk> take_devkit_ask() noexcept { return std::exchange(devkit_ask_, std::nullopt); }
  [[nodiscard]] std::optional<DevkitPictureAsk> take_devkit_picture() noexcept {
    return std::exchange(devkit_picture_, std::nullopt);
  }
  [[nodiscard]] std::optional<DevkitModelAsk> take_devkit_model() noexcept {
    return std::exchange(devkit_model_, std::nullopt);
  }
  // A map's tile a view asks for (GraceUI D298), `frame` as the event has it. Every one is answered once: now, with
  // none or as a stale one, or later by the DLL, which has it from take_devkit_tiles.
  enum class TileGiven : std::uint8_t { None, Stale, Later };
  [[nodiscard]] TileGiven tile(std::string_view frame, const SpaceFacts& facts, std::uint64_t reply);
  [[nodiscard]] std::vector<DevkitTileAsked> take_devkit_tiles() { return std::exchange(devkit_tiles_, {}); }

  // ---- The logs stream: one of the log's lines (its text, `<event> key=value ...`, EldenNet's own), `t_ms` since T1's
  // start, and its level, the logger's. The ring holds the newest 500, whether or not anyone watches.
  void log_line(std::string_view text, std::uint64_t t_ms, LogLevel level);

  // ---- Each wake: the frames to publish now, in order. A topic nobody watches gets none (D169); a watched state
  // topic gets its body when it first is watched and whenever it changes, no oftener than its rate (GraceUI DESIGN
  // §6.5); the watched logs stream gets its rows from the oldest held, then each new row, in batches of at most 100.
  void collect(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames);

  // ---- The bodies, as collect publishes them (the tests and the fixtures read them).
  [[nodiscard]] nlohmann::json body(std::string_view topic, const SpaceFacts& facts) const;
  [[nodiscard]] nlohmann::json book_body(std::string_view topic, const SpaceFacts& facts) const;
  [[nodiscard]] nlohmann::json settings_body() const;
  [[nodiscard]] nlohmann::json log_rows() const;  // every row held, oldest first

 private:
  struct Setting {
    std::string key;
    std::string type;
    nlohmann::json fallback;  // its default
    std::vector<std::string> choices;
    double min = 0;
    double max = 0;
    bool bounded = false;
    std::string third;  // a tri-state's third value
    std::string home;
    bool locked = false;
  };
  static bool fits(const Setting& s, const nlohmann::json& value);  // whether the setting takes such a value
  struct Topic {
    std::uint64_t rev = 0;
    std::string last;           // the body last published, as text
    std::uint64_t last_ms = 0;  // when
    bool fresh = false;         // watched since its last publish: publish now, changed or not
  };
  struct Row {
    std::uint64_t seq = 0;
    std::string time;
    std::string line;
    LogLevel level = LogLevel::Info;
  };
  // A row as the logs stream sends it: its seq, time, scrubbed line and level (GraceUI D257).
  [[nodiscard]] static nlohmann::json log_row(const Row& r);
  // Docs' documents (docs.hpp): `docs.list` and each watched `docs/<id>`, published when watched and, for About, when
  // its slots' values change.
  void collect_samples(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames);
  void collect_docs(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames);
  // Tools › Bug report: its three commands, and the preview's body.
  std::string report_command(const nlohmann::json& id, std::string_view name, nlohmann::json& args,
                             const SpaceFacts& facts, std::uint64_t reply);
  // Tools › Workshop: recording.set, and its topics' frames (cleared the moment Developer views go off).
  std::string workshop_command(const nlohmann::json& id, const nlohmann::json& args);
  void collect_workshop(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames);
  // The maps' revisions (devkit.hpp), published to a new watcher and whenever one changes, also one that was watched
  // and no longer is: that is what lets GraceUI's tiles go once the reader has.
  void collect_devkit_maps(const SpaceFacts& facts, std::vector<std::string>& frames);
  [[nodiscard]] std::uint32_t devkit_map_of(const SpaceFacts& facts, std::size_t sheet) const;
  // The commands of Tools › Devkit and its viewers.
  std::string devkit_command(const nlohmann::json& id, std::string_view name, const nlohmann::json& args,
                             const SpaceFacts& facts);
  // AI › Payloads' members (payloads.hpp): each watched one when its call changed, at most every 250 ms; for a call
  // the record does not keep, payload_gone() once ("This call is no longer kept.").
  void collect_payloads(const SpaceFacts& facts, std::uint64_t now_ms, std::vector<std::string>& frames);
  nlohmann::json report_body(const SpaceFacts& facts) const;
  nlohmann::json pacing_body() const;  // kPacingWords
  // Whether the player changed a setting from what this version ships (GraceUI D198).
  bool is_changed(const Setting& s) const;

  const Setting* find(std::string_view key) const;
  std::string answer(const nlohmann::json& id, std::string_view error, std::string_view detail) const;
  std::string set(const nlohmann::json& id, const nlohmann::json& args, const SpaceFacts& facts);
  std::string reset(const nlohmann::json& id, const nlohmann::json& args, const SpaceFacts& facts);
  std::string ai_command(const nlohmann::json& id, std::string_view name, nlohmann::json& args,
                         const SpaceFacts& facts);
  [[nodiscard]] SetupFacts setup_facts(const SpaceFacts& facts) const;
  void change(const Setting& s, const nlohmann::json& value);
  nlohmann::json settings_description_json_;
  std::vector<Setting> settings_;
  nlohmann::json values_ = nlohmann::json::object();
  std::uint64_t settings_rev_ = 0;  // each change
  std::set<std::string> watched_;
  std::map<std::string, Topic> topics_;
  std::deque<Row> rows_;
  std::uint64_t next_seq_ = 1;
  std::uint64_t logs_sent_ = 0;    // the last row's seq the watched logs stream has had, 0 for none
  std::vector<Change> changes_;
  std::vector<AiRequest> requests_;
  std::vector<SpaceNote> notes_;
  bool synced_once_ = false;  // collect has set the model rows from the facts
  std::uint64_t synced_ = 0;   // from the facts of this revision
  std::set<std::string, std::less<>> picked_;  // the jobs providers.toml holds a pick for, as the facts said
  Characters characters_;  // the Characters pages and the profile editor (characters.hpp)
  MemoryPages memory_;     // the memory pages (memory.hpp)
  std::string about_slots_;  // About's slots' values when it was last published (collect_docs)
  std::string report_what_;  // the player's words for the bug report, masked: in memory, for it alone
  std::set<std::string, std::less<>> report_off_;  // the optional parts of the bug report left out
  std::optional<ReportSave> report_save_;          // the report to save, until the DLL takes it
  std::optional<std::pair<std::uint64_t, nlohmann::json>> report_saving_;  // the save on its way: its reply, its id
  std::optional<FolderAsk> folder_;                                           // the folder to open, until taken
  FolderAsk opening_which_;                                               // the one on its way
  std::optional<std::pair<std::uint64_t, nlohmann::json>> opening_;        // its reply, its id
  std::optional<VoiceTry> voice_try_;                                      // one sentence to try, until taken
  std::vector<SampleRequest> sample_requests_;                             // Voice samples', until taken
  std::optional<AddedFile> voice_file_;                                    // the player's, until taken
  struct Adding {
    std::uint64_t reply = 0;
    nlohmann::json id;
  };
  std::optional<Adding> adding_;                                           // and the answer it waits for
  // Each watched voice.person as last published: SampleFacts::change, and how their try stood.
  std::map<std::string, std::pair<std::uint64_t, std::string>> samples_sent_;
  std::optional<SearchAsk> search_ask_;                                    // the search model's, until taken
  std::optional<LogsTo> logs_pack_;                                        // the logs to pack, until taken
  std::optional<FileAnswer> file_answer_;                                  // until the Overlay has it
  std::optional<std::pair<std::uint64_t, nlohmann::json>> logs_packing_;   // as opening_
  std::vector<std::pair<std::uint64_t, std::string>> answers_;             // the space's own late answers
  struct Forgetting {
    std::uint64_t reply = 0;
    nlohmann::json id;
    bool one = false;  // one memory's change
  };
  std::map<std::uint64_t, Forgetting> forgetting_;  // the forgets and changes on their way, by ask
  std::uint64_t forget_seq_ = 0;
  Workshop workshop_;           // Tools › Workshop's events stream (workshop.hpp)
  bool workshop_was_on_ = false;  // Developer views at the last collect: going off clears what was published
  // Each watched payload member's call revision when it was last published; a member's entry, and the body its Topic
  // last published, go when it is no longer watched (PV4: nothing of a payload is kept past its use).
  std::map<std::string, std::pair<std::uint64_t, std::uint64_t>> payload_revs_;
  std::vector<RecordingRequest> recording_requests_;
  Setup setup_;                // First light: where the player is among its steps (setup.hpp)
  bool setup_invite_ = false;  // it has just asked to be shown
  bool book_whole_ = false;    // the Encyclopedia shows the whole book (encyclopedia.hpp)
  bool lines_asked_ = false;   // "Write lines now" was taken this session
  std::optional<std::size_t> pick_;  // the saved character asked for
  bool devkit_agreed_ = false;       // to Safe use, until the dashboard closes
  bool devkit_check_ = false;        // Check my game was pressed
  std::optional<DevkitAsk> devkit_ask_;  // Game texts: the text asked for
  std::optional<DevkitPictureAsk> devkit_picture_;  // Game pictures: the picture asked for
  std::optional<DevkitModelAsk> devkit_model_;      // Game models: the model and the view asked for
  struct DevkitRevision {
    std::uint32_t rev = 0;  // published last; 0: none yet
    std::uint32_t of = 0;   // whose tiles it has (devkit_shows); 0: nobody's
  };
  std::array<DevkitRevision, kDevkitSheets.size()> devkit_revisions_{};
  std::vector<DevkitTileAsked> devkit_tiles_;  // of the maps and the two squares: asked for by the views
  bool valid_ = false;
};

// The time since T1's start as the log page shows it: "0:12:03".
[[nodiscard]] std::string clock_of(std::uint64_t ms);
// A request's slot as the player reads it, the job it does: "Dialogue", "Combat"; empty for none of them.
[[nodiscard]] const char* job_words(std::string_view slot) noexcept;
// A log line as the logs stream holds it: any run of 17 digits starting 7656119 (a SteamID64's shape) "redacted" (PV5).
[[nodiscard]] std::string scrubbed(std::string_view line);
// A text scrubbed as the bug report's are: a SteamID64's shape, and each word shaped like a path or a local address,
// "redacted"; spaces and line breaks kept (PV5). Workshop's prompt and reply go through it.
[[nodiscard]] std::string words_scrubbed(std::string_view text);
// What stands in a text that a shared bug report never holds, by its shape: "Steam account number", "path", "address"
// (a link's, or a home network's) or "key"; empty for none. EldenNet's own words pass it, its versions among them.
[[nodiscard]] std::string_view report_never(std::string_view text);
// Whether an id a server listed may be one of a picker's choices: 1 to 200 bytes, and nothing that looks like a path
// (a local server's ids can be its model files' paths, which hold the Windows user name: PV5).
[[nodiscard]] bool pickable(std::string_view id) noexcept;

}  // namespace en::overlay
