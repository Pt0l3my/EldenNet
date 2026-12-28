#pragma once
// One open playthrough file and the store's requests on it (MEM §8.6, §8.7): the event log with its frozen audiences,
// pages, conversations, facts, journal and lived versions, memory jobs, and the queries the core reads them back by.
// None of these opens a transaction: the caller wraps each request in one (StoreCore; a burst of appends shares one).
// Every id is 64-bit; every query takes the journey, and a persona sees only its own audience rows (MEM §1.3).
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "en/proto/store.hpp"
#include "en/store/db.hpp"
#include "en/store/files.hpp"

namespace en::store {

struct Playthrough {
  Db db;
  SaveFolder folder;
  proto::PlaythroughKey key;
  std::uint16_t journey = 1;         // meta.current_journey
  std::int64_t epoch = 0;            // meta.current_epoch
  proto::EventId next_event_id = 1;  // meta.next_event_id: never decreases, even after a trim
  proto::RowId next_conv_id = 1;     // meta.next_conv_id
  std::int64_t wall = 0;             // the wall time of the request being run, for its rows (seconds)
};

// Reads meta's counters and current journey and epoch into `pt`.
[[nodiscard]] Result<void> load_meta(Playthrough& pt);
// A new epoch (MEM §9.3, §9.4): its row, and meta's current epoch and journey.
[[nodiscard]] Result<std::int64_t> new_epoch(Playthrough& pt, std::uint16_t journey, proto::Pt start_pt,
                                             std::string_view reason);

// ---- Writes (one request each) ----

// A P event and its audience; the facts its fold changed. A JourneyChanged into a later journey starts that journey's
// epoch first (MEM §9.4), and its event belongs to it.
[[nodiscard]] Result<void> append(Playthrough& pt, const proto::db::Append& a);
// A later page of an NpcSaid: its text appended after a space, its end and pt in the payload's `pages`.
[[nodiscard]] Result<void> append_page(Playthrough& pt, const proto::db::AppendPage& p);
[[nodiscard]] Result<void> conv_open(Playthrough& pt, const proto::ConversationRow& row);
[[nodiscard]] Result<void> conv_close(Playthrough& pt, const proto::ConversationRow& row);
[[nodiscard]] Result<proto::RowId> upsert_job(Playthrough& pt, const proto::MemoryJob& job);
[[nodiscard]] Result<void> commit_journal(Playthrough& pt, const proto::db::CommitJournal& c);
[[nodiscard]] Result<void> commit_lived(Playthrough& pt, const proto::db::CommitLived& c);
// Every memory a row of its own (memories.cpp; proposal 0023 §5.1). What a journal version adds to them, in its own
// transaction: the memories of its list and of `beyond` that are new or changed, and the word that one is over. More
// than kMemoriesMax of one character on one journey: those over go first, whatever they weighed, then the lightest and
// oldest, never one that is not to be forgotten or stands on the list.
inline constexpr std::int64_t kMemoriesMax = 5000;
[[nodiscard]] Result<void> keep_memories(Playthrough& pt, const proto::db::CommitJournal& c);
// The newest wording of every memory the character holds, by number.
[[nodiscard]] Result<std::vector<proto::MemoryRow>> memories_of(const Db& db, std::uint16_t journey,
                                                                const std::string& persona);
// Taken away, or worded anew in every row; the vectors made of the old words go. How many rows it was.
[[nodiscard]] Result<std::uint64_t> change_rows(Playthrough& pt, const proto::db::ChangeMemory& c);
// What the search by meaning still has to read: the rows that hold and have no vector of the model's, the journey's own
// first, then the newest; and the words a vector is made of, its subjects after the text.
[[nodiscard]] Result<std::vector<proto::RowId>> without_vector(const Playthrough& pt, const std::string& model);
[[nodiscard]] Result<std::string> words_of(const Db& db, proto::RowId row);  // empty: the row is gone
[[nodiscard]] Result<void> put_vector(Playthrough& pt, proto::RowId row, const std::string& model,
                                      std::string_view vec);
// One memory taken away or worded anew by hand (O282): db::ChangeMemory's rules.
[[nodiscard]] Result<void> change_memory(Playthrough& pt, const proto::db::ChangeMemory& c);
[[nodiscard]] Result<void> put_facts(Playthrough& pt, const proto::db::PutFacts& f);
// The journey's first flag frame (MEM §12.14; WHY§847), in `meta` as `first_frame.<journey>` = "<pt> <0|1>": written
// when the journey has none, or over it with `replace` (a JourneyChanged's frame).
[[nodiscard]] Result<void> put_first_frame(Playthrough& pt, const proto::db::PutFirstFrame& f);
[[nodiscard]] Result<void> put_reached(Playthrough& pt, const proto::db::PutReached& r);
[[nodiscard]] Result<void> put_book(Playthrough& pt, const proto::db::PutBook& b);
// Someone met for the first time in a journey (S15.1.c): db::PutSighting's rules.
[[nodiscard]] Result<void> put_sighting(Playthrough& pt, const proto::db::PutSighting& s);
// A picture taken for a moment (S14.3.e): written only for an event of that journey and a size within 1 to 512.
[[nodiscard]] Result<void> put_picture(Playthrough& pt, const proto::db::PutPicture& p);
// A decision call's row (ARCH §11.8): written only when it is whole (db::PutDecision's rules).
[[nodiscard]] Result<void> put_decision(Playthrough& pt, const proto::db::PutDecision& d);

// ---- Queries ----

[[nodiscard]] Result<proto::db::BundleResult> bundle(const Playthrough& pt, const proto::db::Bundle& q);
[[nodiscard]] Result<proto::db::JobInputResult> job_input(const Playthrough& pt, const proto::db::JobInput& q);
[[nodiscard]] Result<proto::db::LivedInputResult> lived_input(const Playthrough& pt, const proto::db::LivedInput& q);
[[nodiscard]] Result<proto::db::FoldEvents> fold_events(const Playthrough& pt, const proto::db::EventsForFold& q);
// The pages' reads (S12.2; PAGES §4.6.4, §4.6.5): the journeys, a journey's conversations or memory cards, one
// conversation's lines. The backups are files.hpp's, answered by the store itself.
[[nodiscard]] Result<proto::db::PageRows> page(const Playthrough& pt, const proto::db::PageQuery& q);

// The open memory jobs (queued, running, deferred, parked), oldest first.
[[nodiscard]] Result<std::vector<proto::MemoryJob>> open_jobs(const Db& db);
// Speaking up's two inputs for the journey (MEM §12.14): its first flag frame, none when not kept (or not readable,
// which the fold takes as none: the motive fails closed); and the latest Forget of each persona in `forgotten` (an
// empty persona: the whole journey), in persona order.
[[nodiscard]] Result<std::optional<proto::FirstFrame>> first_frame(const Db& db, std::uint16_t journey);
// Every journey's open texts of the encyclopedia (PutBook), in order.
[[nodiscard]] Result<std::vector<proto::BookHeld>> books(const Db& db);
// The regions a journey's Tarnished stood in (PutReached), sorted.
[[nodiscard]] Result<std::vector<std::string>> reached(const Db& db, std::uint16_t journey);
// Whom the Tarnished met on a journey (PutSighting), the first met first.
[[nodiscard]] Result<std::vector<proto::SightingRow>> sightings(const Db& db, std::uint16_t journey);
[[nodiscard]] Result<std::vector<proto::ForgotRow>> forgotten_latest(const Db& db, std::uint16_t journey);

// The block 6a tail's length: the last committed direct lines of the most recent ended conversation (MEM §4.2).
inline constexpr std::size_t kTailLines = 6;

// ---- Rollback, recovery and forgetting (rollback.cpp; MEM §3.8, §9) ----

// Where a cut falls (MEM §9.2's loop): from the newest epoch back, every epoch that starts after the cut goes whole,
// and the first that starts at or before it is cut into (rows after the cut go). No epoch left: none cut into.
struct CutPlan {
  proto::Pt cut = 0;
  std::vector<std::int64_t> whole;
  std::optional<std::int64_t> partial;
  std::uint16_t partial_journey = 1;
  // An SQL condition over a table with an `epoch` column: its rows the cut removes, by `time` (the column of play time
  // it is cut by). Every value in it is ours (ids and play times as numbers).
  [[nodiscard]] std::string removes(std::string_view time, std::string_view table = {}) const;
};
[[nodiscard]] Result<CutPlan> plan_cut(const Db& db, proto::Pt cut);

// H of MEM §9.1: the newest play time the current epoch holds (an event, a reply's last page or a conversation's
// start), or the epoch's start when it holds none.
[[nodiscard]] Result<proto::Pt> newest_pt(const Playthrough& pt);
// What a cut would undo (O144): each kind counted, the newest few items, the stages undone.
[[nodiscard]] Result<proto::db::RollbackSummary> summarise(const Playthrough& pt, const CutPlan& plan);
// MEM §9.2's trim, inside the caller's transaction; the rows it removed. Sets meta.facts_stale for the core's refold.
[[nodiscard]] Result<std::uint64_t> trim(Playthrough& pt, const CutPlan& plan);
// MEM §3.8 steps 1, 2 and 4: open conversations closed as crashed, each with its ConversationEnded for the persona;
// running jobs queued again. The conversations closed.
[[nodiscard]] Result<std::vector<proto::RowId>> recover(Playthrough& pt);
// MEM §9.5's rows, inside the caller's transaction (the backup before it, and the checkpoint after, are the caller's):
// one profiled NPC's in the journey, or the whole journey's when `persona` is empty. The rows removed.
[[nodiscard]] Result<std::uint64_t> forget(Playthrough& pt, std::uint16_t journey, const std::string& persona,
                                           proto::Pt at_pt);

// ---- The event log's SQL (events.cpp: the only file whose SQL names event_audience, MEM §1.3) ----
namespace events {

[[nodiscard]] Result<void> insert(Playthrough& pt, const proto::StoredEvent& ev);
// An event of the store's own (MEM §3.8: a conversation a crash left open, ended), perceived by its persona alone: the
// audience Augur gives every ConversationEnded (the subject radius), so the store composes no other.
[[nodiscard]] Result<void> insert_own(Playthrough& pt, proto::StoredEvent ev, const std::string& persona);
[[nodiscard]] Result<void> add_page(Playthrough& pt, const proto::db::AppendPage& p);
// The persona's view: events of the journey whose audience holds it, each with its own row alone, by id, in
// (after, upto] (upto unset: no bound).
[[nodiscard]] Result<std::vector<proto::StoredEvent>> seen_by(const Db& db, std::uint16_t journey,
                                                              const std::string& persona, proto::EventId after,
                                                              std::optional<proto::EventId> upto);
[[nodiscard]] Result<std::uint32_t> count_seen_by(const Db& db, std::uint16_t journey, const std::string& persona,
                                                  proto::EventId after);
// The last `n` committed lines of a conversation the persona perceived directly, oldest first, past the event `after`.
[[nodiscard]] Result<std::vector<proto::StoredEvent>> tail(const Db& db, std::uint16_t journey,
                                                           const std::string& persona, proto::RowId conv,
                                                           proto::EventId after, std::size_t n);
// Every event of the journey with every audience row, by id (the refold, MEM §9.2).
[[nodiscard]] Result<std::vector<proto::StoredEvent>> all_of(const Db& db, std::uint16_t journey);
// A conversation's PlayerSaid and NpcSaid rows, oldest first, without their audiences: the transcript page's.
[[nodiscard]] Result<std::vector<proto::StoredEvent>> lines_of(const Db& db, proto::RowId conv);
// The chat box's history (proposal 0012 §3.3): the journey's newest `n` conversation lines, the PlayerSaid and NpcSaid
// rows of its conversations, oldest first, without their audiences.
[[nodiscard]] Result<std::vector<proto::StoredEvent>> recent_lines(const Db& db, std::uint16_t journey, std::size_t n);
// The journey graph's moments (S14.3.b; PAGES §4.6.4), the newest `n`, oldest first, without their text or audiences:
// every ConversationEnded and FoughtBeside, and a PersonaDied the Tarnished perceived (`seen`, SP7); and, for the quest
// steps alone (S14.3.d), a persona's every NativeTalkEnded and StageChanged, and its first PersonaSeen at each stage its
// payload records. What each draws is en-overlay's (memory.hpp's moment_of and add_quest_steps).
[[nodiscard]] Result<std::vector<proto::StoredEvent>> moments_of(const Db& db, std::uint16_t journey, std::size_t n);
// The journey graph's fights (S14.3.f; O216), the newest `n`, oldest first, without their text or audiences: every
// BossFightStarted and BossFightEnded, perceived or not. Which foe each names, and whether it fell, is en-overlay's
// (memory.hpp's fight_of and foes_of).
[[nodiscard]] Result<std::vector<proto::StoredEvent>> fights_of(const Db& db, std::uint16_t journey, std::size_t n);
// What the Tarnished perceived on the journey (`seen`, SP7; History › Events), the newest `n`, newest first, without
// their text, each with its audience: the graces, the great fights, the persons seen, attacked, dead, fought beside or
// spoken with in the game's own dialogue, and the Tarnished's own deaths. Flags, stages, places and talk are left out:
// never told, or on pages of their own.
[[nodiscard]] Result<std::vector<proto::StoredEvent>> perceived(const Db& db, std::uint16_t journey, std::size_t n);
// The events a cut removes, summarised (O144): turns, lines addressed to the Tarnished, witnessed events, stage
// changes, with their newest items.
[[nodiscard]] Result<void> summarise_cut(const Db& db, const CutPlan& plan, proto::db::RollbackSummary& out);
// The events a cut removes, deleted (their audience rows and intents cascade); an NpcSaid that straddles the cut keeps
// the pages shown at or before it. The rows removed.
[[nodiscard]] Result<std::uint64_t> cut_events(const Db& db, const CutPlan& plan);
// What a memory job has left to do after a trim (MEM §3.1, §9.6's T1): the newest event the persona perceived in
// (after, upto] of the journey, and the newest conversation among them; with `conversations_only`, only the lines of
// the persona's conversations that still have 2 of the Tarnished's lines and 4 committed. None: nothing is left.
struct JobLeft {
  proto::EventId last = 0;
  std::optional<proto::RowId> conv;
};
[[nodiscard]] Result<std::optional<JobLeft>> job_left(const Db& db, std::uint16_t journey, const std::string& persona,
                                                      proto::EventId after, proto::EventId upto,
                                                      bool conversations_only);
// One persona's audience rows in a journey, then the speech and the persona's own events left with no row (MEM §9.5).
[[nodiscard]] Result<std::uint64_t> forget_persona(const Db& db, std::uint16_t journey, const std::string& persona);
// The lines of the persona's own talks with the Tarnished, up to `upto` or all of them, are theirs no longer: neither
// told word for word nor evidence for a memory (O282). The lines stay, for the player's record. How many went.
[[nodiscard]] Result<std::uint64_t> let_go_of_lines(const Db& db, std::uint16_t journey, const std::string& persona,
                                                    std::optional<proto::EventId> upto);
// The newest talk with the Tarnished in which the persona said something, while they hold a line of it.
[[nodiscard]] Result<std::optional<proto::db::LastTalk>> last_talk(const Db& db, std::uint16_t journey,
                                                                   const std::string& persona);

}  // namespace events

}  // namespace en::store
