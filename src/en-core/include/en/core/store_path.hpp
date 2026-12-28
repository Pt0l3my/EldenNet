#pragma once
// The store in the core (ARCH §9; MEM §1.5, §8.6, §9.1; v0.3 commit 9). The core speaks to en-store only in C8's
// messages (en-proto's store.hpp): it answers requests in Outputs::db, and the shell hands back each DbResult as an
// input. The core never links en-store.
//
// - **The key** (MEM §8.3): `playthrough_key` from the account the shell found (MEM §8.2), the slot, the name, the
//   archetype and the starting gift. The name is hashed here and goes no further.
// - **Opening** (ARCH §9): the lifecycle waits in Playthrough for Opened; a lock held at open (Busy) is retried 3
//   times, 1 s apart, and then memory is off for the session, as for any other failure. Once Opened (or Resolved), the
//   core refolds the journey's facts from its events (EventsForFold), writes them back when the file says they are
//   stale (PutFacts; WHY§689), and only then lifts the writes it held.
// - **The choice** (MEM §9.1, O144): the world goes on (InWorld), named chat is refused with a status toast, and writes
//   wait in a buffer of 4,096 (the oldest non-speech dropped first) until the player answers; there is never an answer
//   of the core's own. The summary is for the panel (slice 3).
// - **Writes** (MEM §1.5, §8.6): each P event of the step with its frozen audience and the facts its fold moved (one
//   Append), each conversation's row, and each later page of a reply. Ids come from the file's counters. Speech goes
//   out in the step it happens, everything queued before it with it; other writes are coalesced and go out at most
//   every 250 ms.
// - **Memory off** (MEM §8.6): a failed open or a tripped store leaves the session in RAM (the core's MemoryLog), with
//   one toast naming the cause.
//
// The requests carry chat text and the file's key: never logged or recorded (PV rules).
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/augur/events.hpp"
#include "en/core/event_log.hpp"
#include "en/core/identity.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/memory.hpp"
#include "en/core/toasts.hpp"
#include "en/proto/llm.hpp"
#include "en/proto/store.hpp"

namespace en::core {

// MEM §8.3's fingerprint and key. `name` is the character's name as UTF-8; the fingerprint hashes it as UTF-16LE code
// units, as the save holds it. `gift` is 0xFF when the layout does not read it.
[[nodiscard]] proto::PlaythroughKey playthrough_key(std::uint64_t steamid64, std::uint8_t slot, std::string_view name,
                                                    std::uint8_t archetype, std::uint8_t gift);

// What the core shows of the store: toasts (the words are drafts for the owner, src/en-core/README.md).
struct StoreNotice {
  ToastClass cls = ToastClass::Degraded;
  proto::ToastLevel level = proto::ToastLevel::Warning;
  std::string text;
  friend bool operator==(const StoreNotice&, const StoreNotice&) = default;
};
inline constexpr std::string_view kChoicePending = "(Not yet: EldenNet is waiting for your answer about this save.)";
inline constexpr std::string_view kBackupRestored =
    "EldenNet's memory file was damaged, so its newest backup was restored.";
inline constexpr std::string_view kMemoryAnew =
    "EldenNet's memory file was damaged and had no backup, so a new one was started.";
inline constexpr std::string_view kLowDisk = "Less than 200 MB of disk is free: EldenNet may stop saving memories.";
// The shell's spill ring past its non-speech part (MEM §8.6), and no account found under the saves folder (§8.2).
inline constexpr std::string_view kMemoryBehind = "Memory is behind; recent events are not being saved.";
inline constexpr std::string_view kNoAccount = "Memory is off for this session: no Elden Ring save folder was found.";
// The playthrough began with no file to open, and one could be opened now: They remember you came on since, or the
// account was found late. Shown on the pages alone.
inline constexpr std::string_view kMemoryNextLoad = "Memory starts when you next load your character.";
// "Memory is off for this session: ", or "Memory is off until you load your character again: " where the next load opens
// the file anew (it did not open; the store has not tripped), and the cause's words.
[[nodiscard]] std::string memory_off_text(proto::db::Fault cause, bool for_session);
// What is wrong with the memory of the playthrough, for the pages, for as long as it holds: the notice's own words, and
// what the player loses by it and can do. `off`: nothing is kept or read.
struct MemoryTrouble {
  std::string words;
  std::string fix;
  bool off = false;
};
// The events' `tod`, the game's clock when a line was committed (proposal 0012 §3.2): "HH:MM", 24-hour; anything
// else reads as none.
[[nodiscard]] std::string tod_text(proto::Clock c);
[[nodiscard]] std::optional<proto::Clock> tod_clock(std::string_view tod);

class StorePath {
 public:
  enum class Mode : std::uint8_t {
    Off,      // no store: none attached, memory off, or no playthrough
    Opening,  // Open or Resolve sent, or the facts being refolded: writes wait
    Choice,   // the timeline asks (MEM §9.1): writes wait, named chat is refused
    Open,     // writes flow
    Down,     // the open failed or the store tripped for this file: RAM for the session
  };
  static constexpr Mono kCoalesceMs = 250;
  static constexpr std::size_t kHeldCap = 4096;
  static constexpr int kBusyRetries = 3;
  static constexpr Mono kBusyRetryMs = 1000;

  // The account the shell found (MEM §8.2): from then on a playthrough opens its file. Never logged. `why` is the
  // reason for the pick, which each Open carries for the file's meta (the reason words alone, never the SteamID).
  void attach(std::uint64_t steamid64, std::string why = {}) {
    steamid_ = steamid64;
    account_why_ = std::move(why);
  }
  // features.memory (behaviour.hpp): off closes an open file and opens none.
  void set_enabled(bool on);
  [[nodiscard]] bool available() const noexcept { return steamid_ != 0 && enabled_; }
  [[nodiscard]] std::uint64_t account() const noexcept { return steamid_; }

  // A playthrough starts: its file is opened (the previous one closed first).
  void open(const proto::PlaythroughKey& key, proto::Pt pt_now, std::uint16_t journey, Mono now);
  // The dashboard with the game closed (O76; proposal 0014 §6): a saved character's file, opened for reading alone in a
  // playthrough's place. Once the store has answered, what the pages read is here as in the game (the journey, its
  // facts, the regions stood in, the people met). Until close() nothing is sent but what reads, whatever asks. An
  // empty `fp8` opens none: the file open now is closed.
  void browse(std::uint8_t slot, std::string fp8, Mono now);
  [[nodiscard]] bool reading() const noexcept { return browse_.has_value(); }
  // With reading() and the mode Open: the play time at the file's newest record.
  [[nodiscard]] proto::Pt read_at() const noexcept { return read_at_; }
  // What is wrong with the playthrough's file now, or was as it opened; none at the title.
  [[nodiscard]] std::vector<MemoryTrouble> troubles() const;
  // The playthrough ends (the title, another character): what is queued goes out, then Close. Held writes of an
  // unanswered choice are dropped: the next session asks again.
  void close();
  // The player's answer to the choice.
  void resolve(proto::db::Choice choice);
  // MEM §9.5 (History › Memories' Forget): one persona of the open journey forgotten, or the whole journey when
  // `persona` is empty; the store takes a backup first. What the core holds of it goes with it (facts, bundles, open
  // jobs, news). False, and nothing sent, unless the file is open on that journey. How it ended comes back as an
  // Effect's `forgot`, with `ask`; where the store could not (no room for the backup, say) it changed nothing, and what
  // was held here is put back.
  bool forget(std::uint16_t journey, const std::string& persona, proto::Pt at_pt, std::uint64_t ask = 0);
  // One memory of theirs taken away or worded anew (db::ChangeMemory, O282), likewise: the store takes a backup first,
  // before a session's first change alone. The bundle is asked for anew; how it ended comes back as an Effect's
  // `forgot`, with its `item`.
  bool change(std::uint16_t journey, const std::string& persona, const std::string& item,
              std::optional<std::string> text, std::uint64_t ask = 0, std::optional<double> weight = {});
  // The memory call's input in flight is not wanted any more (a Forget, a new journey): its answer is passed over, and
  // the next may be asked at once.
  void drop_inputs() noexcept { input_seq_ = lived_seq_ = 0; }
  // A picture GraceUI took for one of the open journey's moments (S14.3.e; WHY§1129): its record (db::PutPicture),
  // which the store keeps only for an event of that journey it holds. False, and nothing sent, unless the file is open
  // on that journey.
  bool picture(std::uint16_t journey, proto::EventId event, std::uint32_t width, std::uint32_t height);
  // A decision call's one row (ARCH §11.8; db::PutDecision) for the open journey, at play time `pt`: who decided
  // reads `chat` for the model, `rules` for the rules (`system_one` with the System One style, O159). False, and
  // nothing sent, unless the file is open.
  bool decision(const proto::DecisionPick& pick, proto::Pt pt);
  // Speaking up's two inputs the file keeps (MEM §12.14; WHY§847). The session's first flag frame of a journey, noted
  // whenever the core sees one: written when the file, open on that journey, has none (or over it with `replace`, a
  // JourneyChanged's); noted while the file is opening, it goes out once the open answers. An open forgets a frame
  // noted before it, as the core forgets its own at the start of a playthrough.
  void note_first_frame(std::uint16_t journey, proto::FirstFrame frame, bool replace);
  // While the file is open: the journey's first frame as kept, and a persona's latest Forget (its own, or the whole
  // journey's, whichever is later); none when there is none.
  [[nodiscard]] const std::optional<proto::FirstFrame>& first_frame() const noexcept { return first_frame_; }
  [[nodiscard]] std::optional<proto::Pt> forgot_at(std::string_view persona) const;
  // O207's latch: a region of regions.toml the Tarnished stands in, noted while in the world. Kept for the journey in
  // RAM at once, and written once per journey and region to the file open on that journey (held while it opens; an
  // open forgets what was noted before it, as close does). A later journey starts empty.
  void note_reached(std::uint16_t journey, std::string_view region, proto::Pt pt);
  // The steps of the characters' roads seen set are kept by it too, each by its flag's number (Knowledge::steps_set).
  // The regions stood in this journey, and those steps, sorted: the file's and this session's.
  [[nodiscard]] const std::vector<std::string>& reached() const noexcept { return reached_; }
  [[nodiscard]] std::uint16_t reached_journey() const noexcept { return reached_journey_; }  // 0: none noted yet
  // The encyclopedia's locked texts open on a journey now (O234), whole each time: written when they differ from the
  // ones kept, to the file open on that journey (held while it opens). A record's own text that was open on it stays
  // (proto::book_note). And each journey's, as kept, sorted; the revision moves whenever any does.
  void note_book(std::uint16_t journey, std::vector<std::string> open, proto::Pt pt);
  [[nodiscard]] std::span<const std::string> book_open(std::uint16_t journey) const noexcept;
  [[nodiscard]] std::uint64_t book_rev() const noexcept { return book_rev_; }
  // Someone the Tarnished meets (met.hpp; S15.1.c), kept and written by the same rules, once per journey and
  // SightingRow::same(); at most proto::kMaxSightings of them.
  void note_sighting(std::uint16_t journey, const proto::SightingRow& seen);
  // Whom the Tarnished has met this journey, the first met first: the file's and this session's.
  [[nodiscard]] const std::vector<proto::SightingRow>& sightings() const noexcept { return sightings_; }

  // What a result means for the core: the world may go on (the open answered, whichever way), and what to toast.
  struct Effect {
    bool ready = false;
    std::vector<StoreNotice> notices;
    std::optional<proto::db::JobInputResult> job_input;  // the memory job's evidence (MEM §3.3)
    // The open answered with the timeline settled: the chat box's history from the file (proposal 0012 §3.3).
    std::optional<std::vector<proto::StoredEvent>> recent_lines;
    std::optional<proto::db::LivedInputResult> lived_input;  // the lived job's (MEM §13.3)
    std::string lived_persona;
    struct Forgot {
      std::uint64_t ask = 0;
      std::uint16_t journey = 1;
      std::string persona;
      bool done = false;
      std::string item = {};  // one memory's change (change()); empty: a Forget
      bool gone = false;      // not done, for they hold no such memory
    };
    std::optional<Forgot> forgot;  // a Forget's end, or a change's
  };
  Effect on_result(const proto::DbResult& result);
  // Time passing: a Busy open's retry.
  void tick(Mono now);

  // The step's events after the bus, the P ones written with their audiences frozen, speech left to commit(); the
  // content and the knowledge's view name personas and stages.
  void write(const std::vector<augur::Event>& events, const Directory& cast, const KnowledgeView* known, Mono now);
  // One commit of the conversation, in order, with the event the core made of it (its audience resolved; none for a
  // start or a page) and the play time of the step: a conversation's row, a line, a later page, an end.
  // A line's `tod` is the game's clock at its step, when the snapshot read one.
  void commit(const Commit& c, const augur::Event* ev, const Directory& cast, const KnowledgeView* known, proto::Pt pt,
              std::optional<proto::Clock> tod = std::nullopt);
  // Moves what is due into `out`: everything when speech waits or 250 ms have passed since the last flush.
  void pump(Mono now, std::vector<proto::DbRequest>& out);

  [[nodiscard]] Mode mode() const noexcept { return mode_; }
  [[nodiscard]] bool waiting_open() const noexcept { return waiting_open_; }
  [[nodiscard]] const std::optional<proto::db::RollbackSummary>& choice() const noexcept { return choice_; }
  [[nodiscard]] const std::map<std::string, proto::PersonaFacts>& facts() const noexcept { return facts_; }
  // Moves whenever facts() may have changed (a fold, a refold, a forget, a close, a new journey).
  [[nodiscard]] std::uint64_t facts_rev() const noexcept { return facts_rev_; }
  [[nodiscard]] std::uint16_t journey() const noexcept { return journey_; }
  [[nodiscard]] std::size_t held() const noexcept { return held_.size(); }
  [[nodiscard]] std::uint64_t dropped() const noexcept { return dropped_; }
  // Each persona's bundle (MEM §4.1): asked for at PersonaApproached (the prefetch) and when a conversation starts,
  // and again when one ends, so its tail is the newest; null until the store answers.
  void want_bundle(const std::string& persona);
  [[nodiscard]] const MemoryBundle* bundle(std::string_view persona) const;
  // Whose numbers the search by meaning reads (Core::set_meaning); empty: there is no search. The store makes them in
  // its idle time and tells nobody: a bundle with a memory that has none of this model's yet is asked for again a
  // second later, then after twice as long each time, kNumbersAsked times at most. The one held stands until then. With
  // another model than before, every bundle held is such a one.
  void set_search_model(std::string model);
  static constexpr Mono kNumbersMs = 1000;
  static constexpr std::uint32_t kNumbersAsked = 8;
  // The mark of a line of the game's own that was told (memory.hpp's MemoryBundle::told), under the playthrough's own
  // key; none while no playthrough is open.
  [[nodiscard]] std::optional<std::uint32_t> line_mark(std::uint32_t line) const;
  [[nodiscard]] const std::map<std::string, MemoryBundle, std::less<>>& bundles() const noexcept { return bundles_; }

  // The memory jobs (MEM §3.1, §3.2): this journey's open jobs as the store last answered them. A conversation's end
  // with at least 2 lines of the Tarnished's and 4 committed queues one, or merges into the persona's open one
  // (attempts reset); a running job takes the merge after it ends. Each queued job keeps the news new at its last
  // conversation (`known` items absent from world_seen before it), for the job's input.
  [[nodiscard]] std::vector<proto::MemoryJob> runnable() const;  // queued, oldest first
  void want_job_input(proto::RowId job);
  void save_job(const proto::MemoryJob& job);
  // A journal version, the job done and the verified facts, in one transaction; the persona's bundle again after it.
  void commit_journal(proto::db::CommitJournal c);
  [[nodiscard]] std::vector<std::pair<std::string, std::string>> job_news(std::string_view persona) const;
  [[nodiscard]] ByHand by_hand(std::string_view persona) const;  // since their last memory was written
  // The lived layer (MEM §13): its job's input, and a new version in one transaction, the bundle again after.
  void want_lived_input(const std::string& persona);
  void commit_lived(proto::db::CommitLived c);
  // The file's row for a conversation of this session, once written.
  [[nodiscard]] std::optional<proto::RowId> conversation_row(proto::ConvId conv) const;

 private:
  // A write, made when it happens and given its ids when it goes out.
  struct Op {
    enum class Kind : std::uint8_t { Event, ConvOpen, ConvClose, Page, Job };
    Kind kind = Kind::Event;
    proto::StoredEvent event;    // Event: id 0 until it goes out
    proto::ConversationRow row;  // ConvOpen, ConvClose: id 0 until it goes out
    proto::ConvId conv = 0;      // the session's conversation, mapped to its row
    proto::ReplyId reply = 0;    // an NpcSaid and its pages
    std::string text;            // Page
    proto::Pt pt = 0;            // Page, Job
    bool speech = false;
    std::string persona;  // Job
  };
  [[nodiscard]] proto::StoredEvent stored(const augur::Event& ev, const Directory& cast,
                                          const KnowledgeView* known) const;
  void add(Op op);
  void emit(Op& op);
  // A line one NPC said to another outside any conversation, just appended as `ev`: once both have spoken, each of the
  // two has a job up to it (MEM §3.1). One who only overheard it keeps it for its next job.
  void note_exchange(const std::string& from, const std::string& to, proto::EventId ev, proto::Pt pt);
  // A job for `who` up to `ev`, made by a talk with another NPC or by what it witnessed: the open one it has reaches
  // further; a new one, when none of these was made for it in the last kSideJobEveryMs of play. A death it saw
  // (`death`) always has its job: after the one that runs, and whatever was made lately.
  void side_job(const std::string& who, proto::JobCause cause, proto::EventId ev, proto::Pt pt, bool death = false);
  void lift();
  void send(proto::DbRequest::Op op, bool speech);
  void fail(proto::db::Fault cause, bool for_session, Effect& e);

  std::uint64_t steamid_ = 0;
  std::string account_why_;
  bool enabled_ = true;
  Mode mode_ = Mode::Off;
  bool waiting_open_ = false;  // the lifecycle waits for this open's answer
  std::optional<proto::PlaythroughKey> key_;
  proto::Pt open_pt_ = 0;
  std::uint16_t open_journey_ = 1;
  std::optional<proto::db::Browse> browse_;  // the file is a saved character's, looked at off game
  proto::Pt read_at_ = 0;
  std::uint64_t seq_ = 0;
  std::uint64_t open_seq_ = 0;  // the Open or Resolve in flight
  std::uint64_t fold_seq_ = 0;  // the EventsForFold in flight
  int busy_tries_ = 0;
  // Down: why, and whether a load opens the file anew. And how this playthrough's file opened (db::Opened).
  proto::db::Fault down_ = proto::db::Fault::Other;
  bool down_for_session_ = false;
  bool restored_ = false, anew_ = false, low_disk_ = false;
  std::optional<Mono> retry_at_;
  Mono now_ = 0;
  bool facts_stale_ = false;
  proto::EventId next_event_ = 1;
  proto::RowId next_conv_ = 1;
  std::uint16_t journey_ = 1;
  std::optional<proto::db::RollbackSummary> choice_;
  std::map<std::string, proto::PersonaFacts> facts_;  // the journey's, by profile id
  std::uint64_t facts_rev_ = 0;
  std::optional<proto::FirstFrame> first_frame_;      // the journey's, as kept (or as this session wrote it)
  std::map<std::string, proto::Pt, std::less<>> forgotten_;  // the journey's latest Forget per persona ("": all)
  struct NotedFrame {
    std::uint16_t journey = 1;
    proto::FirstFrame frame;
    bool replace = false;
  };
  std::optional<NotedFrame> noted_frame_;  // the session's, until the file open on its journey has taken it
  std::vector<std::string> reached_;                                // O207: this journey's regions stood in, sorted
  std::uint16_t reached_journey_ = 0;                               // the journey they are of; 0: none yet
  std::vector<std::pair<std::string, proto::Pt>> unsent_reached_;  // noted while the file opens
  void take_reached();                                              // writes them once the file is open
  std::map<std::uint16_t, std::vector<std::string>> books_;         // O234: each journey's open texts
  std::optional<proto::db::PutBook> unsent_book_;                   // noted while no file is open
  std::uint64_t book_rev_ = 0;
  std::vector<proto::SightingRow> sightings_;        // S15.1.c: whom the Tarnished met on sightings_journey_
  std::uint16_t sightings_journey_ = 0;              // 0: none yet
  std::vector<proto::SightingRow> unsent_sightings_;  // noted while the file opens
  void take_sightings();                             // writes them once the file is open
  void sightings_of(std::uint16_t journey);          // empties what is of another journey
  void take_frame();                       // writes the noted frame if the open file wants it
  std::map<proto::ConvId, proto::RowId> convs_;
  std::map<std::pair<proto::ConvId, proto::ReplyId>, proto::EventId> replies_;  // each NpcSaid, for its pages
  std::map<std::string, MemoryBundle, std::less<>> bundles_;
  std::map<std::string, std::vector<Memory>, std::less<>> on_the_way_;  // of a bundle asked for anew, till it comes
  std::map<std::uint64_t, std::string> bundle_seqs_;           // the Bundles in flight, by sequence number
  void read_anew(const std::string& persona);                  // what is held of it no longer stands
  struct Unnumbered {
    std::optional<Mono> at;   // when it is asked for again
    std::uint32_t asked = 0;  // how often it was
  };
  void ask_for_numbers(const std::string& persona, const MemoryBundle& m);
  std::map<std::string, Unnumbered, std::less<>> unnumbered_;  // set_search_model
  std::string search_model_;
  std::map<std::string, proto::MemoryJob, std::less<>> jobs_;  // this journey's open jobs, by persona
  std::map<std::uint64_t, std::string> job_seqs_;              // the UpsertJobs in flight
  std::uint64_t input_seq_ = 0;                                // the JobInput in flight
  std::uint64_t lived_seq_ = 0;                                // the LivedInput in flight
  std::string lived_persona_;
  std::map<std::string, std::vector<std::pair<std::string, std::string>>, std::less<>> news_;  // item, certainty
  std::map<std::string, ByHand, std::less<>> by_hand_;
  // The newer upto of a persona's job that is running, or whose first save the store has not answered yet.
  std::map<std::string, proto::EventId, std::less<>> merge_after_;
  // The talks between NPCs going on (MEM §3.1), by the two in order: the newest line's play time, who spoke first, and
  // whether the other has answered.
  struct Exchange {
    proto::Pt pt = 0;
    std::string first;
    bool answered = false;
  };
  std::map<std::pair<std::string, std::string>, Exchange> exchanges_;
  // How many of the Tarnished's lines each NPC has overheard in each conversation still open, and when each NPC last
  // had a job from side_job.
  std::map<proto::ConvId, std::map<std::string, int>> overheard_;
  std::map<std::string, proto::Pt, std::less<>> side_job_pt_;
  // The Forgets in flight, by sequence number, each with what it took, for when the store could not.
  struct Forgetting {
    std::uint64_t ask = 0;
    std::uint16_t journey = 1;
    std::string persona;
    std::string item = {};            // one memory's change; empty: a Forget
    std::optional<proto::Pt> before;  // the Forget before it
    std::map<std::string, proto::PersonaFacts> facts;
    std::map<std::string, proto::MemoryJob, std::less<>> jobs;
    std::map<std::string, std::vector<std::pair<std::string, std::string>>, std::less<>> news;
    std::map<std::string, proto::EventId, std::less<>> merge_after;
    std::vector<proto::SightingRow> sightings;
    std::vector<std::string> portraits;
  };
  std::map<std::uint64_t, Forgetting> forgetting_;
  void put_back(Forgetting f);
  std::vector<Op> held_;
  std::vector<proto::DbRequest> queued_;
  bool urgent_ = false;  // speech is queued
  Mono last_flush_ = 0;
  std::uint64_t dropped_ = 0;
};

}  // namespace en::core
