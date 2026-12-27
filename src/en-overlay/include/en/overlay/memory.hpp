#pragma once
// EldenNet's memory pages (S12.2.a and S12.2.b without Speaking up; PAGES §4.6.1, §4.6.4, §4.6.5; the spoiler rules SP1
// to SP9, PAGES §4.8; the privacy rules, §4.9): what the playthrough's file holds, as the DLL read it from the store
// (en-store's page queries) and the core, in en-overlay's own types (it links neither en-core nor en-store, ARCH §2.3).
// Portable, on nlohmann/json: no Win32, no call to GraceUI. The space (space.hpp) registers them.
//
// - **The Journey** (the space's scope, GraceUI D254): `journeys`, {choices: [{id, label, read_only}], current}, every
//   journey the file holds, an earlier one read only; empty before a playthrough is loaded.
// - **How somebody met is** (`how_they_are`): the words of Characters › Named NPCs' tab, whose topics are characters.hpp's.
// - **History › Conversations** (`history.conversations`): `conversations/<journey>`, every conversation of the
//   journey with a named NPC, newest first (the NPC as shown, when, how many lines, how it ended), its key the
//   conversation's id as a string of digits; `conversation/<id>`, its lines as they were shown, the Tarnished's typed
//   ones and the NPC's displayed ones, nothing unshown (SP2). Both private (PV4; GraceUI D274).
// - **History › Memories** (`history.memories`): `memories/<journey>`, each NPC with a profile that remembers
//   something of the journey; `journal/<journey>.<persona>`, its card (the journal's summary, the disposition word,
//   what the last talk left them with, the name the Tarnished told, when written, the facts in words from MEM §2.2's
//   rendered keys only, never `stage_seen`, `world_*`, `spoke_pt` or `verified:`, SP1), its keepsakes (each one
//   witness's own, at most 8, the protected one marked), its memory work, and its Forget; and `memory.state`, the backups' count and times (no path) and whether a
//   forget may go now. Private where they hold the memory job's words (PV4).
// - **Characters › Journey** (`characters.journey`; S14.3.b, O210, PAGES §4.6.4): `journey.graph/<journey>`, the
//   body GraceUI's graph component draws (protocol 1.28, D361): {nodes, links}. The nodes are the people met on the
//   journey (SP4, SP5), each opening its `met` card, and the moments the store holds with them (MomentFacts): their
//   talks with the Tarnished, the fights beside them and the deaths of theirs the Tarnished saw (SP7). Each moment is
//   linked to its people and threaded through the others in the order of play. Nothing is drawn for a person not met.
//   The foes fought (S14.3.f; O216) are steps of two chains of their own, always in the topic's own body: a great foe
//   of knowledge/foes.toml from its first facing, with Lore's title and lines, and marked felled at its fall; any
//   other foe once the Tarnished felled it and saw it fall, by the name its bar showed, in plain words while the game's
//   text is not read. Places wait for the text too (S14.3.a). Nothing is published until the moments are read, and watching the
//   topic asks the DLL for them. A long journey comes in parts (GraceUI D364): `journey.graph_part/<journey>.<stretch>.
//   <run>`, each closed stretch of play's runs of moments, which change no more; the topic's own body holds the people
//   and the newest stretch's last run, and names the parts. Within GraceUI's limits, the newest moments are kept.
// - **Home's Nearby** (`nearby`): the met NPCs perceived now (SP7), by name as the game shows it, "speaking" while in a
//   conversation, and the disposition word once a journal holds one; no distance, no number.
// - **Home's Happening now and Recent events** (`shortlived`, `events.recent`; S13.3.b): what the Tarnished perceived
//   (proto/seen.hpp; SP7), who and what in our own words, the short-lived ones while they last and the last
//   kRecentRows stored ones of this session with their play time. Someone not met on this journey reads as any
//   stranger, and an event only a person with a profile has is left out for them, uncounted (SP5).
// - **Commands** (the space's one command path): `memory.forget_npc` {key, confirm} and `memory.forget_journey`
//   {confirm}, each confirmed, its second press counting after 1 s (`confirm_after_ms`, D274), and refused unless the
//   journey is the open one and nothing is talking (a backup first, MEM §9.5). The DLL makes them (MemoryRequest).
//   Watching `conversation/<id>` asks the DLL for that transcript.
// - **Words.** Every word a player reads here is a draft for the owner's review (v0.3's words file lists them).
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/book.hpp"
#include "en/proto/fates.hpp"
#include "en/proto/seen.hpp"
#include "en/proto/store.hpp"
#include "en/proto/world_news.hpp"

namespace en::overlay {

inline constexpr std::string_view kJourneysTopic = "journeys";
// "events/<journey>": what the Tarnished perceived on it (History › Events), read while a view watches it.
inline constexpr std::string_view kPastFamily = "events";
// History › World (PAGES §4.6.5; S14.3.a): what has changed in the land, and who among the people met has heard.
inline constexpr std::string_view kWorldTopic = "world";
inline constexpr std::string_view kConversationsFamily = "conversations";
inline constexpr std::string_view kConversationFamily = "conversation";
inline constexpr std::string_view kMemoriesFamily = "memories";
inline constexpr std::string_view kJournalFamily = "journal";
inline constexpr std::string_view kMemoryStateTopic = "memory.state";
inline constexpr std::string_view kNearbyTopic = "nearby";
inline constexpr std::string_view kNowTopic = "shortlived";
inline constexpr std::string_view kRecentTopic = "events.recent";
inline constexpr std::size_t kNowRows = 8;
inline constexpr std::size_t kRecentRows = 10;
inline constexpr float kPastCertain = 0.9f;  // History › Events: an event less sure than this is marked "Likely"
inline constexpr std::string_view kForgetNpc = "memory.forget_npc";
inline constexpr std::string_view kForgetJourney = "memory.forget_journey";
// One memory by itself (the owner, 2026-12-27; O282): "memory.one/<journey>.<persona>.<item>" is all there is to read
// of it, and the two commands name it by the same key. An item is the store's own word (proto::db::ChangeMemory).
inline constexpr std::string_view kMemoryFamily = "memory.one";
inline constexpr std::string_view kEditMemory = "memory.edit";
inline constexpr std::string_view kDeleteMemory = "memory.delete";
// How much a memory matters to them, chosen from kWeightsTopic's four (proposal 0023 §5.5); its words stay.
inline constexpr std::string_view kWeighMemory = "memory.weigh";
inline constexpr std::string_view kWeightsTopic = "memory.weights";
inline constexpr std::string_view kJourneyGraphFamily = "journey.graph";
inline constexpr std::string_view kJourneyGraphPartFamily = "journey.graph_part";
// The Journey's step family (WHY§1126), private: a step's details, fetched when it is opened. "<journey>.p.<persona>"
// is a person's card; "<journey>.e.<id>" a step named by its first moment: its card, and for talks the talks, the
// transcripts of the newest kStepTalks, and the memories the NPC kept from any of them.
inline constexpr std::string_view kJourneyStepFamily = "journey.step";
inline constexpr std::size_t kStepTalks = 10;
// GraceUI's limits (D361 as amended, D364): a body as JSON, the parts a topic names, the nodes across them all.
inline constexpr std::size_t kGraphBytes = 256 * 1024;
// So much of it at most for the rows of a character's memories, the newest first: 400 long ones with their subjects are
// more than a topic holds. The rest of the body is the columns and the card.
inline constexpr std::size_t kMemoryRowsBytes = 232 * 1024;
inline constexpr std::size_t kGraphParts = 64;
inline constexpr std::size_t kGraphNodes = 4096;
// EldenNet's pieces: a stretch of play (10 hours) and a run of moments (500), each run of a closed stretch a part.
inline constexpr std::uint64_t kGraphStretchMs = 10ull * 3600 * 1000;
inline constexpr std::size_t kGraphPartMoments = 500;

// How an NPC came by a memory (MEM §2.5), as the pages say it: "Seen", "You told them", "Heard from others".
enum class Learned : std::uint8_t { Seen, Told, Heard };
// How much a memory matters to them: the memory job's four words for a weight (en-core's kWeightWords; MEM §2.3), in
// their order, as the pages say them: "Passing", "Ordinary", "Weighty", "Never forgotten".
enum class Stays : std::uint8_t { Passing, Ordinary, Weighty, Always };
inline constexpr std::size_t kStays = 4;

struct KeepsakeFacts {
  std::string text;      // the memory job's words (PV4)
  Stays stays = Stays::Passing;
  Learned how = Learned::Seen;
  std::string about;     // our label: "you", "themselves", "the world", or another NPC's name as the game shows it
  bool kept = false;     // the protected one (MEM §2.3)
  std::uint64_t pt = 0;  // play time
  std::vector<std::uint64_t> convs = {};  // the conversations whose lines it cites (MEM §2.3's refs), each once
  std::string about_persona = {};    // another NPC's profile id: named only once seen on the journey (SP4)
  std::string item = {};             // its id in the journal, "k3": what names it on the pages and to the store
  std::string emotion = {};          // how it left them, and what it is of: words of the memory job's closed lists
  std::vector<std::string> tags = {};
  std::vector<std::string> subjects = {};  // what it is about, in the memory job's words: a search finds it by them
  bool operator==(const KeepsakeFacts&) const = default;
};

// An entry of the lived layer (MEM §13): what has changed in them for good.
struct LivedFacts {
  enum class Kind : std::uint8_t { Sees, Wants, Learned, Self, Manner };
  std::string item;  // "t1", "a2", "l1", "s", "m"
  Kind kind = Kind::Sees;
  std::string text;                 // the memory job's words (PV4)
  std::optional<std::uint64_t> pt;  // when it was written
  std::string about = {};           // Sees: another NPC's name; empty: the Tarnished
  std::string about_persona = {};   // and their profile id (SP4)
  bool operator==(const LivedFacts&) const = default;
};

// The last talk, while a prompt still tells it word for word (MEM §4.3).
struct TalkFacts {
  std::uint64_t conv = 0;
  std::uint64_t pt = 0;  // its last line's
  std::string said = {};    // your first line of it
  std::uint32_t lines = 0;  // in all
  bool operator==(const TalkFacts&) const = default;
};

// One NPC with a profile on one journey, as the store and the core know it.
struct MemberFacts {
  std::string persona;  // its profile id
  std::string name;     // as the game shows it, or the first-meeting name (SP3)
  std::uint32_t met = 0, seen = 0, struck = 0, fought_beside = 0, saw_fall = 0;
  std::optional<std::uint64_t> first_met_pt, last_met_pt;
  bool here = false;      // perceived now (SP7)
  bool fell = false;      // a stored death of theirs the Tarnished perceived, this journey (SP7)
  bool away = false;      // `away_pt`: their last-seen point reached without them (DESIGN §6.5)
  bool speaking = false;  // in a conversation now
  // The journal (MEM §2.3), the memory job's words: on History › Memories alone (PV4).
  bool journal = false;
  std::string summary;
  int disposition = 0;  // -2 to 2
  std::string feeling;  // what the last talk left them with, and why (MEM §2.4); empty when nothing
  std::optional<std::uint64_t> written_pt;
  std::string told_name;
  bool told_name_heard = false;  // it only overheard the name
  std::vector<KeepsakeFacts> keepsakes;  // the short list, which every reply draws from
  std::uint32_t kept = 0;                // how many memories they hold in all, these among them
  std::vector<KeepsakeFacts> others;     // those beside it, the newest first: read while a view watches them
  std::vector<LivedFacts> lived;
  std::optional<TalkFacts> talk;
  std::uint32_t queued = 0, running = 0;  // its memory work
  std::string last_job;                   // the newest job's state in our word: "done", "parked", ...
  // On the pages of its journey: met on it, or seen on it by who then reads what it remembers of them. One who only
  // heard or saw the Tarnished from where they never showed themselves keeps memories too, and is not told of (SP4, SP5).
  [[nodiscard]] bool listed() const noexcept { return met > 0 || (journal && seen > 0); }
  bool operator==(const MemberFacts&) const = default;
};

struct ConversationFacts {
  std::uint64_t id = 0;
  std::string persona, name;
  std::uint64_t started_pt = 0;
  std::optional<std::uint64_t> ended_pt;
  std::string end_reason;  // the core's word, "crash" or "trimmed"; empty while open
  std::uint32_t lines = 0;  // shown: the Tarnished's and the NPC's committed lines
  std::vector<std::string> also = {};  // what else they may be looked for by: the list's search alone (O278)
  bool operator==(const ConversationFacts&) const = default;
};

struct LineFacts {
  bool tarnished = false;
  std::string speaker;  // the NPC's name as shown; empty for the Tarnished's
  std::string text;     // as it was shown (PV4)
  std::uint64_t pt = 0;
  bool operator==(const LineFacts&) const = default;
};

// A time as the PC's clock shows it (its own time zone): the DLL converts a wall time with Win32's own conversion
// (WHY§696: no zoned_time in DLL modules); the tests give their own.
struct LocalTime {
  int year = 1970, month = 1, day = 1, hour = 0, minute = 0;  // month 1 to 12
  bool operator==(const LocalTime&) const = default;
};
// "27 November 2026, 14:05": the day, the month's English name, the year, the 24-hour time; no zone (O148).
[[nodiscard]] std::string time_words(const LocalTime& t);

// A moment the journey graph draws (S14.3.b), from a stored event (en-store's moments_of): a talk with the Tarnished
// (ConversationEnded), a fight beside them (FoughtBeside) or a death of theirs the Tarnished saw (PersonaDied). The
// foes fought are read from their fights instead (FightEvent, foes_of; S14.3.f).
struct MomentFacts {
  // Stage: a quest step (S14.3.d), made by add_quest_steps from a meeting, a sighting or a stage change. Native (a talk
  // in the game's own dialogue, a meeting), Seen (a PersonaSeen) and Changed (a StageChanged) are never drawn
  // themselves: add_quest_steps drops them, and the plan never draws one.
  enum class Kind : std::uint8_t { Talk, Beside, Fell, Stage, Native, Seen, Changed };
  Kind kind = Kind::Talk;
  std::uint64_t id = 0;  // the event's, which names its node
  std::uint64_t pt = 0;  // play time, ms
  std::string persona;   // Talk, Beside, Fell: whose
  std::uint32_t lines = 0;          // Talk: the lines shown, 0 when the event holds none
  std::int64_t foe = 0;             // Beside: the foe's bar, by the game's name id; 0 for none
  bool by_player = false;           // Fell
  std::uint64_t conv = 0;           // Talk: its conversation's id, 0 when the event names none
  bool pictured = false;            // a picture GraceUI took at this moment is kept (S14.3.e; GraceUI D370)
  // Talk, Native: whether it was a meeting by MEM's rule (a talk with a line of the NPC's committed; a native talk
  // always). Talk, Native, Seen, Fell: the NPC's stage then, as the event recorded it. Changed: the stage it moved to,
  // and `from`, the one it left. Stage: the stage its step shows.
  bool meeting = false;
  std::string stage{};
  std::string from{};
  // Stage: the Journey's title and line for the player (Lore's, O213). Fell: the line of the stage it died at, if any
  // (`journey_fell`, K72), set by add_quest_steps.
  std::string title{}, line{};
  bool base = false;                // Stage: the base stage's, shown on the person's card, never a step (WHY§1123)
  bool operator==(const MomentFacts&) const = default;
};
// A stored event's moment, from its kind, subject, payload and `seen` alone (never its text); none for anything else,
// and none for a death the Tarnished did not perceive (SP7). A native talk (NativeTalkEnded), a
// sighting (PersonaSeen) and a stage change (StageChanged) of a persona are moments of kind Native, Seen and Changed,
// for add_quest_steps alone.
[[nodiscard]] std::optional<MomentFacts> moment_of(std::uint64_t id, std::uint64_t pt, std::string_view kind,
                                                   std::string_view subject, std::string_view payload, bool seen,
                                                   std::uint64_t conv = 0);

// A stage's Journey lines as the content gives them (S14.3.d; O213): its title and its line for the player, whether
// the stage is the persona's base stage, whose line is the first meeting's (WHY§1123), when its step stands
// (`journey_on`), and the line on the chain's fell step for a death at this stage (`journey_fell`, K72).
struct StageLine {
  enum class On : std::uint8_t { Meeting, Seen, Event };
  std::string title, line;
  bool base = false;
  On on = On::Meeting;
  std::string fell{};
};
// Within this of a death, a stage change into the stage the death recorded stands for the same moment: the dead bit and
// the flags are read apart, so a stage the game moves on the death itself can be current a moment before the dead bit
// rises, and the death's fell line is then the stage's it moved from.
inline constexpr std::uint64_t kFellWindowMs = 10'000;
using StageLines = std::function<std::optional<StageLine>(std::string_view persona, std::string_view stage)>;
// Quest steps (S14.3.d): in `moments` (oldest first), for each person's stage whose Journey line `lines` gives, a
// moment of kind Stage keyed by the event it stands at, with its title, line and picture, just before that event: by
// default the first meeting at which the stage was theirs; for `journey_on = "seen"` (a base stage's only where it
// refuses talk), the first sighting (PersonaSeen) or meeting while it was theirs; for `journey_on = "event"`, the first
// time it became theirs in play (StageChanged), a stage whose `when` reads only the Tarnished's own act or a scene they
// are in (Lore's rule, held in review; NPC §3.1). A
// meeting's step takes the meeting's picture; a sighting's or a change's takes the one taken at it. A base stage's
// moment is marked `base` and takes no picture: the plan shows its line on the person's card, never as a step
// (WHY§1123). A death (Fell) takes the `journey_fell` line of the stage it recorded or, when that stage has none and
// the person's stage moved into it within kFellWindowMs before, of the stage it moved from. Then the Native, Seen and
// Changed moments are dropped.
void add_quest_steps(std::vector<MomentFacts>& moments, const StageLines& lines);

// A great foe's entry as the content gives it (knowledge/foes.toml; O216): its key, and Lore's title and lines for the
// player, a persona's foe taking its stage's Journey title and line as faced.
struct FoeEntry {
  std::string key, title, faced, felled;
};
// The entry a fight's bars name, where the fight is (its region word); none for a foe with no entry.
using FoeEntries = std::function<std::optional<FoeEntry>(std::span<const std::int64_t> bars, std::string_view region)>;

// A fight's start or end (BossFightStarted, BossFightEnded) that the store read (en-store's fights_of), from its kind,
// payload, `seen` and region alone: its bars' name ids, zero dropped; for an end, whether it was won.
struct FightEvent {
  std::uint64_t id = 0, pt = 0;
  bool start = false;
  bool won = false;
  bool seen = false;
  std::vector<std::int64_t> bars;
  std::string region;
  bool pictured = false;  // an end's: a picture GraceUI took at it is kept (S14.3.e)
  bool operator==(const FightEvent&) const = default;
};
[[nodiscard]] std::optional<FightEvent> fight_of(std::uint64_t id, std::uint64_t pt, std::string_view kind,
                                                 std::string_view payload, bool seen, std::string_view region);

// A foe the Tarnished fought on this journey (S14.3.f; O216), one step each. A foe with an entry is a great foe: its
// step stands on the main road's chain from its first facing, and is marked felled at its fall. Any other stands on
// the other foes' chain once felled. `tries` counts its fights that ended without its fall, before the fall or so far.
struct FoeFacts {
  std::string key;  // the entry's; for a foe with none, "b" and its first bar's name id, then "_2" and on for a repeat
  bool great = false;
  std::string title, faced, felled;  // the entry's, Lore's (O213); empty for a foe with none
  std::string name;                  // as the game names its first bar (NPC §2.7), for a foe with no entry; may be empty
  std::vector<std::int64_t> bars;    // every bar's name id seen in its fights, in the order first seen
  std::string region;                // where it was first faced, as the stored event recorded it
  std::uint64_t first_id = 0, first_pt = 0;  // its first facing seen; its fall's, when no start of it was read
  std::uint32_t faced_times = 0, tries = 0;
  std::optional<std::uint64_t> felled_id, felled_pt;
  bool pictured = false;  // a picture GraceUI took at its fall is kept (S14.3.e)
  bool operator==(const FoeFacts&) const = default;
};
// The foes of a journey's fights, oldest first, in the order of their first facing. A start the Tarnished perceived,
// with a bar, opens a fight with the foe its bars name (`entries` telling a great foe, which may span several bars and
// two fights); the next end closes it: a won end they perceived (SP7) is its fall, any other a try. An end with no
// start read before it stands for its fight alone. A fight with a foe already felled counts nothing more.
[[nodiscard]] std::vector<FoeFacts> foes_of(std::span<const FightEvent> fights, const FoeEntries& entries);

// A stored event the Tarnished perceived, as History › Events tells it (S13.3.a; PAGES §4.6.5): the event in Home's own
// words (seen_words), how sure EldenNet was of it, and the people with a profile in its frozen audience.
struct PastEvent {
  std::uint64_t id = 0;
  proto::SeenEvent event;
  float conf = 1.0f;
  std::vector<std::string> knew;  // profile ids, sorted
  bool operator==(const PastEvent&) const = default;
};
// From a row the store read (en-store's perceived). None for what is not told: an event nobody marked as seen, a kind
// that is not listed, a person's event with no person, or a great fight that ended with the Tarnished's death, which
// that death's own row says.
[[nodiscard]] std::optional<PastEvent> past_of(const proto::StoredEvent& e);

struct JourneyFacts {
  std::uint16_t journey = 1;
  bool current = false;
  std::vector<MemberFacts> members;              // by name
  std::vector<ConversationFacts> conversations;  // newest first
  std::vector<MomentFacts> moments;              // oldest first: the graph's, read while a view watches it
  std::vector<FoeFacts> foes;                    // by first facing: the graph's foes (S14.3.f), read with the moments
  bool moments_read = false;
  std::vector<PastEvent> past;  // newest first: History › Events, read while a view watches it
  bool past_read = false;
  std::optional<proto::Book> book;  // the encyclopedia on it (encyclopedia.hpp), made while a view watches it
  bool operator==(const JourneyFacts&) const = default;
};

struct MemoryFacts {
  std::uint64_t revision = 0;  // changes whenever anything below does
  bool loaded = false;         // a playthrough is loaded and its file open
  bool can_forget = false;     // the file open on its current journey, and no conversation open
  std::uint16_t current = 1;
  std::vector<JourneyFacts> journeys;  // in order
  std::map<std::uint64_t, std::vector<LineFacts>> transcripts;  // the conversations read, by id
  std::uint64_t bytes = 0;  // the open file's size, for System › Performance
  std::uint32_t backups = 0;
  std::vector<LocalTime> backup_times;  // newest first, in the PC's own time zone (the DLL converts them, O148)
  proto::SeenEvents seen;  // what the Tarnished perceived lately, from the core at each wake
  std::vector<proto::LineFate> fates;  // what became of each line lately, from the core at each wake (monitor.hpp)
  proto::WorldNews world;  // the land's changes that hold now, and who of `heard_of()` has heard, from the core
  [[nodiscard]] const JourneyFacts* journey(std::uint16_t j) const noexcept;
  [[nodiscard]] bool holds(std::uint64_t conversation) const noexcept;  // it is one of a journey's
  // The people the current journey's news is asked for: met on it (SP4), and not seen to fall. Profile ids, by name.
  [[nodiscard]] std::vector<std::string> heard_of() const;
};

// What a command or a watch asks the DLL for.
struct MemoryRequest {
  enum class Kind : std::uint8_t { ForgetNpc, ForgetJourney, Transcript, Graph, Seen, Book, Change, Kept };
  Kind kind = Kind::Transcript;
  std::uint16_t journey = 1;  // and Graph's, Seen's or Book's journey
  std::string persona;    // ForgetNpc, Change, Kept
  std::uint64_t conv = 0;  // Transcript
  std::uint64_t ask = 0;   // a forget's or a change's, to answer it by (Space::forgotten)
  std::string item = {};   // Change: the memory
  std::optional<std::string> text = {};  // Change: its new words; with no weight either: it goes
  std::optional<Stays> stays = {};       // Change: how much it matters from now on
  bool operator==(const MemoryRequest&) const = default;
};

// The words for the disposition (-2 to 2), as History › Memories and Nearby show it.
[[nodiscard]] std::string_view disposition_word(int d) noexcept;
[[nodiscard]] std::string_view disposition_line(int d) noexcept;  // the same as a sentence: "Warm towards you."
// How somebody met on a journey is: {sentence, heard: {items}}, their state as last perceived (SP7: Here now, Fell, Away,
// Alive when last met, in that precedence), the meetings, how they stand to the player and what they saw of them, and the
// land's news come to them on the journey being played. Empty for somebody not met on it (SP4, SP5).
[[nodiscard]] nlohmann::json how_they_are(const MemoryFacts& f, const JourneyFacts& journey, const MemberFacts& m);
// Play time as the pages write it: "12 min", and from an hour on "41 h 05", which no clock's time can be taken for.
[[nodiscard]] std::string play_clock(std::uint64_t ms);
// An event's actor in the page's words, and who and what it was; an empty `who` is an event that is not told (S13.3.b;
// SP5): shared by Home's cards and Tools › Event monitor.
[[nodiscard]] std::string seen_name(const proto::SeenActor& a, const JourneyFacts* journey);
[[nodiscard]] std::pair<std::string, std::string> seen_words(const proto::SeenEvent& e, const JourneyFacts* journey);
// Which of the three sorts an event is, as the filters of History › Events and the event monitor name them.
[[nodiscard]] std::string_view seen_sort(proto::SeenKind k);

class MemoryPages {
 public:
  // Whether a topic is one of these pages', and the body for it (null facts: the title screen's words or nothing).
  [[nodiscard]] static bool owns(std::string_view topic) noexcept;
  [[nodiscard]] static nlohmann::json body(std::string_view topic, const MemoryFacts* facts);
  // A member's key, "<journey>.<persona>", split; none for anything else.
  [[nodiscard]] static std::optional<std::pair<std::uint16_t, std::string>> member_key(std::string_view key);
  // One memory's key, "<journey>.<persona>.<item>", split into its member's key and its item; none for anything else.
  [[nodiscard]] static std::optional<std::pair<std::string, std::string>> memory_key(std::string_view key);
  // A forget, or one memory's change: its error code, or "" with the request queued, `ask` in it.
  std::string command(std::string_view name, const nlohmann::json& args, const MemoryFacts* facts,
                      std::uint64_t ask = 0);
  // Each collect: a watched `conversation/<id>` the facts lack is asked of the DLL, once, as are the transcripts an
  // opened `journey.step/<journey>.e.<id>` shows; and a watched `journey.graph/<journey>`, `events/<journey>` or
  // `encyclopedia/<journey>` (or a record of it), once while the file stays open (the DLL then reads it again at each
  // refresh, and the book whenever it changes). A `journal/<journey>.<persona>`: every memory of theirs, each time a
  // view turns to it.
  void want(const std::set<std::string>& watched, const MemoryFacts* facts);
  [[nodiscard]] std::vector<MemoryRequest> take_requests();

 private:
  std::vector<MemoryRequest> requests_;
  std::set<std::uint64_t> asked_;
  std::set<std::uint16_t> graphs_;
  std::set<std::uint16_t> past_;
  std::set<std::uint16_t> books_;
  std::set<std::string> kept_;  // the characters whose memories a view watches now
};

}  // namespace en::overlay
