#pragma once
// The conversation, part B's (NPC §5, §6; DESIGN §8): the state machine of NPC §6.1 and its timers (§6.2), as a pure
// object the core steps with the time, what it knows of the world, and the step's surface or model event, answering
// what the surfaces show (proto::UiModel), the requests to send or cancel, and the commits for the event log.
//
// - **Opening** (§5.1, §5.2): the talk key's target is the lock-on target, else the best in a 25° cone within 8 m,
//   else the nearest within 5 m (8 m sheltered), among the characters the identity resolves to personas; the hint
//   changes target only after the new best has led for 500 ms. The box opens when the target is conversable (§5.3),
//   the context is safe (§5.4: L3 or above, a world, no danger) and the native-talk observer, which fails closed until
//   S3 (DESIGN §8.7, §5.8), lets it: the HUD at Default, 3 s free of native talk (the pop-up, the talk camera, or the
//   game's talk record naming a speaker), and 3 s since the persona came within reach. Where the build reads the
//   game's offer to talk, those 3 s start only once the offer has come back after the talk, or 5 s after the talk if
//   it has not (WHY§1340). Before the cone, the character the game's own offer is with is the target (WHY§1350). A
//   refusal gives its toast, or nothing (§5.1).
// - **A line** (§6.1, §6.3): Submit commits PlayerSaid and sends one request, built by the prompt (prompt.hpp) and
//   read back through the sanitizer, the lint and the pager (speech.hpp). Only one request is in flight. In Awaiting
//   or Held, nothing of the reply shown yet, a line waits in the one queued slot (a later one replaces it) and goes
//   when the reply's last page starts showing; in Streaming or Paging it cuts the reply off: the page up stays until it
//   has shown 2 s or its hold ends, the stream is cancelled, unshown pages are dropped, and the NpcSaid is marked cut
//   off. A failed request (en-llm has tried the fallback model already) or 20 s with nothing shown gives the "…" page,
//   never committed, and a toast (DESIGN §11.1, §11.2); a lint hit regenerates once, then deflects (§8.4).
// - **Commit on display** (DESIGN §8.5, NPC §8.7): a reply's first PageShown makes its NpcSaid and each later one grows
//   it; a page never acknowledged is never committed; acks of the last reply are taken 500 ms after an end.
// - **Holding** (§5.8): native talk near by (the partner more than 3 m away), or the overlay hidden, holds the
//   unshown pages and pauses their timers; they resume 1.5 s after the native talk or when the overlay shows again,
//   and are dropped after 10 s (native) or 30 s (hidden).
// - **Danger** (§5.4): the box closes at once, its draft kept 60 s for the target, "The moment has passed."; pages
//   shown keep pacing; 10 s of it ends the conversation. **Endings** (§5.7) as EndReason says, each committed.
// - **Toasts** (§10.5): toasts.hpp's policy.
//
// Pure (ARCH §2.3): no I/O, no clock, no threads; time is the step's `now`. Request ids are the conversation's own,
// from `kConversationRequests` up (core.hpp's ranges), unique among live requests.
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/behaviour.hpp"
#include "en/core/event_log.hpp"
#include "en/core/gate.hpp"  // Mono
#include "en/core/identity.hpp"
#include "en/core/store_path.hpp"
#include "en/core/toasts.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/light_check.hpp"
#include "en/core/predicates.hpp"
#include "en/core/prompt.hpp"
#include "en/core/remind.hpp"
#include "en/core/situation.hpp"
#include "en/core/speech.hpp"
#include "en/core/talk_rows.hpp"
#include "en/proto/calls.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/speech.hpp"
#include "en/proto/ui.hpp"

namespace en::core {

// Speech and the prompt, part A's (or stubs.hpp's in tests), held by reference: the core owns them.
struct SpeechParts {
  const Sanitizer& sanitizer;
  const Lint& lint;
  const Pager& pager;
  const PromptRenderer& prompt;
};

// The conversation's request ids: its own range of LlmRequest ids (barks and memory get theirs as they come).
inline constexpr proto::RequestId kConversationRequests = proto::RequestId{1} << 48;

// The timers and distances of NPC §5 and §6.2.
struct ConversationTimes {
  static constexpr Mono kCardMs = 350;             // the speaker card, in Awaiting with nothing shown
  static constexpr Mono kTotalMs = 20000;          // from Submit, shared with the regeneration
  static constexpr Mono kFailureMs = 2400;         // the "…" page: the hold floor, plus 400 after "…"
  static constexpr Mono kCutOffMs = 2000;          // the page up when a line cuts the reply off
  static constexpr Mono kSkipMinMs = 300;          // Tab ends a hold no sooner (§8.6)
  static constexpr Mono kGraceMs = 500;            // acks after an end
  static constexpr Mono kWalkAwayMs = 2000;
  static constexpr Mono kDangerMs = 10000;
  static constexpr Mono kBlowMs = 3000;            // health lost: the Tarnished counts as in danger this long after
  static constexpr Mono kNativeResumeMs = 1500;
  static constexpr Mono kNativeDropMs = 10000;
  static constexpr Mono kHiddenDropMs = 30000;
  static constexpr Mono kGapEndMs = 10000;        // S14.1.q: a gap-only gate closure held past the gate's 5 s hold
  static constexpr Mono kIdleMs = 120000;
  static constexpr Mono kDraftMs = 60000;
  static constexpr Mono kQuietBarksMs = 3000;
  static constexpr Mono kHintLeadMs = 500;
  static constexpr Mono kObserverMs = 3000;        // free of native talk, and since the persona came within reach
  static constexpr Mono kTalkRestMs = 1000;        // free of native talk, once S3's observer has passed: the gap of two lines
  static constexpr Mono kOfferWaitMs = 5000;       // after native talk, the longest wait for the game's offer to return
  static constexpr Mono kOfferBeforeMs = 2000;     // a talk begun this soon after an offer was taken up, or may have been
  static constexpr Mono kUnresolvedMs = 2000;
  static constexpr Mono kAttackedMs = 30000;
  static constexpr Mono kUnackedTailMs = 500;      // a page up when cut off, not yet acknowledged, waits this long
  static constexpr float kReachM = 8.0f;           // the cone's reach, the persona's approach
  static constexpr float kNearestM = 5.0f;         // rule 5 (8 m sheltered)
  static constexpr float kConeDeg = 25.0f;
  static constexpr float kWalkAwayM = 12.0f;
  static constexpr float kLeaveMoreM = 4.0f;       // one spoken to from farther off parts this much beyond that
  static constexpr float kSpeechM = 16.0f;         // as far as a voice carries (augur's Radius::Speech)
  static constexpr float kNativeKeyM = 8.0f;       // native talk within this of the Tarnished keeps the key
  static constexpr std::size_t kListWhole = 16;    // fewer than the reader's least: the snapshot lists all who are near
  static constexpr float kNativePartnerM = 3.0f;   // native talk of nobody named, this near the partner, is the partner's
};

// Why a persona may not talk now (NPC §5.3), the first check that fails, in this order.
enum class NotConversable : std::uint8_t {
  Dead, Asleep, Muted, Stage, Hostile, RecentlyAttacked, NativeTalk, Busy, Unavailable,
  Away,  // O219: its stage stands in another region than the Tarnished's
};
// Why the context is not safe (NPC §5.4), the first check that fails, in this order.
enum class Unsafe : std::uint8_t { NotActive, Player, Boss, Combat, Hostiles, Menu };

[[nodiscard]] const char* to_string(NotConversable v) noexcept;  // "dead", "asleep", ...
[[nodiscard]] const char* to_string(Unsafe v) noexcept;          // "not_active", "player", ...

// What the gates read, worked out from the newest snapshot and the core's state.
struct Surroundings {
  bool active = false;       // L3 or above, in a world, not dormant (§6.8)
  bool player_dead = false;
  bool riding = false;
  bool boss = false;         // a boss fight
  bool combat = false;       // the Tarnished engaged (Augur's Engaged and Disengaged)
  bool sheltered = false;    // the Roundtable (the rest flag waits for the catalogue): waives the distance checks
  float hostile_m = std::numeric_limits<float>::infinity();          // the nearest live hostile
  float engaged_hostile_m = std::numeric_limits<float>::infinity();  // the nearest that struck or was struck by the Tarnished
  bool caps_combat = true;   // the combat group reads; without it no hostile within 25 m at all
  bool menu = false;         // the HUD not at Default
  bool banner = false;       // a game banner: it stops the box opening, never closes an open one (O108)
  bool native = false;       // the pop-up's talk id, the talk camera, the HUD at PopupMenu, the talk record's speaker, or
                             // a subtitle of the game's own
  // Who has the game's own talk, once S3's observer has passed: the last its record named since the talk began. Empty
  // while nobody has been, and before S3.
  std::optional<proto::ChrHandle> native_by;
  bool native_near = false;    // native, and not a line called out from beyond 8 m: what keeps the key (§5.8)
  bool native_called = false;  // native, as a line alone: no pop-up, no talk camera, no menu (after S3)
  bool hidden = false;       // the HUD hidden, or a banner: the overlay's pages are held
  // The game shows no HUD at all, as in a filmed scene (scene.hpp): the toasts wait too. Not so under a talk's list,
  // which has no HUD either: what we say of that list is for then.
  bool hud_off = false;
  bool caps_conversation = false;  // session, world, player, flags, ui, place and params all read
  bool degraded = false;     // flags, ui or params tripped
  bool camera = false;       // the camera group reads: the cone rule
  std::string region;        // the Tarnished's region key as the flag state reads it (O198); empty while unknown
  std::vector<std::string> beside;  // its neighbours, where only the nearest site of grace gives it (FlagState::beside)
};

[[nodiscard]] std::optional<Unsafe> safe_context(const Surroundings& w) noexcept;
// The call-out's moment (callout.hpp; NPC §9.7): the same clauses with a hostile no nearer than 10 m, the one called
// to included, and no shelter, since the Roundtable has nobody to call out to.
[[nodiscard]] std::optional<Unsafe> callout_context(const Surroundings& w) noexcept;

// ---- What the chat box and the call-out's share ----

// Words a player reads (our own). Drafts until the owner approves them.
inline constexpr std::string_view kDangerNear = "Not now: danger is near.";
inline constexpr std::string_view kMomentPassed = "The moment has passed.";
inline constexpr std::string_view kBoxFault = "Conversation closed after a fault in EldenNet.";
// A part of the core turned off after its second exception (ARCH R8; core.hpp's Part).
inline constexpr std::string_view kTalkOff = "Conversations are off for this session after an internal error.";
inline constexpr std::string_view kRemarksOff =
    "Characters speak only when spoken to for this session, after an internal error.";
inline constexpr std::string_view kMemoriesOff =
    "Characters form no new memories this session, after an internal error.";

// The Tarnished's line as typed, made safe to commit and send: control characters out (C0, DEL, C1), runs of
// whitespace as one space, none at either end, at most `max_chars` characters and `max_bytes` bytes (NPC §8.5).
[[nodiscard]] std::string clean_line(std::string_view typed, std::size_t max_chars = proto::kLineMaxChars,
                                     std::size_t max_bytes = proto::kLineMaxBytes);
// The toast for a box GraceUI refused its input (`detail` the holder's mod id) or answered not now (`detail` the
// overlay's word for why: danger, loading, game_menu, not_ready).
[[nodiscard]] std::string input_refusal(proto::CloseReason why, std::string_view detail);

// One persona's side of §5.3, for a character the identity resolved.
struct PartnerFacts {
  const Persona* persona = nullptr;
  std::size_t stage = 0;
  std::span<const std::size_t> unread;  // the later stages it may stand at, their condition not readable (Grounding)
  const proto::Chr* chr = nullptr;
  bool summon = false;                  // the row's form is a summon
  bool hostile = false;                 // its live team is hostile
  bool holds_boss_bar = false;
  bool muted = false;                   // the player's `dialogue` allowance refuses it (DESIGN §7.6)
  std::optional<Mono> attacked_at;      // the Tarnished last struck it
  bool companion = false;               // there with no body, by its own rule (companions.hpp): O219's guard passes it by
};

[[nodiscard]] std::optional<NotConversable> conversable(const PartnerFacts& p, const Surroundings& w, Mono now) noexcept;

// The game's own talk of one who has one (proposal 0017): whose body, the lines ahead in the script's order up to where
// it waits, and those told in this journey before. Kept in memory alone.
struct GameTalk {
  proto::ChrHandle body;
  std::vector<GameLine> ahead;
  std::vector<std::uint32_t> told;
};

// What the core knows of the world on a step, besides its event.
struct ConversationWorld {
  const proto::WorldSnapshot* snapshot = nullptr;  // the newest snapshot the core holds; null before the first
  bool fresh = false;      // this step's input was that snapshot
  bool in_world = false;   // the lifecycle is InWorld
  bool loading = false;    // the lifecycle is Loading
  bool dormant = true;     // speech off: the gate closed, or not in a world (ARCH §6.8)
  bool gap_hold = false;   // dormant in a world only because the gate closed on a gap alone (S14.1.q): the talk holds
  bool speech = false;     // the ladder at L3 or above: a healthy dialogue model, every structural group up
  bool combat = false;     // the Tarnished engaged
  bool player_died = false;  // PlayerDied on this step
  bool memory_changed = false;  // the player takes away or words anew what the open talk rests on: it ends
  // With whom a talk of the game's own runs that the player asked for (talk_watch.hpp), by our box (way_in.hpp) or by
  // the game's key: ours with them ends at once. Neither the HUD nor a line tells it alone: a line called out reads as
  // the first of a talk does, and a list hides the HUD and has no speaker.
  std::optional<proto::ChrHandle> begun;
  const Directory* cast = nullptr;         // the personas; null before content is loaded
  const Predicates* predicates = nullptr;  // for the stages' `when`
  PredicateFacts facts;
  std::function<bool(const proto::Chr&)> hostile;  // a foe of the Tarnished's now (augur's WorldModel); none: nobody is
  const MemoryLog* log = nullptr;          // block 6 (a): the previous conversation's lines
  // Quest and world awareness (knowledge.hpp; S11.3.c, d), each defaulting to what changes nothing: the core's view of
  // the newest flag state, which then gives each persona's active stage and block 5b's lines (else the stage comes from
  // `predicates`, and block 5b holds the road alone); and the player's switches (behaviour.hpp): `chat` off opens no
  // conversation and ends an open one at the next step, `self_awareness` off leaves block 9's "you, now" line out.
  const KnowledgeView* knowledge = nullptr;
  bool chat = true;
  bool self_awareness = true;
  Safety safety = Safety::Faithful;  // the reply lint's level (O17)
  // A persona's allowance (DESIGN §7.6), read for `dialogue`, `news` and `self_awareness`. Unset, before the types are
  // loaded: everything is allowed.
  std::function<bool(std::size_t persona, Allow key)> allows;
  // The light check's keys (light_check.hpp; O224), given while `features.light_check` is on: each reply's lint gets
  // its persona's keys that the reply's own prompt silences none of. None: the check is off.
  const LightList* light = nullptr;
  // `reactions.news` (O30; behaviour.hpp): off, no reply is cued to raise news, and the since-line stays, since it is
  // what the persona knows, not a wish to say it; its cooldown in milliseconds of play: an item cued within it is not
  // cued again.
  bool news = true;
  std::int64_t news_cooldown_ms = 60000;
  // Named chat held (MEM §9.1: the rollback choice waits): the talk key opens nothing and toasts these words.
  std::string_view chat_held;
  // `chat` is off not by the player's choice but after faults (ARCH R8): the talk key says so in these words.
  std::string_view chat_gone;
  // Somebody mute with nothing to say stands in the talk key's reach (who.hpp's Hint; NPC §5.1): with no one to open on,
  // the key says so rather than nothing.
  bool mute_near = false;
  // A common character the key may call out to stands at hand (callout.hpp; NPC §5.2, rule 6): with no one to talk with,
  // the key is the call-out's (ConversationOutput::call), before the words for the mute.
  bool callout = false;
  // S3's talk observer has passed for this build (checks.hpp; NPC §5.8's second column): the game's own record says who
  // speaks, so its talk is told from the partner's by name, and nothing waits out a greeting that may never come.
  bool observer = false;
  // The store's spill ring is full (MEM §8.6): no new page shows; what waits is held as for a hidden overlay (§5.8).
  bool pages_held = false;
  // Memory (v0.3; MEM §4): the store path while its file is open, whose facts and bundles give block 8 and block 6 (a);
  // null takes block 6 (a) from `log`, and block 8 holds no more than `memory_off` gives it.
  const StorePath* store = nullptr;
  // How many memories a reply holds (the setting `memory.lines`), and the search by meaning among all of them (O283;
  // remind.hpp). Null: no net is there, and words, people and subjects alone bring a memory back.
  std::size_t memory_lines = kMemoryLinesDefault;
  // The most words of a reply of anybody without a limit of their own (the setting `replies.words_max`).
  std::uint32_t reply_words = ReplyLimits{}.words_max;
  const MeaningSearch* meaning = nullptr;
  // No memory at all (StorePath::Mode::Off): the persona then knows of the Tarnished what this session's log holds, and
  // with nothing there block 8 says that they have never spoken, as an open store with no meeting does.
  bool memory_off = false;
  // The world model and the flag state the view came from: the since-line and the cue read them (MEM §12.6, §12.13).
  const Knowledge* world_model = nullptr;
  const GameTalk* game_talk = nullptr;  // null: nobody's lines are known, and a talk goes on without
  const TalkRows* rows = nullptr;  // what somebody's own list holds now, as offered() leaves it; null: not known
  const proto::SpeechNow* voice = nullptr;  // the voice as it stands (SN09 V3); null, or nobody in it: text alone
  std::string player_name;  // the Tarnished's own, as the game shows it: never read as another's (spelling.hpp)
  const FlagState* flags = nullptr;
  // One who visits the Tarnished with no body (O245; visits.hpp), by its index, and what its prompt says of where it is.
  // The talk key never calls it: it speaks first, and is answered by rule 0.
  struct Visitor {
    std::size_t persona = 0;
    std::string_view where;
  };
  std::optional<Visitor> visitor;
  // When the Tarnished last had a talk with a persona, and since when it is at its stage, in play time: with several
  // who travel along with no body, the talk key comes to the one last spoken with, then to the latest come (O252).
  struct Since {
    std::optional<std::int64_t> talked;
    std::optional<std::int64_t> began;
  };
  std::function<Since(std::size_t persona)> since;
  // Target rule 0 (NPC §5.2, §5.9; v0.4 slice 4): a persona's line addressed to the Tarnished that showed within the
  // last 10 s. While it may be answered the hint reads "Answer", and the talk key opens a conversation with its speaker
  // (`opened_by = Npc(line)`), the line its first NPC turn in block 6.
  struct Answer {
    proto::ChrHandle speaker;
    std::string text;
    std::uint32_t line = 0;
  };
  std::optional<Answer> answer;
  // What each persona perceived lately (situation.hpp): with the snapshot, the turn's situation for the knowledge pick
  // (proposal 0010 §2.3). Null: no recent events.
  const RecentEvents* recent = nullptr;
  // The setting `knowledge.lines` (behaviour.hpp): block 7's knowledge lines a turn, at most.
  std::uint32_t knowledge_lines = 10;
  // A turn's resolved subject keys (O202; proposal 0010 §2.3: the knowledge model's), from the same talk and situation
  // the pick read. Those `spoken` takes, what the talk itself is about, are stored with the reply's NpcSaid for the
  // memory job (MEM §2.3 `keys`) and find the memories of the same subject. Unset, a reply stores none.
  std::function<std::vector<std::string>(std::size_t persona, const FlagState&, const WorldView&, const TurnTalk&,
                                         std::span<const Seen>, const Recall&, std::vector<std::string>* spoken)>
      turn_keys;
  // Proposal 0012 §3.2: who hears the Tarnished speak to `partner` now (Augur's in_hearing), as personas of `cast`,
  // the partner first when it hears; none: who would hear a line sent to nobody (O255). Unset, the box's foot names
  // the partner alone.
  std::function<std::vector<std::size_t>(std::optional<std::size_t> partner)> hearing;
  // Block 9's "just now" lines for `persona` (MEM §1.4; heard.hpp): the lines it heard said lately, at most three.
  // Unset, block 9 has none.
  std::function<std::vector<std::string>(std::size_t persona)> just_now;
  // Block 9's place, hour, others near and the Tarnished, as this persona sees them (here.hpp); unset: none of them.
  std::function<Scene(std::size_t persona)> here;
  // What a persona calls the others, by profile id (Core::names_for), for what it remembers of them; unset: each by its
  // record's name.
  std::function<std::function<std::string(std::string_view)>(std::size_t persona)> names_for;
  // A persona's name on screen (names.hpp; NPC §2.7 item 1): as the game names the row it was last seen by. Unset, or
  // while the game's text is unread, its record's name, which every prompt keeps.
  std::function<std::string(std::size_t persona)> shown_name;
  // NPC §9.2, the player's addressee (O97): the `decisions` slot is set up and usable now (proto::NetHealth), and its
  // first-token bound, the pick's deadline from dispatch. Unusable: the header's target answers at once, no call.
  bool decisions = false;
  Mono decisions_bound_ms = 0;
  // The pack's prompts/decisions/ (template 20_addressee.j2, ours). Without the template the call takes the decision
  // client's built-in layout.
  std::span<const ContentFile> decision_prompts;
};

struct ConversationInput {
  Mono now = 0;
  ConversationWorld world;
  const proto::UiEvent* ui = nullptr;    // the step's surface event, if that is what it is
  const proto::LlmEvent* llm = nullptr;  // the step's model event, if that is what it is
};

// What the model calls' record (calls.hpp) needs of the conversation's requests, which their ChatRequest does not say:
// the reply each is for and its speaker as the Tarnished sees them (the speaker card's name, SP3); and a reply whose
// answer a check withheld (the lint's deflection: the persona's own line shows in its place, so the model's did not).
struct CallNote {
  // RecallLine (O181): the reply's Recall line, which the sanitizer dropped, for the reply's trace alone. Decision: a
  // decision call sent (ARCH §11.8), a row of its own on the Requests page, ended by its pick. Batch: a prepared-line
  // batch sent (NPC §9.5), a row of its own, the card's label as its speaker; Filled: that batch's lines went into the
  // pool; Withheld with no conversation: that batch's lines were refused (by its request). Light (O224; K286 h): the
  // light check caught a sentence or line of the request's answer (a reply's by its conversation and reply, any other
  // call's by its request), `slot` what came of it (proto::LightEnd's name) and `text` the catch's short ids
  // (light_catch), never a word; one note a catch. CallOut: a call-out sent (callout.hpp), a row of its own. Shown: the
  // line of a common character's call (its own live line, a call-out's reply) came on screen, by its request, `text`
  // its words, or empty where a written line stood in for an answer that did not come or pass. NameRead (Lore's B87): a
  // word of the line the reply answers, `text` as typed, was read as `name`; one note a word. WordRead (B200): the same
  // of another word, typed with a slip; for the page alone. Sent: `text` holds the lines of the game's own that the
  // prompt carries (proposal 0017), and `titles` the entries of the persona's own list (O285), so that no file of ours
  // takes them.
  enum class What : std::uint8_t {
    Sent,
    Withheld,
    RecallLine,
    Decision,
    Batch,
    Filled,
    Light,
    CallOut,
    Shown,
    NameRead,
    WordRead,
  };
  What what = What::Sent;
  proto::RequestId request = 0;  // Sent, RecallLine, Batch and Filled: the request
  proto::ConvId conv = 0;
  proto::ReplyId reply = 0;
  std::string slot;              // Sent and Batch: the request's slot; Light: what came of the catch
  std::string speaker;           // Sent: as shown; Batch: the card's label
  std::string text;              // RecallLine: its text (never shown, stored or committed); Light: the short ids;
                                 // Sent: the game's own lines in the prompt
  std::string name{};            // NameRead and WordRead: what it was read as
  std::vector<std::string> titles{};  // Sent: the entries of the persona's own list that the prompt holds

  friend bool operator==(const CallNote&, const CallNote&) = default;
};

// What came of the same being said twice (said_again.hpp), for the log alone, never a word of it: Asked, the newest
// line was answered `n` times before, and the prompt says so; Anew, the reply began with what the persona had said
// before and was asked for once more; LeftOut, such a sentence later on, or of the second try, not shown; Kept, `n` of
// them shown after all, since nothing else came, or no more than a few words.
struct AgainNote {
  enum class What : std::uint8_t { Asked, Anew, LeftOut, Kept };
  proto::ConvId conv = 0;
  proto::ReplyId reply = 0;
  What what = What::Asked;
  std::uint32_t n = 0;

  friend bool operator==(const AgainNote&, const AgainNote&) = default;
};
[[nodiscard]] std::string_view to_string(AgainNote::What w) noexcept;

// What a press of the talk key came to, for the log alone: a press that opens nothing is often silent on the screen
// (NPC §5.1), and a player's log is the only witness to why. `what` is a fixed word: opened, again, retarget or call;
// chat_off, held (the content's own hold), ending, nobody or mute; a refusal's (NotConversable's or Unsafe's); or the
// observer's: hud, talk_rest (3 s after the game's own talk) or just_met (3 s since they came within reach).
struct KeyNote {
  std::string_view what;
  std::string who;          // the persona it would have opened on, by id; empty: no one; "own": one the player wrote,
                            // whose id names the player's own file, which no log does
  std::uint32_t row = 0;    // nobody, mute: the nearest living character, whom the content may not know; own: theirs
  std::uint32_t model = 0;
  float m = 0.0f;           // how far they stand
};

// An answer's pages held back while the game's own talk runs or the overlay is hidden (NPC §5.8), and what became of
// them. For the log: without it an answer that nobody saw looks like one that never came.
struct HeldNote {
  std::string_view what;  // began, went_on, dropped
  std::string_view by;    // talk: the game's own; hidden: a menu or the like stands over the overlay
  std::uint32_t ms = 0;   // how long it has been held
};

struct ConversationOutput {
  proto::UiModel ui;                        // what the surfaces show after the step
  std::vector<proto::LlmRequest> requests;  // to submit, in order (C9)
  std::vector<CallNote> calls;              // for the model calls' record, in order
  // The decision calls that ended on this step, each the pick en-llm made or fell back to (ARCH §11.8): one row each in
  // the playthrough's `decisions` table. A call cancelled after its pick was taken still ends here.
  std::vector<proto::DecisionPick> decided;
  std::vector<proto::RequestId> cancels;    // to cancel (a cut-off, a regeneration, an ending)
  std::vector<Commit> commits;              // for the event log, in order, in this step
  std::optional<EndReason> ended;           // the conversation ended on this step
  // NPC §5.2, rule 6: rules 0 to 5 find no one to talk with (and no conversation is open), so the hint may be the
  // call-out's; and the talk key went down so, with someone to call out to at hand.
  bool nobody = false;
  bool call = false;
  std::optional<KeyNote> key;  // the talk key went down on this step
  std::vector<std::uint32_t> told;  // the game's own lines a reply told, by their numbers (proposal 0017)
  std::vector<proto::SpeechOrder> voice;  // for the shell's voice, in order (SN09 V3): a character's words, never logged
  std::vector<RemindNote> reminded;  // what each reply's prompt was given to remember, for the log: counts alone
  std::vector<AgainNote> again;      // what was said before and said again (said_again.hpp), for the log: counts alone
  std::optional<HeldNote> held;  // an answer held back, going on or dropped on this step
};

// A line of an earlier session for the chat box's history, and whom it was with (its persona's id), for a Forget.
struct PastLine {
  PastLine(proto::HistoryLine l, std::string with = {}) : line(std::move(l)), persona(std::move(with)) {}
  proto::HistoryLine line;
  std::string persona;
};

class Conversation {
 public:
  explicit Conversation(SpeechParts parts);
  ~Conversation();
  Conversation(const Conversation&) = delete;
  Conversation& operator=(const Conversation&) = delete;

  ConversationOutput step(const ConversationInput& in);
  // A toast of the core's own (the store's, store_path.hpp), under the same policy; shown from the next step.
  void notice(ToastClass cls, proto::ToastLevel level, std::string text, Mono now);
  // step() threw (ARCH R8): the talk ends at once, as after a fault of the box's, its calls cancelled; what the step
  // had made is lost, and `out` shows nothing until the next.
  void let_go(const ConversationInput& in, ConversationOutput& out) noexcept;
  // A playthrough starts (the title left, or another character): the box's history, the playthrough's, empties
  // (proposal 0012 §3.3).
  void start_playthrough();
  // The earlier sessions' lines from the playthrough's file, oldest first (proposal 0012 §3.3), above this session's;
  // a second call replaces the first's. The history keeps the newest 200 in all.
  void seed_history(std::vector<PastLine> earlier);
  // A Forget (MEM §9.5): the box's lines with this persona, or all of them (empty), leave the history.
  void forget(std::string_view persona);

  [[nodiscard]] const SpeechParts& parts() const noexcept { return parts_; }
  // For tests and the debug view.
  [[nodiscard]] proto::ConvState state() const noexcept;
  [[nodiscard]] bool box_open() const noexcept;
  [[nodiscard]] std::optional<std::string> partner() const;     // the partner's persona id
  // The partner's index in the cast, when they are a companion with no body (O242; companions.hpp).
  [[nodiscard]] std::optional<std::size_t> bodiless() const noexcept;
  // The partner's own character, whose head their pages may stand over (Floating Text, O257); 0 for none.
  [[nodiscard]] proto::ChrHandle body() const noexcept;
  [[nodiscard]] std::optional<std::string> queued() const;      // the line waiting in the queued slot
  [[nodiscard]] std::optional<Mono> barks_quiet_until() const noexcept;
  [[nodiscard]] std::uint64_t epoch() const noexcept;           // the input epoch: a box opening, an end
  // The call-out's box opened (callout.hpp): an input epoch like any box's (NPC §9.4).
  void box_elsewhere() noexcept;
  // The world as the last snapshot showed it, for the call-out's moment.
  [[nodiscard]] const Surroundings& surroundings() const noexcept;
  [[nodiscard]] std::optional<proto::RequestId> live_request() const noexcept;
  // The last step's moment was calm: in a world, not loading, and safe_context's clauses but the ladder's (no danger,
  // no menu or banner): when the rollback choice's panel may be asked (MEM §9.1), whatever the model's health.
  [[nodiscard]] bool calm() const noexcept;
  // The Tarnished in danger, as EldenNet claims it to GraceUI (en-overlay's world.hpp; GraceUI D78), which closes every
  // view and opens none meanwhile: down, a boss, locked on to a target, in a fight, an engaged hostile within 25 m, or
  // health lost in the last 3 s. Narrower than safe_context by choice: riding, or a hostile that is only near, is no
  // reason to shut the menu, where the player also turns EldenNet off.
  [[nodiscard]] bool danger() const noexcept;

  struct Impl;

 private:
  SpeechParts parts_;
  std::unique_ptr<Impl> impl_;
};

}  // namespace en::core
