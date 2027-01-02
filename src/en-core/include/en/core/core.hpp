#pragma once
// en-core's v0.1 slice (the first in-game build, part 5): the lifecycle (ARCH §9, without the store), the gate
// (ARCH §5.1, gate.hpp) and the ladder's first levels, L1 and L2, with Dormant over them (ARCH §6.8). Pure: no I/O, no
// threads, no clocks and no Win32 (ARCH §2.3); the time is the snapshots' own `mono_ms` and the `now` it is given.
//
// The core steps on each input in the order the shell drains them (ARCH §1.3: C2's lifecycle messages, then C1's
// snapshot): `Core::step(CoreInput, Mono)` answers its Outputs, which say what the shell does (the game commands, C15's
// `ai_allowed`) and what the player sees (the banner, the badge), and what changed on this step. Everything the slice
// derives from snapshots can be rebuilt from the next ones, so a lost lifecycle message costs nothing (C2).
//
// What waits for later parts: the store (Playthrough → InWorld waits for `DbResult::Opened` once it exists; here it
// follows at once), barks, memory and the rest of the content.
//
// The first conversation (WHY§364; part B): the surfaces' events (proto::UiEvent, C7), the model client's events
// (proto::LlmEvent, C10) and its health (proto::NetHealth) go in; what the surfaces show (proto::UiModel, C6), the
// requests to send and cancel (C9) and the step's commits come out. The conversation (conversation.hpp) runs on every
// step after Augur, with the personas of the content the shell loaded (load_content); its commits go to the core's
// event log in memory in the same step (event_log.hpp; the store, v0.3, takes its place). The model client's health
// takes the ladder to L3 or L4 (ARCH §6.8), and a conversation needs L3 or above.
//
// Augur (en-augur, ARCH §8; part 11) runs in every step, before anything that consumes the step's events: the slice
// judges the input first (the gate, the phases, the ladder), because Augur's Lifecycle source reads what it changed on
// the same step, and then Augur takes the same input and answers the step's events, which the bus dispatches (none of
// v0.1's subsystems subscribes yet) into Outputs::events. AugurView is what en-core supplies Augur.
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "en/augur/augur.hpp"
#include "en/augur/bus.hpp"
#include "en/core/barks.hpp"
#include "en/core/behaviour.hpp"
#include "en/core/companions.hpp"
#include "en/core/content.hpp"
#include "en/core/conversation.hpp"
#include "en/core/event_log.hpp"
#include "en/core/fates.hpp"
#include "en/core/game_question.hpp"
#include "en/core/gate.hpp"
#include "en/core/heard.hpp"
#include "en/core/identity.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/lived.hpp"
#include "en/core/memory_job.hpp"
#include "en/core/met.hpp"
#include "en/core/names.hpp"
#include "en/core/own_lines.hpp"
#include "en/core/pool_path.hpp"
#include "en/core/predicates.hpp"
#include "en/core/purchase.hpp"
#include "en/core/scene.hpp"
#include "en/core/seen.hpp"
#include "en/core/situation.hpp"
#include "en/core/speak.hpp"
#include "en/core/store_path.hpp"
#include "en/core/taken_lines.hpp"
#include "en/core/talk_rows.hpp"
#include "en/core/talk_watch.hpp"
#include "en/core/there.hpp"
#include "en/core/triggers.hpp"
#include "en/core/turning.hpp"
#include "en/core/visits.hpp"
#include "en/core/way_in.hpp"
#include "en/core/who.hpp"
#include "en/proto/command.hpp"
#include "en/proto/lifecycle.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/pools.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

// The lifecycle's phases (ARCH §9). Dormant is not one of them: it is the gate's orthogonal region (State::dormant).
enum class Phase : std::uint8_t {
  Gate,         // T1 is still starting EldenNet: no DataReady yet
  Banner,       // T1 stopped at a banner (unknown build, anti-cheat, readiness, discovery, registration, first tick)
  Ready,        // the task is registered and ticking, and phase A passed
  Title,        // at the title screen
  Playthrough,  // a playthrough identified (with the store, until its database is open)
  InWorld,      // in a world
  Loading,      // between worlds
};

// The ladder (ARCH §6.8). Off never reaches the core (T1 exits). The values only grow: a level at or above L2 allows
// the model client's calls (C15), and one at or above L3 allows speech.
enum class Level : std::uint8_t {
  Starting,  // neither yet: T1 has neither reached Ready nor stopped
  L1,        // AI off: a banner says why
  L2,        // observing: the task ticks and the structural groups passed phase A
  L3,        // L2, a healthy dialogue model (NetHealth), and an optional group tripped or a part of the core off
  L4,        // L2, a healthy dialogue model, and every group up
};

// Why EldenNet stopped at L1 (ARCH §3.2, §5.4, §10.3).
enum class BannerReason : std::uint8_t {
  UnknownBuild,     // the gate refused the build
  AntiCheat,        // an anti-cheat module, at init or later (§5.3)
  NotStarted,       // the game did not finish starting within 120 s (WaitWindow, WaitEngine)
  DiscoveryFailed,  // a required item missing after the last retry
  RegisterFaulted,  // the one register_task call faulted
  Inert,            // the first tick's group check or a phase-A test failed, or no tick in 30 s
  SessionFailed,    // the `session` group failed its self-test or tripped
  TaskTripped,      // the task or a structural group tripped
  SpikeRun,         // a spike run of GraceUI's observer (S0-E, S4): T1 stops at Register and calls nothing
  CoreFault,        // an exception left Core::step (R8): the shell put a new core in its place, for this banner alone
};

// The parts of a step whose exception stays their own (ARCH R8, §1.2): the first lets go of what the part was doing,
// the second turns the part off for the session. One anywhere else leaves step(), and the core with it (CoreFault).
enum class Part : std::uint8_t {
  Conversation,  // the talk with one character; off, the key opens none, and a third time its step is no longer run
  Remarks,       // whatever is said unasked, and the call-out
  Memories,      // the memory and lived jobs; what is said is still recorded
  Lines,         // the bark pools' job
};
inline constexpr std::size_t kPartCount = 4;
[[nodiscard]] const char* to_string(Part p) noexcept;  // "conversation", "remarks", "memories", "lines"
// What an exception was, in one word for the log: its class, with nlohmann's number ("json.302"). Never its message,
// which may quote what was read. Called inside a handler.
[[nodiscard]] std::string fault_word();

[[nodiscard]] const char* to_string(Phase p) noexcept;         // "gate", "banner", "ready", "title", ...
[[nodiscard]] const char* to_string(Level l) noexcept;         // "starting", "L1", "L2", "L3", "L4"
[[nodiscard]] const char* to_string(BannerReason r) noexcept;  // "unknown_build", "anticheat", ...

// What the player reads (ARCH §5.4, §10.3). `build` is the game build as players know it ("2.x.y.z"); `reason` the
// fixed words T1 gives with DiscoveryFailed, RegisterFaulted and Inert. The texts are ours.
[[nodiscard]] std::string banner_text(BannerReason r, std::string_view build, std::string_view reason);
// DiscoveryFailed's reasons that are EldenNet's own files for the game's builds (gal/), missing or damaged: a fresh copy
// of EldenNet mends them, and no update has to come.
[[nodiscard]] constexpr bool own_files_reason(std::string_view reason) noexcept {
  return reason == "files" || reason == "gal_files" || reason == "builds_file" || reason == "no_builds_file";
}
inline constexpr std::string_view kBadgeMultiplayer = "EldenNet paused (multiplayer)";

// A banner from T1, before or instead of DataReady (ARCH §1.4: "Banner(reason) → L1").
struct BootBanner {
  BannerReason reason = BannerReason::UnknownBuild;
  std::string detail;  // fixed words for the reason's %s, never text from the game

  friend bool operator==(const BootBanner&, const BootBanner&) = default;
};

// A playthrough's identity: what PlaythroughReady carries that tells one character from another (the key of DESIGN
// §10.5 is made from these, with the SteamID, by the store). The name stays in the core; nothing here writes it.
struct PlaythroughId {
  std::uint8_t slot = 0;
  proto::PlayerName name;
  std::uint8_t archetype = 0;
  std::uint8_t keepsake = 0;

  friend constexpr bool operator==(const PlaythroughId&, const PlaythroughId&) = default;
};

struct CoreInput {
  struct Tick {};  // C16: the 100 ms tick, for time that passes with no snapshot
  // Pause AI for this session (D15; PAGES §4.6.1): on, the ladder stands at L2 with the reason "AI paused" and no model
  // request goes out (ARCH §1.5, §6.8); off, it climbs back to what the rest of the state gives. Never stored: every
  // core starts with it off.
  struct Pause {
    bool on = false;
  };
  // The account the shell found under the saves folder (MEM §8.2): with it, each playthrough opens its file. It names
  // the player's account, so it is never recorded or logged. 0: the shell looked and found none (MEM §8.2 step 4):
  // memory is off for the session, with a toast at the first playthrough.
  struct Account {
    std::uint64_t steamid64 = 0;
    std::string why = {};  // MEM §8.2's reason, as the shell names it (one, newest, changed): recorded in meta
    bool pools = false;    // T9 holds the bark pools' file (NPC §9.5; pool_path.hpp): its generated lines serve
  };
  // History › Memories' Forget (MEM §9.5; PAGES §4.6.5), through the space's one command path: one persona of the
  // journey, or the whole journey when `persona` is empty. A talk open with whom it is about ends first, on the same
  // step (Core::rests_on; WHY§2122). Refused where no file is open on that journey (Core::can_forget).
  // `ask` comes back with how it ended (Outputs::forgot).
  struct Forget {
    std::uint16_t journey = 1;
    std::string persona;
    std::uint64_t ask = 0;
  };
  // One memory taken away or worded anew, likewise (O282): its item as the store names it (db::ChangeMemory), and the
  // new words, or none and it goes; a weight alone waits for no talk. Refused as a Forget is, for an item nobody could
  // hold, and for words of nothing or
  // more than its kind takes (proto::db::item_words_max). `ask` comes back with how it ended (Outputs::forgot).
  struct ChangeMemory {
    std::uint16_t journey = 1;
    std::string persona;
    std::string item;
    std::optional<std::string> text;
    std::uint64_t ask = 0;
    std::optional<double> weight = {};  // how much it matters to them, its words kept (db::ChangeMemory)
  };
  // The shell's spill ring (MEM §8.6) when it changes: `behind`, events not being saved (a toast as it turns on);
  // `pages_held`, the ring full, so the chat shows no new page until it drains (they wait, as for a hidden overlay).
  struct StoreBacklog {
    bool behind = false;
    bool pages_held = false;
  };
  // The player's answer to the rollback choice (MEM §9.1); the panel that asks is slice 3's.
  struct MemoryChoice {
    proto::db::Choice choice = proto::db::Choice::Forget;
  };
  // A picture GraceUI took for one of the journey's moments (S14.3.e; WHY§1129; GraceUI D369), its capture ended ok:
  // the store records it (db::PutPicture), for the journey's count and for naming a step's picture. Its pixels are
  // GraceUI's; nothing of them comes here.
  struct Picture {
    std::uint16_t journey = 1;
    proto::EventId event = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
  };
  // A character's portrait GraceUI took, its capture ended ok (O243; Core::portrait_due): noted with the journey, so
  // that no other is asked until the save is taken back past it.
  struct PortraitTaken {
    std::uint16_t journey = 1;
    std::string persona;
  };
  // AI › Models and servers' "Write lines now" (PAGES §4.6.2; NPC §9.5's pre-bake; pool_path.hpp), through the
  // space's one command path, which refused it unless the pools may run. Never stored: it lasts until done or the
  // session ends.
  struct Prebake {};
  // The dashboard with the game closed (O76; proposal 0014 §4): the first input of a core with no game to read. From
  // then on it asks no model for anything, says nothing, writes nothing and sends the game nothing. What it still takes
  // is the account, the saved character to look at, the store's answers, the model client's health, Pause AI and the
  // tick; any other input is let go. Refused once the core has heard of a game.
  struct OffGame {};
  // The game's own lines ahead of somebody's talk (proposal 0017), as the reader follows its script: whose body, the
  // lines in order up to where the script waits; none, when it has nothing to say or isn't known. The newest counts.
  // The rest answers Outputs::talk_want (O267): for which talk, how many answers it was asked with, and where the
  // script waits for the Tarnished's choice, what may be chosen and the lines behind each.
  struct GameLines {
    proto::ChrHandle body;
    std::vector<GameLine> ahead;
    std::uint32_t talk = 0;
    std::uint32_t choices = 0;
    std::vector<TalkAhead::Answer> answers = {};
    bool ends = false;  // the talk is over behind them (TalkAhead)
  };
  // What the list of the one named by Outputs::rows_want holds now (talk_rows.hpp; O285), whenever that changes; none,
  // when it isn't known any more.
  struct Rows {
    TalkRows rows;
  };
  // A window of the game's that waits for the Tarnished's answer (game_question.hpp; O286), as it comes up and whenever
  // something of it changes; with nobody's body once none is up. While a talk of the game's runs, Outputs::rows_want
  // names the one it is with.
  using Question = GameQuestion;
  // How the choice that Outputs::choose asked for ended.
  struct Chosen {
    std::uint32_t id = 0;  // the question's
    ChoiceEnd end = ChoiceEnd::Done;
  };
  // And how the press of the talk key that Outputs::open_talk asked for ended, with whom.
  struct TalkOpened {
    proto::ChrHandle body;
    TalkEnd end = TalkEnd::Opened;
  };
  // The goods of the shop that is open beside somebody, whenever what is for sale changes (purchase.hpp); and how the
  // purchase that Outputs::buy asked for ended.
  struct WaresNow {
    std::vector<WareNow> wares;
    bool own = false;  // the player's own things that may be sold for them, and not a shop's goods
  };
  struct BuyOver {
    BuyGood good;  // as it was asked for (Outputs::buy)
    BuyEnd end = BuyEnd::Untold;
  };
  // For the tests alone, and a probe build's own switch: the part's next run throws, or the step itself without one.
  struct Break {
    std::optional<Part> part;
  };
  // Off game alone: the saved character whose file the pages show (StorePath::browse); an empty `fp8` closes it.
  struct Browse {
    std::uint8_t slot = 0;
    std::string fp8;
  };
  // C1's snapshot, C2's lifecycle message, T1's banner, the tick; then the surfaces' event (C7), the model client's
  // event (C10) and the model client's health, which the shell passes when it changes; and the player's Pause AI.
  // Then the store's answers (C8, in order), the account, the answer to the choice and the spill ring's state; a
  // forget the pages asked, a picture GraceUI took, and "Write lines now". Then the two of the dashboard off game, the
  // game's own lines, which of them are hidden and how the voice stands, whenever that changes.
  std::variant<std::unique_ptr<proto::WorldSnapshot>, proto::Lifecycle, BootBanner, Tick, proto::UiEvent,
               proto::LlmEvent, proto::NetHealth, Pause, proto::DbResult, Account, MemoryChoice, StoreBacklog, Forget,
               ChangeMemory, Picture, PortraitTaken, Prebake, OffGame, Browse, GameLines, HushNow, Rows, Question,
               Chosen, TalkOpened, WaresNow, BuyOver, proto::SpeechNow, Break>
      payload;
};

inline constexpr Mono kWaitsLongMs = 30'000;  // a world shown for this long and not read: the pages say so (State)

// Where the slice stands after a step: what the status block and the debug view show.
struct State {
  Phase phase = Phase::Gate;
  Level level = Level::Starting;
  bool gate_open = false;
  Unclean gate_why = Unclean::Loading;  // the last snapshot's verdict
  bool dormant = true;                  // speech off: the gate is closed, or not in a world (§6.8)
  bool badge = false;                   // "EldenNet paused (multiplayer)" is up
  // The game has shown a world for kWaitsLongMs, and a part of it that EldenNet needs still isn't there or can't be read.
  // It goes on trying; the pages and the log say so meanwhile.
  bool waits_long = false;
  bool ai_paused = false;               // Pause AI is on (D15): L2 at most, for the reason "AI paused"
  bool off_game = false;                // the dashboard with the game closed (CoreInput::OffGame): it stays
  std::optional<BannerReason> banner;   // the L1 banner, once shown (it stays)
  std::uint64_t snapshots = 0;          // processed
  std::uint64_t playthroughs = 0;       // entered (a new identity each)

  friend constexpr bool operator==(const State&, const State&) = default;
};

// One change on a step, for the log and the recording: a phase left for another, the gate opening or closing, the
// level changing.
struct Change {
  enum class What : std::uint8_t { Phase, GateOpened, GateClosed, Level, Banner, Badge };
  What what = What::Phase;
  std::uint8_t from = 0;  // the old Phase or Level; for GateClosed the Unclean reason
  std::uint8_t to = 0;    // the new Phase or Level; for Banner the BannerReason; for Badge 1 up, 0 down
  Mono at = 0;            // the snapshot's mono_ms, or the step's now

  friend constexpr bool operator==(const Change&, const Change&) = default;
};

[[nodiscard]] const char* to_string(Change::What w) noexcept;

// One called to a fight beside the Tarnished, as the log tells it: a player's log is what shows whether the reader found
// everybody they called (Lodestar's round 53).
struct CalledNote {
  bool here = true;         // false: gone again, sent home or fallen
  std::string who;          // the persona, by id; "own": one the player wrote; empty: nobody of ours
  std::uint32_t row = 0;
  std::uint8_t type = 0;
  bool followed = false;    // the game's list of those near had left them out
  std::uint64_t handle = 0;  // for the core alone, never for the log
};

struct Outputs {
  // C4: SetTracked{} when the gate closes and when a world is left (§5.2, §9); and the speakers of the lines a label
  // may show (v0.4), at most eight, whenever they change, so that the render feed carries their heads (ARCH §7.4).
  std::vector<proto::GameCommand> game;
  bool ai_allowed = false;               // C15: network calls allowed (the gate open, and L2 or above)
  State state;
  std::vector<Change> changes;
  std::vector<StepSeen> steps;  // the steps' numbers borne out or not (step_watch.hpp): for the log and the recording
  // Augur's events of the step, in dispatch order (ARCH §8.9), then the conversation's commits as events, each with its
  // audience frozen (MEM §1.1): ConversationStarted, PlayerSaid, NpcSaid (at a reply's first page), ConversationEnded.
  std::vector<augur::Event> events;
  proto::UiModel ui;                 // C6: what the surfaces show after this step, whole (the newest wins)
  // C9: to submit, in order (Service::submit); none while !ai_allowed (C4) or while AI is paused (D15).
  std::vector<proto::LlmRequest> requests;
  std::vector<CallNote> calls;              // the conversation's notes of `requests`, for the calls' record (calls.hpp)
  std::vector<proto::RequestId> cancels;    // C9: live requests to cancel (Service::cancel)
  // Each Forget's end (MEM §9.5), once the store has answered: done; refused, a conversation being open or the journey
  // another by then; or failed, the store having changed nothing (no room for the backup it takes first, say).
  struct Forgot {
    enum class End : std::uint8_t { Done, Refused, Failed, Gone };  // Gone: they hold no such memory (`item`)
    std::uint64_t ask = 0;
    std::uint16_t journey = 1;
    std::string persona;  // empty: the whole journey
    End end = End::Done;
    std::string item = {};  // one memory's change (CoreInput::ChangeMemory); empty: a Forget
  };
  std::vector<Forgot> forgot;
  // The game's own lines a reply told on this step (proposal 0017), by the game's numbers: never for a log.
  std::vector<std::uint32_t> told_lines;
  std::vector<RemindNote> reminded;  // what the step's replies were given to remember (O283): for the log, counts alone
  std::vector<AgainNote> again;      // what was said before and said again (said_again.hpp): the same
  // The game's own talk in the person's own words (O267; taken_lines.hpp): what the reader is to find out, as long as
  // it stands; the game's lines that are to be hidden, and silent for so long, the whole list, for kTakenLeaseMs at a
  // time (HushNow answers); and what came of it, in numbers, for the log.
  std::optional<TalkWant> talk_want;
  std::vector<Hush> hide_lines;
  // Whose own list the reader is to follow, as long as it stands (O285): the partner of the talk, or whom the talk key
  // would reach. None: nobody's.
  std::optional<proto::ChrHandle> rows_want;
  std::vector<TakenNote> taken;
  // The answer that what the Tarnished said chose (O286), once: light its line in the game's window and choose it, and
  // tell by CoreInput::Chosen how that ended. And what came of the question, for the log.
  std::optional<ChosenAnswer> choose;
  std::vector<QuestionNote> question;
  // The game's own talk with somebody, to be opened by one press of its talk key, once (way_in.hpp);
  // CoreInput::TalkOpened says how that ended. And what came of the way in, for the log.
  std::optional<OpenTalk> open_talk;
  std::vector<WayNote> way;
  // One good to be bought on the page that the way in has just opened, once (purchase.hpp); CoreInput::BuyOver says how
  // that ended. And what came of "Buy", for the log.
  std::optional<BuyGood> buy;
  // What was asked for in an earlier step is taken back: nothing is pressed for it any more. Once it is chosen it is
  // followed to its end as ever, and its BuyOver is passed over here.
  bool buy_off = false;
  std::vector<BuyNote> bought;
  // Whom the game's body is turned for, for as long as it is said (O261; turning.hpp): told anew with every step.
  TurnOrder turn;
  // What the voice is to do, in order (SN09 V3; O260). A character's words: never logged, recorded or counted.
  std::vector<proto::SpeechOrder> voice;
  // The step's commits, already applied to the core's event log (log()): chat text, so never for a log file, a
  // recording or a numbers-only report (PV rules).
  std::vector<Commit> commits;
  std::optional<EndReason> ended;  // a conversation ended on this step
  std::optional<KeyNote> key;      // the talk key went down on this step, and what came of it: for the log
  std::optional<HeldNote> answer_held;  // an answer held back, going on or dropped on this step: for the log
  std::optional<bool> filmed;      // a filmed scene of the game's began or ended on this step (scene.hpp): for the log
  std::vector<CalledNote> called;  // who was called to a fight on this step, and who has gone again: for the log
  std::optional<std::uint32_t> spoke;  // the row of a body recorded as silent that the game's record named: for the log
  // C8: the requests for the store, in order (store_path.hpp). Chat text and the file's key: never logged.
  std::vector<proto::DbRequest> db;
  // The bark scheduler's notes of the step (barks.hpp; v0.4): each line admitted, shown or dropped, with its text, so
  // never for a log file, a recording or a numbers-only report (PV rules). The scenarios and the eval read them.
  std::vector<BarkNote> barks;
  // The parts of this step that threw (ARCH R8): for the log.
  struct Fault {
    Part part = Part::Conversation;
    bool off = false;  // for the session, from now on
    std::string word;  // fault_word()
  };
  std::vector<Fault> faults;
};

// What en-core supplies Augur (ARCH §8.1). The Tarnished classifies as Player; every other character by who.hpp's
// resolution (since v0.4): a persona of the loaded content as that persona, at the stage the knowledge's view gives
// it, its chat off where speech.toml or a built-in rule takes its voice; a card as that card with its variant; anything
// else as Mute (character profiles come with slice 6). A persona may perceive while it is conscious at its active
// stage, that stage does not mute it, and speech.toml lets it be perceived and remember (MEM §1.2; Augur checks it is
// alive); cards never do, so they never enter an audience. The predicates are v0.1's (predicates.hpp); the seed root
// is 0 until the store's playthrough key exists.
class AugurView final : public augur::AugurCtx {
 public:
  explicit AugurView(const Predicates& predicates) : predicates_(predicates) {}
  [[nodiscard]] augur::Subject classify(const proto::Chr& chr) const override;
  [[nodiscard]] bool eval(augur::PredicateId pred, const augur::EvalScope& at) const override;
  [[nodiscard]] bool persona_may_perceive(augur::PersonaId id) const override;
  // splitmix64's finaliser over the seed root, the event and the salt: deterministic, and the same in every build.
  // BLAKE3 (DESIGN's blake3(seed_root ‖ ev ‖ salt)) replaces it with the seed root; no v0.1 rule draws from it.
  [[nodiscard]] std::uint64_t rng(augur::EventId ev, std::uint32_t salt) const override;
  // PersonaAway's points (DESIGN §6.5): the core's, from the open file's facts (facts.hpp's away_watch).
  [[nodiscard]] std::span<const augur::AwayPoint> away_points() const override { return away; }
  // The companions with no body whom the Tarnished travels with (companions.hpp; O242): the core's, from the flags
  // read.
  [[nodiscard]] std::span<const augur::PersonaId> travelling() const override { return with; }

  std::optional<proto::ChrHandle> player;  // the Tarnished's handle at the last snapshot
  proto::Boss boss;                         // the boss bars at the last snapshot (built-in rule (a))
  PredicateFacts facts;
  std::uint64_t seed_root = 0;
  const Directory* directory = nullptr;  // the loaded content's personas; none before a load
  const KnowledgeView* known = nullptr;  // each persona's active stage
  const Identity* identity = nullptr;    // who may speak (who.hpp); not loaded before a load
  IdCache* cache = nullptr;              // its cache, the core's
  std::string build;                     // the game build's key, for the checks record ("" before it is known)
  std::span<const augur::AwayPoint> away;  // the core's away_, set before each step
  std::span<const augur::PersonaId> with;  // the core's taking_in_, set at each snapshot

 private:
  [[nodiscard]] std::size_t active_stage(std::size_t persona) const noexcept;
  const Predicates& predicates_;
};

// The rule files built into this build (content/eldenring/augur/*.toml, read at configure time): v0.1 has no content
// loader, so the shipped set is part of the binary.
struct BuiltinFile {
  std::string_view name;
  std::string_view text;
};
[[nodiscard]] std::span<const BuiltinFile> builtin_rule_files() noexcept;
// The shipped persona index and records (content/eldenring/identity/ and personas/), by their paths in the pack: the
// shell gives them to load_content as the shipped files, with the overrides folder's after them.
[[nodiscard]] std::span<const BuiltinFile> builtin_content_files() noexcept;
[[nodiscard]] std::vector<ContentFile> builtin_content();
// What the game's values mean, as Augur reads them (teams.toml's hostile set, DESIGN §5.3; the victory banners, §6.5;
// the throw states of a critical hit, §6.5; the open world's areas, ARCH §8.8). teams.toml joins with content.
[[nodiscard]] augur::WorldFacts world_facts();

struct ContentParts;  // content_parts.hpp

// The speech parts the core uses when it is given none: part A's sanitizer, lint, pager and prompt, the lint and the
// prompt over the loaded content's lexicon and templates (speech_content.hpp). Defined in core.cpp.
struct BuiltinSpeech;

class Core {
 public:
  // Loads the built-in rule set; a set that fails to load (a defect: en_core_tests loads it) leaves Augur with none,
  // and rule_errors() says why. Speech is the built-in parts.
  Core();
  // The same, with the caller's speech parts, which outlive the core (the tests and the eval).
  explicit Core(SpeechParts speech);
  ~Core();
  Core(const Core&) = delete;
  Core& operator=(const Core&) = delete;

  // One input. `now` is the core's mono time; a snapshot is judged by its own mono_ms.
  [[nodiscard]] Outputs step(CoreInput input, Mono now);

  [[nodiscard]] const State& state() const noexcept { return state_; }
  [[nodiscard]] const Gate& gate() const noexcept { return gate_; }
  [[nodiscard]] proto::Capabilities caps() const noexcept { return caps_; }
  [[nodiscard]] const std::optional<PlaythroughId>& playthrough() const noexcept { return current_; }
  // The fixed words T1 gave with its banner (for banner_text's reason), or empty.
  [[nodiscard]] const std::string& banner_detail() const noexcept { return banner_detail_; }
  [[nodiscard]] const augur::Augur& augur() const noexcept { return augur_; }
  [[nodiscard]] const augur::Bus& bus() const noexcept { return bus_; }
  [[nodiscard]] const std::vector<augur::RuleError>& rule_errors() const noexcept { return rule_errors_; }
  // Replaces the rule set (tests and tools); on any error the old set is kept and the errors are answered.
  std::vector<augur::RuleError> load_rules(std::span<const augur::RuleFile> files);
  // Loads the content the shell read (content.hpp), for the realm (identity.hpp: the DLL's is Game), and answers its
  // errors; on any error the old content is kept. The pack's prompts and lexicon load with it (speech_content.hpp), and
  // a pack whose prompts or lexicon fail is refused; the built-in speech's lint and prompt then read the new ones.
  // Before any load the core knows no persona, so no conversation opens.
  std::vector<ContentError> load_content(std::span<const ContentFile> files, Realm realm);
  // The same with the parts made already (content_parts.hpp): what load_content does once they are.
  void take_content(ContentParts parts);
  // The last load's warnings: disable.toml's ids that name nothing (S11.3.g), then the player's own records whose block
  // 2 passes its cap (WHY§388), which still render.
  [[nodiscard]] const std::vector<ContentError>& content_warnings() const noexcept { return content_warnings_; }

  [[nodiscard]] const Directory& directory() const noexcept { return directory_; }
  // The loaded content's NPC types (types.toml), for the page of every allowance; null before a load.
  [[nodiscard]] const TypeTable* npc_types() const noexcept { return identity_.loaded() ? &identity_.types() : nullptr; }
  // The last load's findings about the player's layers (profile.hpp): each layer's, a refused one's errors among them,
  // for the profile editor's states (S7.2.b).
  [[nodiscard]] const std::vector<LayerFinding>& layer_findings() const noexcept { return layer_findings_; }
  [[nodiscard]] const MemoryLog& log() const noexcept { return log_; }
  // The store's side (store_path.hpp): its mode, the choice's summary while it waits, the journey's facts.
  [[nodiscard]] const StorePath& store() const noexcept { return store_; }
  // What is wrong with the playthrough's memory now, for the pages: the file's troubles, no account to keep one under
  // (MEM §8.2), and the shell's spill ring behind (§8.6). None at the title or with They remember you off.
  [[nodiscard]] std::vector<MemoryTrouble> memory_troubles() const;
  // A part turned off for the session after an exception (ARCH R8), and what to do, for the pages; none for the pools',
  // whose card says it.
  [[nodiscard]] bool off(Part p) const noexcept { return faults_[static_cast<std::size_t>(p)] >= 2; }
  [[nodiscard]] std::vector<MemoryTrouble> part_troubles() const;
  [[nodiscard]] const PoolPath& pools() const noexcept { return pools_; }
  // AI › Models and servers' Combat lines card (PAGES §4.6.2): the pools' state as the last step left it, and counts
  // per card that may speak; never a line.
  [[nodiscard]] proto::PoolsView pools_view() const;
  // Whether a forget may go: the file open on the journey, and not only looked at. An open talk is no hindrance: a talk
  // stays open for two minutes after its last line, which is just when a player looks at what was remembered of it
  // (the owner's fifteen presses of OK, 2026-12-28; WHY§2122).
  [[nodiscard]] bool can_forget(std::uint16_t journey) const noexcept;
  // The personas perceived in the newest snapshot (SP7), alive, by profile id: Home's Nearby and Playthrough's "Here
  // now"; and whether a perceived one lies dead (never "Here now"; Fell itself is the store's, a seen death, SP7).
  [[nodiscard]] std::vector<std::pair<std::string, bool>> present() const;
  // What the Tarnished perceived lately (seen.hpp; SP7), for Home's Happening now and Recent events: the short-lived
  // events still live at `now`, and this session's stored ones; nothing outside a world.
  [[nodiscard]] proto::SeenEvents seen(Mono now) const;
  // What became of each line somebody had a mind to say (fates.hpp), for Tools › Event monitor: newest first, in a
  // world alone.
  [[nodiscard]] std::vector<proto::LineFate> fates() const;
  // What has changed in the land, and which of `people` (profile ids, the ones met) have heard of it (world_news.hpp;
  // SP1, SP4, SP6), for History › World: from the flags read now and what each was told before; nothing outside a
  // world. `world_rev` moves whenever the flags' reading does, so that a caller asks again only then.
  [[nodiscard]] proto::WorldNews world_news(std::span<const std::string> people) const;
  [[nodiscard]] std::uint64_t world_rev() const noexcept { return world_rev_; }
  // The encyclopedia of a journey of the open file (proposal 0015; O234; book.hpp): what is open from the start and
  // what the journey has opened, or every record with `whole`. Its revision moves whenever a journey's may have
  // changed.
  [[nodiscard]] proto::Book book(std::uint16_t journey, bool whole) const;
  [[nodiscard]] std::uint64_t book_rev() const noexcept { return store_.book_rev() + watch_version_; }
  // What a crop of the journey's pictures frames a persona by (S14.3.e; WHY§1164): its position in the newest snapshot
  // (the nearest character bound to it, at its feet) and that snapshot's camera; none outside a world, before the
  // content, without the camera, or with no character of it there.
  struct Framing {
    std::array<float, 3> feet{};
    proto::CameraView camera;
  };
  [[nodiscard]] std::optional<Framing> framing(std::string_view persona) const;
  // The character whose portrait (content.hpp's Portrait) may be taken at this moment: in the newest snapshot with the
  // camera, awake and at one of its portrait's stages, the journey holding none of it yet, its file open, and
  // the moment calm (no danger, no menu over the picture). Whether the crop is a good one is the overlay's to say
  // (pictures.hpp's portrait_of). None otherwise.
  struct PortraitDue {
    std::string persona;
    std::uint16_t journey = 1;
    Framing at;
    std::array<float, 3> player{};  // the Tarnished's feet, who may stand before it
    float low_m = 0;
    float high_m = 0;
  };
  [[nodiscard]] std::optional<PortraitDue> portrait_due() const;
  // How many times what is remembered has changed by a Forget: one sent to the store, or one it could not do, after
  // which all is as before (the shell reads the pages' data again after each).
  [[nodiscard]] std::uint64_t forgets() const noexcept { return forgets_; }
  // Single memories the store has changed or refused to: the pages read them again. What was sent to a model before
  // stays with the calls (AI > Payloads), as it was.
  [[nodiscard]] std::uint64_t memory_changes() const noexcept { return memory_changes_; }
  // Whether a memory job is in flight (its input asked for, or its request out).
  [[nodiscard]] bool memory_busy() const noexcept { return memory_run_.has_value(); }
  // Whether a lived update is due and waits for its quiet moment (MEM §13.2). One that is due but held by the two hours
  // of play between a person's updates, or by a failed one's wait, is not waiting.
  [[nodiscard]] bool lived_waiting() const noexcept;
  [[nodiscard]] const Conversation& conversation() const noexcept { return conversation_; }
  // The newest snapshot, the companions with no body among its characters (companions.hpp); null before the first. And
  // the deeds kept for those who saw them, a companion's own two moments among them (witnessed.hpp).
  [[nodiscard]] const proto::WorldSnapshot* snapshot() const noexcept { return last_.get(); }
  [[nodiscard]] const Deeds& deeds() const noexcept { return deeds_; }
  [[nodiscard]] proto::NetHealth net() const noexcept { return net_; }

  // Quest and world awareness (knowledge.hpp; S11.3.c). A load builds the knowledge with the content (its errors refuse
  // the pack) and a watch list of the catalogue's verified, resolved aliases for the load's realm; the next step sends
  // it as SetWatchFlags when it is not empty (in game none is verified before S6, so nothing is sent). A snapshot's
  // FlagFrame of that list's version gives the flag state, and a change of it the view: each persona's active stage and
  // block 5b's lines, which the conversation reads. Until a playthrough's first frame every alias is Unknown, so
  // nothing holds and block 5b has the road alone; a new playthrough or the title forgets the frame.
  [[nodiscard]] const Knowledge& knowledge() const noexcept { return knowledge_; }
  [[nodiscard]] const WatchList& watch_list() const noexcept { return watch_; }
  [[nodiscard]] const FlagState& flags() const noexcept { return flags_; }
  [[nodiscard]] const KnowledgeView& known_view() const noexcept { return known_; }
  // The player's behaviour settings (behaviour.hpp): from the next step; one out of bounds is refused (the old stays),
  // and its key answered.
  std::optional<std::string> set_behaviour(const Behaviour& b);
  [[nodiscard]] const Behaviour& behaviour() const noexcept { return behaviour_; }
  // Who may speak (who.hpp; v0.4): built with the content (its errors refuse the pack), and its cache, cleared on
  // loading, at the title and at every load. The game build's key (gal/builds.toml's, "2.7.2.0-ww") chooses the checks
  // record; before the shell gives it, every check is unknown.
  [[nodiscard]] const Identity& identity() const noexcept { return identity_; }
  [[nodiscard]] const IdCache& id_cache() const noexcept { return id_cache_; }
  void set_game_build(std::string key);
  // Where the game keeps its NPCs' names (names.hpp), as the build's layout knows them, before the first step; and a
  // persona's name on screen: as the game names the row it was last seen by in this playthrough, else its record's.
  void set_name_tables(NameTables t);
  [[nodiscard]] std::string shown_name(std::size_t persona) const;
  // What else a player may look for a persona by, whom a list shows as `shown` (O278): the names it tells at any stage,
  // the game's own, and its id's words, since many are listed by how they look until the game has named them. For a
  // list's search alone: no page draws one, no log or prompt holds one. The player's own have the game's name alone.
  [[nodiscard]] std::vector<std::string> other_names(std::size_t persona, std::string_view shown) const;
  [[nodiscard]] const NpcNames& names() const noexcept { return names_; }
  // How somebody near is where they are found, by the content's row for their body; whoever fights, was called to a fight
  // or is not one of the content's people stands.
  [[nodiscard]] Pose pose_of(const proto::Chr& c) const;
  // How tall somebody is in metres, by the game's table (names.hpp's height_of); empty for the people of the common body,
  // whom the table has at more than two metres though they are built like the Tarnished (Lodestar 374).
  [[nodiscard]] std::optional<float> height_of(const proto::Chr& c) const noexcept;
  // A bar's name id the Tarnished saw before (a foe felled on the journey), whose name a page shows: read in a world.
  void want_name(std::uint32_t name_id) { names_.want_id(name_id); }
  // A character's row whose name a page shows (Voice samples), whether or not the Tarnished has met them.
  void want_row_name(std::uint32_t row) { names_.want(row); }
  // Whom the Tarnished has met on this journey (met.hpp), the first met first: those whose name the game has given.
  [[nodiscard]] std::vector<MetPerson> met() const;
  // The identity pack's check (pack_check.hpp), made in the first world after a content load and kept from then on.
  [[nodiscard]] const PackCheck& pack_check() const noexcept { return pack_; }
  [[nodiscard]] const std::string& game_build() const noexcept { return view_.build; }
  // Own-initiative lines (barks.hpp; v0.4 slice 2): the triggers loaded with the content (their errors refuse the pack)
  // and the scheduler, stepped on every step after the conversation; its lines are in Outputs::ui's barks, its K
  // NpcSaid events in Outputs::events with their audiences, its notes in Outputs::barks. Every line, request, ring and
  // key goes on loading, at the title and at a content load; the generic keys at the Tarnished's death. The seed root
  // of line choice is 0 in game; the scenarios set theirs (NPC §9.6).
  [[nodiscard]] const Triggers& triggers() const noexcept { return triggers_; }
  [[nodiscard]] const Barks& barks() const noexcept { return barks_; }
  void set_line_seed(std::uint64_t root) noexcept { barks_.set_line_seed(root); }
  // The search by meaning among a character's memories (O283; remind.hpp), given before the first step or once its file
  // is read; none: words, people and subjects alone bring a memory back.
  void set_meaning(std::optional<MeaningSearch> m) {
    store_.set_search_model(m ? m->model : std::string());
    meaning_ = std::move(m);
  }
  // What the scheduler asks the core for a persona's own line (own_lines.hpp): its stage, its beckon, its prompt.
  // Public for the eval's sets of unasked lines, which ask for the same prompt the scheduler would.
  [[nodiscard]] bool lets(std::size_t persona, Allow key) const;
  [[nodiscard]] OwnHost own_host() const;
  // The prompt of a line of the game's own talk in the persona's own words (taken_task.hpp; proposal 0018 §4); none
  // when it does not render. Public for the eval's sets, as own_host is.
  [[nodiscard]] std::optional<RenderedPrompt> taken_prompt(std::size_t persona, proto::ChrHandle as,
                                                           const TakenTask& task) const;
  // A line said by someone here, heard as a bark or an own line is (hear()): the line as kept, or none when no one is
  // at that handle, no name is held for the speaker or no one hears it. For the eval's sets of answers alone: the
  // game's own lines come by their steps.
  std::optional<HeardLine> overhear(proto::ChrHandle speaker, std::string_view text,
                                    const std::optional<augur::ActorRef>& to);
  // A talk of the Tarnished's with `with`, just over, as one who travels along knows it (note_moments), with its last
  // lines, each with whether the Tarnished said it. For the eval's sets of unasked lines alone, as overhear is.
  std::optional<augur::EventId> talk_ended(std::size_t witness, const std::string& with,
                                           std::span<const std::pair<bool, std::string>> last);

 private:
  void place_in(proto::WorldSnapshot& s) const;
  void scene_in(proto::WorldSnapshot& s, Outputs& out);
  void silence_in(const proto::WorldSnapshot& s, Outputs& out);
  void called_in(const proto::WorldSnapshot& s, Outputs& out);
  void on_flags(const proto::WorldSnapshot& s);
  void forget_flags();
  // The gate after a snapshot or a silence: its change told, and the state's two words of it.
  void on_gate(bool changed, Mono at, Outputs& out);
  // A tick, or the time before a snapshot: readings that have stopped shut the gate (gate.hpp).
  void on_silence(Mono now, Outputs& out);
  void on_snapshot(const proto::WorldSnapshot& s, Outputs& out);
  void on_lifecycle(const proto::Lifecycle& l, Mono now, Outputs& out);
  void step_off_game(CoreInput& input, Mono now, Outputs& out);
  void on_banner(const BootBanner& b, Mono now, Outputs& out);
  void enter(Phase to, Mono at, Outputs& out);
  void set_level(Level to, Mono at, Outputs& out);
  void raise_banner(BannerReason r, Mono at, Outputs& out);
  void track_none(Outputs& out);
  void track_barks(Outputs& out);
  bool ready_for_playthrough(const proto::WorldSnapshot& s) const noexcept;
  void start_playthrough(const proto::WorldSnapshot& s, Outputs& out);
  void settle(Mono at, Outputs& out);
  void run_augur(const proto::WorldSnapshot* s, const proto::Lifecycle* l, Mono now, Outputs& out);
  void climb(Mono at, Outputs& out);
  void run_conversation(Mono at, bool fresh, const proto::UiEvent* ui, const proto::LlmEvent* llm, Outputs& out);
  void run_barks(Mono at, const proto::UiEvent* ui, const proto::UiEvent* own_ui, const proto::UiEvent* callout_ui,
                 const proto::LlmEvent* own_llm, Outputs& out);
  void run_taken(Mono at, const proto::UiEvent* ui, const proto::LlmEvent* llm, Outputs& out);
  void follow_game_talk(Mono at);
  void run_turning(Mono at, bool fresh, Outputs& out);
  void run_question(Mono at, const proto::UiEvent* box_ui, const proto::UiEvent* page_ui, const proto::LlmEvent* llm,
                    Outputs& out);
  [[nodiscard]] std::optional<TakenPerson> taken_person(proto::ChrHandle who) const;
  [[nodiscard]] std::string voice_of(std::size_t persona) const;  // the id they speak under; empty: none, or none let
  void run_callout(const proto::UiEvent* ui, BarksIn& in, const BarkContext& ctx, Outputs& out);
  void append_said(augur::Event e, Outputs& out);
  [[nodiscard]] BarkWorld bark_world(Mono at) const;
  // A persona's own lines (core_own.cpp; v0.4 slice 4): the host's answers, the session's record, the NpcSaid.
  [[nodiscard]] std::size_t persona_stage(std::size_t persona) const;
  [[nodiscard]] StageHold stage_hold(std::size_t persona) const;
  [[nodiscard]] std::optional<Beckon> beckon_of(std::size_t persona) const;
  [[nodiscard]] std::optional<PlayMs> spoke_of(std::size_t persona, std::string_view key) const;
  [[nodiscard]] std::optional<PlayMs> talked_of(std::size_t persona) const;  // their last talk with the Tarnished
  [[nodiscard]] std::optional<PlayMs> stage_since(std::size_t persona) const;  // since when it is at its active stage
  // Whether the Tarnished has attacked it, and the two haven't spoken since nor a later stage of its begun (O245).
  [[nodiscard]] bool wronged(std::size_t persona) const;
  [[nodiscard]] std::optional<RenderedPrompt> own_prompt(std::size_t persona, proto::ChrHandle as,
                                                         const UnaskedTask& task) const;
  [[nodiscard]] std::optional<RenderedPrompt> own_prompt(std::size_t persona, proto::ChrHandle as,
                                                         const UnaskedTask& task, const TakenTask* taken,
                                                         const QuestionTask* question = nullptr) const;
  void speak_record(const std::vector<augur::Event>& events);
  void own_said(const OwnSaid& s, Outputs& out);
  // Heard lines (heard.hpp; NPC §9.8) and deeds seen (witnessed.hpp): the step's NpcSaid events, kills and victories
  // kept for the next steps' readers, the old ones gone.
  void hear(Mono at, const Outputs& out);
  void note_moments(Mono at, const Outputs& out);
  void follow_kept(const proto::WorldSnapshot& s);  // what a companion at the graces has kept, told once she is there
  [[nodiscard]] Scene here(std::size_t persona) const;  // block 9's place, hour, others near and the Tarnished
  // Block 9's "just now" lines for a persona (MEM §1.4): what it heard and saw lately, `moment`'s line first.
  [[nodiscard]] std::vector<std::string> just_now(std::size_t persona, Mono at,
                                                  const augur::EventId* moment = nullptr) const;
  [[nodiscard]] std::string actor_named(const augur::ActorRef& r) const;
  // Whether a character near the Tarnished lives or lives in death, by its card's type, else the type of its row or
  // model (types.toml's `life`). A profile's own character has no type: nothing is said of it.
  [[nodiscard]] Life life_of(const augur::ActorRef& r) const;
  // What `persona` calls others: another persona by its own word for them (Persona::calls), else by the name what it
  // knows gives them (Knowledge::names_known), else by what it sees of them (seen_as), and by the name of actor_named
  // only where nobody has written that; everyone else as actor_named has it. Made for one prompt, never kept.
  [[nodiscard]] ActorNamer namer(std::size_t persona) const;
  // The same by profile ids, for what it remembers: the last resort is content_name, and "" stays for an id the content
  // does not hold. A memory is worded as they were known when it was written.
  [[nodiscard]] std::function<std::string(std::string_view)> names_for(std::size_t persona) const;
  // Both's own part: its word for another persona (by index), empty where nothing says.
  [[nodiscard]] std::function<std::string(std::size_t)> words_for(std::size_t persona) const;
  void speech_events(const std::vector<Commit>& commits, Mono at, Outputs& out);
  void on_store(const proto::DbResult& r, Mono now, Outputs& out);
  void choice_model(Mono now, Outputs& out);
  // The names of those in the snapshot who have one of ours to show (names.hpp).
  void check_identity(Mono now);
  void follow_bodies();
  void follow_turns(const proto::WorldSnapshot& s);
  // Who travels with the Tarnished with no body (companions.hpp), put among the snapshot's characters where they are.
  void follow_companions(proto::WorldSnapshot& s);
  // One who comes to them for a while before that (visits.hpp): what may bring her, her coming and her going.
  void follow_visits(const proto::WorldSnapshot& s, std::string_view region);
  // The box while she stays and no talk is open: the strip with her line, holding no input, and her portrait beside it.
  void show_visit(Outputs& out) const;
  void show_portrait(std::size_t persona, Outputs& out) const;  // beside the box, when this journey holds it (O243)
  void show_own_portrait(Outputs& out) const;  // the same beside a line one with no body says unasked, no box being up
  [[nodiscard]] bool portrait_kept(const std::string& persona) const;  // this journey holds their portrait (O243)
  void run_names(const proto::WorldSnapshot& s, Mono now, Outputs& out);
  void run_met(const proto::WorldSnapshot& s, Mono now);
  void watch_steps(const proto::WorldSnapshot& s, Mono now, Outputs& out);
  void note_moves(const proto::WorldSnapshot& s, const FlagState& next);
  void run_memory(Mono at, Outputs& out);
  // The bark pools' job (pool_path.hpp): its calm, and what it reads.
  void run_pools(Mono at, Outputs& out);
  [[nodiscard]] PoolJobInput pool_input(bool calm);
  void on_job_input(const proto::db::JobInputResult& r, Mono at, Outputs& out);
  void send_memory(Mono at, Outputs& out);
  [[nodiscard]] std::shared_ptr<const LightKeys> memory_light(std::string_view persona,
                                                              std::span<const proto::Message> messages) const;
  void memory_hygiene(std::function<bool(std::string_view)>& banned, std::vector<std::string>& aliases) const;
  void on_memory_event(const proto::LlmEvent& e, Mono at, Outputs& out);
  void on_lived_input(const proto::db::LivedInputResult& r, const std::string& persona, Mono at, Outputs& out);
  void on_lived_reply(const proto::ChatResult& result, proto::RequestId request, Mono at, Outputs& out);
  [[nodiscard]] bool claim_holds(std::size_t persona, std::string_view key) const;
  // The name a prompt gives an NPC, by its profile id: its record's, never its runtime name (NPC §2.7 item 3); empty
  // for an id the content does not hold.
  [[nodiscard]] std::string content_name(std::string_view persona) const;
  // Its record's name for it, at its stage now; it lives as long as the persona.
  [[nodiscard]] const std::string& record_name(std::size_t persona) const;
  void init();
  // Runs a part inside a handler: false when it threw, or is no longer run. The caller lets go of what it was doing.
  template <class F>
  bool contain(Part p, Mono at, Outputs& out, F&& f);
  void note_fault(Part p, Mono at, Outputs& out);
  void let_go_memories(Mono at, Outputs& out);
  std::array<std::uint8_t, kPartCount> faults_{};  // this session's exceptions, by part
  std::array<bool, kPartCount> breaks_{};          // asked for (CoreInput::Break)

  State state_;
  Gate gate_;
  proto::Capabilities caps_;
  std::optional<PlaythroughId> current_;       // the playthrough in progress
  std::optional<PlaythroughId> pending_;       // the newest PlaythroughReady not yet taken up
  std::optional<std::uint64_t> prev_play_ms_;  // the player's play time on the previous snapshot, for "rising"
  bool play_rising_ = false;
  std::optional<std::uint32_t> prev_counter_;  // the load counter on the previous snapshot
  bool prev_in_world_ = false;                 // the previous snapshot showed a world (main player, InGame)
  std::optional<Mono> shown_since_;            // since when the game has shown a world that EldenNet can't talk in yet
  std::uint8_t stable_ = 0;                    // consecutive snapshots in a world with the same counter (Loading)
  std::string banner_detail_;
  bool paused_multiplayer_ = false;  // the gate closed in a world for a session reason
  bool tracked_none_sent_ = false;   // one SetTracked{} per step
  proto::GameCommand::SetTracked tracked_;  // the handles the last SetTracked named
  std::uint16_t groups_tripped_ = 0;  // the groups whose GroupTripped Augur has had, one bit each (once per session)

  Predicates predicates_;
  AugurView view_{predicates_};
  augur::Augur augur_;
  augur::Bus bus_;
  std::vector<augur::RuleError> rule_errors_;

  // The first conversation.
  std::unique_ptr<BuiltinSpeech> builtin_;  // when the core was given no speech parts
  Conversation conversation_;
  Directory directory_;
  NpcNames names_;
  ItemNames items_;
  struct ShownBy {  // what the game names a persona by: the bar it was last seen to hold, else its NpcParam row
    std::uint32_t row = 0;
    std::uint32_t bar = 0;
  };
  std::vector<ShownBy> shown_by_;  // by persona; empty before it was seen in this playthrough
  std::vector<bool> turned_;       // by persona: its bar shows the name of its fight's second part (kTurnStage)
  std::vector<augur::PersonaId> with_;  // the companions with no body at a stage of their presence (companions.hpp)
  std::vector<augur::PersonaId> taking_in_;  // those of them who take in what happens on the way (Presence::witnesses)
  VisitRun visits_;                // and one who visits them now, who is then among those (O245)
  std::vector<Tri> world_was_;     // by world stage: as last read on this journey, unknown where never
  std::string new_land_;           // a region first stood in this journey, not the journey's first: its key, one step
  // What a companion who comes at a lit grace alone (Presence::By::Grace) has to say of the way there: the last great foe
  // the Tarnished brought down, and the last land new to the journey, since she was last near. For kKeptMs of play.
  struct Kept {
    std::size_t persona = 0;
    bool here = false;  // at the last snapshot
    std::optional<Deed> fall;
    std::string land;   // its key
    PlayMs fall_pt = 0, land_pt = 0;
  };
  static constexpr PlayMs kKeptMs = 20 * 60 * 1000;
  std::vector<Kept> kept_;
  MeetWatch meet_;
  StepWatch steps_;
  std::vector<StepSeen> rose_;  // the steps whose number rose since the last step (on_flags)
  std::vector<std::uint8_t> was_clear_;  // by the catalogue's row: a step read not set in this journey
  bool mute_near_ = false;     // one with nothing to say in the talk key's reach, at the newest snapshot (NPC §5.1)
  std::size_t met_named_ = 0;  // how many of the journey's rows had their names asked for
  PackCheck pack_;
  bool pack_done_ = false;  // every row of the check answered or given up
  bool content_loaded_ = false;
  bool no_account_ = false;        // the shell found no account (MEM §8.2): toasted once, at the first playthrough
  bool no_account_told_ = false;
  CoreInput::StoreBacklog backlog_;  // the shell's spill ring
  // The rollback choice's panel (choice.hpp): up in the model now, its id, when it closed with no answer, and the talk
  // key pressed while it waits.
  bool choice_up_ = false;
  std::uint32_t choice_id_ = 0;
  std::optional<Mono> choice_closed_at_;
  bool choice_wanted_ = false;
  std::uint64_t forgets_ = 0;
  std::uint64_t memory_changes_ = 0;
  std::vector<LayerFinding> layer_findings_;
  std::vector<ContentError> content_warnings_;
  MemoryLog log_;
  StorePath store_;
  proto::SpeechNow voice_;  // the voice as the shell last told it
  HushNow hush_;            // and what of the game's own lines is hidden
  TakenLines taken_;    // the game's own talk in the person's own words (O267)
  QuestionBox question_;   // the game's question or list that waits for an answer (O286)
  TalkWatch rows_watch_;   // with whom a talk of the game's runs, for the list and the question
  proto::ChrHandle game_talk_with_;  // nobody: none runs
  Turning turning_;                  // whom the game's body is turned for (O261)
  std::optional<std::pair<proto::ChrHandle, Mono>> told_us_;  // who spoke to the Tarnished last, and until when
  std::optional<TalkRows> rows_;  // CoreInput::Rows, the newest
  std::optional<std::int64_t> goods_;  // the entry whose goods are open (PersonMenu::open)
  std::optional<std::int64_t> goods_after_;  // and were, as a talk of the game's own began that still runs
  bool dealt_ = false;  // in that talk one of them was bought or sold for the player, or the way to it was found
  std::string beside_;                 // the name on the screen beside them
  WayIn way_;                          // "Buy" and "Sell": into the game's own page
  Purchase purchase_;                  // and "Buy" in one go
  Purchase sale_{true};                // and "Sell"
  GameTalk game_talk_;  // CoreInput::GameLines, the newest, and what of them was told in this journey
  // PersonaAway's points for Augur (DESIGN §6.5; MEM §2.2), worked out again when the facts, the file's mode or the
  // content change (refresh_away), never per step.
  std::vector<augur::AwayPoint> away_;
  std::optional<std::tuple<std::uint64_t, bool, std::uint64_t, std::size_t>> away_key_;
  void refresh_away();
  void want_rows(Outputs& out);
  void ask_goods(const proto::UiEvent* ui);
  void person_menu(Outputs& out);
  [[nodiscard]] bool way_asked(const proto::UiEvent& e, Mono now);
  // Personas whose active stage moved with the flag frame (persona, from, to): StageChanged at the next Augur run.
  std::vector<std::array<std::uint32_t, 3>> stage_moves_;
  bool flags_read_ = false;  // a frame of this playthrough has been read: a stage that moves after it moved in play
  std::uint64_t world_rev_ = 0;  // moves whenever flags_ and known_ do (world_rev)
  // The memory job in flight (MEM §3.2): one at a time, its input, its tries and its request.
  struct MemoryRun {
    proto::MemoryJob job;
    std::optional<JobInput> input;
    std::optional<proto::RequestId> request;
    int tries = 0;  // retries spent in this run (at most 2)
    std::optional<Mono> retry_at;
    JobFailure failure = JobFailure::None;
    bool lived = false;  // a lived job (MEM §13): its input instead of the journal's
    std::optional<LivedJobInput> lived_input;
    std::shared_ptr<const LightKeys> light;  // the persona's keys its prompt left live (O224); null: none
  };
  // The lived layer's due counts, last updates and failed attempts, per persona (MEM §13.2), in RAM.
  std::map<std::string, LivedDue> lived_due_;
  std::map<std::string, proto::Pt> lived_next_;  // the earliest play time of its next update
  [[nodiscard]] bool fighting() const noexcept;  // the Tarnished is engaged with somebody, by Augur's world
  [[nodiscard]] bool lived_may(const std::string& persona) const noexcept;  // whether that time has come
  [[nodiscard]] bool left_its_place(std::size_t persona) const noexcept;    // Persona::may_have_left, where it stands now
  std::map<std::string, int> lived_attempts_;
  std::optional<MemoryRun> memory_run_;
  // The memory of this persona being written (of anybody's: empty) is let go, its call cancelled, with what this
  // session counted towards the next: a Forget, or a new journey, which takes nothing of the last along (MEM §9.4).
  void drop_memory_run(std::string_view persona, Outputs& out);
  // Likewise before one memory of theirs changes under it (O282); the job runs again, on what they then hold.
  void begin_memory_again(const std::string& persona, Outputs& out);
  // Whether the open talk rests on what these remember (of anybody's: empty): its lines, on the screen and in its next
  // prompt, hold the old words. Such a talk ends before what it rests on goes or changes; the changes wait for it.
  [[nodiscard]] bool rests_on(const std::string& persona) const;
  void forget_now(const CoreInput::Forget& f, Outputs& out);
  void change_now(const CoreInput::ChangeMemory& c, Outputs& out);
  void changes_after_talk(Outputs& out);
  std::vector<std::variant<CoreInput::Forget, CoreInput::ChangeMemory>> after_talk_;  // none is left after a step
  // What this session holds of a persona (of everybody: empty) beside the store's: a Forget (MEM §9.5).
  void let_go(const std::string& persona, Outputs& out);
  std::optional<Mono> calm_since_;
  proto::RequestId next_memory_id_ = kMemoryRequests;
  std::vector<ContentFile> memory_prompts_;  // the pack's prompts/memory/
  std::vector<ContentFile> decision_prompts_;  // the pack's prompts/decisions/ (NPC §9.2's addressee)
  std::vector<ContentFile> pool_prompts_;      // the pack's prompts/pool/, live/ and registers/ (NPC §9.5, §9.9)
  std::shared_ptr<const LightList> light_;      // the light check's keys, from the loaded pack (O224)
  std::shared_ptr<const SpeechLint> pool_lint_;  // the loaded lexicon, whoever's speech parts the core was given
  std::vector<std::string> pool_names_;          // the Tarnished's name, as the job's input holds it
  std::string pool_idle_ctx_;                    // the idle key where the Tarnished is, as the last step's barks read it
  std::vector<Card> pool_cards_;  // the content load's cards, then its personas' who fight (part e): the job's cards
  std::optional<Mono> pool_calm_since_;
  proto::PoolState pool_state_ = proto::PoolState::Closed;  // as run_pools last found it
  proto::NetHealth net_;
  bool optional_tripped_ = false;   // an optional group tripped: L3 at most (ARCH §6.8)
  std::unique_ptr<proto::WorldSnapshot> last_;  // the newest snapshot, for the conversation
  RecentEvents recent_;                         // what each persona perceived lately (situation.hpp)
  SeenLog seen_log_;                            // what the Tarnished perceived lately (seen.hpp)
  FateLog fates_;                               // what became of each line lately (fates.hpp)

  // Quest and world awareness, and the behaviour settings.
  Knowledge knowledge_;
  There there_;  // whom the game has loaded and switched off, as well as can be told
  // Who is called to a fight, and when each was last seen so: told as gone only after kCalledGoneMs, since a reading
  // short of time leaves out those it follows.
  static constexpr Mono kCalledGoneMs = 2'000;
  std::vector<std::pair<CalledNote, Mono>> called_;
  FilmedScene scene_;  // whether the game's own camera films (scene.hpp)
  std::set<std::uint32_t> spoke_;  // the rows recorded as silent that were heard all the same (silence_in)
  Realm realm_ = Realm::Game;
  WatchList watch_;
  std::uint32_t watch_version_ = 0;
  bool watch_pending_ = false;  // the list is to go out with the next step
  FlagState flags_;
  KnowledgeView known_;
  Behaviour behaviour_;

  // Who may speak (v0.4).
  Identity identity_;
  IdCache id_cache_;
  std::uint32_t content_gen_ = 0;  // +1 at every load: the cache's key
  Triggers triggers_;
  PoolPath pools_;  // the bark pools' generated lines and their requests (NPC §9.5); its cache is barks_'s
  Barks barks_;
  std::optional<MeaningSearch> meaning_;  // set_meaning
  Callout callout_;  // NPC §9.7: the talk key on a common character; its reply is barks_' to show
  // What the conversation left to it on this step (ConversationOutput::nobody, ::call).
  struct {
    bool nobody = false;
    bool call = false;
  } key_left_;
  // Speaking up (v0.4 slice 4; speak.hpp): this session's record of what the motive reads, for while the store is not
  // open (its facts answer while it is), by persona id; the journey's first flag frame; the "Forget this NPC"s.
  struct SpeakSeen {
    std::map<std::string, proto::Pt> stage_pt;  // the latest StageChanged{P, to: S} by stage id
    std::optional<proto::Pt> talk_end_pt;       // P's latest NativeTalkEnded
    std::map<std::string, proto::Pt> spoke;     // spoke_pt
  };
  struct JourneyFrame {
    proto::Pt pt = 0;
    bool at_start = false;  // under 60 s of play, or the NG+ transition
  };
  std::map<std::string, SpeakSeen, std::less<>> speak_seen_;
  Heard heard_;      // every NpcSaid of the last heard_ttl_s (heard.hpp)
  Mono clock_ = 0;     // the newest time a step went by, its own or its snapshot's
  Mono heard_at_ = 0;  // the time the ring was last brought up to date
  Deeds deeds_;        // the kills and the great foes' falls personas saw lately (witnessed.hpp)
  std::optional<JourneyFrame> journey_frame_;
  std::map<std::string, proto::Pt, std::less<>> forgot_;
  std::optional<PlaythroughId> record_of_;  // whose this session's record is: the last character's, past the title too
};

}  // namespace en::core
