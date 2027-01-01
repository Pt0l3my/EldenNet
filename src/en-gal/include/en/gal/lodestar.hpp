#pragma once
// Lodestar's finder (proposal 0005 §6.2, §11; O100, O102): what `eldennet-engine lodestar find` runs on an executable
// with the game closed, and its report. It runs the recipes that need no running game and says, in numbers, what they
// found: the image's fingerprint and whether gal/builds.toml knows the build; the accessor's shape (its places, the
// sites accepted and refused, and every static they load, each with the places that load it); the classes the leads
// name, by their run-time type information, with their tables of methods; and the task groups' table.
//
// For as long as the shape is new, it also counts what the withdrawn pattern would have found: the derivation cuts
// that pattern from the executable in memory, as R0 did, and the finder compares the two sets of accepted sites. The
// pattern is never written: the report's vocabulary has no key that can hold a byte, a pattern, text, a name or an
// instruction in any form (report schema 2, kind `lodestar`). It holds whole numbers, booleans, fixed words and the
// leads' own labels.
//
// It reads the file only (O73, O75): nothing here runs the game, opens its memory or knows it.
//
// The in-game round (step L5; proposal 0005 §6.1's `instance_class`, O92) adds two things, both read-only:
// - name_instances: which static holds which manager. For each static the accessor's sites load, the instance it holds
//   as the game runs, that instance's first word read once through the caller's guarded copy, and that word's class by
//   the run-time type information of the image as loaded. A lead names the one static whose class has its name, or its
//   name with Imp. The classes' names stay in memory: the report carries the catalogue's labels and numbers.
// - draft_table: what the round found, as the entries of a build's table (layout.hpp, schema 2), each checked against
//   the image before it is written and each a lead until its review.
// - Trial (lodestar_trial.hpp, in the part that runs in the game): the reader tried on the managers just named. On the
//   thread that will read in v1 (the frame service's own
//   thread, O101), about ten times a second, each manager's slot and its instance's first word are read through the
//   guarded reader, and the slot read again: what was null, what still had its class, what had another, what faulted
//   and what changed between the two reads are counted. It reads sixteen bytes a manager and writes nothing.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "en/gal/builds.hpp"
#include "en/gal/derive.hpp"
#include "en/gal/foes.hpp"
#include "en/gal/ids.hpp"
#include "en/gal/layout.hpp"
#include "en/gal/layout_look.hpp"
#include "en/gal/pe.hpp"
#include "en/gal/recipes.hpp"
#include "en/gal/report.hpp"
#include "en/proto/expected.hpp"

namespace en::gal::lodestar {

inline constexpr std::size_t kMaxStaticsReported = 1024;  // statics written; the count says how many there were
inline constexpr std::size_t kMaxSiteWitnesses = 8;       // places kept per static (layout.hpp's kMaxWitnesses)

struct ImageFound {
  std::array<std::uint16_t, 4> file_version{};
  bool has_version = false;
  std::uint32_t time_date_stamp = 0;
  std::uint32_t size_of_image = 0;
  std::uint64_t file_size = 0;
  std::uint64_t sections = 0;
  std::uint64_t functions = 0;
  bool known_build = false;                // gal/builds.toml's gate passes
  std::optional<GateProblem> gate_problem; // else why not
};

// One static the accessor's accepted sites load: a manager's slot, not yet named (its name is the in-game round's).
struct StaticFound {
  std::uint32_t rva = 0;
  std::uint32_t class_object = 0;
  std::uint32_t sites = 0;
  std::vector<std::uint32_t> witnesses;  // the first places that load it, each the load itself
};

enum class Expect : std::uint8_t { Within, Below, Above };

// Why the shape does not stand at sites the pattern accepts: which step differs, how, and at how many sites.
struct Why {
  std::uint8_t step = 0;
  shape::Differs differs = shape::Differs::Other;
  std::uint64_t count = 0;
};

// Another shape of the accessor (a recipe of the same kind under another id: the compiler does not write every
// accessor the same way), counted beside the accessor's own: where it stands, and which statics it reaches that the
// accessor's own sites do not. Counts and places only.
struct VariantFound {
  std::string label;  // the recipe's id
  std::uint64_t hits = 0;
  std::uint64_t accepted = 0;
  std::array<std::uint64_t, 9> refused{};  // by fd4::Refusal
  Expect expect = Expect::Within;          // the hits against the recipe's expect_matches
  std::uint64_t statics_found = 0;         // distinct statics of its accepted sites
  std::uint64_t known = 0;                 // of those, statics the accessor's own sites load too
  std::uint64_t agreeing = 0;              // of the known, those it gives the same class object
  std::uint64_t shared_class_objects = 0;  // class objects its new statics share with another static, of any shape
  std::vector<StaticFound> statics;        // the statics only it reaches, by offset, the first 64
};

struct AccessorFound {
  bool recipe = false;  // recipes.toml holds an accessor
  std::uint64_t hits = 0;
  std::uint64_t sites = 0;     // the hits kept (all of them, up to the finder's cap)
  std::uint64_t accepted = 0;
  std::array<std::uint64_t, 9> refused{};  // by fd4::Refusal
  Expect expect = Expect::Within;          // the hits against the recipe's expect_matches
  std::uint64_t statics_found = 0;         // distinct statics of the accepted sites
  std::uint64_t class_objects = 0;
  // Each manager has one slot and one class object of its own. A class object that goes with two statics, or a
  // static with two class objects, means a site took something else for the slot: on 2.7.2.0 the withdrawn pattern
  // did so at 4 sites, where the test is of another register than the one just loaded
  // (docs/ops/probes/2026-11-22-l3.md).
  std::uint64_t shared_class_objects = 0;  // class objects the accepted sites pass with more than one static
  std::uint64_t shared_statics = 0;        // statics the accepted sites load with more than one class object
  std::vector<StaticFound> statics;        // by offset, the first kMaxStaticsReported
  std::vector<std::uint32_t> getters;      // distinct, by offset, the first 64
  // The withdrawn pattern, cut again in memory for the comparison and never written.
  bool pattern = false;
  std::uint64_t pattern_hits = 0;
  std::uint64_t pattern_accepted = 0;
  std::uint64_t both = 0;          // accepted sites the two share
  std::uint64_t only_shape = 0;    // accepted by the shape alone
  std::uint64_t only_pattern = 0;  // accepted by the pattern alone
  std::uint64_t pattern_statics = 0;              // distinct statics of the pattern's accepted sites
  std::vector<Why> only_pattern_why;              // for the sites the pattern alone accepts, by step and kind
  std::vector<StaticFound> only_pattern_statics;  // the statics only those sites load, each with those sites
  std::vector<VariantFound> variants;             // the other recipes of the accessor's kind, in the file's order
};

// Every static the naming looks at: the accessor's own, then each variant's new ones (a static two variants reach is
// taken once).
[[nodiscard]] std::vector<StaticFound> all_statics(const AccessorFound& accessor);

struct ClassFound {
  std::string label;  // the lead's
  derive::Status status = derive::Status::Missing;
  std::uint32_t type_descriptor = 0;
  std::uint64_t classes = 0;
  std::vector<std::uint32_t> vtables;  // primary, ascending, the first 64
};

struct TableFound {
  derive::Status status = derive::Status::Missing;
  std::uint32_t rva = 0;
  std::uint32_t entries = 0;
  std::uint32_t stride = 0;
  std::optional<std::uint32_t> name_offset;
  bool wide = false;
  std::uint32_t index = 0;  // the lead's group's place
};

// One manager the leads ask for, under the catalogue's label and number.
struct ManagerFound {
  std::string label;
  std::uint32_t id = 0;
  derive::Status status = derive::Status::Missing;  // derived, ambiguous (two statics of its class) or missing
  std::uint32_t rva = 0;     // its static
  std::uint32_t vtable = 0;  // its instance's table of methods
  std::uint32_t sites = 0;   // the accessor's sites that load the static
  bool imp = false;          // named by the lead's name with Imp
  bool by_base = false;      // named by a class that derives from the lead's class, not by the class itself
  bool by_related = false;   // named by a class whose name holds the lead's (the image has none of its name, with or
                             // without Imp, and none deriving from such): weaker than the others, and marked
  bool variant = false;      // its static is one only a variant of the accessor's shape reaches
  bool by_search = false;    // its static is none of the accessor's: found by the search of the data's slots
  std::uint32_t search_found = 0;  // slots that search found holding an object of its class
  // The search's own numbers, kept from its last run: how often it ran, how many slots it had to look at, how many it
  // looked at, how many pointed at memory it could not read, how many distinct objects the slots found hold (one
  // object behind several slots names the manager: the slots are copies of one address), and the slots themselves.
  std::uint32_t search_runs = 0;
  std::uint32_t search_candidates = 0;
  std::uint32_t search_checked = 0;
  std::uint32_t search_unreadable = 0;
  std::uint32_t search_objects = 0;
  std::vector<std::uint32_t> search_slots;  // by offset, the first 16
  // The code's references to each of those slots, in the same order (instructions with a RIP-relative operand that
  // is the slot): where the slots found hold one object, the one the code refers to most is the manager's, and its
  // references are its sites and witnesses.
  std::vector<std::uint32_t> search_refs;
  // Objects of its class that lie in the image's own data, not on the heap (the image's data holds one of its
  // tables of methods at an 8-aligned place): how many, and the first.
  std::uint32_t in_data = 0;
  std::uint32_t in_data_rva = 0;
  std::uint32_t pass = 0;    // the round's pass that named it (1 the first); 0 while unnamed
  std::vector<std::uint32_t> witnesses;  // the first of those sites, each the load itself
};

// What the image holds under one lead's name: counts, so that a reviewer can tell a manager that is not there from
// one that is there under another name, or with no type information at all. The name itself is never written.
struct LeadClasses {
  std::string label;            // the catalogue's label where it holds the lead, else the lead's own
  std::uint32_t id = 0;         // the catalogue's number; 0 where it does not hold the lead
  std::uint32_t named = 0;      // classes with tables of methods whose innermost name is the lead's
  std::uint32_t named_imp = 0;  // and those whose innermost name is the lead's with Imp
  std::uint32_t vtables = 0;    // primary tables of methods of those classes and of every class deriving from them
  std::uint32_t texts = 0;      // places in the image where a type's name of either form stands, in any namespace,
                                // with or without tables of methods
  std::uint32_t related = 0;    // classes with tables of methods whose innermost name holds the lead's name and is
                                // neither of the two above: a manager that goes by a longer name
};

// A lead the catalogue does not hold as a static (a lead on trial: it gets a number once a round has counted it):
// how many of the statics hold an object of its class at this pass, and the first.
struct OtherLead {
  std::string label;
  std::uint32_t held = 0;
  std::uint32_t rva = 0;
  std::uint32_t vtable = 0;
};

// What a static that only a variant of the accessor's shape reaches held at a pass.
enum class Holds : std::uint8_t { Nothing, Unread, Unclassed, Classed };
struct NewStatic {
  std::uint32_t rva = 0;
  Holds holds = Holds::Nothing;
  std::uint32_t vtable = 0;  // its object's table of methods, where the image's type information knows it
  bool lead = false;         // that class answers one of the leads
};

// The in-game round's naming (O92), per distinct static of the accessor's accepted sites.
struct InstancesFound {
  std::uint64_t tried = 0;      // statics looked at
  std::uint64_t null = 0;       // the static holds no instance yet
  std::uint64_t unread = 0;     // the instance's first word could not be read
  std::uint64_t in_image = 0;   // the instance lies inside the image (an object the game keeps in its own data): its
                                // first word is read through the image's view, and it is classed like any other
  std::uint64_t unclassed = 0;  // read, but no table of methods the image's type information knows
  std::uint64_t classed = 0;    // an instance whose class the image gives
  std::uint64_t leads = 0;      // managers the leads ask for
  std::uint64_t unlisted = 0;   // of those, the ones whose label the catalogue does not hold as a static
  std::uint64_t named = 0;
  std::uint64_t ambiguous = 0;
  std::uint32_t passes = 0;            // how many times the round named (merge counts them)
  std::vector<ManagerFound> managers;  // by number: every lead the catalogue holds, found or not
  std::vector<OtherLead> others;       // the leads the catalogue does not hold, in the leads' order
  std::vector<NewStatic> new_statics;  // what the statics only a variant reaches held at this pass
  std::vector<NewStatic> held;         // what every static held at this pass, in all_statics' order: a map from the
                                       // statics to the classes of their objects, as numbers
};

inline constexpr std::size_t kTrialFaultKinds = 6;  // guarded.hpp's kFaultKinds (checked where the trial is built)

// The reader's trial on one manager: what its readings saw.
struct TrialManager {
  std::uint32_t id = 0;
  std::string label;
  std::uint64_t null = 0;   // the slot held no instance
  std::uint64_t null_runs = 0;     // separate stretches of readings that found it empty
  std::uint64_t null_longest = 0;  // the longest of them, in readings
  std::uint64_t null_world = 0;    // of `null`, the readings made while the stage's manager had an instance
  std::uint64_t same = 0;   // the instance's first word was the table of methods it was named by
  std::uint64_t other = 0;  // another word there: an object of another class, or none
  std::uint64_t fault = 0;  // a read was refused or faulted (caught)
  std::uint64_t torn = 0;   // the slot changed between its two reads: the reading judged nothing
};

struct TrialFound {
  std::uint64_t steps = 0;       // times the reader's thread ran the trial
  std::uint64_t readings = 0;    // of those, the ones that read (one each period)
  std::uint64_t world_readings = 0;  // of those, the ones made while the stage's manager had an instance (the world)
  std::uint64_t stage_changes = 0;   // times the stage's manager came or went between two readings
  std::uint64_t elapsed_ms = 0;  // from the first reading to the last
  std::uint64_t reading_p50_us = 0;
  std::uint64_t reading_p99_us = 0;
  std::uint64_t reading_max_us = 0;
  std::uint64_t copies = 0;
  std::array<std::uint64_t, kTrialFaultKinds> faults{};  // the guarded reader's, by kind (guarded.hpp's FaultKind)
  std::vector<TrialManager> managers;                // by number
};

// A field that behaves as a clock's minutes do, in the object behind one of the accessor's statics (the clock
// search, lodestar_trial.hpp): where it is and how it behaved. Numbers only.
struct ClockHit {
  std::uint32_t rva = 0;         // the static
  std::uint32_t offset = 0;      // the field, from the object's start
  std::uint32_t width = 1;       // its size in bytes: 1 or 4
  std::uint32_t ticks = 0;       // readings at which it had stepped forward, by 1 to 5, round 60
  std::uint32_t wraps = 0;       // of those, the ones at which it went round
  bool has_hour = false;         // a field of the same size beside it stayed under 24 and stepped by one
  std::uint32_t hour_offset = 0;
  std::uint32_t hour_steps = 0;
};

struct ClockFound {
  std::uint64_t candidates = 0;
  std::uint64_t passes = 0;
  std::uint64_t unreadable = 0;  // candidates whose object could not be copied
  std::vector<ClockHit> hits;    // the most ticks first, at most 32
};

// A 32-bit field that rose by the clock's milliseconds, in the object behind a slot of the data (probe.hpp's
// RisingSearch: the play time rises in the world and stands still at the title and in menus). Numbers only.
struct RisingHit {
  std::uint32_t rva = 0;     // the slot
  std::uint32_t offset = 0;  // the field, from the object's start
  std::uint32_t rose = 0;    // passes it rose in by the time between them
  std::uint32_t still = 0;   // passes it held its value in
  std::uint32_t other = 0;   // passes it changed otherwise
};

struct RisingFound {
  std::uint64_t candidates = 0;
  std::uint64_t passes = 0;
  std::uint64_t unreadable = 0;
  std::uint64_t risen = 0;      // fields that rose in at least one pass
  std::vector<RisingHit> hits;  // of those, the ones that rose in the most passes, at most 32
};

// What the searches had to go on (in game): the data's 8-aligned slots whose value could be a heap address, sorted
// by what Windows says of the memory there when the round asks (VirtualQuery, which reads nothing), and what became
// of the reads the searches then asked for. Counts only.
struct SearchFound {
  std::uint64_t pointer_like = 0;  // slots whose value lies in user space, outside the image, 8-aligned
  std::uint64_t live = 0;          // of those, values where memory is committed and may be read: the candidates
  std::uint64_t not_committed = 0; // values where there is no memory (free or only reserved): not addresses
  std::uint64_t no_access = 0;     // values at a guard page or a page that may not be read
  std::uint64_t asked = 0;         // reads the searches asked for
  std::uint64_t refused_gone = 0;  // of those, refused because the memory was no longer committed
  std::uint64_t refused_access = 0;// refused because of a guard page or a page that may not be read
  std::uint64_t copy_failed = 0;   // asked, allowed, and Windows could not copy it all the same
  std::uint64_t steps = 0;         // the reader's steps that gave the searches time
  std::uint64_t steps_cut = 0;     // of those, the ones a search's share of the step ran out in
};

// An object of a lead's class found through another object (the member search, in game): a named or classed
// static's object holds, within its first bytes, either the lead's object itself or a pointer to it.
struct MemberHit {
  std::uint32_t id = 0;        // the lead's number; 0 for a lead the catalogue does not hold
  std::string label;
  std::uint32_t rva = 0;       // the static whose object holds it
  std::uint32_t offset = 0;    // where in that object
  bool embedded = false;       // the lead's object lies there itself; else a pointer to it does
  std::uint32_t vtable = 0;    // the table of methods found
};

struct MembersFound {
  std::uint64_t objects = 0;     // statics' objects gone through
  std::uint64_t unreadable = 0;  // of those, the ones that could not be copied
  std::uint64_t pointers = 0;    // pointers followed, one read each
  std::uint64_t passes = 0;
  std::vector<MemberHit> hits;   // at most 32
};

// The object scan (in game; probe.hpp's ObjectScan): the game's readable private memory gone through once for an
// object of an unnamed lead's class (a word that is one of its tables of methods), then, up to three times more, for
// what holds the address of what was found. A node is an object: of a lead's class (level 0), or one that holds the
// address of a node one level down, or encloses it. Places are offsets into objects and into the image; no address of
// the heap and nothing of what the memory held is written.
struct ScanNode {
  std::uint32_t level = 0;
  std::uint32_t id = 0;       // the lead's number; 0 for one the catalogue does not hold
  std::string label;          // the lead's
  std::uint32_t vtable = 0;   // the node's own class: its first word, as an offset in the image; 0 where the holder
                              // lies in no object the image's type information knows (an array, say)
  std::uint32_t parent = 0;   // level 1 and up: which node (by place in the list) it holds the address of
  std::uint32_t offset = 0;   // level 1 and up: where in the node that address lies
  bool embedded = false;      // level 1: no pointer to the parent was found, and the parent lies inside this object
  std::uint32_t holders = 0;  // words of the memory gone through that hold this node's address
  std::uint32_t slots = 0;    // slots of the image's data that hold this node's address
  std::uint32_t slot = 0;     // the first of them
  bool is_static = false;     // that slot is one of the accessor's statics, of any shape
};

struct ScanFound {
  std::uint64_t regions = 0;     // regions of private, writable memory gone through, over all sweeps
  std::uint64_t mib = 0;         // what was read, in MiB
  std::uint64_t unreadable = 0;  // pieces a read was refused for
  std::uint64_t sweeps = 0;      // sweeps finished
  std::uint64_t elapsed_ms = 0;
  bool done = false;
  bool own_known = false;        // our own memory was known and left out
  std::vector<ScanNode> nodes;   // at most 64
};

// What an 8-byte word of a watched object looked like (the watch, lodestar_trial.hpp): nothing, a small number, a
// table of methods the image knows, another address in the image, an address of live memory outside it, or
// something else.
enum class WordKind : std::uint8_t { Zero, Small, Vtable, Image, Heap, Other };

// One word of a watched object that was ever anything but zero, or ever changed: what it looked like, and how its
// two halves behaved from one reading to the next. Counts only; never what it held.
struct WatchWord {
  std::uint32_t offset = 0;
  WordKind kind = WordKind::Zero;  // at the last look
  std::uint32_t flips = 0;         // looks at which its kind was another than at the look before
  std::uint32_t changes_low = 0;   // readings at which its low half differed from the reading before
  std::uint32_t rises_low = 0;     // of those, the ones at which it was greater
  std::uint32_t changes_high = 0;
  std::uint32_t rises_high = 0;
};

// A run of bits of a watched object that behaved as a clock's minutes do: 6 bits that never held 60 or more and
// stepped forward by 1 to 5, round 60; with, where there is one, a run of 5 bits near it that behaved as hours.
struct BitHit {
  std::uint32_t offset = 0;  // the 8-byte word, from the object's start
  std::uint32_t bit = 0;     // the run's lowest bit in that word
  std::uint32_t ticks = 0;   // readings at which it had stepped forward
  std::uint32_t wraps = 0;   // of those, the ones at which it went round
  std::uint32_t jumps = 0;   // readings at which it changed otherwise
  bool has_hour = false;
  std::uint32_t hour_offset = 0;
  std::uint32_t hour_bit = 0;
  std::uint32_t hour_steps = 0;
};

// A 32-bit field of a watched object that kept rising at a steady pace, read as a fraction or as a whole number: a
// clock kept as seconds, hours or a part of the day. A jump is a rise far above its pace, or a fall: what a clock
// does when the player lets time pass.
struct RiseHit {
  std::uint32_t offset = 0;
  bool whole = false;            // read as a whole number; else as a fraction
  std::uint32_t rises = 0;       // readings at which it had risen at about its pace
  std::uint32_t jumps = 0;       // readings at which it had risen far above its pace, or fallen
  std::uint64_t rate_micro = 0;  // how much it rose a second of real time, times 1,000,000
};

// A run of 5 bits of a watched object that behaved as a clock's hours do, whatever lies beside it: never 24 or
// more, stepping by one (round 24), and seldom otherwise.
struct HourHit {
  std::uint32_t offset = 0;  // the 8-byte word, from the object's start
  std::uint32_t bit = 0;     // the run's lowest bit in that word
  std::uint32_t steps = 0;
  std::uint32_t jumps = 0;   // readings at which it changed otherwise
};

// One jump of a field listed as a rise or as hours: when, and from what to what.
enum class JumpAs : std::uint8_t { Fraction = 0, Whole = 1, Hour = 2 };
struct JumpEvent {
  std::uint32_t offset = 0;
  std::uint32_t bit = 0;     // an hour's run; else 0
  JumpAs as = JumpAs::Fraction;
  std::uint32_t second = 0;  // since the watch's first reading
  std::uint64_t from = 0;    // a fraction times 1,000; a whole number or an hour as it is
  std::uint64_t to = 0;
};

// One watched object: the way to it, how often it was there, and how its first bytes behaved.
struct WatchObject {
  std::string label;       // ours: a manager's, a lead's, or `play_time`
  std::uint32_t id = 0;    // the catalogue's number, where it has one
  std::uint32_t rva = 0;     // the static the way starts at
  std::uint32_t offset = 0;  // added to the address the static holds
  bool deref = false;        // the object is the one whose address is kept there; else it lies there itself
  bool deeper = false;       // one step more: the object whose address is kept `via` bytes into that one
  std::uint32_t via = 0;
  bool clock = false;        // its bits and fractions were watched for a clock
  bool wide = false;         // one of the many watched only for a clock: its words are not written
  bool words_left_out = false;  // its words were dropped to keep the report within the writer's limit
  std::uint64_t readings = 0;
  std::uint64_t empty = 0;        // the static, or the address on the way, held nothing
  std::uint64_t unreadable = 0;
  std::uint64_t moved = 0;        // readings at which it was another object than at the reading before
  std::uint64_t vtable_same = 0;  // readings at which its first word was the table of methods expected
  std::uint64_t same_address = 0; // readings at which it was the very object the first way of its label led to
  std::uint32_t span = 0;         // bytes watched
  std::uint32_t vtable = 0;       // its class at the last reading, where the image knows it
  std::uint64_t address = 0;      // where it stood at the last reading: for the round's own use, never written
  std::vector<WatchWord> words;
  std::vector<BitHit> bits;       // the best first, at most 16
  std::vector<RiseHit> rises;     // those that jumped a few times first, then fractions, then the most rises; at most 8
  std::vector<HourHit> hours;     // the most steps first, at most 6
  std::vector<JumpEvent> jumps;   // of the rises and hours listed, at most 4 each, in the order they happened
};

struct WatchFound {
  std::uint64_t passes = 0;
  std::uint64_t wide_ways = 0;        // objects watched only for a clock (every static's)
  std::vector<WatchObject> objects;   // the others, and of the wide ones those with something found, at most 40
};

// The sweep: longer stretches of memory, from the address a way leads to, copied piece by piece and compared with
// the copy before, for bits that flip once: a flag set by something the player does. Only a single bit's flip is
// kept as an event (where, which bit, which way, when); nothing of what the memory holds is written.
struct SweepFlip {
  std::uint32_t offset = 0;  // the byte, from the target's start
  std::uint32_t bit = 0;     // 0 to 7, the lowest first
  bool set = false;          // it went from 0 to 1
  std::uint32_t second = 0;  // since the sweep's first reading
};

// A flip seen around one of the tester's marks (a task confirmed as done): from 15 s before the mark to 60 s after.
struct MarkFlip {
  std::uint32_t mark = 0;  // which mark, from 1
  SweepFlip flip;
};

struct SweepTarget {
  std::string label;
  std::uint32_t id = 0;
  std::uint32_t rva = 0;      // the static the way starts at
  std::uint32_t offset = 0;   // the target is the memory whose address is kept there, from the static's object
  bool deeper = false;        // one step more: whose address is kept `via` bytes into that
  std::uint32_t via = 0;
  std::uint64_t bytes = 0;         // how far it could be read, at most
  std::uint64_t readings = 0;      // sweeps of it that read something
  std::uint64_t empty = 0;         // sweeps at which the way led nowhere
  std::uint64_t unreadable = 0;    // pieces that could not be read
  std::uint64_t moved = 0;         // sweeps at which it was at another address than before
  std::uint64_t changed_words = 0; // 8-byte words that ever differed from the copy before
  std::uint64_t busy_words = 0;    // of those, the ones that did so four times or more
  std::uint64_t changed_pages = 0; // pages of 4 KiB with a changed word
  std::uint64_t quiet_pages = 0;   // of those, the ones with eight changed words at most
  std::uint64_t single_flips = 0;  // bytes that differed by one bit
  std::uint64_t other_changes = 0; // bytes that differed by more
  // Single flips in words that are not busy, of quiet pages (each page's first four), the quietest pages' first; in
  // the order seen, at most 8.
  std::vector<SweepFlip> flips;
  // The flips around the tester's marks, in words that are not busy: at most 16 a mark, in the order seen.
  std::vector<MarkFlip> mark_flips;
  bool retired = false;  // too much of it changed all the time: it was read no more (and lists no flips)
  std::uint64_t address = 0;  // where it stood at the last pass: for the round's own use, never written
};

struct SweepFound {
  std::uint64_t passes = 0;
  std::vector<std::uint32_t> mark_seconds;  // when each mark was taken, since the sweep's first reading
  std::vector<SweepTarget> targets;
};

// The tree beside the flags (our notes' lead: a tree whose records name each group's block). The records reached
// from its root by their first three words (each an address or nothing) are read once, 64 bytes each, and counted
// field by field, as sixteen 32-bit numbers: which fields vary, which hold multiples of a block's 125 bytes. Then
// the joins: a record one of whose numbers is the start or the index of the block a marked flip lies in, or whose
// word is that block's address; such a record is written out as its sixteen numbers, addresses left out.
enum class TreeMatch : std::uint8_t { Start = 0, Index = 1, Address = 2 };
struct TreeField {
  std::uint32_t offset = 0;        // of the 32-bit field, from the record's start
  std::uint32_t nonzero = 0;       // records in which it held something
  std::uint32_t distinct = 0;      // how many different numbers, to 65,535
  std::uint32_t lowest = 0;        // of the numbers held (addresses aside)
  std::uint32_t highest = 0;
  std::uint32_t multiples = 0;     // records in which it held a multiple of 125 (nothing aside)
  std::uint32_t addresses = 0;     // records in which its word looked like an address
  bool rising = false;             // walked left to right, it never fell: a key the tree is ordered by
};
struct TreeJoin {
  std::uint32_t mark = 0;          // the mark the flip was seen around, from 1
  std::uint32_t target = 0;        // the swept stretch, by its offset in the store
  std::uint32_t flip = 0;          // the flipped byte, from the stretch's start
  std::uint32_t bit = 0;
  TreeMatch match = TreeMatch::Start;
  std::uint32_t field = 0;         // the matching field's (or word's) offset in the record
  std::vector<std::uint32_t> values;  // the record's sixteen numbers; a word that looked like an address reads 0
  bool reached = false;            // going down from the root by the key, as a reader does, arrived at this record
  std::uint32_t depth = 0;         // after so many records (0: the way was not tried, or it ended elsewhere)
};
struct TreeFound {
  std::uint32_t rva = 0;           // the static the way to the root starts at
  std::uint32_t offset = 0;        // the root is the record whose address is kept there, from the static's object
  bool done = false;               // the walk ended
  bool capped = false;             // it ended at the most records it takes
  std::uint32_t records = 0;       // records read and of the tree's shape
  std::uint32_t off_shape = 0;     // addresses followed that held something else
  std::uint32_t unreadable = 0;
  std::uint32_t order = 0;         // 0: no field rises in either order; 1: first word left, third right; 2: the reverse
  std::uint32_t key_field = 0;     // the key's offset in the record (the first field the tree is ordered by); 0: none
  std::vector<std::uint32_t> divisor_at;  // offsets in the store's first 256 bytes that hold 1,000 (the round's read)
  std::vector<std::uint32_t> block_at;    // and those that hold 125
  std::vector<TreeField> fields;   // the sixteen
  std::vector<TreeJoin> joins;     // one a flip, at most 24 a stretch and 48 in all
};

// The state search (the twelfth read-only round; WHY§460): a static found by what a field of its object holds in two
// states of the game the tester moves it between. Our notes' lead for the game state's object: its save slot reads
// -1 at the title and the slot's number once a save is loaded. Over the data's slots that point at live memory, the
// first bytes of each object are read in four passes (the title, the world, the title again, the world again); a
// 32-bit field that reads -1, a small number, -1 and a small number again is a hit: the same number where the same
// save was loaded twice, two numbers where two saves were (the thirteenth round: the stronger evidence).
struct StateHit {
  std::uint32_t rva = 0;     // the slot
  std::uint32_t offset = 0;  // the field, from the object's start
  std::uint32_t value = 0;   // what it held in the world at the second look (0 to 15)
  std::uint32_t again = 0;   // and at the fourth: the same where the same save was loaded, another save's number else
  std::uint32_t same_as = 0; // hits with one number here are one field of one object, seen through several slots
  std::uint32_t sites = 0;   // instructions of the code that refer to the slot (the round's count)
};
// One pass of the state search, as it went: a pass must be through before the tester moves the game on, or its later
// candidates were read in the next state.
struct StateLook {
  std::uint32_t took_ms = 0;  // from its first read to its last; 0 while it is not through
  bool through = false;
  bool overrun = false;       // the next pass was asked for before this one was through
};
struct StateFound {
  std::uint32_t candidates = 0;
  std::uint32_t passes = 0;         // passes finished, of four
  std::uint32_t asked = 0;          // passes asked for
  bool title_clean = true;          // no pass at the title was made while a save was loaded (the round's word)
  std::vector<std::uint32_t> alive; // candidates still read as the same object after each pass
  std::uint32_t fields_after_title = 0;  // 32-bit fields that read -1 at the first pass, over all candidates
  std::uint32_t fields_after_world = 0;  // of those, the ones that read a small number at the second
  std::uint32_t fields_after_again = 0;  // of those, the ones that read -1 again at the third
  std::vector<StateHit> hits;       // of those, the ones that read a small number again at the fourth; at most 64
  std::uint32_t slots_hit = 0;      // different slots among all hits
  std::uint32_t slots_differ = 0;   // different slots among the hits whose two numbers differ (two saves were loaded)
  std::uint32_t fields_differ = 0;  // different fields (object and offset) among those
  std::vector<StateLook> looks;     // one a pass asked for
  bool overrun = false;             // any pass was overrun: the hits are weaker for it, and no slot is named
};

// The character search (the thirteenth read-only round; WHY§460's second step: the pointers and lists by search and
// class). From the characters manager's object: the words that hold the address of an object of a character class
// (the main player's among them), the pairs of addresses that bound a run of elements holding characters (the list
// by distance), the addresses of memory that holds the main player's address (the player set), and what the main
// player's own object and the save data's point at. Offsets, sizes, counts and tables of methods only.
struct CharPointer {
  std::uint32_t offset = 0;  // in the manager's object
  bool player = false;       // the object is of the player's class; else of the character's
};
struct CharList {
  std::uint32_t offset = 0;      // of the first of the two addresses, in the manager's object
  std::uint32_t bytes = 0;       // between the two
  bool three = false;            // a third address follows, at or past the second (begin, end, capacity)
  std::uint32_t stride = 0;      // an element's size
  std::uint32_t chr_at = 0;      // where in an element the character's address lies
  std::uint32_t elements = 0;    // read (at most 16 KiB of the run)
  std::uint32_t characters = 0;  // of them, elements whose address is a character's
  bool has_player = false;       // the main player is one of them
  bool has_distance = false;     // a fraction in every element, never negative and never falling along the run
  std::uint32_t distance_at = 0;
  bool has_fraction = false;     // a fraction in every element, never negative, not the same in all (in order or not)
  std::uint32_t fraction_at = 0;
  bool expected = false;         // it lies where the build's layout puts a list (`characters.by_distance`)
};
struct CharSet {
  std::uint32_t offset = 0;  // in the manager's object: an address of memory that holds the main player's address
  std::uint32_t chr_at = 0;  // where behind it (within 256 bytes)
  std::uint32_t vtable = 0;  // that memory's table of methods; 0 for none
};
struct CharMember {
  std::uint32_t offset = 0;    // in the object: a word that holds the address of readable memory
  std::uint32_t vtable = 0;    // what lies there: an object's table of methods; 0 for none
  std::uint32_t pointers = 0;  // addresses among its first 32 words
  std::uint32_t classed = 0;   // of its first 16 words, addresses of objects with a table of methods (counted only
                               // where at least 8 of the 16 are addresses: a holder of parts)
};
struct CharLook {
  std::uint32_t mark = 0;           // how many of the tester's marks had come when it was asked for
  bool through = false;
  bool overrun = false;             // the next look was asked for before this one was through
  bool cut = false;                 // it reached its limit of reads
  std::uint32_t took_ms = 0;
  std::uint32_t reads = 0;
  std::uint32_t manager_bytes = 0;  // read of the manager's object and what follows it; 0: the slot was empty
  std::uint32_t pointer_words = 0;  // words of it that hold the address of readable memory
  std::uint32_t targets_read = 0;   // different addresses followed
  bool targets_cut = false;         // more than the search keeps
  std::uint32_t characters = 0;     // words of the manager that hold a character's address
  std::uint32_t players = 0;        // different objects of the player's class among them
  std::vector<CharPointer> pointers;  // the players' first; at most 48
  std::vector<CharList> lists;        // at most 16
  std::vector<CharSet> sets;          // at most 16
  std::uint32_t player_bytes = 0;     // read of the main player's object; 0: none
  std::uint32_t members_total = 0;
  std::vector<CharMember> members;    // of the main player's object; at most 96
  std::uint32_t save_bytes = 0;       // read of the save data's object; 0: none
  std::uint32_t save_members_total = 0;
  std::vector<CharMember> save_members;  // at most 48
};
struct CharFound {
  std::uint32_t rva = 0;    // the manager's slot
  std::uint32_t asked = 0;
  std::uint32_t passes = 0;
  bool overrun = false;
  std::vector<CharLook> looks;  // one a look that is through
};

// The pair search (the fourteenth read-only round): a field by two numbers it must read. The owner's save file gave
// the slots of the characters (one fact read offline), so the save's slot is sought as the field that reads the first
// loaded character's slot in the first world and the second's in the second, over the data's slots in use in the
// world, with no rule about the title and none about the object behind a slot staying the same.
// The character survey (in game; the eighteenth round): the characters the near list holds, and the main player,
// read for the first 2 KiB of their objects every two seconds, for a character's other fields. Behaviour only: where
// a number lies and how it stands among the characters and over the session; no value of any character is written.
struct SurveyField {             // a 32-bit field that keeps still in nearly every character
  std::uint32_t offset = 0;
  std::uint32_t seen = 0;        // characters seen at the last pass
  std::uint32_t changed_for = 0; // characters, of all followed, in which it ever changed
  std::uint32_t distinct = 0;    // different values among the characters seen
  std::uint32_t most = 0;        // the largest group of them that shares one value
  std::uint32_t zeros = 0;       // of them, zero
  std::uint32_t small = 0;       // of them, 1 to 255
  std::uint32_t addresses = 0;   // of them, half of a word that is an address
  std::uint32_t block_like = 0;  // of them, shaped as a map block's id (a low byte of 0, a top byte of 10 to 61)
  std::uint32_t id_like = 0;     // of them, 10,000,000 or more and under 2^31
  bool player_alone = false;     // the main player's value is no other character's
};
struct SurveyPair {              // two such fields: one is the other divided by 10,000
  std::uint32_t a = 0;           // the larger number's field
  std::uint32_t b = 0;           // the smaller's
  std::uint32_t holds = 0;       // characters for which a / 10,000 == b, with a at least 10,000
  std::uint32_t of = 0;          // characters seen, the main player aside
};
// One check of a place the round names (a candidate from an earlier round's survey), counted over the sightings of
// the pass's characters: how often it holds, for the main player and for the others apart. No value is kept.
struct SurveyCheck {
  enum Kind : std::uint32_t {
    kIs = 0,          // the 32-bit number at `a` is the number `b`
    kEqual = 1,       // the 32-bit numbers at `a` and at `b` are the same
    kWithPlayer = 2,  // the character's number at `a` is the main player's at `b` in the same pass (the others only)
    kBlock = 3,       // the number at `a` is shaped as a block's id
    kBitsEqual = 4,   // the bits `a` and `b` (the byte times 8, plus the bit) read the same
    kChanged = 5,     // the number at `a` is not what it was at the character's sighting before
    kBitAtZero = 6,   // the bit `a` is set, counted over the sightings in which the health read nothing
    kKinds = 7,
  };
  std::uint32_t kind = kIs;
  std::uint32_t a = 0;
  std::uint32_t b = 0;
  std::uint32_t holds = 0;         // sightings of the others for which it holds
  std::uint32_t of = 0;            // of so many
  std::uint32_t player_holds = 0;  // the main player's sightings for which it holds
  std::uint32_t player_of = 0;     // of so many
};
struct SurveyDead {              // a bit that flipped as a character's health went to nothing
  std::uint32_t offset = 0;      // the byte
  std::uint32_t bit = 0;
  bool set = false;              // it went from 0 to 1 (else from 1 to 0)
  std::uint32_t agree_alive = 0; // sightings of a living character with the bit as it was before
  std::uint32_t agree_dead = 0;  // sightings of a dead one with the bit as it became
  std::uint32_t against = 0;     // sightings that say otherwise
};
struct SurveyFlip {              // a bit that flips while the tester looks around and not while they stand
  std::uint32_t offset = 0;
  std::uint32_t bit = 0;
  std::uint32_t look = 0;        // flips in the looking phase, over the characters
  std::uint32_t passes = 0;      // passes of that phase in which it flipped in some character
  std::uint32_t still = 0;       // and in the standing phase
  std::uint32_t flipped_in = 0;  // characters it flipped in (counted when another character than the last flips)
};
struct SurveyFound {
  std::uint32_t passes = 0;
  std::uint32_t absent = 0;         // passes with no main player or no list
  std::uint32_t tracked = 0;        // characters followed over the session (128 at most)
  std::uint32_t most_listed = 0;    // the most characters read in one pass
  std::uint32_t phase = 0;
  std::vector<std::uint32_t> phase_passes;
  std::uint32_t deaths = 0;         // characters whose health went from more than nothing to nothing
  std::uint32_t fields_total = 0;
  std::vector<SurveyField> fields;  // by offset; as the last pass told them that had four characters or more and
                                    // at least half as many as the fullest pass
  std::vector<std::uint32_t> handles;  // 8-byte fields that never changed, differ in every character seen and are
                                       // no address: at most 16
  std::vector<SurveyPair> pairs;    // at most 16, the best first
  std::uint32_t dead_total = 0;
  std::vector<SurveyDead> dead_bits;    // at most 32, the best first
  std::uint32_t screen_total = 0;
  std::vector<SurveyFlip> screen_bits;  // at most 32, the most flips first
  std::vector<SurveyCheck> checks;      // the round's own checks, in the order given (32 at most)
  // Whether a character of the world has a sheet as the main player has (O124), where the round gives the sheet's
  // place in a character: sightings of the others whose word there leads to an object of the class of the main
  // player's sheet, to an object of another class, or to nothing.
  std::uint32_t sheet_same = 0;
  std::uint32_t sheet_other = 0;
  std::uint32_t sheet_none = 0;
  // The focus and the stamina of the characters near (the twenty-second round), where the round gives their places
  // in the part of health: sightings of the others in which the part was read, and of those the ones in which a
  // pair read as one (nothing or more, and no more than its most), had a most of nothing, or was another than at
  // the character's sighting before. Counts only.
  std::uint32_t vitals_seen = 0;
  std::uint32_t fp_ok = 0, fp_none = 0, fp_changed = 0;
  std::uint32_t stamina_ok = 0, stamina_none = 0, stamina_changed = 0;
};

// The sheet scan (in game; the twentieth round, the owner's O121 and O122): the save data's object and the main
// player's sheet, read every two seconds, and every 32-bit number in them that may be a count or a level told with
// its place: as first read, as last read, in how many passes it changed and in which of the tester's phases. The
// owner chose the numbers written; they go from the owner to the reviewer and no further. What reads as text is
// never told (a name lies in the sheet): only where such a run lies and how long it is. Nor is an address. Text is
// two 16-bit units or more in a row from U+0020 up, in any script; a text of one single letter cannot be told from
// a small number by its shape, and the round's README says so.
struct SheetField {
  std::uint32_t offset = 0;
  std::uint32_t first = 0;    // as first read
  std::uint32_t last = 0;     // as last read
  std::uint32_t changes = 0;  // passes in which it was another number than in the pass before
  std::uint32_t phases = 0;   // bit n: it changed in the tester's phase n
};
struct SheetText {
  std::uint32_t offset = 0;   // where a run that reads as text begins
  std::uint32_t fields = 0;   // how many 32-bit fields it touches
};
// A field that rose by exactly one between two passes, once, and never changed otherwise: told for every field,
// whatever it holds (a text and an address included), since only its behaviour is told and never a value. A count
// that stands beside a larger number is taken for text and not told as a number (the twentieth round lost the
// count of deaths so); it is found here.
struct SheetRise {
  std::uint32_t offset = 0;
  std::uint32_t phases = 0;      // bit n: a rise fell in the tester's phase n
  bool from_nothing = false;     // it read nothing before (a flag set, more likely than a count)
  std::uint32_t times = 1;       // how many times it rose (each by one, and it changed in no other way)
};
struct SheetObject {
  std::uint32_t which = 0;           // 0: the save data's object; 1: the sheet
  bool there = false;                // it was read at least once
  std::uint32_t bytes = 0;           // the most a pass read of it
  std::uint32_t passes = 0;          // passes that read it
  std::uint32_t moved = 0;           // passes in which it lay at another address than before
  std::uint32_t fields_total = 0;    // numbers that would be listed
  std::uint32_t text_fields = 0;     // fields left out for being text
  std::uint32_t address_fields = 0;  // fields left out for being half of an address
  std::uint32_t restless = 0;        // numbers left out for changing in more than eight passes
  std::vector<SheetField> fields;    // by offset, 2,048 at most
  bool cut = false;                  // the round wrote fewer of them than it had, for the report's size
  std::vector<SheetText> texts;      // by offset, 32 at most
  std::uint32_t rises_total = 0;     // fields that rose by one once and never changed otherwise
  std::vector<SheetRise> rises;      // by offset, 256 at most
};
// A field of the main player's part of health that reads the same as a number of its sheet (the owner's wish of
// 2026-11-27: the focus and the stamina, which the sheet names and a character's part must hold too). Counted over
// the passes; no value is told. A field that follows its number through a change is the one.
struct SheetMatch {
  std::uint32_t anchor = 0;    // the number's place in the sheet (one the round gives)
  std::uint32_t offset = 0;    // the field's place in the part
  std::uint32_t equal = 0;     // passes in which the two read the same
  std::uint32_t of = 0;        // passes in which both were read
  std::uint32_t together = 0;  // of the equal ones, passes in which both had changed since the pass before
};
struct SheetFound {
  std::uint32_t passes = 0;
  std::uint32_t absent = 0;          // passes that read neither object
  std::uint32_t phase = 0;
  std::vector<std::uint32_t> phase_passes;
  bool sheet_classed = false;        // the sheet's first word lies in the image: an object of a class
  bool sheet_is_first = false;       // the sheet is the object the save data's first given word leads to
  bool sheet_is_second = false;      // or its second
  std::vector<SheetObject> objects;
  std::uint32_t part_passes = 0;     // passes that read the main player's part of health beside the sheet
  std::vector<SheetMatch> matches;   // by anchor, the fields that followed it best first; 8 an anchor at most
};

// EldenNet's own reader on the world's leads (in game; ErBackend::world_alone, the seventeenth round): the game's
// state's slot, the main player with its health and position, and the near list, read through the build's layout
// once a second. Counts over the frames, and what the first frame after each of the tester's marks read. The
// health, its maximum and the save's slot are written as numbers, for the tester to hold against the screen (the
// owner agreed, 2026-11-24); the position never is: only whether it moved from one frame to the next.
struct WorldAt {
  std::uint32_t mark = 0;     // the tester's marks so far (0: before the first)
  bool there = false;         // the game's state's object was there
  bool loaded = false;        // its slot read 0 or more: a save is loaded
  std::uint32_t slot = 0;     // the slot, where loaded
  bool player = false;        // an object of the player's class behind the main player's word
  bool has_hp = false;        // the health and its maximum were read
  std::uint32_t hp = 0;
  std::uint32_t max_hp = 0;
  std::uint32_t near_all = 0; // the near list's elements
};
// One character that stood within three metres of the main player in a span (the thirty-second round; Engine's
// K119, B): which it is by the game's own numbers, and counts of the frames it stood there.
struct WorldClose {
  std::uint64_t handle = 0;      // its handle (0: the row is empty)
  std::uint32_t entity = 0;      // its entity id (0: none)
  std::uint32_t param = 0;       // its kind's number
  std::uint32_t looks = 0;       // frames it stood within three metres
  std::uint32_t dead = 0;        //   of them with its dead bit set
  std::uint32_t on_screen = 0;   //   and with its on-screen bit set
  std::uint32_t at_hand = 0;     //   and with a distance below zero: the game's own for the character at hand
  std::uint32_t nearest_cm = 0;  // the least distance the near list gave for it (0xFFFFFFFF: none but at hand)
};
// One line of a talk as EldenNet's own reader read the game's talk record through the layout (the thirty-third
// round; Engine's K155, K159): the record's line number with the speaker beside it, and which character that is
// by the near list's numbers, where it was near.
struct WorldLine {
  std::uint32_t line = 0;      // the record's line number
  std::uint64_t speaker = 0;   // the record's speaker's handle
  std::uint32_t entity = 0;    // that character's entity id, where the near list held the handle (0: none)
  std::uint32_t param = 0;     //   and its kind's number (0: the handle was in no near list while the line stood)
  std::uint32_t looks = 0;     // frames that read this line with this speaker
  std::uint32_t first_span = 0;  // the span of the first of them
  std::uint32_t last_span = 0;   // the span of the last
  std::uint32_t came = 0;      // times the pair came after another (a pair that came back counts again)
  bool last_same = false;      // the record's last speaker was this speaker in every frame of it
};
// The thirty-fourth round, "the talk as events" (Engine's K192, K196): what Augur, stepped on the reader's own
// thread over a snapshot made from each of the reader's frames, told of the talks; and what the frames read of the
// leads beside the talk record. Fixed rows, so that a copy of it allocates nothing.
// One event of Augur's, against the tester's presses.
struct WorldEvent {
  static constexpr std::uint32_t kTalkStarted = 1, kTalkEnded = 2, kLineStarted = 3, kLineEnded = 4;
  // The thirty-fifth round's, told by the round itself beside Augur's four (no kind of Augur's): the first frame
  // after a talk's end in which the offer to talk is on screen again, when the game lets the player act. Its
  // held_ms is the time since that talk's end.
  static constexpr std::uint32_t kTalkFree = 5;
  std::uint32_t kind = 0;           // one of the five above (0: the row is empty)
  std::uint32_t span = 0;           // the marks passed when it came
  std::uint32_t since_mark_ms = 0;  // the time since that mark (before the first: since the reader's first frame)
  std::uint32_t line = 0;           // a line's: its id, the record's line number
  std::uint64_t speaker = 0;        // a line's: the speaker's handle (0: the event named no one)
  std::uint32_t entity = 0;         //   that character's entity id, where a near list held the handle (0: none)
  std::uint32_t param = 0;          //   and its kind's number
  bool record = false;              // a talk's start: the talk record was among its signals
  std::uint32_t held_ms = 0;        // a talk's end: how long Augur says it held
};
// The thirty-fifth round, "the menus by family" (Engine's K211): what the reader's frames read of the leads for
// the game's menus (ErBackend::WorldAlone::MenuLeads, in the catalogue's order) and of the menus' open kinds
// beside them, as one row for each different value a lead took in a span: the lead, the span, the value, the
// frames it stood, and the time since the span's mark at its first and at its last frame. Fixed rows.
struct WorldMenuLeads {
  static constexpr std::size_t kLeads = 4;    // the three leads kept (K264), then the menus' open kinds
  static constexpr std::size_t kRows = 512;
  struct Row {
    std::uint8_t lead = 0, span = 0;
    std::uint32_t frames = 0;        // 0: the row is empty
    std::uint64_t value = 0;
    std::uint32_t first_ms = 0, last_ms = 0;
  };
  bool on = false;                   // the plan asked for it
  std::uint64_t asked = 0, failed = 0;  // frames that tried the leads, and in which an object was not reached
  std::array<std::uint32_t, kLeads> read{};  // by lead: frames that read a value
  std::uint32_t n = 0;               // rows in use
  std::uint64_t more = 0;            // readings that found no row
  std::array<Row, kRows> rows{};
};
struct WorldEvents {
  WorldMenuLeads menus;
  static constexpr std::size_t kRows = 96;   // the events kept, in the order they came
  static constexpr std::size_t kSpans = 16;  // as WorldRead's: before the first mark, then after each of fifteen
  static constexpr std::size_t kSeen = 32;   // rows of `kinds` and of `hands`
  bool on = false;               // the plan asked for it
  std::uint32_t rules = 0;       // the rules of the set Augur holds (0: the set was refused, and nothing is told)
  bool line_rule = false;        // the probe's own rule for a line is among them
  std::uint64_t steps = 0;       // Augur's steps: one for each frame of the reader's
  std::uint64_t augur_us = 0, augur_most_us = 0;  // their time by the reader thread's clock, summed and the longest
  std::uint64_t refused = 0;     // fires whose payload Augur refused
  std::uint64_t others = 0;      // events of any other kind than the four (counted, not kept)
  std::uint64_t more = 0;        // events of the four that found no row
  std::uint32_t n = 0;           // rows of `rows` in use
  std::array<WorldEvent, kRows> rows{};
  // The leads beside the talk record, by span. The record's fraction that fades after a talk: frames that read
  // it, that read one or more, and that read a part between nothing and one.
  std::array<std::uint32_t, kSpans> fade_read_by{}, fade_full_by{}, fade_part_by{};
  // Whom the speaker speaks to (its speech part's handle): frames that read it, in which it was the main
  // player's, and in which it named someone else.
  std::array<std::uint32_t, kSpans> spoken_read_by{}, spoken_self_by{}, spoken_other_by{};
  // The offer to talk: frames that tried it and whose copy the game refused; by span, the frames that read its
  // first object's two fields, in which the fraction beside the kind was above nothing (the offer on screen), in
  // which a character stood behind the second object's pointer, and in which that character's speech part named
  // someone.
  std::uint64_t offer_asked = 0, offer_failed = 0;
  std::array<std::uint32_t, kSpans> offer_read_by{}, offer_shown_by{}, at_hand_by{}, at_hand_spoken_by{};
  // Each different kind of act the offer named in a span, as read, with its frames and how many of them had the
  // offer on screen; and each different character at hand in a span, by its handle and the near list's numbers.
  struct Kind {
    std::uint32_t value = 0, span = 0, frames = 0, shown = 0;
  };
  struct Hand {
    std::uint64_t handle = 0;
    std::uint32_t entity = 0, param = 0, span = 0, frames = 0;
  };
  std::array<Kind, kSeen> kinds{};
  std::array<Hand, kSeen> hands{};
  std::uint32_t kinds_more = 0, hands_more = 0;  // frames whose kind, or whose character, found no row
};
struct WorldRead {
  WorldEvents events;
  static constexpr std::size_t kLines = 96;  // rows of `lines`: the different pairs of line and speaker
  // The game's talk record through the layout: frames that asked for it, that reached the record, and whose first
  // copy the game refused; by span, the frames that reached it; the pairs, in the order they first came; and the
  // frames whose pair found no row.
  std::uint64_t talk_asked = 0, talk_way = 0, talk_failed = 0, talk_more = 0;
  // What the frames themselves cost (Engine's K163): their time by the reader thread's clock, summed and the
  // longest; the bytes of their reads, summed and the most in one; and their copies.
  std::uint64_t frame_us = 0, frame_most_us = 0, frame_bytes = 0, frame_bytes_most = 0, frame_copies = 0;
  std::vector<std::uint32_t> talk_way_by;
  std::vector<WorldLine> lines;
  static constexpr std::size_t kSpans = 16;  // before the first mark, then after each of fifteen
  static constexpr std::size_t kClose = 4;   // rows of `close_by` a span
  // By span, kClose rows each: the first different characters seen within three metres in it, one by one; and
  // the sightings of further ones that found no row.
  std::vector<WorldClose> close_by;
  std::vector<std::uint32_t> close_more_by;
  std::uint32_t lacks = 0;          // the parts the layout does not bind (ErBackend::WorldAlone's bits); 0: none
  std::uint64_t calls = 0;          // frames asked for
  std::uint64_t state_frames = 0;   // in which the game's state's object was there
  std::uint64_t slot_frames = 0;    // in which a save's slot read 0 or more
  std::uint64_t player_frames = 0;  // in which the main player was there
  std::uint64_t hp_frames = 0;      // in which its health was read
  std::uint64_t hp_over = 0;        // of those, the health above its maximum, or the maximum 0
  std::uint64_t pos_frames = 0;     // in which its position was read
  std::uint64_t list_frames = 0;    // in which the near list's bounds made sense
  std::uint32_t near_most = 0;      // the longest list seen
  std::uint64_t near_read = 0;      // elements looked at, over the frames
  std::uint64_t near_chr = 0;       // of them, a character behind the address
  std::uint64_t near_distance = 0;  // of them, a plain fraction beside it
  std::uint64_t near_rising = 0;    // of them, not below the element's before it
  std::vector<std::uint32_t> pos_frames_by;  // by span (the marks so far): frames with a position after one with one
  std::vector<std::uint32_t> pos_moved_by;   // of those, the position more than a centimetre from the frame's before
  std::vector<WorldAt> at_marks;    // the first frame of each span: what was read just after the mark
  // A character's other fields through the layout (the nineteenth round), over the frames that read them: counts of
  // the near list's characters that are not the main player, the most a frame had, and the main player's own.
  std::uint32_t fields_bound = 0;      // which fields the layout binds (ErBackend::WorldAlone's bits)
  std::uint64_t fields_frames = 0;     // frames that read them
  std::uint64_t chr_self = 0;          // list elements that were the main player itself
  std::uint64_t chr_object = 0;        // the others' objects copied
  std::uint64_t chr_handle = 0;        // of them, a handle that is not nothing
  std::uint64_t chr_param = 0;         // a kind's number of an id's size
  std::uint64_t chr_kin = 0;           // the kind's number over 10,000 is the model's
  std::uint64_t chr_entity = 0;        // an entity's id that is not nothing
  std::uint64_t chr_dead = 0;          // the dead bit set
  std::uint64_t chr_on_screen = 0;     // the on-screen bit set
  std::uint64_t handles_shared = 0;    // frames in which two characters had one handle
  std::uint32_t objects_most = 0;      // the most a frame had: objects,
  std::uint32_t handles_most = 0;      //   different handles,
  std::uint32_t kinds_most = 0;        //   different kinds,
  std::uint32_t entities_most = 0;     //   different entity ids,
  std::uint32_t teams_most = 0;        //   different teams,
  std::uint32_t team_group_most = 0;   //   and characters of one team
  std::uint64_t self_frames = 0;       // frames with the main player's object copied for its fields
  std::uint64_t self_handle_frames = 0;      // of them: its handle not nothing
  std::uint64_t self_param_frames = 0;       // its kind's number not nothing
  std::uint64_t self_dead_frames = 0;        // its dead bit set
  std::uint64_t self_team_alone_frames = 0;  // its team no other's in the list
  std::vector<std::uint32_t> chr_object_by;     // by span: the others' objects copied,
  std::vector<std::uint32_t> chr_dead_by;       //   of them with the dead bit set,
  std::vector<std::uint32_t> chr_on_screen_by;  //   and with the on-screen bit set
  // The type and the block through the layout (the twentieth round), over the same frames.
  std::uint64_t chr_block = 0;             // the others with a block that reads as a block's id
  std::uint64_t chr_block_self = 0;        // of them, in the block the main player is in
  std::uint64_t chr_type_main = 0;         // the others of the frame's largest group of one type, summed
  std::uint32_t types_most = 0;            // the most different types a frame had
  std::uint64_t self_type_none_frames = 0; // frames in which the main player's type read nothing
  std::uint64_t self_block_frames = 0;     // frames in which its block read as one
  std::uint64_t zero_fields_frames = 0;    // frames with the fields in which its health read nothing
  std::uint64_t dead_at_zero = 0;          // of them, with its dead bit set
  std::vector<std::uint32_t> self_frames_by;         // by span: frames with the main player's fields,
  std::vector<std::uint32_t> self_dead_by;           //   of them with its dead bit set,
  std::vector<std::uint32_t> self_block_changes_by;  //   and in which its block was another than in the frame before
  // In every frame.
  std::vector<std::uint32_t> calls_by;     // by span: frames,
  std::vector<std::uint32_t> player_by;    //   with the main player there,
  std::vector<std::uint32_t> hp_zero_by;   //   and with its health reading nothing
  std::uint64_t clock_frames = 0;          // frames with a clock (an hour below 24, a minute below 60)
  std::uint64_t clock_steps = 0;           // of them: the minute one on from the frame's before (the hour with it)
  std::uint64_t clock_same = 0;            //   the same minute as before
  std::uint64_t clock_jumps = 0;           //   anything else
  std::uint64_t play_frames = 0;           // frames with a play time
  std::uint64_t play_rose = 0;             // of them: above the frame's before
  std::uint64_t play_fell = 0;             //   below it
  // The main player's sheet through the layout (the twenty-first round). Neither the level nor the name's length is
  // written here: only that they were there and whether they changed.
  std::uint64_t sheet_frames = 0;          // frames with the sheet's object
  std::uint64_t level_frames = 0;          // of them: a level in the layout's range
  std::uint64_t level_changes = 0;         //   another than in the frame before
  std::uint64_t name_frames = 0;           // a name of one to sixteen letters
  std::uint64_t name_changes = 0;          //   of another length than in the frame before
  std::uint32_t name_letters = 0;          //   how many, the last time: for the tester to say whether it is so
  // The main player's focus and stamina through the layout (the twenty-second round): no value is written.
  std::uint64_t fp_frames = 0;             // frames with the focus and its most
  std::uint64_t fp_over = 0;               //   of them: the most nothing, or the focus above it
  std::vector<std::uint32_t> fp_changes_by;       // by the marks: the focus another than in the frame before
  std::uint64_t stamina_frames = 0;
  std::uint64_t stamina_over = 0;
  std::vector<std::uint32_t> stamina_changes_by;
  // The save data's count of deaths through the layout, against the reader's own count of the health's falls.
  std::uint64_t deaths_frames = 0;         // frames with the count
  std::uint64_t deaths_rose = 0;           //   one more than in the frame before
  std::uint64_t deaths_other = 0;          //   changed otherwise
  std::uint64_t hp_falls = 0;              // frames in which the health read nothing and had not the frame before
  // The twenty-third round, by the marks. The level: frames in which it was another than in the frame before. The
  // "most" of the health, the focus and the stamina: likewise. The main player's lock through the layout: frames
  // in which the field read a handle; of the frames that also read the near characters' fields, those in which it
  // read a handle, and those in which that handle was one of theirs. No value of any is written.
  std::vector<std::uint32_t> level_changes_by;
  std::vector<std::uint32_t> hp_most_changes_by, fp_most_changes_by, stamina_most_changes_by;
  std::uint64_t lock_frames = 0;           // frames in which the lock's field was read
  std::vector<std::uint32_t> lock_set_by;
  std::vector<std::uint32_t> lock_fields_by, lock_near_by;
  // The twenty-fourth round: looks with the focus or the stamina below its most, by the marks; the count of
  // loading screens through the layout (frames that read it, rises by one and other changes by the marks); and
  // the main player's ride state (frames that read it, frames not nothing by the marks, different values).
  std::vector<std::uint32_t> fp_low_by, stamina_low_by;
  std::uint64_t load_frames = 0;
  std::vector<std::uint32_t> load_rose_by, load_other_by;
  std::uint64_t ride_frames = 0;
  std::vector<std::uint32_t> ride_set_by;
  std::uint32_t ride_values = 0;
  // The twenty-fifth round: the open kinds through the layout (frames that read it, frames not nothing by the
  // marks), and frames with a near character of a type that is not the commonest, by the marks.
  std::uint64_t open_frames = 0;
  std::vector<std::uint32_t> open_set_by, odd_kind_by;
};

struct PairHit {
  std::uint32_t rva = 0;     // the slot
  std::uint32_t offset = 0;  // the field, from the object's start
  std::uint32_t width = 4;   // 4: a 32-bit number read both; 1: one byte did (and the 32-bit number it lies in did not)
  std::uint32_t sites = 0;   // instructions of the code that refer to the slot (the round's count)
  bool lead = false;         // its object's class is the one the game state's lead names (the game's own type information)
};
struct PairFound {
  std::uint32_t first = 0;   // the number sought in the first world
  std::uint32_t second = 0;  // and in the second
  std::uint32_t candidates = 0;
  std::uint32_t asked = 0;
  std::uint32_t passes = 0;
  bool overrun = false;
  std::vector<StateLook> looks;
  std::uint32_t objects_first = 0;  // objects read at the first look
  std::uint32_t objects_second = 0; // of those with a field that read the first number, objects read at the second
  std::uint64_t words_first = 0;    // 32-bit fields that read the first number
  std::uint64_t bytes_first = 0;    // bytes that did
  std::uint32_t word_hits = 0;      // 32-bit fields that then read the second number
  std::uint32_t byte_hits = 0;      // bytes that did, outside those fields
  std::uint32_t leads = 0;          // tables of methods the image holds under the game state's lead's name
  std::vector<PairHit> hits;        // the 32-bit ones first; at most 64
};

// The parts watch (the fourteenth round; WHY§460's third step: the moving numbers by invariant, with the tester's
// tasks): the objects the holder of the main player's parts points at, read once a second, and each 32-bit field
// counted for how it changed in each phase of the round (the tester stands, walks, stands, is hit, heals). What a
// field held is never reported: only where it lies and how it behaved.
struct PartFound {
  std::uint32_t index = 0;   // which word of the holder
  std::uint32_t vtable = 0;  // the part's table of methods; 0 for none
  std::uint32_t bytes = 0;   // read of it a pass
};
struct PartMove {            // a field that changed while the tester walked and never while they stood
  std::uint32_t part = 0;
  std::uint32_t offset = 0;
  bool fraction = false;     // it reads as a plain fraction
  std::uint32_t span = 0;    // how far it ranged while the tester walked, as a fraction: 0 not known, 1 within 2 (a
                             // direction), 2 within 8 (an angle, a speed), 3 within 10,000 (a place), 4 further
  std::vector<std::uint32_t> changed;  // by phase: passes in which it differed from the pass before
};
struct PartFall {            // a number that fell when the tester was hit
  std::uint32_t part = 0;
  std::uint32_t offset = 0;
  std::uint32_t fell = 0;    // passes of the hit's phase in which it fell
  std::uint32_t rose = 0;    // passes of the heal's phase in which it rose
  bool has_max = false;      // a number beside it never changed and is at least as large: its maximum
  std::uint32_t max_at = 0;
};
struct PartsFound {
  std::uint32_t player_word = 0;  // where in the manager the main player's address stands (the character search's)
  std::uint32_t holder_at = 0;    // where in the player's object the holder's address stands
  std::uint32_t passes = 0;
  std::uint32_t absent = 0;       // passes at which there was no player or no holder
  std::uint32_t restarts = 0;     // times the player's object or the holder was another than before
  std::uint32_t phase = 0;        // the phase under way
  std::vector<std::uint32_t> phase_passes;  // counted passes by phase (the first seconds of a phase are not counted)
  std::vector<PartFound> parts;
  std::uint32_t moves_total = 0;
  std::vector<PartMove> moves;    // at most 64
  std::uint32_t falls_total = 0;
  std::vector<PartFall> falls;    // at most 32
};

// EldenNet's own reader on the flags (the eleventh read-only round; WHY§457): discovery through the build's layout
// as it stands, the backend built on it, and its flags group read alone on the round's reading thread; compared
// with what the round's own tree reader and sweep found. A flag is written by its number.
struct BackendFlag {
  std::uint32_t flag = 0;   // the flag's number
  bool expected = false;    // what the sweep saw the bit become (the known flag: set)
  bool known = false;       // this is the flag that is set in every playthrough, not one from a mark
  bool valid = false;       // the backend found the flag's group
  bool set = false;         // what the backend read
};
struct BackendFound {
  bool discovered = false;   // discovery read the build's files and made its pass
  bool flags_group = false;  // it found everything the flags group asks for
  bool ready = false;        // it found enough to start (not expected: only the flags are placed)
  std::uint32_t items = 0;   // items resolved, of those the design asks for
  std::uint32_t table_items = 0;
  std::uint32_t table_refused = 0;
  std::uint64_t calls = 0;   // times the flags group was read alone
  std::uint64_t reads = 0;   // of those, the ones that gave a frame
  bool known_read = false;   // the known flag was read at the last call
  bool known_set = false;
  bool tripped = false;      // the flags group's breaker tripped
  std::uint64_t reader_faults = 0;
  std::vector<BackendFlag> flags;  // the known flag first, then the marks' flags; at most 64
};

// A static found by what its object holds (proposal 0005 §6.1's `invariant`): the slot of the data behind which one
// field rose by the clock in nearly every pass of the rising search, far ahead of every other. The code's references
// to the slot are its sites and witnesses.
struct InvariantFound {
  std::string label;       // the catalogue's
  std::uint32_t id = 0;
  std::uint32_t rva = 0;     // the slot
  std::uint32_t offset = 0;  // the field, from the object's start
  std::uint32_t rose = 0;    // passes it rose in
  std::uint32_t passes = 0;  // of so many comparisons of the field from its first rise
  std::uint32_t sites = 0;   // instructions of the code that refer to the slot
  std::vector<std::uint32_t> witnesses;
};


// The scan by phases (in game; the twenty-second read-only round). A set of objects is copied in each of the
// tester's phases, and for every 32-bit field it is kept, a phase at a time, which bits never changed in it. A
// pattern of the round's names phases in which a field is to hold one value and phases in which it is to hold
// another (the game's menu open against closed; mounted against on foot), or phases across which a count is to
// have gone up by so many (the loading screens so far). What is told is where a field or a bit fits: never a
// value of it.
struct PhaseHit {
  std::uint32_t target = 0;   // which of `targets`
  std::uint32_t offset = 0;   // the 32-bit field, from the object's start
  bool whole = false;         // the whole field fits; else one bit of it does
  std::uint32_t bit = 0;      // that bit; with `whole`, the one bit the two values differ in, where `one_bit`
  bool one_bit = false;       // whole: the two values differ in one bit only
  bool off_zero = false;      // whole: the value outside the pattern's phases is nothing
  bool on_small = false;      // whole: the value inside them is 1 to 255
};
struct PhasePatternFound {
  std::uint32_t pattern = 0;      // which of the round's patterns (its word)
  std::uint32_t targets = 0;      // targets it could be tried on: of its group, copied in every phase it names
  std::uint32_t wholes = 0;       // fields that fit as a whole, in all
  std::uint32_t bits = 0;         // bits that fit where the whole field does not
  bool cut = false;               // not all of them are in `hits`: more fitted than are listed, or the round
                                  // shortened the list to keep the report within its limit
  std::vector<PhaseHit> hits;     // the first of them, by target and offset; of a cut list, whole fields first
};
struct PhaseTarget {
  std::uint32_t kind = 0;         // 0 a static's object, 1 the main player's object, 2 one of its parts
  std::uint32_t id = 0;           // the catalogue's number, where the static has one
  std::uint32_t rva = 0;          // the static
  std::uint32_t part = 0;         // the part's place in the holder, in words
  std::uint32_t group = 0;        // the round's: which patterns are tried on it
  std::uint32_t bytes = 0;        // the least a copy held
  std::uint32_t copies = 0;
  std::uint32_t phases_seen = 0;  // a bit a phase in which it was copied
  std::uint32_t skip = 0;         // where in the object its copy begins (a fit's offset counts from here)
};
struct PhaseFound {
  std::uint32_t passes = 0;
  std::uint32_t absent = 0;       // passes with no main player
  std::uint32_t phase = 0;
  std::uint32_t targets_total = 0;
  std::uint32_t targets_copied = 0;
  std::vector<std::uint32_t> copies_by;  // by phase: copies folded in, of the targets copied at every pass
  std::vector<std::uint32_t> once_by;    //   and of those copied once a phase
  // By phase: passes that ended before their last target because the next mark had come (overtaken), or because
  // the pass was still under way too long after the phase's mark (late). Their targets not yet copied were left.
  std::vector<std::uint32_t> overtaken_by, late_by;
  std::vector<PhaseTarget> targets;  // those copied once at least and named by the round (a static with a number,
                                     // the player, its parts), and any target with a hit
  std::vector<PhasePatternFound> patterns;
};

// The watch of listed fields (the twenty-fourth round): a few 32-bit fields, or single bits, of a static's object
// or of the main player's, looked at often (ten times a second) or once a second. Of each: in how many looks it
// read something, in how many it had changed, by the tester's spans; how many different values it took; and,
// where the round says so, the values themselves (a state of the game's own, as a menu's) and when each change
// came, in milliseconds since the watch's first look. Of a field of the main player's never a value.
struct FieldTold {
  std::uint32_t kind = 0;    // 0 a static's object, 1 the main player's
  std::uint32_t id = 0;      // the catalogue's number, where the static has one
  std::uint32_t rva = 0;     // the static
  std::uint32_t offset = 0;  // of the 32-bit field in the object
  std::uint32_t bit = 32;    // the one bit looked at, or 32: the whole field
  bool fast = false;         // looked at ten times a second (once a second otherwise)
  std::uint32_t looks = 0;   // looks that read it
  std::uint32_t set = 0;     //   of them, not nothing
  std::uint32_t changes = 0; //   and another value than the look before
  std::uint32_t rose = 0;    //   of those, a rise by one
  std::vector<std::uint32_t> looks_by, set_by, changes_by;  // by the marks passed
  std::uint32_t values_seen = 0;           // how many different values (nine: more than eight)
  std::vector<std::uint32_t> values;       // those values, where the round tells them
  std::vector<std::uint32_t> change_ms;    // when the first changes came, where the round tells it
  std::vector<std::uint32_t> change_to;    //   and to which value, where the values are told
  // The field lies behind the pointer at `via` in the static's object (0xFFFFFFFF: in the static's object itself).
  std::uint32_t via = 0xFFFF'FFFF;
  std::uint32_t no_way = 0;                // looks in which that pointer was nothing or could not be read: no value
};
struct FieldsFound {
  std::uint32_t fast_passes = 0;
  std::uint32_t slow_passes = 0;
  std::uint32_t absent = 0;                // slow passes with no main player
  std::vector<std::uint32_t> mark_ms;      // when each mark came, on the same clock as change_ms
  std::vector<FieldTold> fields;
};

// The search for the camera's matrix (the twenty-fifth round): in the camera's object and the objects it points
// to, a block of sixteen fractions whose three axes are unit vectors at right angles and whose position lies near
// the main player. Of each candidate: where it lies, and counts of looks in which a statement about it held, some
// by the tester's spans. No position, no axis and no angle is told.
struct CameraTold {
  bool own = false;          // in the camera's own object (else behind the pointer at `via` in it)
  std::uint32_t via = 0;
  std::uint32_t offset = 0;  // of the sixteen fractions in that object
  bool columns = false;      // the axes and the position in the columns, not the rows
  // The block holds the other transform, from the world to the camera (Engine's WHY§812 names it as its
  // fallback): the axes are then read across the block and the position worked out from its fourth row or column.
  bool inverse = false;
  std::uint32_t looks = 0;
  std::uint32_t shaped = 0;      // looks with three unit axes at right angles
  std::uint32_t nearby = 0;      //   the position 2 to 20 m from the main player
  std::uint32_t towards = 0;     //   the third axis pointing from the position towards the main player
  std::uint32_t away = 0;        //   or away from it
  std::uint32_t up_level = 0;    //   the second axis pointing up
  std::uint32_t cross_plus = 0;  //   the first axis cross the second is the third
  std::uint32_t cross_minus = 0; //   or its opposite
  // By the marks passed: looks; looks in which the third axis's heading (its x against its z) had grown, or
  // shrunk, since the look before; whether it went once round, growing or shrinking (0 or 1); looks in which the
  // third axis's height had risen or fallen; whether that height swung by half or more (0 or 1); looks in which
  // the main player had moved since the look before, and of those the ones in which the position moved with it.
  std::vector<std::uint32_t> looks_by, turn_plus_by, turn_minus_by, round_plus_by, round_minus_by, rose_by, fell_by,
      swung_by, moved_by, follows_by;
  std::vector<std::uint32_t> still_fractions;  // places of fractions between 0.2 and 2.5 just after the block
                                               // that never changed (a field of view may be one)
  std::vector<std::uint32_t> still_classes;    // of each: 1 below 0.6, 2 from 0.6 to 1.2, 3 above (a field of view
                                               // in radians is of class 2 measured upright, mostly 3 across)
};
struct CameraFound {
  std::uint32_t searches = 0;         // passes over the camera's object and what it points to
  std::uint32_t objects = 0;          // objects copied in the last one
  std::uint32_t looks = 0;            // looks at the candidates
  std::uint32_t without_player = 0;   // looks skipped for want of the main player's position
  std::vector<CameraTold> candidates;
};

// The types of the characters near, as read through the layout (the twenty-fifth round): for each value seen (the
// game's own small numbers), in how many sightings, by the marks passed.
struct KindTold {
  std::uint32_t value = 0;
  std::uint32_t sightings = 0;
  std::vector<std::uint32_t> sightings_by;
};

// The camera as the reader read it through the layout (the twenty-sixth round): the same counts as a candidate of
// the search has, on the layout's own reading; and of the field of view and the aspect beside it, in how many
// looks each was of a plausible size and how often it changed. No value.
struct CameraReadFound {
  CameraTold told;
  std::uint32_t fov_in_range = 0;     // looks with the field of view between 0.2 and 2.5
  std::uint32_t fov_changes = 0;
  std::uint32_t aspect_in_range = 0;  // looks with the aspect between 1 and 4
  std::uint32_t aspect_changes = 0;
  // By the marks passed (the twenty-seventh round): the shaped looks, those with the position 2 to 20 m from the
  // main player, those with the third axis towards it, and the looks in which the field of view had changed.
  std::vector<std::uint32_t> shaped_by, nearby_by, towards_by, fov_changes_by;
};

// The look at the set of players (the twenty-sixth round): behind the characters manager's pointer to it, the
// addresses that lead to something shaped as a character (its first word in the game's image, its handle
// something). By the marks passed: looks; such characters summed over the looks, and the most in one look; looks
// in which the main player was one of them; looks in which another was; and of the others, those of the main
// player's own class. The others' types by value. And where in the set's first 1 KiB such an address stood.
struct SetFound {
  std::uint32_t looks = 0;
  std::uint32_t absent = 0;  // looks with no set behind the pointer
  std::vector<std::uint32_t> looks_by, entries_by, most_by, self_by, others_by, same_class_by;
  std::vector<KindTold> kinds;
  std::vector<std::uint32_t> places;
};

// The look at the characters manager's other lists (the twenty-seventh round): each word of the manager's object
// after its pointer to the set of players that holds an address is looked at as the set is: the first bytes behind
// it, and behind each address listed there. By the marks passed, for each such word: looks in which it held an
// address; looks in which that address led straight to something shaped as a character; such characters listed
// behind it, summed and the most in a look; looks with the main player among them, with another, and the others of
// the main player's class. The types of the characters by value, and where in the object their addresses stood.
struct ListTold {
  std::uint32_t word = 0;  // the word's place in the manager's object
  std::uint32_t looks = 0;
  std::vector<std::uint32_t> looks_by, direct_by, entries_by, most_by, self_by, others_by, same_class_by;
  std::vector<KindTold> kinds;
  std::vector<std::uint32_t> places;
};
// A word of the manager's object told by its values (the owner allowed the numbers, 2026-12-05): the 32-bit number
// at the place, by the marks passed, eight different ones at most. A look in which the eight bytes there hold an
// address is counted and its value is not told.
struct ValueTold {
  std::uint32_t word = 0;
  std::uint32_t looks = 0;
  std::uint32_t more = 0;  // looks with a ninth value or a later one
  std::vector<std::uint32_t> addresses_by;
  std::vector<KindTold> values;
};
struct ListsFound {
  std::uint32_t passes = 0;  // looks over all the words
  std::uint32_t absent = 0;  // with no manager's object to read
  std::vector<std::uint32_t> passes_by;
  std::vector<ListTold> lists;
  std::vector<ValueTold> values;
};

// The talk (the twenty-seventh round). Four times a second the first bytes of the menus' object: by the marks
// passed, the looks, those with the line's bit of the open kinds, and those with a number at the talk's place; the
// number's values (the owner allowed them); and, in the looks that had the near characters' ids from the reader,
// whether the number is one of their handles (the eight bytes, or either half), entity ids or NPC param ids.
// While the line's bit stands, the search for the line's text: the menus' object, what it points to and what
// those point to, each looked through for text by its shape. A place of text is told by where it lies, and one
// whose text had more than one length also by how many characters it held; no character of it is kept or told.
struct TextTold {
  std::uint32_t depth = 0;   // 0: in the menus' own object; 1: behind a pointer of it; 2: behind one of that
  std::uint32_t via = 0;     // depth 1 and 2: the pointer's place in the menus' object
  std::uint32_t inner = 0;   // depth 2: the second pointer's place in the object between
  std::uint32_t offset = 0;  // of the text in what was read
  std::uint32_t sightings = 0;
  std::uint32_t length_changes = 0;  // sightings with another length than the sighting before
  std::uint32_t to_end = 0;          // sightings in which it ran to the end of what was read: the length is the least
  std::vector<std::uint32_t> sightings_by, length_by;  // by the marks passed: sightings, and the length last seen
  std::vector<std::uint32_t> lengths;                  // the different lengths, eight at most, in characters
                                                       // (both lengths only where the place had more than one)
  // The twenty-eighth round: where a run was cut by its copy's end, one longer read at its place; how many, and
  // of them those the longer read's end cut as well (they give no length either).
  std::uint32_t long_reads = 0, long_cut = 0;
};
struct TalkFound {
  std::uint32_t looks = 0;
  std::vector<std::uint32_t> looks_by, line_by, number_by;
  std::vector<KindTold> numbers;
  std::uint32_t numbers_more = 0;  // looks with a ninth value or a later one
  std::vector<std::uint32_t> near_known_by, as_handle_by, as_handle_half_by, as_entity_by, as_param_by;
  std::uint32_t searches = 0;      // searches for the line's text that came to their end
  std::uint32_t searches_cut = 0;  //   and those the line's end cut short
  std::uint32_t searches_held = 0;  //   the looks at a standing line at which no search began, because the
  std::vector<std::uint32_t> searches_held_by;  //   length to pass over was not yet known; and by span
  std::vector<std::uint32_t> searches_by;
  // The twenty-eighth round: searches begun without the subtitle's bit, in a span the round names for it (a talk
  // held with the subtitles off, between the tester's two marks), by span; the longer reads at cut runs, those
  // still cut, and the cut runs of a search beyond the ones it reads again.
  std::vector<std::uint32_t> searches_marked_by;
  std::uint32_t long_reads = 0, long_cut = 0, long_more = 0;
  std::uint32_t objects = 0, deep_objects = 0;  // objects copied in the last search, by depth
  std::vector<TextTold> texts;
  std::uint32_t texts_more = 0;      // places of text kept beyond the ones told
  std::uint32_t sightings_lost = 0;  // sightings at places beyond the ones kept
};

// The follow (the twenty-eighth round). Twice a second, from the first mark to the end of the talks, one look:
// the named objects' first bytes, the main player's object and its parts, each copied whole; and the menus' first
// bytes before and after, by which the look is sorted: a subtitle shown, the open kinds' sign of a talk, and, by
// the tester's marks, inside a talk or in the stand after one. A look is folded in two seconds later, once it is
// known what came after it; one whose sign changed while it was taken, or stands next to a change, is left out of
// that sign's two sides. A pattern is a sign's two sides: a field, or a bit, fits it that read one way in every
// look on the one side and another way in every look on the other. The partner's pattern: a whole field that
// kept one value through each talk, the same in the talks with the one NPC, another in those with the other.
// Its hits are PhaseHit's, with `bit` holding which of the near characters' ids both values were (1 a half of a
// handle, 2 an entity id, 4 an NPC param id, 8 a half of an address) and `on_small` that the talks with the
// subtitles off agree. The fields that fitted the subtitle's pattern when the first talk with the subtitles off
// began are then counted look by look: on its one value, on its other, or neither, by span. Places and counts:
// no value of any field is kept past the look or told.
struct FollowPatternFound {
  std::uint32_t pattern = 0;   // 0 the subtitle, 1 the talk's sign, 2 inside a marked talk, 3 the partner
  std::uint32_t on_looks = 0;  // looks folded into its one side, and into its other
  std::uint32_t off_looks = 0;
  std::uint32_t wholes = 0, bits = 0;
  bool cut = false;
  std::vector<PhaseHit> hits;  // whole fields first
};
struct FollowCandidate {
  std::uint32_t target = 0, offset = 0;
  std::uint32_t bit = 32;      // one bit of the field, or 32: the whole field
  std::vector<std::uint32_t> on_by, off_by, other_by;  // looks from the learning on, by the marks passed
};
struct FollowFound {
  std::uint32_t looks = 0;     // looks taken
  std::uint32_t folded = 0;    //   of them folded in
  std::uint32_t mixed = 0;     // looks dropped: the menus' first bytes did not read, or the copies ran out
  std::uint32_t absent = 0;    // looks with no main player
  std::vector<std::uint32_t> looks_by;                      // by the marks passed
  std::vector<std::uint32_t> subtitle_by, sign_by, marked_by, quiet_by;  // folded into each side, by span
  std::vector<PhaseTarget> targets;
  std::vector<FollowPatternFound> patterns;
  bool learned = false;
  std::vector<FollowCandidate> candidates;
  std::uint32_t candidates_more = 0;
  std::uint32_t near_kept = 0;  // near characters whose ids were kept for the partner's comparison
};

// The tape (the twenty-ninth round; the owner's words of 2026-12-06: "make sure the data gets captured", and yes to
// values). It only captures; every comparison is made afterwards, from what it wrote. Each look copies its targets:
// the roots the round names, and what the pointers they hold lead to, a step or two behind. Before anything of a
// copy is kept its text is taken out: every run of text is zeroed and only its place and length kept, and any
// stretch equal to the character's name, which the tape reads for this and never writes, is zeroed with no length.
// Then, for each target, the 32-bit fields that changed since its last look go on the tape with their new values.
// These are the tape's own counts; the tape itself is a file of records beside the report (TapeSeek's format).
// The survey of the game's two stores of tables (plan 20, the first focused job; Engine's K303): what a walker of
// the probe's own found there, by counts, ids and lengths. The rows are flat lists of numbers, so many columns a
// row (TablesSeek's constants name them):
//   lists (8): the word of the store's object the list stands behind (0xFFFFFFFF: the store's own object); where its
//     first table's word stands and the step between tables' words (params), 0 and 8 (text); its entries; its level
//     (2: its entries are lists themselves); and the tables, the nothings and the failures among its entries.
//   counts (3): a list's row, a place in the store's object, and the number there, where it may be the list's count.
//   shapes (9): the blocks that agreed on it; then, of a text block, where its groups' count stands, where its
//     groups begin, 0, a group's size and the order of its three numbers (0 to 5: the places of index, first id and
//     last id); of a param block, 0xFFFFFFFF, where its row references begin (or the word they stand behind), 1 for
//     behind, a reference's size, 0, where in it the row's place stands and how wide, and 1 for an address.
//   paths (4): the entries that took it; the pointers followed from an entry to its block (0 to 2), and where each
//     stands in its object.
//   stored (4): what a block's header stores (1 the groups' count, 2 the strings' count, 3 the groups' place, 4 the
//     offsets' place, 5 the rows' count, 6 the rows' place, 7 the address of the list of strings, 9 a number less
//     than 64 bytes past the end of the block's last string: its length; 10 the place of a param table's own name, at the
//     end of its rows' data or just behind; and 8, of that list's own entries: 1 they
//     are the strings' addresses, 0 their places in the block), where (0xFFFFFFFF: not stored, it follows what is
//     before it), how wide, and the blocks that agreed.
//   rows (10): the list's row, the entry (its place in the list; params: its word's place), the group (text, in a
//     list of lists: the entry within, from 1), the state (0 nothing, 1 a table, 2 no table by any shape, 3 not
//     readable, 4 a list); then of a text table its groups, its ids, the ids that have a string, its first and its
//     last id, and the lengths of its first and last strings in units (the first in the high half; 0xFFFF: none);
//     of a param table the pointers followed, its rows, a row's size, whether the block says its rows itself, its
//     first and its last id, and the mark of its own name (FNV-1a, 32 bits; 0: none met): never the name.
//   a sample: bytes as numbers of four bytes, after the tape's rule against text (its runs: a place, a length and a
//     kind each): 1 the store's first bytes, 2 a block's header (never as far as a string or a row), 3 its first
//     four groups or row references, 4 and 5 the objects on the way to it (to the pointer followed), 6 the classes
//     of an object's words (no values), 7 the first bytes of an object where no table was found.
// A look-up: an id the game named in the run (a line spoken, a kind of character near), and every table that holds it.
//   text (6): the id, the list's row (0xFFFFFFFF: in no table), the entry, the group, which of the table's groups
//     holds it, and its string's length in units (0xFFFE: in a group, with no string; 0xFFFF: not read).
//   params (3): the id, the list's row (0xFFFFFFFF: in no table) and the entry.
// The names' search (a job's `names`, Engine's K336), once a pass has told its tables: where in a kind's row the
// number of its name stands, and in which tables of text the names lie. The job names the text's entries to search,
// in the order EldenNet would. The sheets of rows that hold the kinds near are read whole, and of every 32-bit field
// it is counted how many rows hold nothing, a number one of those tables has a string for, or another number: a
// name's field is the one whose numbers are nearly all names. It is taken only where it stands out: with many different
// numbers, and twice as many as the next field of any sheet; where two are close, or none will do, the counts say so
// and no value of a row is kept (Engine's K345: rather a second run than a guess). Of the field taken, only the numbers
// of the kinds that stood near are kept, and of a string only its length and two yes-or-no answers. A foe's bar brings
// its own number of a name and the kind it stands for: the same name by two ways that share nothing.
//   tables (6): the text's entry, whether a table is there, its ids, those with a string, its first and its last id.
//   sheets (6): the params' list and the entry, its rows, a row's size, the rows read, and the kinds near it holds.
//   fields (9): the sheet, the field's place; the rows that hold nothing (nought or less), a number with a string,
//     one in a group with none, and one no table has; its different numbers (at most 1024, a little under the true
//     count); and the first and the last of the job's tables that gave a string (their places in the job's order).
//   by (4): the sheet, the field's place, the table (its place in the job's order) and the rows it gave a string for.
//   answers (8): 1 a kind near, by its row, or 2 a foe's bar, by its own number; the kind; the sheet and the field's
//     place (0xFFFFFFFF for a bar); the name's number; the table that gave it (its place in the job's
//     order; 0xFFFFFFFF: none did); its string's length in units (0xFFFF: none); and what stands in the string (1 a
//     "<", 2 a line's end, 4 another unit below a blank).
struct TablesNames {
  std::vector<std::uint32_t> tables, sheets, fields, by, answers;
  std::uint32_t verdict = 0;         // 0 no field will do (so far), 1 one stands out, 2 two are too close
  std::uint32_t sheet = 0, at = 0;   // the field taken, where one stands out
  std::uint32_t bars_wanted = 0;
  std::uint32_t left = 0;            // sheets not read to their end, and kinds and bars not answered yet
};
// The sheets' search (a job's `sheets`, for package 53), once a pass has told its tables: of each param table the job
// names by its number in the game's list, which fields hold numbers of texts and of which text tables; by which fields
// a row stands in the world, told by the rows near which the player stood at each press; and whether the lines spoken
// are rows of it; and which fields hold numbers of event flags. Counts and places: of a row only its own id, where the
// player stood by it or a line was it, of the texts that its fields name the table and the length, and of the flags
// whether they are set. No value of a field is kept, and no text.
//   sheets (5): the param table's number, its rows, a row's size, the rows read, and the fields told of it.
//   fields (12): the sheet (its place in the job's order), the field's place; the rows that hold nothing (nought or
//     less), an id of some text table (with a string or not), and another number; its different ids (at most 1024, a
//     little under the true count); and the three text tables with most of them, each its number and the rows.
//   arrivals (5): the press; the map's number, as the player's character has it, and the player's place in that map
//     in decimetres (three; below nothing as two's complement; 0xFFFFFFFF: no number).
//   places (8): the press, the sheet; where in the row the map's number stands and how (0 as the character has it,
//     1 byte by byte; 2 and 3 the same, in a square of the open country beside the player's own), where the place's
//     three numbers stand; the nearest row's id, how far it is in decimetres, and how many rows are within three
//     hundred metres along each axis. The nearest first, 32 at most a sheet and a press.
//   answers (8): 1 a line spoken or 2 an arrival; the line's number or the press; the sheet, the row's id, and how
//     far the line's number is above it (0: the row is the line's own); the field's place, the text table and the
//     string's length in units (0xFFFFFFFF: none). Of an arrival, the four nearest different rows of each sheet.
//   flags (6): the sheet, the field's place; the rows whose number is a flag that is set, one that is not, and of no
//     flag the game keeps; and the different flags (at most 1024, as above).
//   lit (5): the press, the sheet, the row's id, the field's place, and whether that flag is set (1, 0; 0xFFFFFFFF: no
//     such flag).
struct TablesSheets {
  std::vector<std::uint32_t> sheets, fields, arrivals, places, answers, flags, lit;
  std::uint32_t lines = 0;           // the lines spoken that were asked for
  std::uint32_t left = 0;            // sheets, arrivals, lines and answers not gone through yet
};
struct TablesSample {
  std::uint32_t what = 0, list = 0, slot = 0;
  std::vector<std::uint32_t> words, runs;
};
struct TablesStore {
  bool there = false;                // the store's static held an object
  std::uint32_t span = 0;            // bytes of it that were copied
  std::vector<std::uint32_t> lists, counts, shapes, paths, stored, rows;
  std::uint32_t rows_more = 0;       // rows beyond the cap
  std::vector<TablesSample> samples;
  std::uint32_t tables = 0, nulls = 0, failed = 0;
  std::uint64_t items = 0;           // text: groups; params: rows
  std::uint64_t strings = 0, present = 0;  // text: ids, and ids with a string
  std::uint32_t searches = 0, shape_searches = 0;  // whole searches of a way, and of a shape, that found nothing
};
struct TablesFound {
  std::uint32_t passes = 0, asked = 0;
  std::vector<std::uint32_t> pass_ms, pass_copies;  // each pass: its end since the walker's first step, its copies
  std::uint64_t copies = 0, refused = 0, cuts = 0;
  std::uint64_t dropped = 0;         // parts of the walk that did not fit one step's share of copies, left out
  std::uint32_t differ = 0;          // rows of the last pass that differ from the pass before
  bool capped = false;               // the last pass ended at its cap of copies
  std::uint32_t ids_kept = 0;        // param ids held for the look-ups
  TablesStore text, params;
  std::vector<std::uint32_t> text_lookups, param_lookups;
  std::uint32_t text_wanted = 0, param_wanted = 0;
  std::optional<TablesNames> names;  // where the job asks for the names' search
  std::optional<TablesSheets> sheets;  // where the job asks for the sheets' search
  // Where the job asks for items' names, 5 numbers an item: its kind (proto::ItemKind), its name's number, the first of
  // the job's tables of that kind with a string for it (0xFFFFFFFF: none has one), the string's length in UTF-16 units
  // (0xFFFE: a table has the number and no string; 0xFFFF: no table has it, or it did not read), and its marks (as the
  // names' answers have them).
  std::vector<std::uint32_t> item_lookups;
  std::uint32_t items_wanted = 0;
  // Where the job asks for ids (its `ranges`): of each group of those tables of text, 3 numbers: the text's entry, the
  // group's first id and its last. Ids of texts, never a text: the place where a field of an object holds one of
  // them is then looked for in the tape, with the game closed.
  std::vector<std::uint32_t> text_ranges;
  std::uint32_t text_ranges_more = 0;  // groups beyond the cap
};

// The watch of small numbers (plan 21, the place's job; lodestar_trial.hpp's SmallWatch). Of a few statics' objects,
// their first bytes as 32-bit words, looked at from the round's start, the title and the loading screens among them,
// where the tape may not look (no name to take out). Only a word that reads below kSmall, or all ones, is told:
// no letter of any text is such a number, so nothing of a name or of the game's text can stand in a row.
//   words: rows of 6: the object (its place among the round's), the word's offset, the values seen (bit n: n),
//     whether it read all ones, its changes, and the looks in which it read anything else (never told what).
//   events: rows of 6: milliseconds since the first look, the marks passed, the object, the offset, from, to
//     (all ones as it is). A word's changes beyond its share, and all beyond the cap, are counted in `events_more`.
struct SmallFound {
  std::uint32_t looks = 0, absent = 0;  // looks; and an object that was not there or did not read, each time
  std::vector<std::uint32_t> looks_by;  // looks, by the marks passed
  std::vector<std::uint32_t> words, events;
  std::uint32_t events_more = 0;
};

// The points that move with a body (the head's job; Engine's K915; lodestar_trial.hpp's PointsSeek). What the walks
// found and what the file beside this report holds; the points themselves are in the file alone.
//   walked: rows of 8: the subject, its slot (0 the player), its kind, the objects read, the deepest step, the objects
//     kept, the points in them, and how the walk ended (0 its room for objects was full, 1 whole, 2 its time was up).
//   under_way: the walk that was not over: its subject, the objects read, those met, and its looks (nothing: none was).
struct PointsFound {
  std::uint32_t looks = 0, subjects = 0, subjects_more = 0;  // looks; bodies followed; and those beyond the room for them
  std::uint64_t objects = 0, refused = 0;                    // objects read by the walks; and addresses that did not read
  std::uint32_t kept = 0, points = 0, points_more = 0;       // objects with a point; points; and points beyond the cap
  std::uint64_t changes = 0, bytes = 0;                      // a point's new places written; the file's bytes
  std::uint32_t breaks = 0;                                  // steps of a way that led elsewhere later on
  std::uint32_t turns_cut = 0;                               // looks whose time did not reach every kept object
  std::uint32_t left = 0;                                    // walks given up: the body had gone, or was hardly there yet
  std::uint32_t probes_most = 0;                             // the longest search of a walk's table for one address
  bool full = false;                                         // the file's cap was met
  std::vector<std::uint32_t> walked, under_way;
};

// The numbers that turn with the view (the compass, O280; Engine's K1214; lodestar_trial.hpp's TurnSeek): counts alone;
// the numbers themselves are in the file beside this report.
//   walked: rows of 4, a root each and then what the image's statics point to: the objects met, those read, those refused,
//     and how it ended (0 the room for objects was full, 1 whole, 2 its time was up).
//   by_depth: the objects met, by their steps from the root.
//   passes: rows of 6: which (1 to 4), the objects read, refused, the numbers that went on, those beyond the room, and the
//     objects that had moved.
struct TurnsFound {
  std::uint32_t looks = 0, unread = 0;  // looks; and those in which the heading did not read
  std::uint32_t stage = 0, again = 0;   // the stage reached; and passes begun anew, as the view had moved
  std::uint32_t statics = 0;            // objects the image's statics point to: entered last
  std::uint32_t late_left = 0;          // ways to one of them that were not taken
  std::uint64_t kept_bytes = 0;         // copied of the objects met
  std::uint32_t kept_more = 0;          // objects beyond the room for copies
  bool deepest = false;                 // the cap on steps was met: something lay beyond it
  std::uint32_t followed = 0, followed_more = 0;  // numbers followed; and those beyond the room
  std::uint32_t holders = 0, holders_more = 0;    // objects on the way to one whose still numbers were read; and beyond the room
  std::uint32_t turned = 0;                       // degrees the view has turned while they were
  bool by_marks = false, missed = false;          // a list's marker's search; and one of its presses came too soon
  std::uint64_t stirs = 0;                        // changes told of small numbers on the way to a marker's
  std::uint32_t places = 0, places_more = 0;      // of a place's search: objects that hold it; and those past the room
  std::uint64_t changes = 0, bytes = 0;           // new values written; the file's bytes
  std::uint32_t cut = 0;                          // looks whose time did not reach every number followed
  bool full = false;                              // the file's cap was met
  std::vector<std::uint32_t> walked, by_depth, passes;
};

// The proof of the talk's words by EldenNet's own reader (lodestar_trial.hpp's WordsProof): counts alone. No number of a
// line or of a text, and no word.
//   state: ErBackend::TalkWordsSeen's (0 unasked, 1 proving, 2 ready, 3 off), with what failed: the sheet's ParamMiss,
//     or a table's TextMiss and its number.
//   read, no_text, wordless, unread: the lines asked for by their answer: words found; no row, or a row without a text;
//     a text's number that none of the tables has; what could not be read.
//   tables: pairs of a table's number and the lines whose words stood in it.
struct WordsFound {
  std::uint32_t looks = 0, ready_looks = 0;  // looks; and those until the proofs had their answer
  std::uint32_t state = 0, sheet_miss = 0, text_miss = 0, table = 0;
  std::uint32_t lines = 0, lines_more = 0;   // lines heard, each once; and those past the room for them
  std::uint32_t read = 0, no_text = 0, wordless = 0, unread = 0, units_most = 0;
  std::vector<std::uint32_t> tables;
};

// The trials that change something in the game for a moment (O268; en-trial): counts and times alone, with no address,
// no handle and no number of a line.
//   spans: rows of kSpanColumns, a step of the job each: what it tries (0 a look, 1 the last row, 2 the talk learned,
//     3 its texts, 4 its voices, 5 both, 6 its voices at a number near that no sound has, 7 at one far off, 8 as 6 and the
//     texts gone, 9 its voices at the longest silent sound, 10 at a shorter one, 11 as 9 and the texts gone, 12 a
//     body turned by its heading's first place, 13 by all of them, 14 the compass put away by one write of its switch, 15
//     by one whenever the game puts it on), its press, whether it began and ended, why it ended
//     early (Director::Why),
//     why a place was refused last (0 never; No, without its sign), places taken, lines met, lines learned before it,
//     and when after its press it began.
//   places: rows of kPlaceColumns, a place taken each: its span's row, the place's kind, how it ended (End), how long
//     it was open in ms, our writes, the file's looks at it, those that found ours, those that found it emptied by the
//     game, and, of a look, how long it took to empty itself after our last word.
//   lines: rows of kLineColumns, a line spoken in a step of the talk's each, never by its number: the press before it,
//     which it is of the lines since that press (from 1), its place in the talk learned (from 1; 0 for another), when it
//     began after the first one there, and how long it stood, in ms.
//   turns: rows of kTurnColumns, a body turned each (first-writes §9): its span's row, how it ended (TurnEnd), the places
//     of the heading that were led, how long it was open and of that on the way back in ms, the file's looks, those after
//     which we wrote, how far it went from rest in tenths of a degree, and the ways asked for; then of each of four
//     places the looks that found ours there, what stood there before, and another heading.
//   switches: rows of kSwitchColumns, a time the compass was put away each (first-writes §10): its span's row, how it
//     ended (SwitchEnd), how long it was off and of that waiting to go back in ms, the file's looks, our writes, the looks
//     that found it off, on again, and with a menu open (not judged), and after how long it was first on again, in
//     microseconds (all ones: never).
//   sound: the silent sounds, never by their numbers: how the asking went (0 no step wants one, 1 not asked or not yet
//     answered, 2 found, 3 there is none, 4 no answer), then of the longest and of the shorter one each where it lies
//     (0 there is none, 1 with the person's own voices, 2 in the common ones) and how long it lasts, in ms.
struct TrialsFound {
  static constexpr std::size_t kSpanColumns = 10, kPlaceColumns = 9, kLineColumns = 5, kTurnColumns = 21,
                               kSwitchColumns = 10;
  std::uint32_t looks = 0;
  bool stopped = false;  // the tester's key
  std::uint32_t sheet = 0;  // the sheet of lines: 0 not asked for, 1 its proof still ran, 2 proved, 3 refused
  std::array<std::uint32_t, 5> sound{};
  std::vector<std::uint32_t> spans, places, lines, turns, switches;
  // By the press before it, a bit each: the steps that were to change something and took no place at all, whatever the
  // reason. (A look and the learning of a talk change nothing.)
  [[nodiscard]] std::uint32_t idle() const noexcept;
};

struct TapeFound {
  std::uint32_t looks = 0;          // looks taken
  std::uint32_t held = 0;           // looks not taken: the name was not read (fail closed)
  std::vector<std::uint32_t> looks_by;  // by the marks passed
  std::uint32_t roots = 0;          // targets the round named
  std::uint32_t targets = 0;        // all targets, those made on the way among them
  std::uint32_t targets_more = 0;   // pointers met that got no target: the root's share, or the tape's, was used up
  std::uint64_t copies = 0;         // copies made, and the bytes they held
  std::uint64_t bytes_read = 0;
  std::uint64_t refused = 0;        // copies refused (the address did not read)
  std::uint64_t changes = 0;        // fields' changes kept, with their values
  std::uint64_t changes_noise = 0;  // changes of fields past the noise's count: not kept
  std::uint64_t noise_sampled = 0;  // of those, in a target read at every look: written all the same, one in ten
  std::uint64_t noise_rested = 0;   // values written when a noise field of such a target came to rest
  std::uint32_t noisy_fields = 0;   // fields that changed more often than the noise's count
  std::uint64_t noise_turns = 0;       // a noise field's stops and starts, told by the look alone
  std::uint64_t noise_turns_more = 0;  // those past a field's share: not told
  std::uint32_t targets_late = 0;      // targets made after the first looks, from the later share
  std::uint64_t skipped = 0;           // copies that were what they were at the look before: nothing to take out
  std::uint32_t cut = 0;               // looks that the reader's share ended early
  std::uint32_t lean_look = 0;         // the look from which only the core roots were followed (0: never)
  bool first_again = false;            // the first pass met the account id and the tape began again
  std::uint32_t passes = 0;            // passes through what stands behind the core roots, each in its turn
  std::uint32_t passes_rest = 0;       // passes through the other roots and what stands behind them
  std::uint32_t accounts_late = 0;     // lower halves of an account id learned after the first passes were told
  std::uint64_t readings = 0;          // targets read, all looks together
  std::uint32_t read_us = 0;           // what a reading cost by the last looks, the look's own work included
  std::uint32_t restless = 0;       // targets whose address changed more often than the restless count
  std::uint64_t wide_runs = 0;      // runs of UTF-16 text zeroed (sightings)
  std::uint64_t narrow_runs = 0;    // runs of ASCII text zeroed
  std::uint64_t name_hits = 0;      // stretches equal to the name zeroed, and the cuts below that met one
  std::uint64_t name_cuts = 0;      // copies in which the name's own field was cut by its place
  std::vector<std::uint32_t> moved;  // by compared root: bit n, it read differently at the end of span n than at its
                                     //   beginning (a job file's `changed`)
  std::uint64_t account_hits = 0;   // account ids zeroed (eight bytes by their prefix), and their lower halves
  std::uint64_t account_low_hits = 0;  //   met alone and zeroed
  std::uint32_t accounts = 0;       // different account ids met
  std::uint32_t account_look = 0;   // the look that met the first (0: none)
  std::uint64_t tape_bytes = 0;     // written to the tape
  bool full = false;                // the tape reached its size and stopped
  bool done = false;                // the tape ended
  std::uint32_t look_us_most = 0;   // the longest look, and all looks together, in the reader's own time
  std::uint64_t look_us_total = 0;
  // The thirtieth round's.
  std::uint64_t spared_words = 0;   // words spared as pointers (sightings), and the readings made to ask
  std::uint64_t spare_probes = 0;
  std::uint64_t spared_by_page = 0; // words asked about in a region whose number reads as text, and on a held page
  std::uint64_t spare_waits = 0;    // copies whose words could not all be asked about in their look
  std::uint32_t arenas = 0;         // regions the tape has read a target in
  std::uint32_t kept_fields = 0;    // fields the round named as numbers or pointers
  std::uint64_t guard_words = 0;    // guard words round the tape's own buffers at the last test, and how many of
  std::uint32_t guards_broken = 0;  //   them did not hold their value (the most at any test)
  std::uint32_t guard_tests = 0;
  std::uint64_t copy_us = 0;        // the copies alone, by the caller's clock; and the text rule's work
  std::uint64_t scrub_us = 0;
  std::uint64_t always_readings = 0;  // readings made because their root is read at every look
  std::uint32_t slot_changes = 0;   // times a near slot took another character
  std::uint32_t hand_changes = 0;   // times the slot of the character at hand took another character
  std::uint32_t hand_drops = 0;     // times it let its character go because that character's memory was refused
  std::uint64_t hand_held = 0;      // looks in which it kept its character while the pointer read zero
};

// The player's summoned spirits through the layout (the twenty-eighth round), frame by frame of the reader: by the
// marks passed, the frames that read the layout's leads, those in which the list's object was copied, those with a
// character at its start and in its slots, the most in its slots in one frame, and what was listed and is no
// character, and the frames in which a read was refused (the look ended there); the frames in which a slot's
// character stood within thirty metres of the main player, and beyond, and the same of the one at the start; the
// two counts' values and the types' values, as kinds are told. No handle and no position. (One distance only: the
// owner was asked for thirty metres.)
struct SummonsFound {
  std::uint32_t frames = 0;
  std::vector<std::uint32_t> frames_by, list_by, head_by, slots_by, most_by, not_chr_by, refused_by;
  std::vector<std::uint32_t> near_by, far_by, head_near_by, head_far_by;
  std::vector<KindTold> groups, counts, head_kinds, slot_kinds;
};

// The search for where the game lists some of the characters near (the twenty-fifth round; a summoned spirit, an
// invader): in the characters manager's object and the objects it points to, the places that held the handle or
// the address of a near character whose type is not the commonest. Places and counts by span; no handle and no
// address is told.
struct HandleTold {
  bool own = false;            // in the manager's own object (else behind the pointer at `via` in it)
  std::uint32_t via = 0;
  std::uint32_t offset = 0;    // of the eight bytes in that object
  bool address = false;        // it held the character's address, not its handle
  std::uint32_t hits = 0;
  std::vector<std::uint32_t> hits_by;  // by the marks passed
};
struct HandleFound {
  std::uint32_t seeks = 0;                 // passes made with such a character near
  std::vector<std::uint32_t> seeks_by;     // by the marks passed
  std::uint32_t objects = 0;               // objects copied in the last one
  std::vector<HandleTold> candidates;
};

// What the round itself cost (the twenty-second round; the engine's question, with the owner's word, O151):
// EldenNet's own megabytes on its heap, and the time its reader thread spent at work in its steps, by EldenNet's
// own clock (no thread time is asked of Windows).
struct CostFound {
  std::uint32_t own_mb_start = 0;    // the DLL's own heap, in MB, when the round began
  std::uint32_t own_mb_most = 0;
  std::uint32_t own_mb_end = 0;      // at this report
  std::uint64_t reader_busy_ms = 0;  // the reader thread's steps, begin to end, summed
  std::uint64_t session_s = 0;       // since the round began
  // The searches' copies (the thirtieth round; WHY§1147): how many were asked for, and what the two halves of a
  // copy took, all together and at the most: the asking (what Windows says of the pages), and the copy itself.
  std::uint64_t asked = 0, ask_us = 0, copy_us = 0, ask_most_us = 0, copy_most_us = 0;
  // The thirty-first round (WHY§1163, rulings 1 and 3). The asking, counted apart: the questions put to Windows,
  // the copies that an answer of the same step served, those that an answer of an earlier step served (the trial:
  // for a second at most), and the copies that failed after such an older answer. The tape's thread and operator
  // new: the looks counted once the tape was warm, the calls in them, and the looks with a call. And the leaving:
  // whether the round left when the game's window went, and the milliseconds from the window's going to this
  // report.
  std::uint64_t questions = 0, again_step = 0, again_across = 0, failed_again = 0;
  std::uint64_t tape_warm_looks = 0, tape_news = 0, tape_news_looks = 0;
  bool left = false;
  std::uint64_t left_ms = 0;
};

struct Found {
  ImageFound image;
  AccessorFound accessor;
  std::vector<ClassFound> classes;
  TableFound table;
  std::vector<LeadClasses> lead_classes;    // for each manager the leads ask for, offline and in game
  std::optional<InstancesFound> instances;  // the in-game round's; nothing offline
  std::optional<TrialFound> trial;          // the in-game round's
  std::optional<ClockFound> clock;          // the in-game round's searches by what an object holds (step L6)
  std::optional<RisingFound> rising;
  std::optional<SearchFound> search;
  std::optional<MembersFound> members;
  std::optional<ScanFound> scan;
  std::optional<WatchFound> watch;
  std::optional<SweepFound> sweep;
  std::optional<TreeFound> tree;
  std::optional<BackendFound> backend;
  std::optional<StateFound> state;
  std::optional<CharFound> chars;
  std::optional<PairFound> pair;
  std::optional<PartsFound> parts;
  std::optional<WorldRead> world;
  std::optional<SurveyFound> survey;
  std::optional<SheetFound> sheet;
  std::optional<PhaseFound> phases;
  std::optional<FieldsFound> fields;        // the watch of listed fields (the twenty-fourth round)
  std::optional<CameraFound> camera;        // the search for the camera's matrix (the twenty-fifth round)
  std::optional<HandleFound> handles;       // the search for where some near characters are listed
  std::vector<KindTold> kinds;              // the near characters' types
  std::optional<CameraReadFound> camera_read;  // the camera through the layout (the twenty-sixth round)
  std::optional<SetFound> player_set;          // the look at the set of players
  std::vector<KindTold> ride_states;           // the ride state's values, as kinds are told
  std::optional<ListsFound> lists;             // the manager's other lists (the twenty-seventh round)
  std::optional<TalkFound> talk;               // the talk's number and the line's text
  std::optional<FollowFound> follow;           // the follow (the twenty-eighth round)
  std::optional<TapeFound> tape;               // the tape (the twenty-ninth round)
  std::optional<TablesFound> tables;  // the survey of the two stores of tables (plan 20)
  std::optional<SmallFound> small;    // the watch of small numbers (plan 21)
  std::optional<PointsFound> points;  // the points that move with a body (the head's job)
  std::optional<TurnsFound> turns;    // the numbers that turn with the view (the compass)
  std::optional<TrialsFound> trials;  // the trials that write (O268)
  std::optional<WordsFound> words;    // the talk's words, proved by EldenNet's own reader
  std::optional<LayoutFound> layout;  // a job's readings through the build's table (layout_look.hpp)
  std::optional<StoresFound> stores;  // and what EldenNet's own reader made of the two stores of tables (package 52)
  std::optional<SummonsFound> summons;         // the summoned spirits through the layout
  std::vector<KindTold> subtitle_talk, subtitle_event;  // the subtitles' two states, as kinds are told
  std::optional<CostFound> cost;
  std::vector<InvariantFound> invariants;
  // The foes watch (the thirty-sixth round, en/gal/foes.hpp): the round's tally, the flags it watched in the
  // tally's order, and whether the episodes' words were left out so that the report could be written.
  std::shared_ptr<const WorldFoes> foes;
  std::vector<FoeFlagTold> foe_flags;
  bool foes_words_cut = false;
};

// Runs the offline recipes on an image read from its file. `builds` may be null (the build is then unknown). With
// `ids`, the catalogue, what the image holds under each lead's name is counted under the catalogue's labels
// (`lead_classes`); without it, under the leads' own.
[[nodiscard]] Found find(const ImageInfo& image, const ByteSource& source, std::uint64_t file_size,
                         const derive::Leads& leads, const RecipeSet& recipes, const Builds* builds,
                         const Catalogue* ids = nullptr);

// Whether the run found what the next step needs: the accessor's recipe, with hits within its range and at least one
// accepted site; one class object for each static and one static for each class object; and, where the withdrawn
// pattern could be cut, no site the shape alone accepts. Sites the pattern alone accepts do not count against it:
// they are reported with why the shape leaves them out (on 2.7.2.0, rightly: docs/ops/probes/2026-11-22-l3.md).
[[nodiscard]] bool complete(const Found& found);

// One guarded 8-byte read at an address outside the image; nothing when the read is refused or faults.
using ReadWord = std::function<std::optional<std::uint64_t>(std::uint64_t address)>;

// Names the managers by their instances (O92). Made once over the image (its type information does not change while
// the game runs), then asked as often as the round likes: a pass reads each static's slot, 8 bytes through `live`,
// and one word at each instance through `read_word`, and nothing else.
// A lead names the one static whose instance's class has its name or its name with Imp; where no static does, the
// one whose instance's class derives from such a class (`by_base`); and where the image has no class of its name at
// all, the one whose instance's class has a name that holds the lead's (`by_related`). Two statics that match the same way leave the lead
// ambiguous. A lead's label is the catalogue's label for the same thing, or the label it had before (`was`).
class Namer {
 public:
  Namer(const ImageInfo& image, const ByteSource& source, const derive::Leads& leads, const Catalogue& ids);
  ~Namer();
  Namer(const Namer&) = delete;
  Namer& operator=(const Namer&) = delete;

  // What the image holds under each lead's name. Offline too: it reads the image only.
  [[nodiscard]] const std::vector<LeadClasses>& lead_classes() const noexcept;
  [[nodiscard]] InstancesFound pass(const ByteSource& live, const AccessorFound& accessor,
                                    const ReadWord& read_word) const;
  // The tables of methods an instance of a lead's manager may carry (its class's and those of classes deriving from
  // it), as offsets, ascending: what a search for its instance looks for. Nothing for an id no lead asks for, or for a
  // lead with no class of its name.
  [[nodiscard]] std::vector<std::uint32_t> vtables(std::uint32_t id) const;
  // The same for every lead at once, the catalogue's or not: each table of methods with the lead it answers (the
  // lead's number, 0 where the catalogue does not hold it, and its label). What the member search looks for.
  struct LeadTable {
    std::uint32_t vtable = 0;
    std::uint32_t id = 0;
    std::string label;
  };
  [[nodiscard]] std::vector<LeadTable> lead_tables() const;
  // A lead of the leads' [statics] names the class of an object the accessor does not reach (the game's state): its
  // class's innermost name is compared, here as everywhere, and kept nowhere. Whether `vtable` is the primary table
  // of methods of a class of that name (1), of that name with Imp (2), or neither (0); and how many tables answer the
  // lead at all (0: the image holds no class of its name, or the leads hold no such lead).
  [[nodiscard]] int static_lead_class(std::string_view label, std::uint32_t vtable) const;
  [[nodiscard]] std::uint32_t static_lead_tables(std::string_view label) const;
  // Every class's primary table of methods the image's type information gives, as offsets, ascending: what an
  // object's first word is compared with to tell where an object starts.
  [[nodiscard]] std::vector<std::uint32_t> primary_tables() const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

// One pass of a Namer made for the call: the image is read whole each time. A round that names more than once keeps
// a Namer instead.
[[nodiscard]] InstancesFound name_instances(const ImageInfo& image, const ByteSource& live, const AccessorFound& accessor,
                                            const derive::Leads& leads, const Catalogue& ids, const ReadWord& read_word);

// Folds a later pass into what the round holds (a manager the game makes only once a save is loaded is null at the
// title): the counts become the later pass's, a manager once named stays as it was named, and one still unnamed takes
// the later pass's finding, with the pass that named it; what the searches found for a manager (set_by_search,
// set_in_data) is kept through every later pass. `named` and `ambiguous` are counted again over the whole.
// The counts, and what each static held (`held`, `new_statics`, `others`), are those of the fullest pass: the one
// that found the fewest statics empty, the latest of equals. The last pass of a session is made as the game closes,
// and says little of the game in play (the fourth round of 2026-11-22 reported it).
void merge(InstancesFound& held, const InstancesFound& later);

// A manager that no accessor's static holds, looked for by the search of the data's slots for an object of its class
// (probe.hpp's SlotSearch, read-only). The slots found name the manager when they hold one object between them: one
// slot, or several that are copies of one address (the first by offset is taken, and the others are reported). Two
// objects leave it ambiguous; none changes only the search's own numbers. A manager already named by a static of the
// accessor's keeps its name, and one the search named keeps the search's finding through later passes (merge).
struct SlotSearchResult {
  std::vector<std::uint32_t> slots;  // by offset
  std::uint32_t objects = 0;         // distinct objects behind them
  std::uint32_t vtable = 0;          // the first slot's object's table of methods
  std::uint32_t candidates = 0;
  std::uint32_t checked = 0;
  std::uint32_t unreadable = 0;
};
void set_by_search(InstancesFound& held, std::uint32_t id, const SlotSearchResult& result);

// The code's references to the slots a search found, in search_slots' order, and the first places that refer to each
// (at most kMaxSiteWitnesses a slot). Where the search named the manager (one object), its slot becomes the one the
// code refers to most (the first by offset among equals), with those references as its sites and witnesses.
void set_search_refs(InstancesFound& held, std::uint32_t id, const std::vector<std::uint32_t>& counts,
                     const std::vector<std::vector<std::uint32_t>>& places);

// For each of `rvas` (slots), the places in a section of the image's code whose instruction has a RIP-relative
// operand that is the slot: how many there are, and the first `max`, each the instruction's start, ascending. The
// image is read from `source` once. What the resolver checks a witness by (resolve.hpp) is the same reading of one
// instruction.
struct References {
  std::uint64_t count = 0;
  std::vector<std::uint32_t> places;
};
[[nodiscard]] std::vector<References> references(const ImageInfo& image, const ByteSource& source,
                                                 std::string_view section, std::span<const std::uint32_t> rvas,
                                                 std::size_t max);

// Which functions of the image use certain places of one object together (package 77: the compass's switch, which the game
// sets in every frame; read-only, and nothing is run or hooked). `offsets`: the places in the object, as a job names them.
// Three kinds of function count, each by what it reaches from registers, a register and a number: Together, two of the
// places at least (or the one asked for); Sets, one of them alone, which it writes; and Part, none of these, but it takes
// the address of something at most `kBeside` bytes before them or among them: a part of the object that is set by its own.
// Told of each: where it begins in the image and how long it is, the places it reaches from those same registers (all of
// them of Together, those within `kBeside` bytes of the others), how and of how many bytes, and the functions that call it
// by a relative call. Of a piece of a larger function, where that one begins, and then whoever calls that one. Numbers
// alone: no instruction, no byte.
struct Use {
  enum How : std::uint8_t { Reads = 0, Writes = 1, Changes = 2, Address = 3 };  // Changes: reads and writes; Address: takes it
  std::uint32_t offset = 0;
  How how = Reads;
  std::uint8_t size = 0;  // bytes; 0: not told
  friend constexpr bool operator==(const Use&, const Use&) = default;
};
struct Function {
  enum Kind : std::uint8_t { Together = 0, Sets = 1, Part = 2 };
  static constexpr std::size_t kKinds = 3;
  Kind kind = Together;
  bool fragment = false;  // a piece of a larger function, whose beginning is elsewhere (or that can't be told)
  std::uint32_t at = 0, length = 0;
  std::uint32_t whole = 0;             // where the function begins that it is a piece of (0: none, or it can't be told)
  std::vector<Use> uses;               // by offset, each kind once
  std::uint32_t more = 0;              // past the room for them
  std::uint32_t calls = 0;             // the relative calls and jumps to it
  std::vector<std::uint32_t> callers;  // the functions they stand in, by where they begin
};
// Who sets one byte, `byte`, of the part that stands at `part` of an object (the compass's switch, reached as +0x38 of
// what stands at +0x1038). Gone after are the functions that take the part's address, whoever they hand it to as the first
// argument, by a relative call, and the functions of the tables that are set at the part's start; each from its beginning
// to its end as it stands, not as it runs. So each is a lead, and what is handed on by another way is counted alone.
struct PartByte {
  std::uint32_t part = 0, byte = 0;
};
struct Setter {
  std::uint32_t at = 0, length = 0;
  std::uint32_t whole = 0;  // as in Function
  Use::How how = Use::Writes;
  std::uint8_t depth = 0;     // calls from the one that takes the address; 0: that one
  bool from_table = false;    // reached through a table of the part's
  std::uint32_t from = 0;     // the function, or the table, that led to it
  friend constexpr bool operator==(const Setter&, const Setter&) = default;
};
struct SettersFound {
  std::vector<Setter> setters;  // by where they begin
  // Functions that take the part's address, and those gone through after them; tables set at its start; calls by an
  // address in memory that it is handed to (who they reach is not told); and what there was no room for.
  std::uint32_t takers = 0, handed = 0, tables = 0, indirect = 0, more = 0;
};
struct UsesFound {
  std::vector<Function> functions;                    // by their kind, and where they begin
  std::array<std::uint32_t, Function::kKinds> met{};  // and how many of each there are
  SettersFound part;                                  // where it is asked for
};
inline constexpr std::size_t kMaxSetters = 64, kMaxHanded = 2048, kMaxInTable = 64;
inline constexpr std::uint8_t kMaxHands = 4;  // calls deep
inline constexpr std::size_t kMaxUsers = 256, kMaxUsesOf = 64, kMaxCallers = 8;  // (users: of each kind)
inline constexpr std::uint32_t kBeside = 0x40;
[[nodiscard]] UsesFound uses(const ImageInfo& image, const ByteSource& source, std::string_view section,
                             std::span<const std::uint32_t> offsets, std::optional<PartByte> part = std::nullopt);

// Objects of a manager's class in the image's own data: how many, and the first. Reported, never a name by itself.
void set_in_data(InstancesFound& held, std::uint32_t id, std::uint32_t count, std::uint32_t first);

// The round's findings as a build's table: `[provenance]` and one `[item.<label>]` for each manager named, each class
// the leads' sets gave and the groups' table, in the catalogue's order. Each entry is checked against the image first
// (resolve.hpp): one that fails its placement is left out and counted, a witness that no longer refers to its id is
// dropped, and `checks` lists only what passed. Every entry is a lead: the review confirms it.
struct DraftTable {
  std::string text;          // TOML, to follow a schema-2 layout's head
  std::uint32_t entries = 0;
  std::uint32_t left_out = 0;          // entries whose placement failed
  std::uint32_t witnesses_dropped = 0;
};
[[nodiscard]] DraftTable draft_table(const Found& found, const Catalogue& ids, const TableProvenance& provenance,
                                     const ImageInfo& image, const ByteSource& source);

[[nodiscard]] const report::Vocabulary& vocabulary() noexcept;  // kind `lodestar`, schema 2
[[nodiscard]] proto::Expected<std::string, report::Problem> write_report(const Found& found);

}  // namespace en::gal::lodestar
