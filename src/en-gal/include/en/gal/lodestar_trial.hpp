#pragma once
// The reader's trial of Lodestar's in-game round (step L5; proposal 0005 §6.2, §10; O101): the reader tried on the
// managers the round has just named. On the thread that will read in v1 (the frame service's own thread), about ten
// times a second, each manager's slot and its instance's first word are read through the guarded reader, and the slot
// read again: what was null, what still had its class, what had another, what faulted and what changed between the
// two reads are counted. It reads sixteen bytes a manager a reading, and writes nothing.
//
// It belongs to the part of en-gal that runs in the game (it holds a GuardedReader, whose shape depends on the probe
// option); its counts, TrialFound, are lodestar.hpp's, which the report writes.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "en/gal/guarded.hpp"
#include "en/gal/health.hpp"
#include "en/gal/lodestar.hpp"
#include "en/gal/sys.hpp"

namespace en::gal {
class ErBackend;
}

namespace en::gal::lodestar {

static_assert(kTrialFaultKinds == kFaultKinds, "lodestar.hpp's count of the reader's fault kinds is out of date");

// A task body for the frame service's own thread. Managers are added by the thread that names them, at any time; the
// reader's thread reads those added so far. Nothing is ever removed.
class Trial final : public TaskBody {
 public:
  static constexpr std::size_t kMaxManagers = 32;

  // `base` is the image's address as loaded; a manager's slot and table of methods are offsets from it.
  Trial(SysLayer& sys, std::uint64_t base, std::uint64_t period_us = 100'000) noexcept;

  // Adds a manager the round named (status derived); false when it is there already, or the trial is full.
  bool add(const ManagerFound& manager);
  // The manager whose instance tells the stage: a reading made while it has one is a reading in the world (the
  // characters' manager exists only with a save loaded). 0, the default: no stage is told.
  void set_stage(std::uint32_t id) noexcept { stage_id_.store(id, std::memory_order_relaxed); }

  void run(const proto::GameThread& gt, const FrameCtx& frame) override;

  // The counts so far, from any thread.
  [[nodiscard]] TrialFound found() const;
  [[nodiscard]] std::uint64_t readings() const noexcept { return readings_.load(std::memory_order_relaxed); }

 private:
  struct Slot {
    std::uint32_t id = 0;
    std::string label;
    std::uint64_t slot = 0;    // absolute
    std::uint64_t vtable = 0;  // absolute
    std::atomic<std::uint64_t> null{0};
    std::atomic<std::uint64_t> null_runs{0};
    std::atomic<std::uint64_t> null_longest{0};
    std::atomic<std::uint64_t> null_world{0};
    std::uint64_t run = 0;  // the reader's thread only: the stretch of empty readings it is in
    std::atomic<std::uint64_t> same{0};
    std::atomic<std::uint64_t> other{0};
    std::atomic<std::uint64_t> fault{0};
    std::atomic<std::uint64_t> torn{0};
  };

  SysLayer& sys_;
  GuardedReader reader_;
  std::uint64_t base_;
  std::uint64_t period_us_;
  std::array<Slot, kMaxManagers> slots_;
  std::atomic<std::size_t> count_{0};  // slots published to the reader's thread
  std::atomic<std::uint64_t> steps_{0};
  std::atomic<std::uint64_t> readings_{0};
  std::atomic<std::uint64_t> world_readings_{0};
  std::atomic<std::uint64_t> stage_changes_{0};
  std::atomic<std::uint32_t> stage_id_{0};
  int last_stage_ = -1;  // the reader's thread only: 0 title, 1 world, -1 not yet read
  std::atomic<std::uint64_t> first_us_{0};
  std::atomic<std::uint64_t> last_us_{0};
  Histogram reading_us_;
  std::uint64_t next_us_ = 0;  // the reader's thread only
  bool bound_ = false;
};

// The clock search (step L6's first invariant of our own; proposal 0005 §6.1): which manager holds the time of day,
// by what its object holds. A manager with no type information cannot be named by its class (on 2.7.2.0 the world's
// clock has none: docs/ops/probes/2026-11-22-l5.md), so it is known by how its fields behave.
// Each candidate is one of the accessor's statics. About once a second, on the reader's thread, its slot is read and
// the first bytes of the object behind it copied, through the guarded reader. In those bytes, every 1-byte field and
// every 4-aligned 32-bit field is watched: one that has only ever held 0 to 59 and has only ever stood still or
// stepped forward by 1 to 5, round 60, behaves as minutes do; one that has only ever held 0 to 23 and stepped by one,
// round 24, as hours do. A hit is a minutes field that has stepped at least kMinTicks times; a field of the same size
// beside it that behaves as hours makes it a clock. Nothing is concluded here: the hits are counts for the review.
// It reads, at most, kSpan bytes of each candidate a second, and writes nothing. Everything is allocated when it is
// made; the reader's thread allocates nothing.
class ClockSearch {
 public:
  static constexpr std::uint32_t kSpan = 0x100;
  static constexpr std::size_t kMaxCandidates = 512;  // the accessor's statics and those its other shapes add
  static constexpr std::size_t kMaxHits = 32;
  static constexpr std::uint32_t kMinTicks = 10;
  static constexpr std::uint64_t kMinIntervalUs = 1'000'000;

  // `statics` are offsets of the candidates' slots; `base` and `size` the image's address as loaded and its size.
  ClockSearch(std::vector<std::uint32_t> statics, std::uint64_t base, std::uint64_t size);

  // Reads up to `copies` candidates at `now_us`; answers whether a pass over all of them ended on this call. A pass
  // is a sweep in which at least one candidate was read.
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t copies, std::uint64_t now_us);

  // The counts and the hits as the last pass left them, from any thread.
  [[nodiscard]] ClockFound found() const;

 private:
  static constexpr std::size_t kFields = kSpan + kSpan / 4;  // every byte, then every 4-aligned 32-bit field
  struct Field {
    std::uint8_t minute_dead = 0;
    std::uint8_t hour_dead = 0;
    std::uint16_t ticks = 0;
    std::uint16_t wraps = 0;
    std::uint16_t hour_steps = 0;
  };
  struct Candidate {
    std::uint32_t rva = 0;
    std::uint32_t span = kSpan;      // shortened when the object is smaller than the span
    std::uint64_t instance = 0;      // the object the last copy was of; 0 before the first
    std::uint64_t last_us = 0;
    bool dead = false;               // its object cannot be copied at any span
    bool seen = false;               // `last` holds a copy of the same object
    std::array<std::byte, kSpan> last{};
    std::array<Field, kFields> fields{};
  };
  void compare(Candidate& c, std::span<const std::byte> now) noexcept;
  void publish() noexcept;

  std::uint64_t base_;
  std::uint64_t size_;
  std::vector<Candidate> candidates_;
  std::size_t next_ = 0;
  bool read_in_sweep_ = false;  // a sweep that read no candidate (each was read under a second ago) is no pass
  std::array<ClockHit, kMaxHits> hits_{};
  std::atomic<std::size_t> hit_count_{0};
  std::atomic<std::uint64_t> passes_{0};
  std::atomic<std::uint64_t> unreadable_{0};
};

// The member search (in game, read-only): a lead's manager that no slot of the image's data points at may be held
// by another object, as a member of it or behind a pointer in it. For each static given, its slot is read and the
// first bytes of the object behind it copied; every 8-aligned word of the copy after the first is looked at: one that
// is a table of methods of a lead's class says an object of that class lies there itself (`embedded`); one that could
// be a heap address is followed by one 8-byte read, and a lead's table of methods there says the member points at
// the lead's object. The hits are places for the review (a static and an offset into its object), never a name.
// A pass goes through every static once; the next starts kPassEveryUs later. It copies kSpan bytes of an object at
// most (less where the object's memory ends sooner) and reads 8 bytes behind each pointer. Everything is allocated
// when it is made; the reader's thread allocates nothing.
class MemberSearch {
 public:
  static constexpr std::uint32_t kSpan = 0x4000;  // guarded.hpp's longest copy
  static constexpr std::size_t kMaxStatics = 1024;
  static constexpr std::size_t kMaxHits = 32;
  static constexpr std::uint64_t kPassEveryUs = 30'000'000;

  // `statics`: offsets of the slots; `tables`: what to look for (Namer::lead_tables(), or a part of it); `base` and
  // `size`: the image's address as loaded and its size.
  MemberSearch(std::vector<std::uint32_t> statics, std::vector<Namer::LeadTable> tables, std::uint64_t base,
               std::uint64_t size);

  // Up to `reads` reads at `now_us` (an object's copy is one, a pointer followed is one); answers whether a pass ended
  // on this call.
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t reads, std::uint64_t now_us);

  // The counts and the hits so far, from any thread.
  [[nodiscard]] MembersFound found() const;

 private:
  struct Table {
    std::uint64_t address = 0;  // the table of methods, absolute
    std::uint32_t lead = 0;     // which of leads_
  };
  struct Lead {
    std::uint32_t id = 0;
    std::string label;
  };
  struct Hit {
    std::uint32_t lead = 0;
    std::uint32_t rva = 0;
    std::uint32_t offset = 0;
    std::uint32_t vtable = 0;
    bool embedded = false;
  };
  [[nodiscard]] const Table* table_at(std::uint64_t word) const noexcept;
  void hit(const Table& t, std::uint32_t rva, std::uint32_t offset, bool embedded) noexcept;

  std::uint64_t base_;
  std::uint64_t size_;
  std::vector<std::uint32_t> statics_;
  std::vector<Table> tables_;  // by address
  std::vector<Lead> leads_;
  std::array<std::byte, kSpan> copy_{};
  std::uint32_t copied_ = 0;     // bytes of copy_ that hold the current static's object; 0: not copied yet
  std::uint64_t instance_ = 0;
  std::size_t next_ = 0;         // the current static
  std::uint32_t word_ = 8;       // the next offset of its copy to look at
  std::uint64_t pass_end_us_ = 0;
  bool resting_ = false;
  std::array<Hit, kMaxHits> hits_{};
  std::atomic<std::size_t> hit_count_{0};
  std::atomic<std::uint64_t> objects_{0};
  std::atomic<std::uint64_t> unreadable_{0};
  std::atomic<std::uint64_t> pointers_{0};
  std::atomic<std::uint64_t> passes_{0};
};

// The watch (step L6's first; in game, read-only): what do the objects the round has found hold, by how their first
// bytes behave? A way leads to an object: a static's slot, an offset added to the address it holds, and, for a
// pointer kept there, one more read. About once a second, on the reader's thread, each way is followed and the first
// kSpan bytes of its object copied (fewer where its memory ends sooner). From one copy to the next, for every 8-byte
// word: whether each half changed and whether it rose; and now and then what the word looks like (nothing, a small
// number, a table of methods, an address in the image, an address of live memory, something else). For a way marked
// `clock`, every run of 6 bits is also watched for a clock's minutes (never 60 or more; steps forward by 1 to 5,
// round 60) and every run of 5 bits for its hours, and every 32-bit field read as a fraction for a steady rise.
// A way may ask for a longer span (to kMaxSpan) and a slower pace, and many ways may be `wide`: every static's object
// watched only for a clock, of which found() lists those where something was found.
// What it keeps is counts; found() gives them from any thread. Ways are added by the naming thread at any time and
// never removed. Everything is allocated when a way is added; the reader's thread allocates nothing.
class Watch {
 public:
  static constexpr std::size_t kMaxObjects = 320;
  static constexpr std::uint32_t kSpan = 0x200;       // a way's span unless it asks for another
  static constexpr std::uint32_t kMaxSpan = 0x4000;   // the guarded reader's longest copy
  static constexpr std::uint64_t kEveryUs = 1'000'000;
  static constexpr std::size_t kMaxWideListed = 24;
  static constexpr std::uint64_t kKindEveryUs = 20'000'000;
  static constexpr std::size_t kMaxBitHits = 8;
  static constexpr std::size_t kMaxRiseHits = 8;
  static constexpr std::size_t kMaxHourHits = 6;
  static constexpr std::size_t kJumpsKept = 3;         // a field's or a run's first jumps, kept with their times
  static constexpr std::uint32_t kMinTicks = 5;
  static constexpr std::uint32_t kMinSteady = 4;       // rises at a pace before a rise far above it is a jump
  static constexpr double kPaceFactor = 4.0;           // "far above": so many times the pace
  static constexpr std::uint32_t kQuietAfter = 4;      // comparisons with no change before a wide way is slowed
  static constexpr std::uint64_t kQuietSlower = 8;     // and by how much

  struct Way {
    std::string label;
    std::uint32_t id = 0;
    std::uint32_t static_rva = 0;
    std::uint32_t offset = 0;
    bool deref = false;
    std::uint32_t expect = 0;  // the table of methods its first word should be, as an offset; 0: none expected
    bool clock = false;
    std::uint32_t span = kSpan;            // bytes watched: 16 to kMaxSpan, a multiple of 8
    std::uint64_t every_us = kEveryUs;     // how often it is followed
    bool wide = false;                     // one of many watched only for a clock: found() lists it only with a find
    bool deeper = false;                   // one step more: the object whose address is kept `via` bytes into the
    std::uint32_t via = 0;                 // object the way led to (which must then be a `deref` way)
  };
  // Whether memory that may be read stands at an address, asked without reading it (VirtualQuery in the round).
  using Live = std::function<bool(std::uint64_t address)>;

  // `primary`: every class's primary table of methods, as offsets, ascending.
  Watch(std::uint64_t base, std::uint64_t size, std::vector<std::uint32_t> primary, Live live);
  ~Watch();
  Watch(const Watch&) = delete;
  Watch& operator=(const Watch&) = delete;

  // Adds a way; false when the watch is full or holds the same way already. From one thread at a time.
  bool add(const Way& way);
  [[nodiscard]] std::size_t ways() const noexcept { return count_.load(std::memory_order_acquire); }

  // Follows up to `objects` ways that are due at `now_us`, the plain ones before the wide ones; answers whether a pass
  // ended on this call (every plain way that was due has been followed).
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint32_t objects, std::uint64_t now_us);

  [[nodiscard]] WatchFound found() const;

 private:
  struct Object;
  [[nodiscard]] WordKind kind_of(std::uint64_t word) const;
  void compare(Object& o, std::span<const std::byte> now, std::uint64_t now_us) noexcept;

  std::uint64_t base_;
  std::uint64_t size_;
  std::vector<std::uint32_t> primary_;
  Live live_;
  std::array<std::unique_ptr<Object>, kMaxObjects> objects_;
  std::atomic<std::size_t> count_{0};
  std::size_t next_ = 0;       // the plain ways' turn
  std::size_t next_wide_ = 0;  // the wide ways' turn
  bool read_in_sweep_ = false;
  std::uint64_t start_us_ = 0;  // the first step's time: a jump's second counts from it
  std::atomic<std::uint64_t> passes_{0};
};

// The sweep (lodestar.hpp's SweepFound): each target's memory copied piece by piece, a piece a call, and compared
// with the copy before. A pass goes through every target once; then the sweep rests until kEveryUs after the pass
// began. Memory in use all the time (a neighbour of what a way leads to) changes everywhere; flags change a bit here
// and there. So each page of a stretch keeps its own first flips, and only the quiet pages' flips are listed. A piece
// that cannot be read ends the target's stretch for that pass: what stands before the end of the memory there is
// read in smaller pieces, to the page.
class Sweep {
 public:
  static constexpr std::uint32_t kPiece = 0x4000;  // the guarded reader's longest copy
  static constexpr std::uint32_t kPage = 0x1000;
  static constexpr std::size_t kMaxTargets = 40;
  static constexpr std::uint32_t kMaxPieces = 128;  // 2 MiB a target (what the owner agreed to, 2026-11-22)
  static constexpr std::size_t kPageEvents = 4;     // flips kept a page of a target's stretch
  static constexpr std::uint16_t kQuietPage = 8;    // changed words to which a page is quiet: flags lie in quiet ones
  static constexpr std::size_t kMaxListed = 8;
  static constexpr std::size_t kMaxMarks = 16;      // the tester's marks it takes
  static constexpr std::size_t kMarkEvents = 32;    // flips kept a mark and target
  static constexpr std::size_t kMarkListed = 16;
  static constexpr std::size_t kRecent = 64;        // a target's latest flips, kept for a mark that comes after them
  static constexpr std::uint64_t kMarkBeforeUs = 15'000'000;  // a mark's flips: seen from so long before it
  static constexpr std::uint64_t kMarkAfterUs = 60'000'000;   // to so long after it
  static constexpr std::uint64_t kRetireBusy = 1024;  // busy words from which a target is read no more
  static constexpr std::uint64_t kRetireAfter = 3;    // and after so many readings
  static constexpr std::uint8_t kBusy = 4;          // changes of a word from which it is busy: no flag
  static constexpr std::uint64_t kEveryUs = 30'000'000;

  struct Target {
    std::string label;
    std::uint32_t id = 0;
    std::uint32_t static_rva = 0;
    std::uint32_t offset = 0;
    bool deeper = false;
    std::uint32_t via = 0;
    std::uint32_t pieces = 16;  // of kPiece bytes: 1 to kMaxPieces
  };

  explicit Sweep(std::uint64_t base);
  ~Sweep();
  Sweep(const Sweep&) = delete;
  Sweep& operator=(const Sweep&) = delete;

  // Adds a target; false when the sweep is full or holds the same way already. From one thread at a time.
  bool add(const Target& target);
  [[nodiscard]] std::size_t targets() const noexcept { return count_.load(std::memory_order_acquire); }

  // Follows one target's way, or reads one piece of it; answers whether a pass ended on this call. A call while the
  // sweep rests reads nothing.
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  // The tester marked a task as done at `now_us`: flips seen around that moment are kept under the mark, and the
  // next pass starts at once. From any one thread; the stepping thread takes it up at its next step.
  void mark(std::uint64_t now_us) noexcept;
  [[nodiscard]] std::size_t marks() const noexcept { return mark_count_.load(std::memory_order_acquire); }

  // Whether a call at `now_us` would read: it has a target and is not resting. For the stepping thread only.
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept {
    return count_.load(std::memory_order_acquire) != 0 &&
           (!(resting_ && now_us < pass_us_ + kEveryUs) || marks_taken_ < mark_count_.load(std::memory_order_acquire));
  }

  [[nodiscard]] SweepFound found() const;

 private:
  struct State;
  void compare(State& t, std::uint64_t at, std::span<const std::byte> now, std::uint64_t now_us) noexcept;
  void finish(State& t, std::size_t n, bool& ended);

  std::uint64_t base_;
  std::array<std::unique_ptr<State>, kMaxTargets> targets_;
  std::atomic<std::size_t> count_{0};
  std::size_t at_ = 0;            // the target whose turn it is
  std::uint64_t start_us_ = 0;    // the first step's time
  std::uint64_t pass_us_ = 0;     // when the pass under way began
  bool resting_ = false;
  std::array<std::atomic<std::uint64_t>, kMaxMarks> mark_us_{};
  std::atomic<std::size_t> mark_count_{0};
  std::size_t marks_taken_ = 0;   // the marks the stepping thread has taken up
  std::vector<std::byte> piece_;  // one piece, as just read
  std::atomic<std::uint64_t> passes_{0};
};

// The tree's reader (lodestar.hpp's TreeFound): from the root, a record a call, breadth first by each record's first
// three words, each record read once. Everything it needs is allocated when it is made; a step allocates nothing.
// The walk is the stepping thread's; found() is for another thread and reads the records only once the walk is done.
class TreeRead {
 public:
  static constexpr std::size_t kMaxRecords = 32'768;
  static constexpr std::uint32_t kRecord = 64;
  static constexpr std::size_t kFields = kRecord / 4;
  static constexpr std::uint32_t kBlock = 125;       // a block's bytes, by our notes' lead
  static constexpr std::size_t kJoinsATarget = 24;  // a flip is joined to one record; a stretch to so many
  static constexpr std::size_t kMaxJoins = 48;

  // A flip to join the records with: seen around `mark`, `flip` bytes into the stretch that stood at `address` and
  // is kept `target` bytes into the store.
  struct Flip {
    std::uint32_t mark = 0;
    std::uint32_t target = 0;
    std::uint32_t flip = 0;
    std::uint32_t bit = 0;
    std::uint64_t address = 0;
  };

  // The image's place, for telling its addresses from numbers; the way to the root.
  TreeRead(std::uint64_t base, std::uint64_t size, std::uint32_t static_rva, std::uint32_t offset);
  ~TreeRead();
  TreeRead(const TreeRead&) = delete;
  TreeRead& operator=(const TreeRead&) = delete;

  // Follows the way to the root, or reads one record; answers whether the walk has ended.
  bool step(const proto::GameThread& gt, GuardedReader& reader);
  [[nodiscard]] bool done() const noexcept { return done_.load(std::memory_order_acquire); }

  // Once the walk is done, and before found() is to count anything: tells which of the records' words past their
  // links are addresses. A word that only looks like one (a key and a mode side by side do) is asked about with
  // `live` (whether memory that may be read stands there; nothing is read); with none, a word counts as an address
  // only within 64 MiB of the records' own. From the thread that calls found(); once.
  void settle(const Watch::Live& live);
  [[nodiscard]] bool settled() const noexcept { return settled_; }

  // `index_field`: where a record keeps its block's index, where a layout says so (its offset in the record): a
  // join by index then looks there alone. Without it, in any field but the key.
  [[nodiscard]] TreeFound found(std::span<const Flip> flips,
                                std::optional<std::uint32_t> index_field = std::nullopt) const;

 private:
  struct Record {
    std::uint64_t address = 0;
    std::array<std::uint32_t, kFields> fields{};
    std::uint8_t addresses = 0;  // by word: it looked like an address
  };
  [[nodiscard]] bool address_like(std::uint64_t word) const noexcept;
  bool seen(std::uint64_t address) noexcept;  // puts it among the seen; answers whether it was there

  std::uint64_t base_;
  std::uint64_t size_;
  std::uint32_t static_rva_;
  std::uint32_t offset_;
  bool rooted_ = false;
  std::vector<Record> records_;          // kMaxRecords reserved; filled in the order read
  std::vector<std::uint64_t> queue_;     // addresses to read; kMaxRecords * 3 + 1 reserved
  std::size_t next_ = 0;                 // the queue's place
  std::vector<std::uint64_t> table_;     // the seen addresses: open addressing, a power of two
  std::atomic<std::uint32_t> count_{0};  // records, as found() may read them
  std::atomic<std::uint32_t> off_shape_{0};
  std::atomic<std::uint32_t> unreadable_{0};
  std::atomic<bool> capped_{false};
  std::atomic<bool> done_{false};
  bool settled_ = false;
};

// The state search (lodestar.hpp's StateFound). Each candidate is a slot of the data; a pass reads the first bytes of
// the object each slot points at, a candidate a call. The passes are asked for one by one, from another thread (the
// round's, at the tester's marks); the stepping thread takes each up when the one before is done. Everything is
// allocated when the search is made.
class StateSearch {
 public:
  static constexpr std::uint32_t kSpan = 0x2000;       // bytes of each object: 8 KiB, shortened where it ends sooner
  static constexpr std::size_t kMaxCandidates = 8192;
  static constexpr std::size_t kKept = 16;             // fields kept a candidate after the second pass
  static constexpr std::size_t kMaxHits = 64;
  static constexpr std::uint32_t kPasses = 4;          // the title, the world, the title, the world (another save's,
                                                       // where the tester loads one: the field's two numbers differ)
  static constexpr std::uint32_t kSmall = 15;          // "a small number": 0 to 15

  // `image`: where given, a slot is read from the image as loaded (its data is always there) and only the object
  // through the guarded reader: one careful read a candidate, not two.
  StateSearch(std::uint64_t base, std::vector<std::uint32_t> slots, const ByteSource* image = nullptr);
  ~StateSearch();
  StateSearch(const StateSearch&) = delete;
  StateSearch& operator=(const StateSearch&) = delete;

  // Asks for the next pass. From one thread; at most kPasses times. A pass still under way (or not yet begun) when
  // the next is asked for is marked overrun: the tester has moved the game on under it.
  void ask() noexcept;
  [[nodiscard]] std::uint32_t asked() const noexcept { return asked_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t passes() const noexcept { return done_.load(std::memory_order_acquire); }
  // Whether a call would read: a pass is asked for and not finished. For the stepping thread only.
  [[nodiscard]] bool due() const noexcept { return done_.load(std::memory_order_relaxed) < asked(); }

  // Reads one candidate of the pass under way; answers whether a pass ended on this call. `now_us`: the stepping
  // thread's clock, for the pass's time.
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us = 0);

  // The hits' `sites` are left 0: the caller counts the code's references.
  [[nodiscard]] StateFound found() const;

 private:
  struct Candidate;
  std::uint64_t base_;
  const ByteSource* image_;
  std::vector<Candidate> candidates_;
  std::vector<std::uint64_t> bits_;   // by candidate: kSpan / 4 bits, a field that read -1 at the first pass
  std::vector<std::byte> bytes_;      // one object's bytes, as just read
  std::size_t cursor_ = 0;
  std::atomic<std::uint32_t> asked_{0};
  std::atomic<std::uint32_t> done_{0};
  std::array<std::atomic<std::uint32_t>, kPasses> alive_{};
  std::array<std::atomic<std::uint32_t>, 3> fields_{};  // after the first, second and third pass
  std::array<std::atomic<std::uint32_t>, kPasses> took_ms_{};
  std::array<std::atomic<bool>, kPasses> overrun_{};
  std::uint64_t pass_start_us_ = 0;  // the stepping thread's
  bool pass_started_ = false;
};

// The character search (lodestar.hpp's CharFound): looks asked for as the state search's are, each a walk from the
// characters manager's slot. One careful read a call at most; nothing is allocated on the stepping thread (its
// tables and lists are made when the search is). A look reads: the manager's object and what follows it, up to
// kManagerSpan; the first kHead bytes behind each address found there (at most kMaxTargets different ones); up to
// kPiece bytes of each run two neighbouring addresses bound (at most kMaxLists) and the first bytes behind the
// addresses in it; kPlayerSpan of the main player's object and kSaveSpan of the save data's, with the first bytes
// behind their addresses; and never more than kMaxReads reads.
class CharSearch {
 public:
  static constexpr std::uint32_t kPiece = 0x4000;
  static constexpr std::uint32_t kManagerSpan = 0x40000;  // 256 KiB
  static constexpr std::uint32_t kHead = 0x100;
  static constexpr std::uint32_t kPlayerSpan = 0x4000;
  static constexpr std::uint32_t kSaveSpan = 0x1000;
  static constexpr std::uint32_t kListSpan = 0x10000;     // the most two addresses may lie apart to bound a run
  static constexpr std::size_t kMaxTargets = 8192;
  static constexpr std::size_t kMaxLists = 64;
  static constexpr std::size_t kMaxHolders = 24;
  static constexpr std::uint32_t kMaxReads = 12'000;
  static constexpr std::uint32_t kPasses = 4;
  static constexpr std::size_t kListedPointers = 48, kListedLists = 16, kListedSets = 16, kListedMembers = 96,
                               kListedSaveMembers = 48;

  struct Options {
    std::uint64_t base = 0;
    std::uint64_t image_size = 0;
    std::uint32_t manager_slot = 0;                 // the characters manager's static
    std::uint32_t save_slot = 0;                    // the save data's static; 0 for none
    std::uint32_t main_player_word = 0;             // in the manager's object; 0 where it is not known
    std::uint32_t list_word = 0;                    // where the build's layout puts a list's bounds there; 0: nowhere
    std::vector<std::uint32_t> character_vtables;   // of the character's class and every class deriving from it
    std::vector<std::uint32_t> player_vtables;      // of the player's class and every class deriving from it
    const ByteSource* image = nullptr;              // the image as loaded: the slots are read from it
  };
  explicit CharSearch(Options options);
  ~CharSearch();
  CharSearch(const CharSearch&) = delete;
  CharSearch& operator=(const CharSearch&) = delete;

  // Asks for the next look; `mark`: how many of the tester's marks had come (the look's place in the round). From
  // one thread; a look still under way when the next is asked for is marked overrun.
  void ask(std::uint32_t mark = 0) noexcept;
  // The save data's static, once the caller knows it: looks begun after this read its object too.
  void set_save_slot(std::uint32_t rva) noexcept;
  // Where in the manager's object the main player's address stands, once the caller knows it (the build's layout):
  // looks begun after this take the main player from there. Without it the first object of the player's class in
  // the manager's words is taken, which is wrong where the world holds several (the fourteenth round met eight).
  void set_main_player_word(std::uint32_t offset) noexcept;
  // Where in the manager's object the build's layout puts a list (the first of its two addresses): looks begun
  // after this judge the run there first, whatever else the manager's words offer, and list it as `expected`.
  void set_list_word(std::uint32_t offset) noexcept;
  [[nodiscard]] std::uint32_t asked() const noexcept { return asked_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t passes() const noexcept { return done_.load(std::memory_order_acquire); }
  [[nodiscard]] bool due() const noexcept { return done_.load(std::memory_order_relaxed) < asked(); }

  // Works on the look under way until it has made one read or the look ends; answers whether it ended.
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us = 0);

  [[nodiscard]] CharFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::atomic<std::uint32_t> asked_{0};
  std::atomic<std::uint32_t> done_{0};
  std::array<std::atomic<bool>, kPasses> overrun_{};
  std::array<std::atomic<std::uint32_t>, kPasses> mark_{};
  std::atomic<std::uint32_t> save_slot_{0};
  std::atomic<std::uint32_t> main_player_word_{0};
  std::atomic<std::uint32_t> list_word_{0};
};

// The pair search (lodestar.hpp's PairFound): two looks, asked for when the tester says the game is in the first
// world and in the second. At the first, for every candidate slot, the first kSpan bytes of the object behind it:
// which 32-bit fields and which bytes read `first`. At the second, the object behind the slot then (another object
// counts as well): which of those read `second`. One careful read a call; nothing allocated on the stepping thread.
class PairSearch {
 public:
  static constexpr std::uint32_t kSpan = 0x2000;
  static constexpr std::size_t kMaxCandidates = 8192;
  static constexpr std::size_t kMaxHits = 64;
  static constexpr std::uint32_t kPasses = 2;

  // `image`: the image as loaded, from which each slot's value is read.
  PairSearch(std::vector<std::uint32_t> slots, std::uint32_t first, std::uint32_t second, const ByteSource* image);
  ~PairSearch();
  PairSearch(const PairSearch&) = delete;
  PairSearch& operator=(const PairSearch&) = delete;

  void ask() noexcept;
  [[nodiscard]] std::uint32_t asked() const noexcept { return asked_.load(std::memory_order_acquire); }
  [[nodiscard]] std::uint32_t passes() const noexcept { return done_.load(std::memory_order_acquire); }
  [[nodiscard]] bool due() const noexcept { return done_.load(std::memory_order_relaxed) < asked(); }
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us = 0);
  // The hits' `sites` are left 0: the caller counts the code's references. Hits only after the second look.
  [[nodiscard]] PairFound found() const;

 private:
  struct Candidate;
  const ByteSource* image_;
  std::uint32_t first_, second_;
  std::vector<Candidate> candidates_;
  std::vector<std::uint64_t> words_;  // by candidate: kSpan / 4 bits
  std::vector<std::uint64_t> bytes_;  // by candidate: kSpan bits
  std::vector<std::byte> buffer_;
  std::size_t cursor_ = 0;
  std::atomic<std::uint32_t> asked_{0};
  std::atomic<std::uint32_t> done_{0};
  std::array<std::atomic<std::uint32_t>, kPasses> took_ms_{};
  std::array<std::atomic<bool>, kPasses> overrun_{};
  std::array<std::atomic<std::uint32_t>, kPasses> objects_{};
  std::atomic<std::uint64_t> words_first_{0}, bytes_first_{0};
  std::uint64_t pass_start_us_ = 0;
  bool pass_started_ = false;
};

// The parts watch (lodestar.hpp's PartsFound). A pass, once a second: the main player's address from the manager,
// the holder's from the player's object, the holder's first kHolderWords words, and kPartSpan bytes of each object
// they point at (less where memory ends sooner); each 32-bit field is compared with the pass before and counted by
// the phase under way. The caller says when a phase ends (the tester's marks); the first kGraceUs of a phase are
// read and not counted. One careful read a call; nothing allocated on the stepping thread. `found()` gives what
// the last finished pass left.
class PartsWatch {
 public:
  static constexpr std::size_t kHolderWords = 32;
  static constexpr std::uint32_t kPartSpan = 0x1000;
  static constexpr std::uint32_t kPhases = 6;
  static constexpr std::uint64_t kEveryUs = 1'000'000;
  static constexpr std::uint64_t kGraceUs = 4'000'000;
  static constexpr std::size_t kMaxMoves = 64, kMaxFalls = 32;

  struct Options {
    std::uint64_t base = 0;
    std::uint64_t image_size = 0;
    std::uint32_t manager_slot = 0;
    std::uint32_t player_word = 0;  // in the manager's object
    std::uint32_t holder_at = 0;    // in the player's object
    const ByteSource* image = nullptr;
    std::uint32_t still_a = 0, walk = 1, still_b = 2, hit = 3, heal = 4;  // which phase is which
  };
  explicit PartsWatch(Options options);
  ~PartsWatch();
  PartsWatch(const PartsWatch&) = delete;
  PartsWatch& operator=(const PartsWatch&) = delete;

  void mark(std::uint64_t now_us) noexcept;  // the next phase begins; from one thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);  // whether a pass ended
  [[nodiscard]] PartsFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The character survey (lodestar.hpp's SurveyFound; the eighteenth round): every kEveryUs it reads the main player's
// address and the near list's bounds from the characters manager, the list's first kMaxList elements, and of the
// main player and each listed character the first kSpan bytes of the object (less where memory ends sooner) and,
// through the holder of its parts, its health (two reads of 8 bytes). A character is followed by its address
// (kMaxTracked at most). Per pass it compares each character's copy with the one before and counts; nothing is
// allocated on the stepping thread, and one careful read is made a call at most.
class CharSurvey {
 public:
  static constexpr std::uint32_t kSpan = 0x800;
  static constexpr std::size_t kMaxList = 48;
  static constexpr std::size_t kMaxTracked = 128;
  static constexpr std::uint32_t kPhases = 4;
  static constexpr std::uint64_t kEveryUs = 2'000'000;
  static constexpr std::size_t kListedFields = 512, kListedHandles = 16, kListedPairs = 16, kListedBits = 32,
                               kMaxDeadBits = 512;

  struct Options {
    std::uint64_t base = 0;
    std::uint64_t image_size = 0;
    std::uint32_t manager_slot = 0;       // the characters manager's static
    std::uint32_t main_player_word = 0;   // in the manager's object
    std::uint32_t list_word = 0;          // the near list's first address there
    std::uint32_t stride = 0x10;          // an element's size
    std::uint32_t chr_at = 0;             // where in an element the character's address lies
    std::uint32_t parts_at = 0;           // where in a character the holder of its parts lies
    std::uint32_t vitals_at = 0;          // where in the holder the health's object lies
    std::uint32_t hp_at = 0;              // where in that object the health lies (32 bits)
    std::vector<std::uint32_t> character_vtables;  // of the character's class and every class deriving from it
    const ByteSource* image = nullptr;
    std::uint32_t still = 0, look = 1;    // which phase is which
    // The round's own checks of places an earlier survey left open (kind, a and b; the counts start at nothing).
    // kMaxChecks at most; a check whose place lies outside a character's copy is not counted for that sighting.
    std::vector<SurveyCheck> checks;
    std::uint32_t sheet_at = 0;           // where in a character the sheet's address lies (0: not looked for)
    // Where in the health's object the focus, the stamina and the most of each lie (32 bits each; `pairs` false:
    // not looked at). The four and the health must lie within kVitalsSpan bytes of one another.
    bool pairs = false;
    std::uint32_t fp_at = 0, max_fp_at = 0, stamina_at = 0, max_stamina_at = 0;
  };
  static constexpr std::uint32_t kVitalsSpan = 0x40;
  static constexpr std::size_t kMaxChecks = 32;
  explicit CharSurvey(Options options);
  ~CharSurvey();
  CharSurvey(const CharSurvey&) = delete;
  CharSurvey& operator=(const CharSurvey&) = delete;

  void mark(std::uint64_t now_us) noexcept;  // the next phase begins; from one thread
  // How long after a pass the next is due (kEveryUs at first): the round slows the survey once it has what it is
  // after, so that the reader's spare time goes to the other searches. From any thread.
  void set_every(std::uint64_t every_us) noexcept;
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);  // whether a pass ended
  [[nodiscard]] SurveyFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The sheet scan (lodestar.hpp's SheetFound; the twentieth read-only round, the owner's O121 and O122). Every two
// seconds: the main player's address from the characters manager, the sheet's address from the main player, and the
// two objects (the save data's, whose address its static holds, and the sheet) in pieces of 16 KiB, 64 KiB of each
// at most and less where memory ends sooner. One guarded read a step. A pass that reads less than an earlier one
// (the world going as the tester quits or dies) changes nothing of what the earlier passes told.
class SheetScan {
 public:
  static constexpr std::uint32_t kSpan = 0x10000, kPiece = 0x4000;
  static constexpr std::size_t kObjects = 2, kListed = 2048, kListedTexts = 32, kListedRises = 256;
  static constexpr std::uint32_t kPhases = 6;
  static constexpr std::uint32_t kMaxChanges = 8;        // a number that changed in more passes is not listed
  static constexpr std::uint32_t kMost = 99'999'999;     // a number above it is not told (nor is nothing)
  static constexpr std::uint64_t kEveryUs = 2'000'000;

  struct Options {
    std::uint64_t base = 0;
    std::uint64_t image_size = 0;
    const ByteSource* image = nullptr;
    std::uint32_t save_slot = 0;          // the save data's static
    std::uint32_t manager_slot = 0;       // the characters manager's static
    std::uint32_t main_player_word = 0;   // in the manager's object
    std::uint32_t sheet_at = 0;           // in the main player's object: the sheet's address (the round's lead)
    std::uint32_t save_sheet_word = 0;    // or, with sheet_at 0, in the save data's object (the layout's own field)
    std::uint32_t save_first_word = 0;    // in the save data's object: two words the sheet may be behind (leads)
    std::uint32_t save_second_word = 0;
    // The main player's part of health, read beside the sheet (0x200 bytes) and held against numbers of the
    // sheet: where the holder of parts lies in a character and the part in the holder (the layout's), and up to
    // eight places of the sheet (the round's). With `parts_at` 0, or no anchor, the part is not read.
    std::uint32_t parts_at = 0;
    std::uint32_t vitals_at = 0;
    std::array<std::uint32_t, 8> anchors{};
    std::uint32_t anchor_count = 0;
  };
  static constexpr std::uint32_t kPartSpan = 0x200;
  static constexpr std::size_t kListedMatches = 8;  // an anchor
  explicit SheetScan(Options options);
  ~SheetScan();
  SheetScan(const SheetScan&) = delete;
  SheetScan& operator=(const SheetScan&) = delete;

  void mark(std::uint64_t now_us) noexcept;  // the next phase begins; from one thread
  void set_every(std::uint64_t every_us) noexcept;  // as the survey's
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);  // whether a pass ended
  [[nodiscard]] SheetFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The scan by phases (lodestar.hpp's PhaseFound; the twenty-second round). Its targets are a static's object, the
// main player's object, or one of the main player's parts; each is copied only in the phases the round names for
// it, in the seconds just after the phase's mark (the tester has then done what the task asked and not yet what
// the next one asks), at most once every kEveryUs, or once a phase where the round says so. For each field and
// phase it keeps the bits that were always set and the bits that were ever set: a bit kept still in a phase where
// the two agree. The round's patterns are tried when a pass ends. Everything is allocated when it is made.
class PhaseScan {
 public:
  static constexpr std::uint32_t kPhases = 16;
  // kListed: the fits told a pattern. A place's number is one among all that differ with the place, so the list is
  // long, and the report writes a fit as four numbers.
  static constexpr std::size_t kMaxTargets = 512, kMaxPatterns = 13, kListed = 4096, kMaxParts = 32;
  static constexpr std::uint32_t kMaxSpan = 0x2000;
  static constexpr std::uint64_t kEveryUs = 2'000'000;
  // After a phase's mark. A pass begins no later than seven seconds after it: a pass of the named objects and
  // the player takes a second or two in the game and one with every static's object some eight (the twenty-third
  // round), and the tester's tasks hold a state for ten seconds or more.
  static constexpr std::uint64_t kWindowFromUs = 1'500'000, kWindowToUs = 7'000'000;
  // A pass copies nothing later than this after its phase's mark, nor once the next mark has come: it ends there,
  // and the round is told (PhaseFound's late_by and overtaken_by), so that no copy of the next state is folded
  // into a phase unseen (Engine, 2026-11-29).
  static constexpr std::uint64_t kPassEndUs = 11'000'000;
  enum : std::uint32_t { kStatic = 0, kPlayer = 1, kPart = 2 };
  enum : std::uint32_t { kLevel = 0, kCount = 1 };
  static constexpr std::uint32_t kNoAlso = 0xFFFF'FFFF;

  struct Target {
    std::uint32_t kind = kStatic;
    std::uint32_t id = 0;       // the catalogue's number, where the static has one
    std::uint32_t rva = 0;      // kStatic: the static
    std::uint32_t part = 0;     // kPart: the part's place in the holder, in words (0 to kMaxParts - 1)
    std::uint32_t group = 0;
    std::uint32_t span = 0x400; // bytes copied, a multiple of 4 up to kMaxSpan; shortened where memory ends sooner
    std::uint32_t phases = 0;   // a bit a phase in which it is copied
    bool once = false;          // one copy a phase
    // Where in the object the copy begins, a multiple of 8 (the twenty-sixth round: an object far longer than
    // kMaxSpan is copied as windows, a target each). A fit's offset counts from here.
    std::uint32_t skip = 0;
  };
  struct Pattern {
    std::uint32_t kind = kLevel;
    std::uint32_t group = 0;    // tried on the targets of this group
    std::uint32_t on = 0;       // kLevel: the phases with the one value; kCount: the phases it is tried over
    std::uint32_t off = 0;      // kLevel: the phases with the other
    std::array<std::uint8_t, kPhases> count{};  // kCount: what the count is to have gone up by, by phase
    bool whole_only = false;    // kLevel: no bit by itself (a number is looked for, as a place's id, not a flag)
    std::uint32_t also = kNoAlso;  // a second group it is tried on (the twenty-seventh round)
  };
  struct Options {
    std::uint64_t base = 0;
    std::uint64_t image_size = 0;
    const ByteSource* image = nullptr;
    std::uint32_t manager_slot = 0;       // the characters manager's static
    std::uint32_t main_player_word = 0;   // in the manager's object
    std::uint32_t parts_at = 0;           // in a character: the holder of its parts (0: no part is copied)
    std::vector<Target> targets;          // kMaxTargets at most
    std::vector<Pattern> patterns;        // kMaxPatterns at most
  };
  explicit PhaseScan(Options options);
  ~PhaseScan();
  PhaseScan(const PhaseScan&) = delete;
  PhaseScan& operator=(const PhaseScan&) = delete;

  void mark(std::uint64_t now_us) noexcept;  // the next phase begins (the first mark begins phase 0); one thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  bool step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);  // whether a pass ended
  [[nodiscard]] PhaseFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The watch of listed fields (lodestar.hpp's FieldsFound; the twenty-fourth round). Its fast fields are read every
// kFastUs, a static's object once for all its fields; its slow ones every kSlowUs, the main player's object once.
// A look is a few reads of a few hundred bytes: it is made at the start of the stepping thread's step, before
// the round's longer passes, so that none of them keeps it waiting. Everything is allocated when it is made.
// Every read is the guarded reader's, within its budget; nothing is read twice in a look.
class FieldWatch {
 public:
  static constexpr std::size_t kMaxFields = 32, kEvents = 64, kValues = 8;
  static constexpr std::uint32_t kSpans = 16;
  static constexpr std::uint32_t kStaticSpan = 0x200, kPlayerSpan = 0x800;
  // A field behind one pointer of a static's object (the thirty-second round; Engine's K119, A): where the
  // pointer stands in the static's object, and how far into the object behind it a field may lie.
  static constexpr std::uint32_t kNoVia = 0xFFFF'FFFF, kViaSpan = 0x800;
  static constexpr std::uint64_t kFastUs = 100'000, kSlowUs = 1'000'000;
  enum : std::uint32_t { kStatic = 0, kPlayer = 1 };

  struct Field {
    std::uint32_t kind = kStatic;
    std::uint32_t id = 0;       // the catalogue's number, where the static has one
    std::uint32_t rva = 0;      // kStatic: the static
    std::uint32_t offset = 0;   // of the 32-bit field, below kStaticSpan or kPlayerSpan (kViaSpan behind `via`)
    std::uint32_t bit = 32;     // one bit of it, or 32: the whole field
    bool fast = false;
    bool values = false;        // its values are told
    bool times = false;         // its changes' times are told
    // kStatic: the field lies in the object behind the pointer at `via` in the static's object, one pointer only.
    // A look in which that pointer is nothing or cannot be read gives the field no value, and is counted.
    std::uint32_t via = kNoVia;
  };
  struct Options {
    const ByteSource* image = nullptr;
    std::uint32_t manager_slot = 0;      // the characters manager's static
    std::uint32_t main_player_word = 0;  // in the manager's object
    std::vector<Field> fields;           // kMaxFields at most
  };
  explicit FieldWatch(Options options);
  ~FieldWatch();
  FieldWatch(const FieldWatch&) = delete;
  FieldWatch& operator=(const FieldWatch&) = delete;

  void mark(std::uint64_t now_us) noexcept;                     // the next span begins; any thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] FieldsFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The search for the camera's matrix (lodestar.hpp's CameraFound; the twenty-fifth round). The round hands it the
// main player's position each time its reader has read one; a look at the candidates follows, and now and then a
// search of the camera's object and what it points to for new ones. A few copies a step; everything is allocated
// when it is made. The position, the axes and every angle stay on the stepping thread.
class CameraSeek {
 public:
  static constexpr std::size_t kMaxObjects = 63, kMaxCandidates = 16, kStill = 16;
  static constexpr std::uint32_t kSpans = 16, kSpan = 0x400, kNoVia = 0xFFFF'FFFF;
  static constexpr std::uint64_t kSearchEveryUs = 15'000'000;
  struct Options {
    const ByteSource* image = nullptr;
    std::uint32_t camera_slot = 0;  // the camera's static
  };
  explicit CameraSeek(Options options);
  ~CameraSeek();
  CameraSeek(const CameraSeek&) = delete;
  CameraSeek& operator=(const CameraSeek&) = delete;

  void mark() noexcept;                                                 // the next span begins; any thread
  void position(const std::array<float, 3>& at, std::uint64_t now_us);  // the stepping thread's
  [[nodiscard]] bool due() const noexcept;                              // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] CameraFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The camera as the reader read it (lodestar.hpp's CameraReadFound; the twenty-sixth round): no reads of its own.
// The round hands it the view's fractions and the main player's position of one frame of the reader's; it counts
// what the search's candidates are counted by, on the layout's reading: rows, the camera's own transform.
class CameraWatch {
 public:
  CameraWatch();
  ~CameraWatch();
  CameraWatch(const CameraWatch&) = delete;
  CameraWatch& operator=(const CameraWatch&) = delete;

  void mark() noexcept;  // the next span begins; any thread
  void look(const std::array<float, 16>& matrix, float fov, float aspect, const std::array<float, 3>& player);
  [[nodiscard]] CameraReadFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The look at the set of players (lodestar.hpp's SetFound; the twenty-sixth round). Once a second: the manager's
// pointer to the set and its main player's address; the set's first kSetSpan bytes; and of each plausible address
// in them (kMaxEntries at most) the first kLookSpan bytes of what it leads to. A few copies a step.
class SetSeek {
 public:
  static constexpr std::size_t kMaxEntries = 8, kMaxKinds = 8, kMaxPlaces = 16;  // eight: what the owner was told
  static constexpr std::uint32_t kSpans = 16, kSetSpan = 0x400, kLookSpan = 0x70;
  static constexpr std::uint64_t kEveryUs = 1'000'000;
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0;        // where the game's image lies, and how long it is
    std::uint64_t image_size = 0;
    std::uint32_t manager_slot = 0;      // the characters manager's static
    std::uint32_t set_word = 0;          // in the manager's object: the pointer to the set
    std::uint32_t main_player_word = 0;  // and the main player's address
    std::uint32_t handle_at = 0x8;       // in a character: its handle, and its type
    std::uint32_t type_at = 0x68;
  };
  explicit SetSeek(Options options);
  ~SetSeek();
  SetSeek(const SetSeek&) = delete;
  SetSeek& operator=(const SetSeek&) = delete;

  void mark() noexcept;                                         // any thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] SetFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The look at the manager's other lists (lodestar.hpp's ListsFound; the twenty-seventh round). Every kEveryUs a
// pass: kWords words of the characters manager's object from `first_word` on, in one copy, and the main player's
// address and class; then, for each of those words that holds an address outside the game's image, the first
// kSetSpan bytes behind it and the first kLookSpan bytes behind each plausible address in them (kMaxEntries at
// most). A few copies a step. Everything is allocated when it is made.
class ListsSeek {
 public:
  static constexpr std::size_t kWords = 32, kMaxEntries = 8, kMaxKinds = 4, kMaxPlaces = 8, kMaxValues = 2,
                               kValuesTold = 8;
  static constexpr std::uint32_t kSpans = 16, kSetSpan = 0x400, kLookSpan = 0x70;
  static constexpr std::uint64_t kEveryUs = 2'000'000;
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0;        // where the game's image lies, and how long it is
    std::uint64_t image_size = 0;
    std::uint32_t manager_slot = 0;      // the characters manager's static
    std::uint32_t first_word = 0;        // in the manager's object: the first of the kWords words looked at
    std::uint32_t main_player_word = 0;  // and the main player's address
    std::uint32_t handle_at = 0x8;       // in a character: its handle, and its type
    std::uint32_t type_at = 0x68;
    // Words among the kWords told by their values (0: none).
    std::array<std::uint32_t, kMaxValues> value_words{};
  };
  explicit ListsSeek(Options options);
  ~ListsSeek();
  ListsSeek(const ListsSeek&) = delete;
  ListsSeek& operator=(const ListsSeek&) = delete;

  void mark() noexcept;                                         // any thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] ListsFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The talk (lodestar.hpp's TalkFound; the twenty-seventh round). Every kEveryUs the first kHead bytes of the
// menus' object. While the line's bit of the open kinds stands there, and only then, the search for the line's
// text: the object's first kOwnSpan bytes, the first kObjectSpan bytes behind each address in them (kMaxObjects
// at most), and the first kDeepSpan bytes behind each address in those (kMaxDeep at most); the first bytes are
// read again at each step of it, and it stops where the bit is gone. Text is known by its shape (text_run below)
// and dropped where it is found: its place and its length are kept, and the length is told only of a place that
// had more than one. Everything is allocated when it is made.
// The twenty-eighth round's two additions. The search also runs, whatever the bit says, in the spans the round
// names (a talk held with the subtitles off, between the tester's two marks). And where a copy's end cut a run of
// text, the run's place is read once more when the search has gone through its objects, kLongSpan bytes at most
// (kMaxLong such reads a search): a run that ends within them gives its length as any other does; one that the
// longer read's end cuts as well gives none. The longer read is wiped as soon as it is judged.
class TalkSeek {
 public:
  static constexpr std::size_t kMaxNear = 48, kMaxNumbers = 8, kMaxTexts = 192, kToldTexts = 96, kMaxObjects = 256,
                               kMaxDeep = 1024, kMaxLengths = 8, kRunsAnObject = 6, kMaxLong = 16;
  static constexpr std::uint32_t kSpans = 16, kHead = 0x100, kOwnSpan = 0x2000, kObjectSpan = 0x400,
                                 kDeepSpan = 0x100, kStepCopies = 96, kLongSpan = 0x800;
  static constexpr std::uint64_t kEveryUs = 250'000, kSearchRestUs = 500'000, kNearFreshUs = 3'000'000;
  struct Near {
    std::uint64_t handle = 0;
    std::uint32_t entity = 0, param = 0;
  };
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0;  // where the game's image lies, and how long it is
    std::uint64_t image_size = 0;
    std::uint32_t menus_slot = 0;  // the menus' static
    std::uint32_t kinds_at = 0;    // in its object, below kHead: the open kinds
    std::uint32_t line_bit = 0;    //   their bit that stands while a line is spoken (0: no text is searched for)
    std::uint32_t number_at = 0;   //   and the talk's number, at a multiple of 8
    std::uint32_t search_spans = 0;  // a bit a span (by the marks passed) in which the search runs without the bit
    bool long_reads = false;         // a run the copy's end cut is read once more at its place
  };
  explicit TalkSeek(Options options);
  ~TalkSeek();
  TalkSeek(const TalkSeek&) = delete;
  TalkSeek& operator=(const TalkSeek&) = delete;

  // A run of text at `at` (even) in `bytes`, by its shape: four or more UTF-16 units, each a printable character
  // of the Latin scripts, common punctuation or a line's break, two letters among them, ended by a zero unit or by
  // the end of the bytes (`to_end`). Its length in units, or 0.
  [[nodiscard]] static std::uint32_t text_run(std::span<const std::byte> bytes, std::size_t at, bool& to_end) noexcept;

  void mark() noexcept;                                             // any thread
  void nearby(std::span<const Near> now_near, std::uint64_t now_us);  // the stepping thread's
  // Text of this many units is passed over as if it were not there (the stepping thread's; 0: none). The round
  // hands it the length of the player character's name, so that no place's lengths can tell it.
  void pass_over(std::uint32_t units) noexcept;
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;      // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] TalkFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The follow (lodestar.hpp's FollowFound; the twenty-eighth round). Every kEveryUs, in the spans the round names,
// one look, made whole within one step: the menus' first kHead bytes; the main player's address and its parts';
// every target's bytes (a static's object, the main player's, or one of its parts); and the menus' first bytes
// again. A look in which the two readings of the menus' bytes disagree on the subtitle or on the talk's sign, or
// that the reader's share cut, is dropped. The looks wait in a ring of kRing: one is folded in when kRing - 1
// later ones have been taken (two seconds), so that it is known whether the sign held on either side of it and
// whether the tester's mark of the talk's end came within two seconds after it. Everything is allocated when it
// is made; a look's bytes are overwritten kRing looks later, and nothing of them is told.
class FollowSeek {
 public:
  static constexpr std::size_t kMaxTargets = 63, kMaxParts = 32, kMaxTalks = 8, kMaxNear = 48, kRing = 5,
                               kListed = 2048, kMaxCandidates = 64;
  static constexpr std::uint32_t kSpans = 16, kHead = 0x100, kMaxSpan = 0x1000, kLeastSpan = 0x40, kLeastLooks = 2;
  static constexpr std::uint64_t kEveryUs = 500'000, kQuietFromUs = 2'000'000, kQuietToUs = 7'500'000,
                                 kAfterLastUs = 10'500'000, kPublishUs = 5'000'000;
  enum : std::uint32_t { kStatic = 0, kPlayer = 1, kPart = 2 };
  enum : std::uint32_t { kSubtitle = 0, kSign = 1, kMarked = 2, kPartner = 3, kPatterns = 4 };
  enum : std::uint32_t { kAsHandle = 1, kAsEntity = 2, kAsParam = 4, kAsAddress = 8 };

  struct Target {
    std::uint32_t kind = kStatic;
    std::uint32_t id = 0;        // the catalogue's number, where the static has one
    std::uint32_t rva = 0;       // kStatic: the static
    std::uint32_t part = 0;      // kPart: the part's place in the holder, in words (0 to kMaxParts - 1)
    std::uint32_t span = 0x400;  // bytes copied, a multiple of 4 up to kMaxSpan; shortened where memory ends sooner
  };
  struct Talk {
    std::uint32_t span = 0;      // the span (by the marks passed) between the tester's two marks of it
    std::uint32_t who = 0;       // 0 the one NPC, 1 the other
  };
  struct Near {
    std::uint64_t handle = 0, at = 0;
    std::uint32_t entity = 0, param = 0;
  };
  struct Options {
    const ByteSource* image = nullptr;
    std::uint32_t manager_slot = 0;       // the characters manager's static
    std::uint32_t main_player_word = 0;   // in the manager's object
    std::uint32_t parts_at = 0;           // in a character: the holder of its parts (0: no part is copied)
    std::uint32_t menus_slot = 0;         // the menus' static
    std::uint32_t kinds_at = 0;           // in its object, below kHead: the open kinds
    std::uint32_t sign_bits = 0;          //   their bits that are the talk's sign
    std::array<std::uint32_t, 2> subtitle_at{};  // the two bytes of the subtitles' state, below kHead (0: none)
    std::uint32_t subtitle_shown = 0;     //   and the value that says one is shown
    std::vector<Target> targets;          // kMaxTargets at most
    std::vector<Talk> talks;              // kMaxTalks at most; the partner's pattern is judged on the first three
    std::uint32_t quiet_spans = 0;        // a bit a span whose first seconds are a stand
    std::uint32_t first_span = 1;         // looks are taken from this span on
    std::uint32_t last_span = 1;          //   to kAfterLastUs after the mark that begins this one
    // The span of the first talk held without subtitles (0: none). The subtitle's two sides are folded up to the
    // end of the stand before it (kQuietToUs after that span's mark: the tester begins the talk before its own
    // mark); once they are closed, their fits are learned and counted look by look.
    std::uint32_t learn_span = 0;
  };
  explicit FollowSeek(Options options);
  ~FollowSeek();
  FollowSeek(const FollowSeek&) = delete;
  FollowSeek& operator=(const FollowSeek&) = delete;

  void mark(std::uint64_t now_us) noexcept;                           // the next span begins; one thread
  void nearby(std::span<const Near> now_near);                        // the stepping thread's
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;        // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] FollowFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The tape (lodestar.hpp's TapeFound; the twenty-ninth round). About ten times a second, from the first mark to a
// little after the last, one look: every target is copied, its text taken out, and the fields that changed since its
// last look written to the tape with their values. Targets: the roots the round names (a static's object, a stretch
// further into one, the main player's object, its parts), and, behind a root, what the pointers it holds lead to,
// `depth` steps deep, made as they are met, each root with a share. Read-only; the stepping thread's guarded copies.
//
// The tape, little-endian. A head: the eight bytes "ENTAPE\0\1", then u32 schema (1), u32 the head's size, u64 the
// image's base, u64 its size, u32 the count of roots, and for each root eight u32: kind, id, rva, part, offset, span,
// depth, share. Then records, each a u8 type and its payload:
//   1 look     u32 ms on the tape's clock (from the first mark, or from its first look where that came before), u8 the
//              marks passed
//   2 mark     u32 ms, u8 the marks passed with it
//   3 target   u16 the new target, u16 its parent, u16 the word of the parent that points to it
//   4 at       u16 target, u64 address (0: none), u32 bytes read, u16 the target already read at that address this
//              look (0xFFFF: none). A new address clears the target: its fields are zero until changes say otherwise.
//   5 changes  u16 target, u16 n, then n of: u16 the field (a word of four bytes), u32 its new value
//   6 runs     u16 target, u16 n, then n of: u16 offset, u16 length, u8 kind (0 ASCII, bytes; 1 UTF-16, units;
//              2 UTF-16 of the far-eastern and the other scripts that start a run of their own), each from zero
//              to zero. All of the target's runs at this look, written when they change.
//   7 near     u8 n, then n of: u64 handle, u64 address, u32 entity id, u32 NPC param id
//   8 summons  u8 flags (1 the list read, 2 a character at its start), u32 the two counts, u8 n, then n of u64: the
//              listed characters' handles, as EldenNet's reader read them through the layout
//   9 noise    u16 target, u16 field: it changed kNoise times, or at nearly every look, and is no longer written
//  10 restless u16 target: its address changed kRestless times, or at nearly every look; only its address is
//              written from here, and after kNoise changes not even that
//  11 end      u32 ms, u8 why (0 the round's end, 1 the tape is full)
//  12 took     u32 what the look before it took, in millionths of a second of the reader's thread
//  13 still    u16 target, u16 field: a field that is noise did not change in the last kStill readings of its
//              target
//  14 stirs    u16 target, u16 field: a field that was still changed again at this look. No value with either; a
//              field tells kMaxTurns of them (Engine, 2026-12-06: a field that ticks only while a talk is open
//              then still shows when the talk began and ended)
//  15 lean     (nothing) from this look on only the core roots and what stands behind them are followed: three
//              quarters of the tape are written. The other targets keep what they held.
//  16 read     u16 n, then n of u16: the targets read at this look, in order. A look reads the core roots at
//              every look and the others in turn, as its time allows; a target not named was not looked at, and
//              one named with no other record was what it had been.
// No text, no name and no account id is on the tape: lengths and places of text only (the owner's words of
// 2026-12-06; Engine's ruling of the same day for the account id).
class TapeSeek {
 public:
  // kLateReserve of the targets are kept for what was not there at first.
  static constexpr std::size_t kMaxRoots = 512, kMaxTargets = 16384, kLateReserve = 4096, kMaxParts = 32,
                               kMaxNear = 128, kMaxListed = 8, kMaxName = 32, kMaxRuns = 256, kNearSlots = 4,
                               kNearFirst = 2, kHandSlot = kNearSlots, kSlots = kNearSlots + 1;
  static constexpr float kNamedWithin = 100.0f;  // metres
  static constexpr std::uint32_t kSpans = 16, kMaxSpan = 0x4000, kLeastSpan = 0x40, kChildSpan = 0x800, kNoise = 200,
                                 kRestless = 40, kPutOffAfter = 3, kPutOffLooks = 50, kSchema = 2;
  // The thirtieth round's (Engine's ruling K81, WHY§1146). A word that the text rule would take out is spared where
  // it is a pointer: its upper 16 bits zero, the address it holds a multiple of 8, in the game's image or in a
  // region (the 4 GiB an address lies in) where the tape has read a root or a followed object, and read by the tape
  // (the image through the tape's own reading of it; elsewhere 8 bytes there, remembered by page for kPageLooks
  // looks, kSpareProbes such readings a look at most; a page a target was read on needs none). Where a region's
  // number itself reads as text (it is the address's third UTF-16 unit; Engine's K82), a word is spared only where
  // the tape's records hold a target on the page it points into. kHotAlways: a root read
  // whole, with all behind it, at every look of every span. A look pays for the readings in turn kLeastRing at least.
  // kHotSelf: a root read at every look, and what stands behind it in turn (a bit beyond the last span).
  static constexpr std::uint32_t kPageLooks = 128, kSpareProbes = 32, kSpareTries = 4, kHotAlways = 0xFFFF,
                                 kHotSelf = 1u << kSpans,
                                 kLeastRing = 8, kGuardEvery = 256;
  static constexpr std::uint64_t kGuard = 0x9D5A'C3E1'7B24'F086ull;
  // A field's heat: up by kHeatUp at a change, down by one at a look without; at kHot it is noise (24 changes on
  // end, or two changes in every three looks for a while). A target's address likewise, by kMoveUp to kMoveHot.
  static constexpr std::uint32_t kHeatUp = 4, kHot = 96, kMoveUp = 8, kMoveHot = 64;
  // A field that is noise is still after kStill looks on end without a change; kAtRest marks it told.
  static constexpr std::uint32_t kStill = 5, kAtRest = 255, kMaxTurns = 200;
  // A noise field of a target read at every look: its value is written at every kSampleEvery-th look in which it
  // changed (by the look's number and the field's, so that the fields take turns), and when it comes to rest.
  static constexpr std::uint32_t kSampleEvery = 10;
  // A root's share is for what its targets' pointers lead to at their first whole reading (kEarly marks such a
  // word); what a pointer leads to later, and all that stands behind it, has a share of the same size of its own.
  // A word whose address was refused kGivenUp times is given up; kNever marks a word that the first share could
  // not take. A root of kCoreShare or more, and the stretch, are followed to the tape's end; the others rest once
  // three quarters of the tape are written.
  static constexpr std::uint32_t kGivenUp = 120, kEarly = 0x80, kNever = 0xFF, kCoreShare = 512, kNoEpoch = 0;
  // The pace: a look reads the core roots and the stretch whatever they cost, and of the other targets, in turn,
  // as many as kLookUs pays for at what a reading cost in the last looks (kReadUs before any is measured; never
  // fewer than kLeastTurn). Two rings take turns of their own: what stands behind a core root has three quarters
  // of a look's readings, the other roots and what stands behind them a quarter, and what one ring cannot use the
  // other has.
  static constexpr std::uint32_t kLookUs = 80'000, kReadUs = 500, kLeastTurn = 32, kNoPass = 0xFFFF'FFFFu;
  // The account id that the platform gives a player: eight bytes whose upper half is this. Taken out like the name.
  static constexpr std::uint32_t kAccountPrefix = 0x01100001u, kLeastAccount = 0x10000u;
  static constexpr std::size_t kMaxAccounts = 4;
  static constexpr std::uint64_t kEveryUs = 100'000, kAfterLastUs = 2'000'000, kMaxBytes = 512ull << 20;
  static constexpr std::size_t kHeldBytes = std::size_t{128} << 20;  // held in memory before the first hand-over
  // kBehind: what the pointer at `offset` in the static's object leads to. kNearOne: the character in the near
  // slot `part` (the nearest characters the round told of, each kept in its slot while it stays among the nearer);
  // kNearPart: that character's part at the place `offset` (in words) of its holder of parts. kPartBehind: what
  // the pointer at `offset` in the main player's part `part` leads to.
  // The thirty-first round's: the slot kHandSlot, after the near slots, is the character at hand (Options::hand_rva):
  // the one a talk is offered with, held through the talk. kNearOne and kNearPart name it by `part` as any slot.
  enum : std::uint32_t {
    kStatic = 0, kPlayer = 1, kPart = 2, kStretch = 3, kBehind = 4, kNearOne = 5, kNearPart = 6, kPartBehind = 7,
  };
  static constexpr std::uint32_t kPartsEvery = 16;  // a near slot's holder of parts is read again after so many looks
  enum : std::uint8_t {
    kLook = 1, kMark = 2, kTarget = 3, kAt = 4, kChanges = 5, kRuns = 6, kNear = 7, kSummons = 8, kNoisy = 9,
    kRestlessNow = 10, kEnd = 11, kTook = 12, kStillNow = 13, kStirs = 14, kLean = 15, kRead = 16,
    kArena = 17,   // u16: a region's number (address >> 32), told when the tape first reads a target in it
    kKeep = 18,    // u16 root, u16 offset, u16 size: a field the layout names as a number or a pointer; at the start
    kSpared = 19,  // u16 target, u16 n, n * u16 word: the words spared as pointers, whenever the set changes
  };

  struct Root {
    std::uint32_t kind = kStatic;
    std::uint32_t id = 0;        // the catalogue's number, where the static has one
    std::uint32_t rva = 0;       // kStatic, kStretch: the static
    std::uint32_t part = 0;      // kPart: the part's place in the holder, in words
    std::uint32_t offset = 0;    // kStretch: where in the static's object the stretch begins
    std::uint32_t span = 0x1000; // bytes copied, a multiple of 8 up to kMaxSpan; less where memory ends sooner
    std::uint32_t depth = 0;     // steps of pointers followed behind it
    std::uint32_t share = 0;     // targets that may be made behind it
    std::uint32_t hot = 0;       // by span, a bit each: it and all behind it are read at every look of that span
  };
  struct Near {
    std::uint64_t handle = 0, at = 0;
    std::uint32_t entity = 0, param = 0;
    float distance = -1.0f;      // the near list's (negative: none)
    std::uint8_t flags = 0;      // 1: on screen; 2: dead; 4: summoned, and seated before the others (package 57); 8: the near list
                                   // leaves it out; 16: the job names its row, and it is seated first within kNamedWithin
    friend bool operator==(const Near&, const Near&) = default;
  };
  struct Keep {
    std::uint32_t root = 0, offset = 0, size = 0;  // a field of a root's own bytes
  };
  struct Summons {
    bool list = false, head = false;
    std::uint32_t groups = 0, count = 0;
    std::array<std::uint64_t, kMaxListed> handles{};
    std::uint32_t listed = 0;
  };
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0, image_size = 0;
    std::uint32_t manager_slot = 0;       // the characters manager's static
    std::uint32_t main_player_word = 0;   // in the manager's object
    std::uint32_t parts_at = 0;           // in a character: the holder of its parts (0: no part is copied)
    // The character's name, read each look to be taken out of every copy: the save data's static, the word of its
    // object that points to the sheet, and the name's place and most units there.
    std::uint32_t save_slot = 0, sheet_word = 0, name_at = 0, name_units = 16;
    std::vector<Root> roots;              // kMaxRoots at most
    std::uint32_t first_span = 1;         // looks are taken from this span on
    std::uint32_t last_span = 1;          //   to kAfterLastUs after the mark that begins this one
    std::uint32_t hot_span = 0xFFFF;      // from this span on, all behind a stretch is read at every look
    std::uint64_t hold_us = 0;            // nothing is handed over before this long after the first look, and
                                          //   before the main player's object was read (0: the first passes only)
    std::uint64_t max_bytes = kMaxBytes;  // the tape's size
    std::uint64_t every_us = kEveryUs;    // a look this long after the last one began, at the soonest
    std::uint32_t look_us = kLookUs;      // what a look may cost
    bool pay_always = false;              // the readings made at every look are paid from look_us too
    std::vector<Keep> keep;               // the fields that the layout names as numbers or pointers (ruling b, ii)
    bool spare_pointers = false;          // ruling b, i
    // The character at hand (the thirty-first round; WHY§1157): the pointer at `hand_offset` in the object of the
    // static `hand_rva` leads to the character the game offers a talk with, and reads zero during the talk. The
    // slot kHandSlot is that character, kept while the pointer reads zero, until it leads to another or the
    // character's own memory is refused. 0: no such slot.
    std::uint32_t hand_rva = 0, hand_offset = 0;
    // Roots to compare over each span (a job file's `changed`; TapeFound::moved, in this order): whether what the
    // root read at the span's last look differs from what it read at its first, its noise fields apart. For
    // `late_ms` (by the mark that ends the span) after that mark the span's question stays open: a step whose press
    // came a little early is then still answered by what follows it.
    std::vector<std::uint32_t> compare;
    std::array<std::uint32_t, kSpans> late_ms{};
    // The caller's clock, for what the copies and the text rule cost (null: not measured).
    std::uint64_t (*clock)(void*) = nullptr;
    void* clock_self = nullptr;
  };
  explicit TapeSeek(Options options);
  ~TapeSeek();
  TapeSeek(const TapeSeek&) = delete;
  TapeSeek& operator=(const TapeSeek&) = delete;

  void mark(std::uint64_t now_us) noexcept;                           // the next span begins; one thread
  void nearby(std::span<const Near> now_near);                        // the stepping thread's
  void summons(const Summons& now);                                   // the stepping thread's
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;        // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  void took(std::uint64_t us) noexcept;                               // what the step just made took, by the caller's clock
  [[nodiscard]] TapeFound found() const;
  // What the tape gained since the last call, the head first: any thread, one at a time. Empty: nothing new.
  [[nodiscard]] std::vector<std::byte> drain();

  // The text of a copy taken out, in place: runs zeroed and listed (kMaxRuns at most; the rest zeroed and counted
  // in `more`), and every stretch equal to `name` zeroed. A run is text: UTF-16 of three units or more with a
  // letter, ASCII of six bytes or more with three letters, either with eight digits on end, or four units or more
  // of the far-eastern ranges or of Hebrew, Arabic, Devanagari or Thai. A run, once found, goes whole (fail closed
  // on a script the rule does not know; Engine's K36): from the unit after the zero unit before it to the zero
  // unit that ends it (ASCII: by single zero bytes), and that whole stretch is its length. Before all that the
  // account id: every eight bytes whose upper half is
  // kAccountPrefix are zeroed, their lower half is learned into `accounts` (kMaxAccounts at most, each at least
  // kLeastAccount), and every four bytes equal to a learned one are zeroed. The tape's own rule, and its checker's.
  struct Accounts {
    std::array<std::uint32_t, kMaxAccounts> low{};
    std::size_t n = 0;
  };
  struct Run {
    std::uint16_t offset = 0, length = 0;
    std::uint8_t kind = 0;
    friend bool operator==(const Run&, const Run&) = default;
  };
  struct Scrubbed {
    std::uint32_t wide = 0, narrow = 0, name = 0, more = 0, account = 0, account_low = 0;
  };
  // What the rule leaves alone (Engine's ruling K81): the named fields, whole, and of the words that the rule would
  // take out those that `pointer` says are pointers (asked only of a word whose upper 16 bits are zero and whose
  // value is a multiple of 8). The name and the account id are taken out first, of these too. `words` are the
  // words spared, rising; `waits` says that a word could not be asked about in this look. The rest is the caller's
  // room for the rule's work.
  struct Spare {
    std::span<const Keep> fields;
    bool (*pointer)(void* self, std::uint64_t value) = nullptr;
    void* self = nullptr;
    std::vector<std::uint16_t> words;
    bool waits = false;
    std::vector<std::byte> base, work;
    std::vector<std::uint8_t> state;
  };
  static Scrubbed scrub(std::span<std::byte> bytes, std::span<const char16_t> name, std::vector<Run>& runs,
                        Accounts* accounts = nullptr, Spare* spare = nullptr);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The search for where some near characters are listed (lodestar.hpp's HandleFound; the twenty-fifth round). The
// round hands it the handles and the addresses of the near characters whose type is not the commonest; while it
// holds any, it copies the characters manager's object and, one a step, the objects that one points to, and notes
// where one of those numbers stands.
class HandleSeek {
 public:
  static constexpr std::size_t kMaxWanted = 8, kMaxPointers = 48, kMaxCandidates = 48;
  static constexpr std::uint32_t kSpans = 16, kOwnSpan = 0x1000, kInnerSpan = 0x400;
  static constexpr std::uint64_t kEveryUs = 2'000'000;
  struct Wanted {
    std::uint64_t handle = 0;
    std::uint64_t at = 0;
  };
  struct Options {
    const ByteSource* image = nullptr;
    std::uint32_t manager_slot = 0;  // the characters manager's static
  };
  explicit HandleSeek(Options options);
  ~HandleSeek();
  HandleSeek(const HandleSeek&) = delete;
  HandleSeek& operator=(const HandleSeek&) = delete;

  void mark() noexcept;                                           // any thread
  void wanted(std::span<const Wanted> now_near);                  // the stepping thread's; empty: none is near
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;    // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] HandleFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The watch of small numbers (lodestar.hpp's SmallFound; plan 21). Every kEveryUs one copy of each object's first
// bytes; of each 32-bit word only what reads below kSmall or all ones is kept. Everything is allocated when it is
// made; every read is the guarded reader's.
class SmallWatch {
 public:
  static constexpr std::size_t kMaxObjects = 4, kMaxEvents = 4096;
  static constexpr std::uint32_t kSpan = 0x1000, kSmall = 32, kSpans = 16, kWordEvents = 64;
  static constexpr std::uint64_t kEveryUs = 100'000;
  struct Object {
    std::uint32_t rva = 0;       // the static
    std::uint32_t span = kSpan;  // bytes of its object, a multiple of 8 up to kSpan
  };
  struct Options {
    const ByteSource* image = nullptr;
    std::vector<Object> objects;  // kMaxObjects at most
  };
  explicit SmallWatch(Options options);
  ~SmallWatch();
  SmallWatch(const SmallWatch&) = delete;
  SmallWatch& operator=(const SmallWatch&) = delete;

  void mark() noexcept;  // the next span begins; any thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] SmallFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The points that move with a body (lodestar.hpp's PointsFound; the head's job, Engine's K915). For the main player and
// the characters nearest, one after another, a walk from the character's object through its pointers, `kDepth` steps
// deep at most: of each object it copies, only the places are kept where three numbers are a point within a body's
// reach of the character's feet, or a joint's place in the body's own axes (then with the joint's turn beside it, as
// a quaternion or as the rows of a matrix). From then on about ten times a second each of those places is read again
// and written when it has moved. It decides nothing: which of the points is the head is told afterwards, by how each
// moved as the player sat, stood, crouched and jumped, and by the same way on others.
//
// Nothing can be written but this: numbers of steps and offsets, a shape's number, millimetres from the feet (or in
// the body's axes), the character's place, its turn and its animation's number, its kind and its entity number. No byte
// of an object goes to the file as it stands, so no text can. The save data's object and the character's sheet are not
// entered, nor any other character's object. Read-only, through the guarded reader.
//
// A walk ends by its time at the latest, with what it has found by then, the nearest objects first. Round 54 had none:
// the player's never ended (its table of addresses clogged near its cap), and everybody else waited behind it. Those
// who can speak are walked before the others near.
//
// The file (lodestar-points.bin), little-endian. A head: the eight bytes "ENPTS\0\0\1", u32 schema (1), u32 the head's
// size (16). Then records, each a u8 type and its payload:
//   1 look     u32 ms since the first look, u8 the marks passed
//   2 subject  u8 subject, u8 slot (0 the player), u32 kind, u32 entity number
//   3 node     u8 subject, u32 node, u32 parent node, u16 the parent's word (of eight bytes) that leads to it, u8 the steps
//              from the body. Node 0 is the body and has no record. A node may come again with another parent.
//   4 points   u8 subject, u32 node, u16 n, then n of: u16 the offset / 4, u8 shape (kWorld and one of the forms).
//              A subject's points are numbered from 0 in the order they come.
//   5 pose     u8 subject, 3 f32 the feet, 4 f32 the turn (zero: not read), i32 the animation's number (-1: not read)
//   6 moves    u8 subject, u16 n, then n of: u16 the point, 3 i16 its place in millimetres (kGone in all: no number)
//   7 broken   u8 subject, u32 node, u32 parent, u16 word: that word leads elsewhere now
//   8 walked   u8 subject, u32 objects, u32 refused, u8 1 whole, 0 its room for objects was full or 2 its time was up,
//              u32 points beyond the cap
//   9 slot     u8 slot, u8 the subject in it (0xFF: none), whenever it changes
//  10 also     u8 subject, u16 the point, u32 node, u16 the offset / 4: the same point from the object that begins next
//              before the one it is told of. Whose a point is, is a guess by nearness: a copy does not tell where an
//              object ends.
class PointsSeek {
 public:
  // Objects a walk reads at most: from the player's body, and from another's.
  static constexpr std::size_t kMaxObjects = std::size_t{1} << 19, kMaxObjectsNear = std::size_t{1} << 18;
  static constexpr std::size_t kSlots = 5, kMaxSubjects = 24, kMaxPoints = 16384,
                               kMaxBytes = std::size_t{384} << 20, kMaxNear = 128, kMaxClasses = 32, kMaxOthers = 3;
  static constexpr std::uint32_t kDepth = 6, kSpan = 0x1000, kMaxSpan = 0x4000, kLeastSpan = 0x40, kStepMm = 3,
                                 kStillLooks = 5, kStepObjects = 4096, kLinkChecks = 256, kFromDepth = 4;
  static constexpr std::uint64_t kEveryUs = 100'000;
  // The kinds of those who can speak begin here (rounds 41 to 54), but for a few great ones, who are known by the talk
  // the game offers with them (the war counsellor's kind is 46040220).
  static constexpr std::uint32_t kPeople = 500'000'000;
  // How often a walk that found next to nothing is made again (Options::few_points), and how long after.
  static constexpr std::uint32_t kMostWalks = 5;
  static constexpr std::uint64_t kAgainUs = 1'500'000;
  static constexpr float kReach = 1.0f, kLowest = 0.25f, kHighest = 2.6f, kNearTo = 8.0f, kLeaveAt = 14.0f;
  static constexpr float kWideReach = 4.0f, kWideHighest = 8.0f;
  static constexpr std::int16_t kGone = 32767;
  // A point's shape: the space it is in, and what stands beside it.
  enum : std::uint8_t {
    kPlain = 0,   // three numbers alone (in the world only)
    kTurnAfter = 1, kTurnBefore = 2,  // a quaternion in the four numbers after its four, or before
    kRows = 3,    // the last row of four of a matrix whose first three are a turn, of any one scale
    kColumn = 4,  // the last column of three rows of four; its three numbers stand 16 bytes apart (see only_word)
    kWorld = 8,   // in the world; without it in the body's own axes
  };
  struct Near {
    std::uint64_t handle = 0, at = 0;
    std::uint32_t entity = 0, param = 0;
    float distance = -1.0f;  // below zero: the one at hand, whom the game offers a talk with
    bool dead = false;
  };
  static constexpr std::uint32_t kNotRead = 0xFFFF'FFFFu;
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0, image_size = 0;
    std::uint32_t manager_slot = 0, main_player_word = 0;  // the characters manager's static; in its object
    std::uint32_t parts_at = 0;                            // in a character: the holder of its parts
    std::uint32_t motion_at = 0, pos_at = 0, turn_at = kNotRead;  // in the holder; in that part
    std::uint32_t animation_at = 0, number_at = kNotRead;         // likewise
    std::uint32_t save_slot = 0, sheet_word = 0;           // what is not entered: the save data's object, and the sheet
    std::uint32_t walk_us = 140'000, follow_us = 40'000;   // what a look may take for each, by `clock` (an animal's walk: the latter)
    std::uint64_t walk_most_us = 25'000'000, near_most_us = 15'000'000;  // a walk ends after this, the player's and another's
    std::size_t objects = kMaxObjects, objects_near = kMaxObjectsNear;   // and at this many objects met
    // Of the body's own pointers a walk enters this one alone, and goes kFromDepth steps deep. For a road whose first
    // step is known (round 55's to the bones): a walk of everything has more points three steps deep than it can keep.
    // There a joint that a person's proportions stretch is kept too (kColumn), which elsewhere could be anything.
    std::uint32_t only_word = kNotRead;
    // The kinds whose points are looked for, where a job names them: nobody else but the player takes a place, and the
    // player's body is told by its pose alone. Round 66 passed kMaxSubjects bodies, beasts for the most part, before it
    // came to the second of the three it was made for.
    std::vector<std::uint32_t> only_kinds;
    // A walk with fewer points than this, whose body is still there, is made again after a while: a body is seen before
    // what draws it is made (round 66: one object, and no way to a joint).
    std::size_t few_points = 16;
    // How far from the feet a place may lie, aside and above. A troll who sits has his head beyond a person's bounds,
    // and the narrow road above has room for the wider ones (kWide...).
    float reach = kReach, highest = kHighest;
    std::uint64_t (*clock)(void*) = nullptr;               // null: by kStepObjects a look, and every kept object
    void* clock_self = nullptr;
  };
  explicit PointsSeek(Options options);
  ~PointsSeek();
  PointsSeek(const PointsSeek&) = delete;
  PointsSeek& operator=(const PointsSeek&) = delete;

  void mark() noexcept;                                         // the next span begins; any thread
  void nearby(std::span<const Near> now_near);                  // the stepping thread's
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  // Whether the last step followed points of the player's body, and of somebody near who can speak; the stepping thread's.
  struct Held {
    bool player = false, talker = false;
  };
  [[nodiscard]] Held held() const noexcept;
  [[nodiscard]] PointsFound found() const;
  [[nodiscard]] std::vector<std::byte> drain();  // what the file gained since the last call; any thread, one at a time

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The numbers that turn with the view (lodestar.hpp's TurnsFound; the compass, the owner's O280; Engine's K1214). The
// HUD's object holds the compass's heading; what draws it hangs somewhere behind the HUD's and the menus' pointers. The
// search goes through the objects there, breadth first, and keeps what is another in each of three directions of the view
// and is back at its first value when the view is back. It begins with the tester's first press, once they stand where
// they will stay; from then on it goes by the heading it reads itself, never by a press:
//   1 the objects met are copied once and again while the view stands still: what differs already then is left out;
//   2 and 3 the view stands still 45 degrees away at least, twice: what differs each time goes on;
//   4 the view is back within kBack degrees: what is as near its first value as the view is to its first direction;
//   5 those numbers are followed ten times a second, with the heading, until the round ends (reached at 300 degrees).
// A pass during which the view moves is begun anew; and all of it, where another HUD's object stands (after a loading)
// before its fourth stage. After that the numbers are let go.
//
// What holds such a number is told too (Engine's K1215): of the objects on the way to one, the numbers in their first
// 512 bytes that could be a place, once, in whole twentieths.
//
// What is told of the game's memory is these numbers and the ways to them, no other byte; so no text can be. The save
// data's object and the character's sheet are not entered. What a static of the image points to (the world, the
// characters, the stores) is entered last, if there is room: from there everything can be reached. Read-only, through
// the guarded reader, on the reader's thread, each look within its share of time. The caps on steps, objects and bytes
// are told when they are met.
//
// THE MARKER OF A LIST (Options::marker; the owner's floating choices, Engine's K1321): the same search, led by the
// tester's presses in place of the view. A person's list or question stands open behind the menus' pointer; after four
// presses in a row its marker stands still on lines the job names, as 1, 2, 3 and 1 again. The heading is then the line.
// The passes keep every number that changed with the first move of it, and the fourth judges them (judge_lines): what goes by one a
// line and is below 32; what goes by one step a line, a place in the picture; what is one thing on one of the lines and
// another on the rest; a pointer that goes by one step a line. A press that comes before its line's pass was done ends
// the search (TurnsFound's `missed`): what it held would be another line's. What is left is followed by its way from the
// root, at every look, for a window that closes is made anew when it opens again; so moving past the ends shows whether
// the list goes round. And the objects on those ways tell the small numbers in them that change (record 9): one of them
// may say whether the window is seen. At its first look, and whenever it is back, such an object tells its small numbers
// that stand still too, and how far apart two pointers side by side lead (record 10): the number of a list's entries
// stands still while the list is up (Engine's K1348). Of a pointer only how far it moved is told, never where it stands;
// of the other numbers none that could be letters.
//
// THE ENTRIES' OWN NUMBERS (Options::keys; the thing that is lit in a shop: Engine Support's ESL34, Engine's K1484): the same
// search keeps whole numbers from kLeastKey on too, where each of the lines has a number of its own and the line that came
// twice the same one both times. What a row of a table or a thing may be numbered is let through and nothing else (key_of):
// no two letters side by side, no letters with a text's end behind them, no fraction; and no half of an address: where the
// eight bytes that hold it lead into memory of the process it is left out (leads). kMaxKeys places at most, those nearest the
// root, and kMaxKeysOne of one object, so that a table beside the list doesn't fill the room. The file tells each such number
// once, in the order they are met (record 13); in the numbers' own records stands which of them it is, from 1, nought where
// nothing stands there, and -1 for all ones. Two letters of one byte each with noughts behind them may be a number too, and
// are let through only where another line has a number below 65,536 at the same place that is none (Engine's K1491).
//
// WHERE THE WALK BEGINS (Options::way; rounds 73 and 74: what hangs behind the menus' whole object filled the room before
// the shop's page was done). The pointers from the root to one window: its own objects come first and may take all the
// room, and what the statics point to has what they leave. The search waits until the window is there.
//
// A SHOP'S ROWS (Options::shops; Engine's K1491): the numbers of the goods that stand still, as a page's own list of them
// would. The caller hands over the rows of the game's table of shops once (rows(), each row's number and the thing it
// sells, by wants_rows()). While the first copy is made, every four bytes of the window's own objects that are one of
// those numbers are noted. At the end the merchant is told by them: the kRunSpan numbers in a row that hold most of the
// rows met, if they are kLeastRows at least and twice those of any stretch beside them (record 14). Of the noted places
// only those are told that hold a row of this merchant or a thing that such a row sells, that read the same at the end by
// their way from the root, and that are no half of an address; they share the room of kMaxKeys with the lit entry's own,
// after those, and are followed like them.
//
// THE PLAYER'S OWN THINGS (Options::own, in place of a shop's rows; a page that sells them: Engine's K1497, Quarry's QY394).
// The caller hands over what the player carries, as ErBackend::bag_look reads it, once a second (carried(), by wants_bag()).
// A thing is known there by three things: its handle, which no other has; its own number, which two alike have both; and
// its row in the list. So the search lets handles through beside the other numbers, where they equal one the list has or
// had, and no other number with its highest bit set; and tells two forms of a row: a whole number that is a row in use on
// each of the lines (kRow), and a pointer to a row's first byte (kRowAt), told by the row and never by where it leads. What
// stands still is noted as a shop's is, by handle, number or pointer; there is no merchant to tell, so every row counts.
// The list itself is not walked: it would be met a row at a time. The file tells it whole at first, and then what changed.
//
// A PLACE ON THE SCREEN (Options::place; the compass's own, which round 65 told and whose holder it did not find; Engine's
// K1367): the walk alone, with room for four times as many objects and no turning. In every object met it looks for the
// two numbers within kPlaceApart bytes of each other, in either order: in pixels and in twentieths, as single and as
// double fractions, and in twentieths as whole numbers. Of an object that holds them it tells the way to it, where in it
// they stand, and the numbers in its first 512 bytes that could be a place: kMaxPlaces such objects at most, those
// nearest the root. The numbers are told once more kPlaceAfterUs after each later press, while the object is still what it
// was (its first word), so that what the compass's switch changes in it shows. Of every other object counts alone.
//
// A SWITCH AFTERWARDS (Options::after; rounds 69 and 70: the compass's own switch can't be held, for the game sets it in
// every frame, so what draws the compass is looked for). Once the view's search has come to its fifth stage, the same
// objects are gone through a second time, led by four presses: the game's HUD is shown, away, shown and away again, the
// lines 1, 2, 1 and 2. What is one thing whenever it is shown and another whenever it is away goes on (judge_switch): one
// bit of a byte, a small number, a fraction, a pointer that is there or not. The numbers in the objects the first search
// told of come first. Then they are followed as a marker's are, through whatever else puts the compass away. Its stages
// are 6 to 10. A press before its line's pass was done, or another HUD's object, ends it (`missed`).
//
// The file (lodestar-turns.bin), little-endian. A head: the eight bytes "ENTRN\0\0\1", u32 schema (1; 2: a marker's,
// whose headings are lines; 3: a place's; 4: the view's with a switch afterwards; 5: a marker's with the entries' own numbers;
// 6: and with a shop's rows; 7: and with the player's own things), u32 the head's size (16). Then records, each a u8 type
// and its payload:
//   1 look     u32 ms since the first look, u8 the marks passed, u8 the stage reached, f32 the heading (-1: not read)
//   2 pass     u8 which (1 the second copy of the first direction, to 4), f32 the heading, u32 objects read, u32 refused,
//              u32 numbers that go on, u32 beyond the room for them, u32 objects that have moved
//   3 node     u32 node, u32 parent, u16 the parent's word (of eight bytes) that leads to it, u8 the steps from the root.
//              A node may come again with another parent. Parent 0xFFFFFFFF: a part of a root's own object, which is read
//              in parts of kKeep bytes; the word is then the root's place among the roots and twice the part's number.
//   4 number   u32 node, u16 its offset, u8 form (kF32...), u8 1 where the object is found by its way at every look, then
//              4 f32: its values in the directions. Numbers are counted from 0 in the order they come.
//   5 heading  f32, once more within a look
//   6 moves    u16 n, then n of: u16 the number, f32 its value now (kGone: it did not read, or is none any more)
//   8 still    u32 node, u16 n, then n of: u16 the offset, u8 form (kF32 or kF64), i32 the number in twentieths
//   7 also     u16 the number, u32 node, u16 its offset: the same number from the object that begins next before
//   9 stirs    u32 node, u16 n, then n of: u16 the offset, u8 kind (Stir), u32 value (0 where the kind has none). A word
//              of an object on the way that changed; when it does so first, what it read before comes ahead of it. Node
//              0xFFFFFFFF with n 0, once: half of the file's room is used, and no more of these are told. The rest is
//              the followed numbers'.
//  10 stands   u32 node, u16 n, then n of: u16 the offset, u8 kind (Stand), u32 value: an object on the way as it was first
//              seen, or as it came back; kMostStands of them at most, the first in it.
//  11 place    u32 node, u16 the first number's offset in it, u16 the second's, u8 form (kF32, kF64 or kI32), u8 unit
//              (0 pixels, 1 twentieths from the picture's middle; 2 and 3 the same from its top left; 4 and 5 from the
//              middle of its upper edge; 6, 7 and 8 those three in pixels at twice the size)
//  12 again    nothing: the switch's search begins. What follows is as in a marker's file, and the numbers are counted
//              from 0 anew; a number's form may be kBit (the bit's number and one, less than nought while it is clear)
//              or kThere (1 a pointer is there, 0 none)
//  13 key      u16 which (from 1, one after another), u32 an entry's own number. Which 0: how many more places held such
//              numbers than are told.
//  14 shop     u32 the first and u32 the last row met of the merchant's (0: none was told from the rest), u16 how many of
//              his rows were met, u16 how many of the best stretch beside them, u32 the rows of the table (0: it was not
//              read), u32 the places noted. Of the player's own things: 0, 0, how many of them were met, 0, how many rows
//              the list had, and the places
//  15 bag      u32 how many rows the game says are in use, u8 1 the list was read whole and 2 what is worn is known, u16 n,
//              then n of: u16 the row, u32 the handle, u32 the thing's number with its kind, u32 how many, u8 1 worn. All of
//              them at first, then those that changed (handle, number and how many 0: the row is free again)
class TurnSeek {
 public:
  static constexpr std::size_t kMaxObjects = std::size_t{1} << 18, kMaxKept = std::size_t{256} << 20,
                               kMaxEntries = std::size_t{1} << 20, kMaxFollowed = 8192, kRoots = 2,
                               kMaxBytes = std::size_t{64} << 20, kMaxStatics = std::size_t{1} << 20,
                               kMaxHolders = 4096;
  static constexpr std::uint32_t kDepth = 12, kSpan = 0x1000, kKeep = 0x800, kLeastSpan = 0x40, kHolderSpan = 0x200, kMaxOthers = 3,
                                 kStepReads = 2048, kStillLooks = 8, kNotRead = 0xFFFF'FFFFu;
  static constexpr std::uint32_t kLines = 4, kMostLine = 16, kSmall = 32, kMaxStirs = 200;  // of a marker's search
  static constexpr std::size_t kMaxMarkerHolders = 1024;
  // Of the entries' own numbers: the least (past a letter of two bytes), the places told, those of one object, and the
  // different numbers told.
  static constexpr std::uint32_t kLeastKey = 592, kMaxKeys = 256, kMaxKeysOne = 16, kMaxKeysMet = 1024;
  // Of a shop's rows: the numbers in a row that one merchant's rows lie within, the fewest of them that tell him, the
  // places noted, those of one object that are told, and how long the first copy waits for the table.
  static constexpr std::uint32_t kRunSpan = 100, kLeastRows = 4, kMaxNoted = 1u << 16, kMaxStillOne = 64;
  static constexpr std::uint64_t kRowsWaitUs = 10'000'000, kBagEveryUs = 1'000'000;
  static constexpr std::size_t kMaxPlaces = 64, kMaxObjectsPlace = std::size_t{1} << 20;  // of a place's search, or from tops
  static constexpr std::size_t kMaxKeptTops = std::size_t{512} << 20;
  static constexpr std::uint32_t kPlaceApart = 64;
  static constexpr std::uint64_t kPlaceAfterUs = 2'000'000;
  static constexpr double kLeastStep = 1e-3, kMostStep = 4096, kMostApart = 0x100000;
  static constexpr std::uint64_t kEveryUs = 100'000, kBetweenUs = 2'000'000;  // from the first copy to the second
  static constexpr float kSteady = 0.25f, kApart = 45.0f, kBack = 10.0f, kEnough = 300.0f, kGone = -1e30f;
  static constexpr float kLeast = 1e-3f, kMost = 1e7f;  // a number that could be a place, a turn or a frame's
  static constexpr double kStillLeast = 0.05, kStillMost = 1e5;
  static constexpr std::int32_t kMostWhole = 1'000'000;
  enum Form : std::uint8_t { kF32 = 0, kI32 = 1, kF64 = 2, kI16 = 3, kU8 = 4, kPointer = 5,  // the last two: a marker's
                             kBit = 6, kThere = 7,                                          // and a switch's
                             kKey = 8,                                                      // and a list's own numbers
                             kRow = 9, kRowAt = 10 };                                       // and rows of the player's list
  // What a word of an object on the way to a marker reads: four bytes each below kSmall; a share, 0 to 1; neither (it is
  // not told); or its object is gone.
  enum Stir : std::uint8_t { kBytes = 0, kShare = 1, kOther = 2, kNone = 3 };
  // What stands in such an object: four bytes each below kSmall, not all of them nothing; or how many bytes lie between
  // where a pointer leads and where the next one does (what a list's first and last entry leave between them).
  enum Stand : std::uint8_t { kFour = 0, kBetween = 1 };
  static constexpr std::uint32_t kMostStands = 256, kMostBetween = 0x4000;
  // How a walk ended: its room for objects was full, or nothing was left, or its time was up.
  enum How : std::uint32_t { kFull = 0, kWhole = 1, kLate = 2 };
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0, image_size = 0;
    struct Part {
      std::uint32_t rva = 0, size = 0;
    };
    std::vector<Part> data;                        // the image's written parts, where its statics lie
    std::array<std::uint32_t, kRoots> roots{};     // the statics of the HUD's object and of the menus' (0: none)
    std::array<std::uint32_t, kRoots> root_spans{0x10000, 0x4000};  // the bytes of them: the HUD's elements are built in
    std::uint32_t heading_at = 0;                  // in the first
    // A list's marker in place of the view: the first of the presses, from 1 (0: the view), and the line it stands on
    // after that press and after each of the next three. The menus' object is then the first root, and there is no other.
    struct Marker {
      std::uint32_t from = 0;
      std::array<std::uint8_t, 4> at{};
    };
    Marker marker;
    Marker after;  // the switch's four presses after the view's search: from, and the lines 1 and 2 in turn (0: none)
    bool keys = false;  // of a marker's search: the entries' own numbers too (below)
    bool shops = false;  // and with them the numbers that stand still and are a row of the shops' table, or its thing
    bool own = false;    // or, in place of those, what the player carries
    std::array<std::uint32_t, 4> way{};  // the offsets of the pointers from the first root to where the walk begins
    std::uint32_t way_n = 0;             // 0: at the root's own object, all of it
    // Or, in place of a way, pointers of the first root's: the walk begins at what each of them leads to (one that leads
    // nowhere as it begins is left out, and it waits while none does).
    std::array<std::uint32_t, 2> tops{};
    std::uint32_t tops_n = 0;
    std::uint32_t stage_from = 0;  // the stages of the searches before this one, which stage() counts too
    std::array<std::int32_t, 2> place{};  // a place's two numbers, in whole pixels, neither nought (0, 0: the view)
    std::uint32_t save_slot = 0, sheet_word = kNotRead;  // what is not entered: the save data's object, and the sheet
    std::uint64_t lowest = 0x1'0000'0000;          // no object of the game's stands below
    std::uint32_t look_us = 70'000;                // what a look may take, by `clock`
    std::uint64_t walk_most_us = 45'000'000;       // the walk ends after this, with what it has met
    std::size_t objects = kMaxObjects, kept = kMaxKept, bytes = kMaxBytes;  // (bytes: the file's room)
    std::uint64_t (*clock)(void*) = nullptr;       // null: by kStepReads a look
    void* clock_self = nullptr;
  };
  // A row of the shops' table: its number, and what it sells, with the kind in the four highest bits as the game has it.
  struct Row {
    std::uint32_t row = 0, thing = 0;
    friend bool operator==(const Row&, const Row&) = default;
  };
  explicit TurnSeek(Options options);
  ~TurnSeek();
  TurnSeek(const TurnSeek&) = delete;
  TurnSeek& operator=(const TurnSeek&) = delete;

  void mark() noexcept;                                         // the next span begins; any thread
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] bool wants_rows() const noexcept;               // the stepping thread's: until rows() came
  void rows(std::vector<Row> of);                               // the stepping thread's; none: they can't be read
  [[nodiscard]] bool wants_bag(std::uint64_t now_us) const noexcept;  // the stepping thread's: once a second
  void carried(const BagSeen* of, std::uint64_t now_us);              // the stepping thread's; null: not read this time
  [[nodiscard]] std::uint32_t stage() const noexcept;           // stage_from and 0 to 5, as above (a switch's 6 to 10)
  [[nodiscard]] TurnsFound found() const;
  [[nodiscard]] std::vector<std::byte> drain();  // what the file gained since the last call; any thread, one at a time

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The survey of the game's two stores of tables (lodestar.hpp's TablesFound; plan 20, the first focused job;
// Engine's K303). A walker of the probe's own, which shares no code with EldenNet's reader of text and params: it
// assumes no shape and finds one by strict checks of the numbers themselves, so that what it finds is a second
// reading of what the reader reads (WHY§614). Read-only, through the guarded reader; of a string only its length
// is taken, and of a param row's bytes nothing, unless the job asks for the names' search (TablesNames).
class TablesSeek {
 public:
  static constexpr std::size_t kChunk = 0x4000, kTextHead = 0x480, kTextStore = 0x400, kParamStore = 0x4000,
                               kRegionSpan = 0x4000, kMaxLists = 16, kMaxEntries = 4096, kMaxRegions = 16,
                               kSpread = 64, kMaxTableRows = 8192, kRowColumns = 10, kMaxSamples = 8,
                               kMaxSampleRows = 96, kMaxTextKept = 4096, kMaxWanted = 256, kWayPointers = 16;
  static constexpr std::uint32_t kMaxGroups = 1u << 20, kMaxRows = 0x20000, kMaxRowSize = 0x4000, kMaxUnits = 1024,
                                 kLearned = 3, kSearches = 64, kShapeSearches = 4096, kStepCopies = 1024,
                                 kWayBytes = 0x100, kNoPlace = 0xFFFF'FFFFu;
  static constexpr std::uint64_t kPassCopies = 2'000'000, kMaxIdsKept = 4'000'000;
  // The names' search: the job's tables; the sheets read whole, and those looked for at a time; the bytes of a row
  // whose fields are counted; the fields told; the least rows a field must name to be told, and the least different
  // numbers it must have, all but a quarter of its numbers names, to be taken.
  static constexpr std::size_t kMaxRangeRows = 16'384;  // of all the tables asked for by `ranges`
  static constexpr std::size_t kMaxNameTables = 8, kMaxSheets = 8, kSheetsAtOnce = 3, kNameChunks = 2,
                               kMaxFieldsTold = 24, kMaxNameAnswers = 1024, kSheetSteps = 4,
                               kMaxItems = 640;
  static constexpr std::uint32_t kRowBytes = 0x1000, kLeastNamed = 4, kLeastDifferent = 8, kMaxNameIds = 1u << 20;
  static constexpr std::uint32_t kFlagGroups = 32;  // groups of event flags asked for, a step
  static constexpr std::uint32_t kFlagPatience = 1000;  // askings in a row without an answer
  static constexpr std::uint32_t kNoField = 0, kOneField = 1, kTooClose = 2;
  static constexpr std::uint32_t kAKind = 1, kABar = 2, kMarkup = 1, kLineEnd = 2, kLowUnit = 4;
  // A row's state; what a header stores; what a sample is.
  static constexpr std::uint32_t kNull = 0, kTable = 1, kFailed = 2, kUnreadable = 3, kListRow = 4;
  static constexpr std::uint32_t kStoredGroupCount = 1, kStoredStrings = 2, kStoredGroups = 3, kStoredOffsets = 4,
                                 kStoredRows = 5, kStoredData = 6, kStoredListAt = 7, kStoredEntries = 8,
                                 kStoredLength = 9, kStoredType = 10;
  static constexpr std::uint32_t kSampleStore = 1, kSampleHeader = 2, kSampleRows = 3, kSampleWay = 4,
                                 kSampleClasses = 6, kSampleValues = 7;
  struct Options {
    const ByteSource* image = nullptr;
    std::uint64_t image_base = 0, image_size = 0;
    std::uint32_t text_rva = 0, params_rva = 0;  // the two stores' statics (0: none)
    std::vector<std::uint32_t> names;            // the text's entries searched for names (none: no search)
    std::vector<std::uint32_t> ranges;           // the text's entries whose groups' ids are told (none: no table's)
    std::vector<std::uint32_t> sheets;           // the param tables searched, by number in the list (none: no search)
    std::array<std::vector<std::uint32_t>, proto::kItemKinds> items;  // the text's entries of the items' names, by kind
    // The states of the thousand event flags from group * 1000 on, for the sheets' search: 1 read, 0 the game keeps no
    // such group, -1 not now. The stepping thread's.
    std::function<int(const proto::GameThread&, std::uint32_t group, std::span<std::byte, 125> states)> flags;
  };
  explicit TablesSeek(Options options);
  ~TablesSeek();
  TablesSeek(const TablesSeek&) = delete;
  TablesSeek& operator=(const TablesSeek&) = delete;

  void again() noexcept;              // one more pass over both stores; any thread
  void want_text(std::uint32_t id);   // an id to look up in the tables found; the stepping thread's
  void want_param(std::uint32_t id);  // likewise
  // A foe's bar: its own number of a name, looked up among the job's tables and among all, and the kind it stands for.
  void want_bar(std::uint32_t id, std::uint32_t kind);
  // An item to look up in the job's tables of its kind, by its name's number.
  void want_item(proto::ItemKind kind, std::uint32_t name_id);
  // For the sheets' search: a line spoken; and the map and the place in it where the player stood at a press.
  void want_line(std::uint32_t id);
  void want_place(std::uint32_t press, std::uint32_t map, std::array<float, 3> pos);
  [[nodiscard]] bool busy() const noexcept;  // a pass is under way or asked for; the stepping thread's
  void step(const proto::GameThread& gt, GuardedReader& reader, std::uint64_t now_us);
  [[nodiscard]] TablesFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The proof of the talk's words by EldenNet's own reader (a job's `talk_words`; Engine's K934): the sheet of the talk's
// lines and the tables of their texts by the layout's [talk_words], and then every line spoken meanwhile looked up
// once. The words and the numbers stay in memory; WordsFound holds counts.
class WordsProof {
 public:
  WordsProof();
  // The reader's thread, a frame of the world read a moment ago and not before the first press (until then the game may
  // still be filling its tables). `line`: the talk record's, 0 or all ones while none is spoken.
  void look(const proto::GameThread& gt, ErBackend& backend, std::uint32_t line);
  [[nodiscard]] WordsFound found() const;  // any thread

 private:
  static constexpr std::size_t kLines = 256, kTables = 8;
  std::vector<std::uint32_t> lines_;
  std::size_t at_ = 0;  // the lines asked for so far
  bool asked_ = false, ready_ = false;
  mutable std::mutex mutex_;  // the reader's thread only ever tries it
  WordsFound mine_, shared_;
};

}  // namespace en::gal::lodestar
