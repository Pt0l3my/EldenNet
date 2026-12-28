#pragma once
// The store's messages (ARCH §1.3's C8, §2.2; MEM §8.6): what the core asks of en-store, on T9, and what comes back.
// The core sends a `DbRequest` with a sequence number of its own; the store answers each with one `DbResult` of the
// same number, in order. Rows are plain data: the store keeps the journal's keepsakes and the lived layer's parts as
// the JSON texts the core writes (MEM §8.7), and never reads what they say.
//
// Ids (MEM §0, §10; ARCH §2.2's store rules): an event id is 64-bit, assigned by the core from `next_event_id`,
// monotonic per playthrough file and never reused, even after a trim; every other row id is the store's, never reused
// either. Play time (`pt`) is the game's, in milliseconds, and decides rollback; wall time (seconds since the epoch)
// appears only in file names and diagnostics.
//
// These messages carry chat text, model text and the names of the player's file, so they have no JSON form and are
// never logged, recorded or reported (PV rules): they go from T6 to T9 and back, and nowhere else.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace en::proto {

using EventId = std::int64_t;  // the core's, from meta.next_event_id
using RowId = std::int64_t;    // the store's: conversations, jobs
using Pt = std::int64_t;       // play time, ms

// How an audience row perceived the event (DESIGN §5.4; MEM §1.2). Augur's `How` is this one.
enum class How : std::uint8_t { Direct, Overheard, Witnessed };
[[nodiscard]] const char* to_string(How h) noexcept;  // "direct", "overheard", "witnessed"
[[nodiscard]] std::optional<How> how_from(std::string_view word) noexcept;

// One audience row, frozen when the event was emitted (MEM §1.2): a profile id (the slug, after the alias table).
struct AudienceRow {
  std::string persona;
  How how = How::Witnessed;
  friend bool operator==(const AudienceRow&, const AudienceRow&) = default;
};

// A P event as the store keeps it (MEM §8.7's `events`). `subject` and `object` are actor keys: "player",
// "persona:<id>", "card:<id>/<variant>" or "mute"; empty for none. `text` is speech only, sanitized; `payload` is the
// kind's JSON object (at most 2,048 bytes: an NpcSaid's pages and their pt, its `to`, `motive` and `cue`; a
// ConversationEnded's `known`). `audience` holds every row when the core writes the event, and, in a query, the
// asking persona's row alone: no reader sees who else perceived it (MEM §1.3).
struct StoredEvent {
  EventId id = 0;
  std::uint16_t journey = 1;
  std::int64_t epoch = 0;  // the store's, on writing: the current epoch
  Pt t_play_ms = 0;
  std::optional<Pt> t_play_end_ms;  // an NpcSaid's last page
  std::string kind;
  std::string rule, source;
  double conf = 1.0;
  std::string subject, object;
  std::optional<RowId> conv_id;
  std::optional<std::int64_t> place_id;
  std::string region;
  std::optional<std::uint32_t> block;
  std::string tod;
  std::string dkey;
  std::optional<std::string> text;
  std::string payload = "{}";
  std::vector<AudienceRow> audience;
  // The Tarnished perceived it (DESIGN §5.4; MEM §8.7's `seen`): Augur's audience rule for the Tarnished, which has no
  // row of its own. The live views, History › Events and Fell on Named NPCs read it.
  bool seen = false;
  friend bool operator==(const StoredEvent&, const StoredEvent&) = default;
};

// A fact as `npc_facts` keeps it (MEM §2.2): a cache of the core's fold, by key. In an Append, a row with an empty
// value is a fact the fold cleared (away_pt), which the store deletes.
struct FactRow {
  std::string key;
  std::string value;
  std::optional<EventId> src_event;
  Pt updated_pt = 0;
  friend bool operator==(const FactRow&, const FactRow&) = default;
};

struct PersonaFacts {
  std::string persona;
  std::vector<FactRow> facts;
  friend bool operator==(const PersonaFacts&, const PersonaFacts&) = default;
};

// The two inputs of speaking up's fold the playthrough keeps besides the facts (MEM §12.14; WHY§847): the journey's
// first flag frame, at its start when under 60 s of play or the NG+ transition, so the base stage's record covers every
// talk since; and the latest "Forget this NPC" of each persona, from `forgotten` (an empty persona: the whole journey).
struct FirstFrame {
  Pt pt = 0;
  bool at_start = false;
  friend bool operator==(const FirstFrame&, const FirstFrame&) = default;
};
struct ForgotRow {
  std::string persona;  // empty: the whole journey
  Pt at_pt = 0;         // the latest
  friend bool operator==(const ForgotRow&, const ForgotRow&) = default;
};

// A journey's open texts of the encyclopedia, as kept (db::PutBook), sorted by id; a journey with none has no entry.
struct BookHeld {
  std::uint16_t journey = 1;
  std::vector<std::string> open;
  bool operator==(const BookHeld&) const = default;
};

// Someone the Tarnished has met (NPC §4.7; MEM §8.7's `sightings`): the character's NpcParam row, its row's name id, its
// event entity and the name id of the boss bar it held (0: none), and the play time of the first meeting in the journey.
// Numbers only, never a name.
struct SightingRow {
  std::uint32_t param = 0, entity = 0, name_id = 0, bar = 0;
  Pt first_pt = 0;
  bool foe = false;  // met in a fight alone: behind a boss bar, or an invader
  // Whom it is of: the same three are one row, whatever its name id read.
  [[nodiscard]] bool same(const SightingRow& o) const noexcept {
    return param == o.param && entity == o.entity && bar == o.bar;
  }
  friend bool operator==(const SightingRow&, const SightingRow&) = default;
};
inline constexpr std::size_t kMaxSightings = 1024;  // a journey's; past them no new one is kept

// A conversation's row (MEM §8.7's `conversations`).
struct ConversationRow {
  RowId id = 0;  // the core's ConvId, unique in the file
  std::uint16_t journey = 1;
  std::int64_t epoch = 0;  // the store's
  std::string persona, stage;
  Pt started_pt = 0;
  std::optional<Pt> ended_pt;
  std::string end_reason;  // empty while open; "crash", "trimmed" or the core's reason
  std::uint32_t player_lines = 0, committed_lines = 0;
  std::optional<EventId> first_event_id, last_event_id;
  std::string shown_context = "[]";  // JSON, at most 4,096 bytes
  std::string persona_hash, kb_hash;
  std::optional<std::string> model_fp;
  friend bool operator==(const ConversationRow&, const ConversationRow&) = default;
};

// A journal version (MEM §2.3, §8.7's `npc_journal`): `keepsakes` is the core's JSON array (at most 8).
struct JournalVersion {
  std::uint16_t journey = 1;
  std::string persona;
  std::uint32_t version = 0;
  Pt as_of_pt = 0;
  EventId from_event_id = 0, upto_event_id = 0;
  std::optional<RowId> conv_id;
  std::string summary;
  std::string keepsakes = "[]";
  std::uint32_t next_keepsake = 1;
  std::int8_t disposition = 0;
  std::optional<std::string> told_name;
  bool told_name_verified = false, told_name_heard = false;
  std::optional<std::string> feeling;  // what the last talk left, in its own words (MEM §2.4)
  std::string model_fp, prompt_hash, persona_hash;
  std::optional<RowId> job_id;
  std::int64_t written_wall = 0;
  friend bool operator==(const JournalVersion&, const JournalVersion&) = default;
};

// One memory of a character in its newest wording (proposal 0023 §5.1, §8.7's `memories`): every one the journal ever
// kept, on its short list still or not. `body` is the core's JSON of one keepsake.
struct MemoryRow {
  RowId row = 0;              // one a wording: another wording is another row
  std::string item;           // its number, "k12"
  std::uint32_t version = 0;  // the journal version that wrote this wording
  std::string body;
  std::string model;  // what its vector was made with; empty while it has none
  std::string vec;    // one byte a number, for the search by meaning (en-recall)
  friend bool operator==(const MemoryRow&, const MemoryRow&) = default;
};

// A lived version (MEM §13, §8.7's `npc_lived`): its parts are the core's JSON.
struct LivedVersion {
  std::uint16_t journey = 1;
  std::string persona;
  std::uint32_t version = 0;
  std::uint32_t journal_version = 0;
  Pt as_of_pt = 0;
  std::string towards = "[]", aims = "[]", learned = "[]";
  std::optional<std::string> self_line, manner;
  std::optional<Pt> self_pt, manner_pt;
  std::uint32_t next_entry = 1;
  std::string model_fp, prompt_hash, persona_hash;
  std::optional<RowId> job_id;
  std::int64_t written_wall = 0;
  friend bool operator==(const LivedVersion&, const LivedVersion&) = default;
};

// A memory job (MEM §3.2, §13.2, §8.7's `memory_jobs`).
enum class JobKind : std::uint8_t { Journal, Lived };
enum class JobCause : std::uint8_t { None, Conversation, Exchange, Witness };
enum class JobState : std::uint8_t { Queued, Running, Deferred, Parked, Done };
[[nodiscard]] const char* to_string(JobKind k) noexcept;
[[nodiscard]] const char* to_string(JobCause c) noexcept;  // "" for None
[[nodiscard]] const char* to_string(JobState s) noexcept;

struct MemoryJob {
  RowId id = 0;  // 0: a new job (UpsertJob gives it its id)
  std::uint16_t journey = 1;
  std::string persona;
  JobKind kind = JobKind::Journal;
  JobCause cause = JobCause::None;
  std::optional<RowId> conv_id;
  std::optional<EventId> from_event_id, upto_event_id;
  std::optional<std::uint32_t> journal_version;
  JobState state = JobState::Queued;
  std::uint32_t attempts = 0;
  Pt created_pt = 0;
  std::string last_error;
  std::optional<std::int64_t> last_try_wall;
  friend bool operator==(const MemoryJob&, const MemoryJob&) = default;
};

// The playthrough's key (MEM §8.3): computed by the core, which alone holds the character's name. `fp8` is the first
// 8 hex digits of the fingerprint, `name_hash` the hex of BLAKE3 over the name; the store never sees the name.
struct PlaythroughKey {
  std::uint64_t steamid64 = 0;
  std::uint8_t slot = 0;
  std::string fp8;
  std::string name_hash;
  std::uint8_t archetype = 0;
  std::uint8_t gift = 0xFF;  // 0xFF: the layout does not read it
  friend bool operator==(const PlaythroughKey&, const PlaythroughKey&) = default;
};

// ---- Requests ----

namespace db {

// Open the playthrough's file (MEM §8.3), take its start backup, migrate it, and check its timeline (MEM §9.1).
struct Open {
  PlaythroughKey key;
  Pt pt_now = 0;
  std::uint16_t journey = 1;  // ng_lvl + 1
  // MEM §8.2: why the shell picked this account's folder (one, newest, changed), kept in meta as `account_pick`; the
  // reason words alone, never the SteamID. Empty: not recorded.
  std::string account_pick = {};
};
// The player's answer to the rollback choice (MEM §9.1).
enum class Choice : std::uint8_t { Forget, Keep, NewCharacter };
struct Resolve {
  Choice choice = Choice::Forget;
};
struct Close {};
// The dashboard with the game closed (O76, proposal 0014 §6): the account's saved characters, and one of their files
// opened for reading alone. Nothing in it changes: no backup, no check for an older save, no migration, no recovery;
// every request that writes is refused (Fault::Reading) until the file is closed or another is opened. Never sent in
// the game.
struct Characters {
  std::uint64_t steamid64 = 0;
};
struct Browse {
  std::uint64_t steamid64 = 0;
  std::uint8_t slot = 0;
  std::string fp8;
};
// A P event with its frozen audience, and the facts its fold changed, in one transaction.
struct Append {
  StoredEvent event;
  std::vector<PersonaFacts> facts;
};
// A later page of an NpcSaid that is shown (MEM §8.6): its text is appended, and the page's end and pt go into the
// payload's `pages`.
struct AppendPage {
  EventId event = 0;
  std::string text;
  Pt page_pt = 0;
};
struct ConvOpen {
  ConversationRow row;
};
struct ConvClose {
  ConversationRow row;  // its id, end and counts; the open fields are kept
};
struct UpsertJob {
  MemoryJob job;
};
// A new journal version, the watermark, the job done and the facts it set (`verified:*`, a claim's proofs: the store
// gives each where in the event log it was written as its src_event, and keeps one already there), in one transaction.
struct CommitJournal {
  JournalVersion version;
  std::optional<RowId> job;
  std::vector<FactRow> facts;
  // Beside the version's own list, whose memories the store takes into its rows by itself (MemoryRow): those the job
  // wrote that found no room on it, in the same JSON, and the numbers of those that no longer hold, which are never
  // recalled again. One that only left the list is neither.
  std::string beyond = "[]";
  std::vector<std::string> over;
};
struct CommitLived {
  LivedVersion version;
  std::optional<RowId> job;
};
// The journey's facts, refolded by the core (WHY§689): every persona's facts in the journey that the events give are
// replaced (a fact no event gives, a claim's proof, stays), and `meta.facts_stale` is cleared, in one transaction.
struct PutFacts {
  std::uint16_t journey = 1;
  std::vector<PersonaFacts> personas;
};
// Forget one profiled NPC, or the whole journey when `persona` is empty (MEM §9.5): with the journey, the notes of the
// portraits taken on it (kPortraitNote), whose pictures go with its own, so that each may be taken again.
struct Forget {
  std::uint16_t journey = 1;
  std::string persona;
  Pt at_pt = 0;
};
// One of a character's memories, taken away or worded anew by the player's own hand (O282; MEM §9.7). `item` names it:
// a keepsake or an entry of the lived layer by its id (k3, t1, a2, l1, s, m), or one of the words below. What is taken
// away goes from every version kept, so that an older save doesn't bring it back; so does a keepsake's, an entry's or
// a name's new wording, while a new summary or feeling is the newest version's alone, for the earlier ones tell of an
// earlier time. With any of them, the lines the journal has taken in are told word for word no longer: they would say
// the old again. Invalid when nobody holds such a memory.
struct ChangeMemory {
  std::uint16_t journey = 1;
  std::string persona;
  std::string item;
  std::optional<std::string> text;  // the new wording; with no weight either: it goes
  std::optional<double> weight = {};  // a keepsake's alone: how much it matters to them from now on, its words kept
};
inline constexpr std::string_view kSummaryItem = "summary";  // the journal's: how things stand between the two
inline constexpr std::string_view kFeelingItem = "feeling";  // what the last talk left
inline constexpr std::string_view kNameItem = "name";        // the name the Tarnished gave, or was heard to give
// The last talk, word for word, and the memory still to be written of it: it can go and can't be worded anew. The
// player's own record of it (History › Conversations) stays.
inline constexpr std::string_view kTalkItem = "talk";
// The most bytes an item's new wording takes, about what the memory model may write there, for it stands in the same
// prompts; 0 for the last talk, and for an item nobody can hold.
[[nodiscard]] std::size_t item_words_max(std::string_view item) noexcept;
[[nodiscard]] bool is_item(std::string_view item) noexcept;  // it is one that somebody could hold
// The journey's first flag frame (speaking up's fold, MEM §12.14; WHY§847): kept in `meta` as `first_frame.<journey>`.
// The first one written stands; `replace` is for a JourneyChanged's frame, which is that journey's start by definition.
struct PutFirstFrame {
  std::uint16_t journey = 1;
  FirstFrame frame;
  bool replace = false;
};
// The latch's note that a character's portrait was taken on the journey (O243): "pic_<persona>".
inline constexpr std::string_view kPortraitNote = "pic_";
// A region the Tarnished stood in (O207's latch for spoiler levels 2 and 3): kept in `meta` as
// `reached.<journey>.<region>` with the play time it was first stood in. The first one written stands.
struct PutReached {
  std::uint16_t journey = 1;
  std::string region;  // a key of regions.toml, "f<number>": a step of a character's road, by its flag, or kPortraitNote's
  Pt pt = 0;
};
// The encyclopedia's locked texts that are open on a journey, by id (O234; book.hpp), whole each time: kept in `meta` as
// `book.<journey>.<id>`, the play time each was first open at; one no longer in the list goes. An earlier journey, and
// one looked at with the game closed, so reads as it stood.
struct PutBook {
  std::uint16_t journey = 1;
  std::vector<std::string> open;
  Pt pt = 0;
};
// Someone met for the first time in the journey (S15.1.c), into `sightings`. The first one written stands; one with
// neither a row nor a bar, and one past kMaxSightings, is never written.
struct PutSighting {
  std::uint16_t journey = 1;
  SightingRow seen;
};
// A picture GraceUI took for a moment (S14.3.e; WHY§1129; GraceUI D369): its size in pixels, kept in `pictures` while
// its event lives. One for an event that is not the journey's, or a size outside 1 to 512, is never written; the same
// event again replaces its size (a key captured again replaces its picture).
struct PutPicture {
  std::uint16_t journey = 1;
  EventId event = 0;
  std::uint32_t width = 0, height = 0;
};
// A decision call's one row (ARCH §11.8; MEM §8.7), in `decisions`: the task, its subject (a persona's id, never a
// name), the option keys, the pick, its probability where logprobs gave one, who decided (`chat`, `system_one` or
// `rules`), the latency and the prompt's hash; never the prompt's text. A row with no task, no options, more than 12,
// or a key or backend the store does not know is never written.
struct PutDecision {
  std::uint16_t journey = 1;
  Pt pt = 0;
  std::string task;
  std::optional<std::string> subject;
  std::vector<std::string> options;
  std::string chosen;
  std::optional<double> confidence;
  std::string backend;  // chat, system_one or rules
  std::int64_t latency_ms = 0;
  std::string prompt_hash;
};
struct Checkpoint {};  // a passive checkpoint: at rest and on loading screens (MEM §8.5)

// Queries.
struct Bundle {  // MEM §4.1
  std::uint16_t journey = 1;
  std::string persona;
};
struct JobInput {  // MEM §3.3: the evidence of (watermark, upto]
  RowId job = 0;
};
struct LivedInput {  // MEM §13.3
  std::uint16_t journey = 1;
  std::string persona;
};
struct EventsForFold {  // MEM §9.2: every event of the journey, with every audience row
  std::uint16_t journey = 1;
};
// The pages' reads (S12.2; PAGES §4.6.4, §4.6.5): the DLL's own, from its own sequence numbers (kPageSeq up), never the
// core's. Each answers PageRows of its kind: the journeys the file holds, a journey's conversations (newest first, at
// most kPageConversations), one conversation's shown lines, a journey's memory cards, the backups' count and times, or
// the journey graph's moments and fights (S14.3.b, S14.3.f; PAGES §4.6.4: the newest kPageMoments and kPageFights,
// oldest first), or what the Tarnished perceived on a journey (History › Events, §4.6.5: the newest kPageSeen, newest
// first).
struct PageQuery {
  enum class What : std::uint8_t { Journeys, Conversations, Transcript, Memories, Backups, Graph, Seen, Kept };
  What what = What::Journeys;
  std::uint16_t journey = 1;  // Conversations, Memories, Graph, Seen, Kept
  RowId conv = 0;             // Transcript
  std::string persona = {};   // Kept: every memory of one character, of which Memories' cards hold the short list
};

// The bark pools (NPC §9.5; MEM §8.1, §8.4), in `pools.sqlite`: a global file of its own, shared by playthroughs and
// needing no account, opened at its first request. A pool key is `{card}@{card_hash}/{variant}/{trigger}/{ctx}` (the
// core's PoolKey); `card` may be `persona:<id>` or `character:<id>` later, with their own hash and middle part. Times
// are unix ms. The pools' requests come from their own sequence numbers (kPoolSeq up), and their answers are Done,
// Failed, PoolRows or PoolsOff, never Tripped: a fault in the pools file never turns memory off.
struct PoolLine {
  std::string text;  // as validated (bark_pool.hpp): one line, no markup
  std::string norm;  // its normalised form, the dedupe key (UNIQUE (key, norm))
};
// A validated batch's lines for one key, and the key marked `ok`, in one transaction. A line whose norm the key
// already holds is skipped.
struct PoolPut {
  std::string card, card_hash, variant, trigger, ctx;
  std::vector<PoolLine> lines;
  std::string model_fp;  // the generating model's fingerprint
};
// A key's generation state (NPC §9.5's `failed` with its 1 h backoff, or `pending`).
struct PoolKeyState {
  std::string key;
  std::string status;  // ok, failed or pending
  std::uint32_t attempts = 0;
  std::optional<std::int64_t> next_try_at;  // unix ms
  // A word of ours (a CallOutcome's, `unreadable` or `too few`), never model text.
  std::optional<std::string> last_error;
  // Written instead of next_try_at, as the store's time plus this: the core keeps no wall clock.
  std::optional<std::int64_t> retry_after_ms;
};
// A card's live lines of any other hash retired (NPC §9.5: kept 30 days for audit, never served), and their keys'
// states dropped.
struct PoolRetire {
  std::string card, card_hash;
};
// A card variant's live lines (the newest kPoolKeyLines of each key) and its keys' states.
struct PoolQuery {
  std::string card, card_hash, variant;
};

}  // namespace db

struct DbRequest {
  using Op = std::variant<db::Open, db::Resolve, db::Close, db::Characters, db::Browse, db::Append, db::AppendPage, db::ConvOpen, db::ConvClose,
                          db::UpsertJob, db::CommitJournal, db::CommitLived, db::PutFacts, db::Forget,
                          db::ChangeMemory,
                          db::PutFirstFrame, db::Checkpoint, db::Bundle, db::JobInput, db::LivedInput,
                          db::EventsForFold, db::PageQuery, db::PutReached, db::PutBook, db::PutSighting, db::PutPicture,
                          db::PutDecision, db::PoolPut, db::PoolKeyState, db::PoolRetire, db::PoolQuery>;
  std::uint64_t seq = 0;
  Op op;
  // Speech (a PlayerSaid, or an NpcSaid page) takes the speech reserve of the spill ring (MEM §8.6).
  [[nodiscard]] bool speech() const noexcept;
};

// ---- Results ----

namespace db {

// What the store failed with, by SQLite's class (MEM §8.6), or the store's own.
enum class Fault : std::uint8_t {
  Busy,        // the file was locked past busy_timeout: never counted by the breaker
  Full,        // the disk is full
  IoErr,       // trips the breaker at once
  Corrupt,     // trips it at once; the file is renamed
  NotADb,      // trips it at once
  Constraint,  // a row the schema refuses: the request's fault
  TooNew,      // a newer schema than this build reads (MEM §10)
  NotOpen,     // no playthrough file is open, or the store tripped
  Invalid,     // a request the store refuses before SQL: a cap, an unknown persona key
  Reading,     // the open file is a saved character looked at off game (Browse): nothing is written to it
  Backup,      // the copy a Forget takes first could not be written: nothing was changed; never counted
  Other,
};
[[nodiscard]] const char* to_string(Fault f) noexcept;

// What a rollback would undo, for the choice's panel (O144; MEM §9.1's note of 2026-11-27): ids and numbers only,
// never chat text. An item is one of the things that matter after the cut.
struct RollbackItem {
  enum class Kind : std::uint8_t {
    Turn,       // a conversation's line (PlayerSaid, or NpcSaid in a conversation)
    Addressed,  // an NpcSaid addressed to the Tarnished outside a conversation
    Witnessed,  // a P event whose frozen audience holds a character that keeps memories
    Memory,     // a journal or lived version, or a recall memory, the memory job wrote
    Stage,      // a StageChanged
    Journey,    // a later journey's epoch
  };
  Kind kind = Kind::Witnessed;
  std::string who;                  // a profile id, or empty
  std::optional<std::int64_t> place_id;
  Pt pt = 0;
  friend bool operator==(const RollbackItem&, const RollbackItem&) = default;
};
[[nodiscard]] const char* to_string(RollbackItem::Kind k) noexcept;  // "turn", "addressed", "witnessed", ...

struct StageUndone {
  std::string persona;   // a profile id
  std::string from, to;  // stage ids: `to` is the stage the rollback undoes
  Pt pt = 0;
  friend bool operator==(const StageUndone&, const StageUndone&) = default;
};

struct RollbackSummary {
  Pt save_pt = 0, file_pt = 0;  // the save's play time, and the newest the file holds (H)
  std::uint16_t save_journey = 1, file_journey = 1;
  // Per kind, a count of what would be undone.
  std::uint32_t turns = 0, addressed = 0, witnessed = 0, memories = 0, claims = 0, stages = 0, journeys = 0;
  std::vector<RollbackItem> last;          // the newest few (at most kSummaryItems), newest first
  std::vector<StageUndone> stages_undone;  // at most kSummaryStages, newest first
  // Whether anything here matters, so that the player is asked (O144): every count but `claims`, which counts the
  // claims among the journal versions already counted in `memories`.
  [[nodiscard]] bool matters() const noexcept {
    return turns + addressed + witnessed + memories + stages + journeys > 0;
  }
  friend bool operator==(const RollbackSummary&, const RollbackSummary&) = default;
};
inline constexpr std::size_t kSummaryItems = 8;
inline constexpr std::size_t kSummaryStages = 16;

// The timeline's check at open (MEM §9.1, as O144 narrowed it).
struct Rollback {
  enum class Kind : std::uint8_t { Clean, Trimmed, Choice };
  Kind kind = Kind::Clean;
  Pt delta_ms = 0;             // H − pt_now
  Pt cut = 0;                  // Trimmed and Choice: the cut
  bool lower_journey = false;  // the save is from an earlier journey than the file's
  std::uint64_t rows = 0;      // Trimmed: rows removed
  RollbackSummary summary;     // what the cut undoes: Choice's panel; for a silent trim, what it removed (nothing
                               // that matters)
};

// One saved character, as Characters lists it (proposal 0014 §6): its numbers alone. Its name is in no file.
struct SavedCharacter {
  enum class State : std::uint8_t {
    Ready,    // Browse opens it
    Older,    // written by an older EldenNet: the game's next open brings it up to date, looking never does
    Newer,    // written by a newer EldenNet than this build reads
    Damaged,  // not readable; the game's next open restores a backup
  };
  std::uint8_t slot = 0;
  std::string fp8;
  State state = State::Ready;
  std::uint16_t journey = 1;     // the journey it is on
  Pt play_ms = 0;                // the play time at its newest record
  std::int64_t last_played = 0;  // the file's last change, seconds since the epoch
};
[[nodiscard]] const char* to_string(SavedCharacter::State s) noexcept;
struct CharacterList {
  std::vector<SavedCharacter> rows;  // the last played first; archived files are not listed
};

// After Open; and after Browse, with `reading`: what the file holds, and nothing the open would do or start.
struct Opened {
  bool reading = false;
  Pt read_at = 0;  // with `reading`: the play time at the file's newest record, which its pages show as now
  Rollback rollback;
  EventId next_event_id = 1;  // the core assigns event ids from here (MEM §8.6)
  RowId next_conv_id = 1;     // and conversations' ids
  std::uint16_t journey = 1;  // the file's current journey after the check
  std::int64_t epoch = 0;
  bool created = false;           // a new file
  bool restored_backup = false;   // the live file was corrupt and the newest backup took its place
  bool started_anew = false;      // the live file was corrupt and no backup sound: `created`, with nothing of the old
  bool restored_archive = false;  // an archived file of this character came back
  bool archived_other = false;    // another character's file in the slot was archived
  bool migrated = false;
  bool low_disk = false;          // under 200 MB free
  bool facts_stale = false;       // the core refolds and sends PutFacts
  std::optional<FirstFrame> first_frame;    // the current journey's, as kept (PutFirstFrame)
  std::vector<ForgotRow> forgotten;         // the current journey's, the latest per persona, in persona order
  std::vector<std::string> reached;         // the current journey's regions stood in, sorted (PutReached)
  std::vector<BookHeld> books;              // every journey's open texts of the encyclopedia, in order (PutBook)
  std::vector<SightingRow> sightings;       // whom the Tarnished has met on it, the first met first (PutSighting)
  // The chat box's history (proposal 0012 §3.3): the current journey's newest 200 conversation lines, oldest first,
  // without audiences; once the timeline is settled (none while a Choice waits).
  std::vector<StoredEvent> recent_lines;
  std::vector<RowId> closed_conversations;  // closed by crash recovery (MEM §3.8)
  std::vector<MemoryJob> open_jobs;         // queued, running (now queued again), deferred or parked
};
// After Resolve; also what Open answers once a Choice is resolved.
struct Resolved {
  Opened opened;
};
struct Done {};
struct JobSaved {
  RowId id = 0;
};
struct Failed {
  Fault fault = Fault::Other;
};
// The store tripped for this file and this session (MEM §8.6): memory is off, prompts use RAM state.
struct Tripped {
  Fault cause = Fault::Other;
};

struct BundleResult {
  std::optional<JournalVersion> journal;
  std::optional<LivedVersion> lived;
  std::vector<FactRow> facts;
  // The last committed direct lines of the most recent ended conversation with the persona (block 6a), oldest first.
  std::vector<StoredEvent> prev_tail;
  std::optional<RowId> prev_conv;
  std::string prev_shown;           // that conversation's `shown_context`; without one, the newest before it that has
  std::uint32_t pending_count = 0;  // events above the watermark visible to the persona
  std::vector<MemoryRow> memories;  // every one it holds, by number
};
struct JobInputResult {
  MemoryJob job;
  std::optional<JournalVersion> journal;
  EventId watermark = 0;
  EventId untold = 0;  // the newest event as the player last changed a memory of theirs by hand; 0: never
  std::vector<StoredEvent> evidence;          // above the watermark, up to the job's upto, the persona's own rows
  std::vector<ConversationRow> conversations;  // those the evidence's speech belongs to, for `shown_context`
  std::vector<MemoryRow> memories;             // every one it holds, by number (O283)
};
struct LivedInputResult {
  std::optional<LivedVersion> lived;
  std::optional<JournalVersion> journal;
  std::vector<FactRow> facts;
};
struct FoldEvents {
  std::uint16_t journey = 1;
  std::vector<StoredEvent> events;  // in id order, every audience row
};

// The pages' rows (PageQuery). Chat and model text are here for the pages that show them alone (PV4): never logged.
struct JourneyRow {
  std::uint16_t journey = 1;
  Pt first_pt = 0, last_pt = 0;  // its first epoch's start, and its newest event's play time
  std::uint32_t conversations = 0;
  std::uint32_t pictures = 0;  // pictures taken for its moments (S14.3.e), which its limit counts
  bool current = false;
  friend bool operator==(const JourneyRow&, const JourneyRow&) = default;
};
// A talk of at least this many lines of the Tarnished's, and committed in all, becomes memories (MEM §3.1): a single
// line that was answered is enough, for people tell the greatest things in passing (WHY§2102).
inline constexpr std::uint32_t kJobPlayerLines = 1, kJobCommittedLines = 2;
// The last talk that a persona still holds word for word (BundleResult's prev_tail is its end).
struct LastTalk {
  RowId conv = 0;
  EventId last = 0;  // its last line
  Pt pt = 0;         // that line's
  std::string said = {};    // the Tarnished's first line of it, for the row that stands for the talk; empty: none
  std::uint32_t lines = 0;  // how many lines of it the persona holds
  friend bool operator==(const LastTalk&, const LastTalk&) = default;
};
struct MemoryCard {
  std::string persona;
  std::vector<FactRow> facts;
  std::optional<JournalVersion> journal;  // the newest version
  std::optional<LivedVersion> lived;      // likewise
  std::optional<LastTalk> talk;
  // The talk lines its keepsakes cite ("e:<id>", MEM §2.3) that belong to a conversation: (event id, conversation id),
  // by event id. The Journey's steps open a talk with the memories kept from it (PAGES §4.6.4, WHY§1126).
  std::vector<std::pair<EventId, RowId>> cites;
  std::uint32_t queued = 0, running = 0;  // its memory work: jobs waiting (queued, deferred, parked) and running
  std::optional<JobState> last;           // its newest job's state
  bool fell = false;  // a stored PersonaDied of theirs in the journey that the Tarnished perceived (`seen`; SP7)
  std::uint32_t kept = 0;  // how many memories they hold, the short list's among them (`memories`, proposal 0023)
  friend bool operator==(const MemoryCard&, const MemoryCard&) = default;
};
struct PageRows {
  PageQuery::What what = PageQuery::What::Journeys;
  std::uint16_t journey = 1;
  RowId conv = 0;
  std::vector<JourneyRow> journeys;
  std::vector<ConversationRow> conversations;  // newest first
  std::vector<StoredEvent> lines;              // Transcript: its PlayerSaid and NpcSaid rows, oldest first
  std::vector<MemoryCard> cards;               // by persona
  std::uint64_t bytes = 0;                 // Backups: the open file's size, its write-ahead log with it
  std::uint32_t backups = 0;
  std::vector<std::int64_t> backup_walls;  // newest first
  std::vector<StoredEvent> moments;        // Graph: oldest first, without text or audience (events' moments_of)
  std::vector<StoredEvent> fights;         // Graph: oldest first, without text or audience (events' fights_of)
  std::vector<StoredEvent> seen;  // Seen: newest first, without text; each with its audience's personas
  std::vector<EventId> pictured;  // Graph: those of its moments and fights with a picture (S14.3.e), ascending
  std::vector<MemoryRow> kept;    // Kept: the newest first, kPageMemories at most, without their numbers
  std::vector<std::pair<EventId, RowId>> cites;  // Kept: their cited talk lines, as MemoryCard's
};
inline constexpr std::size_t kPageMemories = 400;  // GraceUI's 256 KiB a topic, at some 600 bytes a row
inline constexpr std::size_t kPageConversations = 200;
inline constexpr std::size_t kPageMoments = 3000;
inline constexpr std::size_t kPageFights = 4096;  // a start and an end each: 2,048 fights
inline constexpr std::size_t kPageSeen = 500;
inline constexpr std::uint64_t kPageSeq = std::uint64_t{1} << 62;  // the pages' sequence numbers, above the core's

// A pool's line as stored, and a key's state (PoolQuery's answer).
struct PoolLineRow {
  std::int64_t id = 0;  // pool_line's row id
  std::string key;      // the full pool key
  std::string text;
  friend bool operator==(const PoolLineRow&, const PoolLineRow&) = default;
};
struct PoolRows {
  std::string card, card_hash, variant;
  std::vector<PoolLineRow> lines;  // by key, then oldest first
  std::vector<PoolKeyState> keys;  // by key
  std::int64_t now_ms = 0;         // the store's time at the query, unix ms: what keys' next_try_at are against
};
// The pools file is off for the session (its breaker tripped, or the file is newer than this build reads): the pools'
// own Tripped, so that memory stays on.
struct PoolsOff {
  Fault cause = Fault::Other;
};
inline constexpr std::size_t kPoolKeyLines = 16;  // NPC §9.5: ≤ 16 generated lines per key
// The pools' sequence numbers: above the core's, below the pages' (kPageSeq).
inline constexpr std::uint64_t kPoolSeq = std::uint64_t{1} << 61;

}  // namespace db

struct DbResult {
  std::uint64_t seq = 0;  // the request's
  std::variant<db::Done, db::Opened, db::Resolved, db::JobSaved, db::Failed, db::Tripped, db::BundleResult,
               db::JobInputResult, db::LivedInputResult, db::FoldEvents, db::PageRows, db::PoolRows, db::PoolsOff,
               db::CharacterList>
      result;
};

}  // namespace en::proto
