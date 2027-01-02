#pragma once
// ErBackend (ARCH §2.2, §6.6 to §6.9, §7.1): the GameBackend that reads the game through GuardedReader, by the layout
// and the items discovery found, on the game thread only. Each snapshot re-reads every static and compares each
// instance's vtable (R5), walks the characters near the player, and reads each live group, with its per-tick
// plausibility checks: a hard fault counts toward the group's breaker (three in 60 s trip it, R8), and a structural
// group that trips makes the backend inert (L1). Phase A's self-tests run on the first ticks after registration, phase
// B's at the start of each playthrough (ARCH §6.7). While loading only the lifecycle subset is read (R11); at the title,
// or with the session not solo, only the session and the lifecycle subset (Dormant). Everything it needs is allocated
// when it is made: nothing on the game thread allocates or frees (R6), and the watch lists the core sends are handed
// back, never freed here (C5).
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "en/gal/discovery.hpp"
#include "en/gal/foes.hpp"
#include "en/gal/layout_look.hpp"
#include "en/gal/guarded.hpp"
#include "en/gal/health.hpp"
#include "en/gal/place_rows.hpp"
#include "en/gal/roles.hpp"
#include "en/gal/sys.hpp"
#include "en/proto/backend.hpp"
#include "en/proto/lifecycle.hpp"
#include "en/proto/talk_read.hpp"
#include "en/proto/wares_read.hpp"

namespace en::gal {

// ARCH §6.9's flag formats and ARCH §6.7's thresholds: the design's own numbers.
inline constexpr std::uint32_t kFlagDivisor = 1000;
inline constexpr std::uint32_t kFlagBlockBytes = 125;
inline constexpr std::uint32_t kFlagKnownSet = 100;  // phase B: this flag is set in every playthrough
inline constexpr std::uint32_t kFlagTreeDepth = 64;
inline constexpr std::uint32_t kMinTextTables = 20;
inline constexpr std::uint32_t kWalkEntries = 48;
// The most of the near list's elements that are looked at, and that world_alone walks where a round asks for more than
// kWalkEntries (set_walk; the thirtieth round).
inline constexpr std::uint32_t kWalkMost = 128;
// How long somebody near is still told whom the list leaves out: two readings of ten a second, and a little. On the
// rounds' tapes, a look every 200 ms, somebody was missing from 100 of 6,707 lists between two that had them, and
// practically nobody from two in a row (Lodestar 55).
inline constexpr std::uint64_t kNearKeptMs = 300;
// The near list's bounds that make sense: no more than a megabyte of elements (ARCH §6.6 #4; WHY§572).
inline constexpr std::uint64_t kMaxNearListBytes = 0x10'0000;
// Phase A's own ticks, the reader's first: what they leave untested (an object the game hasn't made yet) every
// snapshot after them tests again. Nothing is tested before the game shows its title or a character of the player's:
// in its first seconds every manager may be missing or half made. At the title several aren't there until a save is
// loaded (WHY§326, §342). Neither is a fault, however long it lasts.
inline constexpr std::uint32_t kPhaseATicks = 8;
inline constexpr std::uint32_t kObjectsEvery = 5;     // the snapshots between two looks at which objects are there
inline constexpr std::uint32_t kProofReadings = 600;  // a world's for the texts and the tables, proved in parts

// How a look for the place of somebody's head ended (head_joint): found; a body that [joints] doesn't know; no table
// where the layout says; a row that is no turn and place; and the three bounds that somebody of flesh keeps.
enum class JointLook : std::uint8_t { Good, OtherBody, NoTable, NoTurn, Neck, Height, Aside };
inline constexpr std::size_t kJointLooks = 7;
using JointCounts = std::array<std::uint64_t, kJointLooks>;
[[nodiscard]] const char* to_string(JointLook l) noexcept;  // "good", "other_body", "no_table", "no_turn", ...
// What the last look saw whose rows were read and refused, for the log (WHY§2063): the lengths of the head's three rows
// and the most that two of them lean to each other, in thousandths, then from the neck to the head, the head over the
// feet and how far aside, in millimetres. Zero throughout: none was.
inline constexpr std::array<const char*, 7> kJointSeen = {"row_a",   "row_b", "row_c",   "lean",
                                                          "neck_mm", "up_mm", "aside_mm"};
using JointSeen = std::array<std::int32_t, kJointSeen.size()>;
// And how a look for the Tarnished's own outline ended (figure_now): whole; no table where the layout says; a row that
// is no place; a part that isn't as long as it can be; and a joint far from where they stand.
enum class FigureLook : std::uint8_t { Good, NoTable, NoPlace, Length, Far };
inline constexpr std::size_t kFigureLooks = 5;
using FigureCounts = std::array<std::uint64_t, kFigureLooks>;
[[nodiscard]] const char* to_string(FigureLook l) noexcept;  // "good", "no_table", "no_place", "length", "far"

struct BackendOptions {
  ReadBudget budget;
  std::uint32_t keep = 32;            // characters kept, nearest first (DESIGN §5.1)
  float keep_within_m = 40.0f;
  std::uint32_t throttled_keep = 16;  // while throttled (R10)
  float throttled_within_m = 25.0f;
  std::uint32_t text_per_tick = 16;   // new look-ups per snapshot (ARCH §7.2)
  std::uint32_t params_per_tick = 32;
  // What is there and reads as it can't be is off after so many looks running (`test_misses`: an object of another
  // class, a table of another form), or after so many full readings of a world in which its group had never passed
  // (`world_readings`). What isn't there is waited for, however long (Quarry's read of the start, 2026-12-24).
  std::uint32_t test_misses = 3;
  std::uint32_t world_readings = 50;
  // The readings running that must tell the same character before PlaythroughReady names them.
  std::uint32_t same_identity = 1;
  // Steady reading, for a reader that is not in step with the game's frame (the frame service's own thread; proposal
  // 0005 §10, O101 (b)). The game may change what is being read, so a snapshot is published only when:
  // - its structure was the same after the reading as during it: every static's instance, every object's table of
  //   methods and the near list's ends are read again when the snapshot is built, and must be what they were;
  // - a change of the lifecycle (the main player there or not, the screen) has been seen in two readings running;
  // and a group's hard fault counts toward its breaker only when the group faulted in the reading before as well, and
  // once in fault_gap_ms at the most: what goes wrong while the game unmakes a world is over in less.
  // A reading that fails the first two is dropped (ReadError::Unsteady), counted, and counts against no group.
  bool steady = false;
  std::uint32_t fault_gap_ms = 1000;
  // Whether the render feed may tell where a head is by places in the table that no round has confirmed yet (a probe
  // build): what it reads passes checks of its own, and only the height of some words rests on it.
  bool joint_leads = false;
};

// What steady reading dropped or held back, since the start.
struct SteadyCounts {
  std::uint64_t torn = 0;         // readings whose structure changed while they were read
  std::uint64_t held = 0;         // readings dropped while a change of the lifecycle waited for its second sighting
  std::uint64_t unconfirmed = 0;  // group faults seen in one reading and not in the next: not counted
};

// How much a snapshot reads (ARCH §6.8, §7.2).
enum class ReadMode : std::uint8_t {
  Full,      // in the world, solo: every live group
  Dormant,   // the title, or a session that is not solo: the session and the lifecycle subset
  Loading,   // between worlds: the lifecycle subset only (R11)
};
[[nodiscard]] const char* to_string(ReadMode m) noexcept;

// What the first tick found at the layout's group index (ARCH §3.2's FirstTick).
struct GroupCheck {
  bool ok = false;
  bool readable = false;                 // the hub's table could be read
  std::optional<std::uint32_t> found_at; // where the layout's name is, if elsewhere (the probe records it)
};

// The outcome of a tick of phase A.
enum class PhaseA : std::uint8_t { Running, Passed, Failed };

// What turned the params off (Engine's K351): in what the table at the place the layout gives is not the one it means.
enum class ParamMiss : std::uint8_t {
  None,
  Count,   // its count of rows is not the layout's
  Bounds,  // its rows' data begin among the row references, or end past the place where the block says they do
  Size,    // two neighbours' data lie another step apart than the layout's row size
  Order,   // the ids don't rise from row to row
  Known,   // a known id has no row (the layout's [selftest])
  Type     // the table's own name has not the layout's mark
};
[[nodiscard]] const char* to_string(ParamMiss m) noexcept;  // "none", "count", "bounds", "size", "order", "known", "type"

// What turned the text off: in what the text tables are not in the form the layout means (layout.hpp's FmgLayout).
enum class TextMiss : std::uint8_t {
  None,
  Count,   // the store's count of tables is out of all bounds
  Head,    // a table's count of groups is, or its strings' entries don't lie behind its groups and within its length
  Order,   // the groups' ids don't rise, or a group's first entry is not the one after the last group's
  Strings  // the first entry that is there is not the place of a string behind the entries and within the length
};
[[nodiscard]] const char* to_string(TextMiss m) noexcept;  // "none", "count", "head", "order", "strings"

// Where the way that a body faces stands in the game's memory (O261), for the file that turns somebody: this module writes
// nothing. The numbers are addresses: for that file alone, never for a log, a recording or a report.
struct BodyFacing {
  // The words that show that it is still theirs, each at its place: their handle, the word that leads to their parts and
  // the one that leads from there to what moves them.
  struct Word {
    std::uint64_t address = 0, value = 0;
    friend bool operator==(const Word&, const Word&) = default;
  };
  std::array<Word, 3> guard{};
  std::uint64_t address = 0;    // of the way itself: x, y, z and w of a turn, 16 bytes
  std::array<float, 4> is{};    // what stands there
  std::array<float, 3> feet{};  // where they stand
  std::optional<float> head_m;  // how high over them their head is; told of the common human body alone
};

class ErBackend final : public proto::GameBackend {
 public:
  ErBackend(SysLayer& sys, const Discovery& discovery, const BackendOptions& options = {});
  ErBackend(const ErBackend&) = delete;
  ErBackend& operator=(const ErBackend&) = delete;
  ~ErBackend() override;

  // ---- GameBackend ----
  proto::Capabilities probe(const proto::GameThread& gt) override;
  proto::Expected<void, proto::ReadError> snapshot(const proto::GameThread& gt, proto::WorldSnapshot& out) override;
  proto::Expected<void, proto::ReadError> render_feed(const proto::GameThread& gt, std::span<const proto::ChrHandle> want,
                                                      proto::RenderFeed& out) override;
  proto::Expected<void, proto::ApplyError> apply(const proto::GameThread& gt, const proto::GameCommand& cmd) override;

  // The way that the body of `who` faces, of those the last snapshot found, looked up as render_feed looks for a head.
  // Nothing where they are gone since, where the table doesn't place it, or where what stands there is no turn about the
  // upright axis alone: such a body isn't one that stands.
  [[nodiscard]] std::optional<BodyFacing> body_facing(const proto::GameThread& gt, proto::ChrHandle who);

  // ---- The task's controls ----
  // The first tick: the reading thread's stack joins the stack table, reads are bound to this thread, and, for the
  // game's own task (`check_group`), the group at the layout's index must carry the layout's name. A reader on a
  // thread of our own is in no group: its first tick checks none and answers ok.
  GroupCheck first_tick(const proto::GameThread& gt, bool check_group = true);
  [[nodiscard]] const SteadyCounts& steady() const noexcept { return steady_; }
  // Flag frames given up because the tick's budget left too little for them; the reading itself stands.
  [[nodiscard]] std::uint64_t flags_short() const noexcept { return flags_short_; }
  // Slots of a fight's place whose body did not carry the slot's own handle, or could not be read: passed over.
  [[nodiscard]] std::uint64_t odd_slots() const noexcept { return odd_slots_; }
  // The looks for the place of somebody's head, by how each ended (JointLook), one look a frame for everybody asked for.
  [[nodiscard]] const JointCounts& joint_looks() const noexcept { return joint_looks_; }
  [[nodiscard]] const JointSeen& joint_seen() const noexcept { return joint_seen_; }
  [[nodiscard]] const FigureCounts& figure_looks() const noexcept { return figure_looks_; }
  // The two numbers behind the camera's width, as last read: leads, for the log alone. 0 where the layout has none.
  [[nodiscard]] const std::array<float, 2>& view_ends() const noexcept { return view_ends_; }
  // The game's objects at the last look, by their items' places (roles::Item), a bit each: in the low half the ones
  // that were there, in the high half the ones this build has a place for. 0 before the first look.
  [[nodiscard]] std::uint64_t objects() const noexcept {
    return (std::uint64_t{objects_known_} << 32) | objects_there_;
  }
  // Whether a group has passed phase B in the world being read.
  [[nodiscard]] bool passed_in_world(proto::Group g) const noexcept { return book_.phase_b(g); }
  // The last number of the screen, and of the HUD, that the layout has no word for: for the log. Nothing until one is
  // met. Such a number is an unknown screen for that reading, and no fault: the game may have more than the rounds met.
  [[nodiscard]] std::optional<std::uint32_t> odd_screen() const noexcept { return odd_screen_; }
  [[nodiscard]] std::optional<std::uint32_t> odd_hud() const noexcept { return odd_hud_; }
  // One tick of phase A (at most kPhaseATicks): each untested group's test. Failed means a structural group failed.
  // Passed means that the snapshots may begin: a group whose objects are not there yet stays untested, is not read,
  // and is tested by every snapshot outside a loading screen until they are (test_groups).
  PhaseA phase_a(const proto::GameThread& gt);
  // The flags group alone, in a tick of its own (the eleventh read-only round; WHY§457): for a build whose layout
  // places the event flags and nothing else yet, so that snapshot() never reaches them (its mode asks the lifecycle
  // and the session). The store's static is re-read, the watched ids are read as snapshot() reads them, with the
  // divisor's check, into `out.flags`; then the flag that is set in every playthrough is read as phase B reads it.
  // Nothing else of `out` is touched, and the book's phase B is not set. Nothing is read where the group is tripped.
  struct FlagsAlone {
    bool read = false;          // `out.flags` holds a frame
    std::optional<bool> known;  // the known flag: set, not set, or not read (no store yet, or a read refused)
  };
  FlagsAlone flags_alone(const proto::GameThread& gt, proto::WorldSnapshot& out);
  // The table of shops alone, in ticks of its own (package 79; Engine's K1491): every row's number and the thing it
  // sells, its kind in the four highest bits as the game has it (weapons 0, armour 1, talismans 2, goods 4, ashes 8), by
  // the layout's [wares] and its proof. For a build that looks for where the game numbers a good. Running: some of it, call
  // again; Failed: the layout has no such table, or it is not what the layout says.
  struct ShopRow {
    std::uint32_t row = 0, thing = 0;
    friend bool operator==(const ShopRow&, const ShopRow&) = default;
  };
  PhaseA shops_alone(const proto::GameThread& gt, std::vector<ShopRow>& out);
  // The world's leads alone, in a tick of its own (the seventeenth read-only round; WHY§567 to §569): for a build
  // whose layout places the game's state's slot, the main player's word, a character's parts with the health and the
  // position, and the near list, and not yet the rest of the world's and the player's groups, so that snapshot()
  // never reaches them. Each part is read only where the layout binds everything it needs; `lacks` names the parts
  // it does not, and nothing is read for those. The statics are re-read; the objects are copied as snapshot() copies
  // them, with the class's check where the build's table gives the class. A read that fails is no group's fault here
  // (in such a build the groups are not live) and leaves its part empty. The near list may be longer than snapshot()
  // allows (119 elements in the sixteenth round): its length is told, kWalkEntries elements at most are read, and
  // the distance is judged element by element, never for the list (WHY§569). Nothing of a snapshot is touched, and
  // the book's phase B is not set.
  struct WorldAlone {
    static constexpr std::uint32_t kSlot = 1, kPlayer = 2, kParts = 4, kNear = 8, kFields = 16, kClock = 32,
                                   kPlay = 64, kSheet = 128;
    std::uint32_t lacks = 0;                  // the parts the layout does not bind (the bits above)
    bool state = false;                       // the game's state's object was there
    std::optional<std::int32_t> save_slot;    // as read: -1 where no save is loaded
    bool characters = false;                  // the characters manager's object was there
    bool player = false;                      // an object of the player's class behind the main player's word
    std::optional<proto::Meter> hp;           // the main player's health and its maximum
    // Its focus and its stamina, each with its most, where the layout binds both of a pair (the twenty-second
    // round) and neither reads below nothing.
    std::optional<proto::Meter> fp, stamina;
    std::optional<std::array<float, 3>> pos;  // and its position
    bool list = false;                        // the near list's bounds made sense
    std::uint32_t near_all = 0;               // its elements, by its bounds
    std::uint32_t near_read = 0;              // of them, looked at (kWalkEntries at most)
    std::uint32_t near_chr = 0;               // of those, an object of a character's class behind the address
    std::uint32_t near_distance = 0;          // of those, a plain fraction beside it (finite, 0 to 1e6)
    std::uint32_t near_rising = 0;            // of those, one not below the element's before it
    // A character's other fields (the nineteenth round), each through the layout's own field and none kept: only
    // counted, over the list's characters that are not the main player, and told of the main player apart. Read
    // where `fields` asks for them; `lacks` has kFields where the layout binds none of them.
    static constexpr std::uint32_t kHandle = 1, kParam = 2, kModel = 4, kEntity = 8, kTeam = 16, kDead = 32,
                                   kOnScreen = 64, kType = 128, kBlock = 256;
    std::uint32_t fields_bound = 0;           // which of them the layout binds (the bits above)
    bool fields = false;                      // they were asked for, and the layout binds one at least
    std::uint32_t near_self = 0;              // of near_chr, the main player itself
    std::uint32_t near_object = 0;            // of the others, the object copied at the layout's size
    std::uint32_t near_handle = 0;            // of those: a handle that is not nothing
    std::uint32_t near_handles = 0;           //   how many different ones
    std::uint32_t near_param = 0;             // a kind's number of an id's size (ten million and up)
    std::uint32_t near_kinds = 0;             //   how many different ones
    std::uint32_t near_kin = 0;               // the kind's number over 10,000 is the model's number
    std::uint32_t near_entity = 0;            // an entity's id that is not nothing
    std::uint32_t near_entities = 0;          //   how many different ones
    std::uint32_t near_teams = 0;             // how many different teams
    std::uint32_t near_team_most = 0;         // the largest group of one team
    std::uint32_t near_dead = 0;              // the dead bit set
    std::uint32_t near_on_screen = 0;         // the on-screen bit set
    bool self_object = false;                 // the main player's object copied for its fields
    bool self_handle = false;                 // its handle is not nothing
    bool self_param = false;                  // its kind's number is not nothing (a player has none)
    bool self_dead = false;                   // its dead bit set
    bool self_team_alone = false;             // its team is no other's in the list
    // The type and the block (the twentieth round), with the fields above and counted the same way.
    std::uint32_t near_types = 0;             // how many different types among the others
    std::uint32_t near_type_most = 0;         // the largest group of one type
    std::uint32_t near_block = 0;             // a block that reads as a block's id (the round's shape for one)
    std::uint32_t near_block_self = 0;        // of those, the block the main player is in
    bool self_type_none = false;              // the main player's type reads nothing
    // Where the main player stands in its own map, and the map's number, each where the layout binds it.
    std::optional<std::array<float, 3>> map_pos;
    std::optional<std::uint32_t> map_id;
    std::optional<std::uint32_t> self_block;  // its block, where it reads as one: for the caller to see it change
    // The world's clock and the play time, each read where the layout binds it (`lacks` has kClock, kPlay
    // otherwise), in every call: the clock where its hour is below 24 and its minute below 60.
    std::optional<proto::Clock> clock;
    std::optional<std::uint64_t> play_time;
    // The main player's sheet through the save data's own word (the twenty-first round), in every call where the
    // layout binds the word, the sheet's size and its level (`lacks` has kSheet otherwise): the level where it is
    // in the layout's range; and, where the layout binds the name, how many letters lie there before the first
    // nothing (1 to 16, each one a letter). The letters are looked at here and nowhere kept; the caller is to
    // tell no more of the two numbers than that they were there and whether they changed.
    bool sheet = false;                        // the sheet's object was there
    std::optional<std::uint32_t> level;
    std::optional<std::uint32_t> name_units;
    // The main player's lock (the twenty-third round), where the layout binds it: whether the field was read,
    // whether it reads a handle (neither nothing nor all ones), and, in a call that reads the near characters'
    // fields, whether that handle is one of theirs. The handle itself (0: none)
    // is for bodies_look alone: the caller tells it to nobody.
    bool lock_read = false, lock_set = false, lock_near = false;
    std::uint64_t lock_on = 0;
    // The count of loading screens and the main player's ride state (the twenty-fourth round), each as read
    // where the layout binds it: leads, for the caller to count and to see change, and to tell no value of.
    std::optional<std::uint32_t> load_counter;
    std::optional<std::uint32_t> ride;
    // Which kinds of the game's menus are up (the twenty-fifth round), as read where the layout binds it: a lead,
    // a set of bits; nothing with no menu up.
    std::optional<std::uint32_t> open_kinds;
    // The state of the subtitle of a talk's line and of an event's (the twenty-eighth round), each byte as read
    // where the layout binds it: leads, states of the game's own.
    std::optional<std::uint32_t> subtitle_talk, subtitle_event;
    // The game's talk record through the layout (confirmed by the thirty-third round, WHY§1309), read where the
    // build's table places the talks' static (Item::TalkWorld) and the layout binds the pointer and the record's
    // fields. `asked`: the
    // read was tried; `way`: the static held an object and its pointer led to a record that was copied. Then the
    // speaker's and the last speaker's handles and the line's number, each as read (all ones where the game holds
    // none).
    struct TalkRead {
      bool asked = false, way = false, failed = false;
      std::optional<std::uint64_t> speaker, last_speaker;
      std::optional<std::uint32_t> line;
      // Leads, where the layout binds them (the thirty-fourth round). The record's fraction that fades after a
      // talk, as read. And whom the speaker speaks to: in a call that copies the near characters (`fields`), where
      // the speaker stands among them, its speech part's handle as read (all ones where it names no one), and
      // whether that handle is the main player's, judged here so that the caller is told no handle of the player.
      std::optional<float> fade;
      std::optional<std::uint64_t> player_struck_by;  // who struck the player last, as read (package 51's third job)
      bool spoken_read = false;
      std::optional<std::uint64_t> spoken_to;
      bool spoken_self = false;
    };
    TalkRead talk;
    // The offer to talk through the layout (confirmed by the thirty-fourth round; Engine's K211), read where the
    // build's table places its two statics (Item::SpeechA, Item::SpeechB) and the layout binds the rows. `asked`: a
    // read was tried. Of the first object the kind of act offered and whether the offer is on screen, each as read.
    // Of the second the character the offer is with: whether a character's object was copied behind its pointer,
    // that character's handle, and (only where the caller asks: world_alone does) its speech part's handle of whom
    // it speaks to, as read. `failed`: a copy was refused.
    struct OfferRead {
      bool asked = false, failed = false;
      std::optional<std::uint32_t> kind;
      std::optional<float> shown;
      bool at_hand = false;
      std::optional<std::uint64_t> at_hand_handle, at_hand_spoken;
    };
    OfferRead offer;
    // The leads for the game's menus that the thirty-fifth round kept, read only where the caller asks
    // (set_menu_leads) and the layout binds a row: roles::kMenuLeadCount values in the catalogue's order from
    // Fld::MenuUp, each as read, empty where its row is not bound or its object was not reached. `asked`: a read
    // was tried; `failed`: an object asked for was not there or its copy was refused. Leads: the caller tells
    // them in the round's report alone.
    struct MenuLeads {
      bool asked = false, failed = false;
      std::array<std::optional<std::uint64_t>, roles::kMenuLeadCount> values{};
    };
    MenuLeads menu_leads;
    // The player's summoned spirits through the layout (the twenty-eighth round), where it binds the manager's
    // pointer to their list: the two counts beside it as read; whether the list's object was copied; and of the
    // character at its start and of each slot that holds one (kOnes in all at most), its handle, its type and
    // where it stands. Leads. The caller tells no handle and no position.
    struct SummonOne {
      std::uint64_t handle = 0;
      std::uint32_t type = 0;
      bool has_type = false;
      bool head = false;  // the character at the list's start, not one of its slots
      std::optional<std::array<float, 3>> pos;
      std::uint64_t at = 0;
      std::uint32_t entity = 0, param = 0;
      bool on_screen = false, dead = false;
    };
    struct SummonsRead {
      static constexpr std::size_t kOnes = 8;
      std::optional<std::uint32_t> groups, count;
      bool list = false;            // the list's object was copied
      std::uint32_t slots_set = 0;  // its slots that hold an address
      std::uint32_t not_chr = 0;    // of the start and those, what is no character
      bool failed = false;          // a read was refused: the look ended there (counted by the caller, not retried)
      std::array<SummonOne, kOnes> ones{};
      std::uint32_t n = 0;
    };
    std::optional<SummonsRead> summons;
    // The camera through the layout (the twenty-sixth round): the view's sixteen fractions and its field of view
    // as read, where the layout binds the camera's pointer and the view's matrix. The caller tells none of them.
    struct CameraRead {
      std::array<float, 16> matrix{};
      float fov = 0;
      float aspect = 0;  // where the layout binds it; nothing otherwise
    };
    std::optional<CameraRead> camera;
    // The near characters one by one (the twenty-fifth round), in a call that reads their fields: each one's type
    // as read, its handle and where its object lies, for the caller to count the types and to look for where the
    // game lists some of them. The caller tells no handle and no address. Its entity id and its NPC param id too
    // (the twenty-seventh round; 0: none read), for the caller to compare with a number of the game's: none is told.
    struct NearOne {
      std::uint64_t handle = 0;
      std::uint64_t at = 0;
      std::uint32_t type = 0;
      bool has_type = false;
      std::uint32_t entity = 0;
      std::uint32_t param = 0;
      // What the walk reads at the same place and otherwise only counts (the thirtieth round): the list's distance
      // (negative: none), and the character's on-screen and dead bits.
      float distance = -1.0f;
      bool on_screen = false;
      bool dead = false;
      bool lives = false;     // it has that mark and health all the same (round 72: a helper who stood and fought so)
      bool summoned = false;  // from the list of the summoned (set_summons), its distance from the two places
      // Whom its felled_by names, where the layout binds it (package 51; a lead): the handle is compared here and
      // told to no caller. kByNear: a character of this same list, by its kind's number.
      enum Felled : std::uint8_t { kNotRead = 0, kByNoOne = 1, kBySelf = 2, kByNear = 3, kByAnother = 4 };
      std::uint8_t felled = kNotRead;
      std::uint32_t felled_kind = 0;
      // The number of the animation it is in and how far it has noticed the player (round 48's leads), where a job asks
      // (set_near_leads) and it stands within the reach a snapshot keeps.
      std::optional<std::int64_t> animation, noticed;
      std::optional<bool> switched_on;  // and whether the game has it switched on (round 51's lead), likewise
    };
    static constexpr std::size_t kNearOnes = kWalkMost;
    std::array<NearOne, kNearOnes> near_ones{};
    std::uint32_t near_one_n = 0;
    // The save data's count of deaths, where the layout binds it, in every call that reads the save data's object.
    // The caller is to tell no more of it than whether it was there and how it changed.
    std::optional<std::uint32_t> deaths;
  };
  // `fields`: the list's characters' other fields too (one copy of a character each; the round asks every other call).
  WorldAlone world_alone(const proto::GameThread& gt, bool fields = false);
  // The foes watch's look (the thirty-sixth round; en/gal/foes.hpp, backend_foes.cpp): where the HUD's object, or
  // an object one word behind it, names one of `world`'s near characters by its handle, its address or its entity
  // number, and the health of each one named and of each of `watched` (handles; FoesLook::kWatched at most).
  // `world` is the reading world_alone has just made, with the fields. Guarded copies only, within a tick's budget
  // of its own; a refused copy charges no group. Read only where a round asks.
  void foes_look(const proto::GameThread& gt, const WorldAlone& world, std::span<const std::uint64_t> watched,
                 FoesLook& out);
  // A focused job's readings (layout_look.hpp): each field asked, read as snapshot() would read it and told as a number
  // or by whom it names; `near`: the characters the world's last looks met, for a handle's answer. Guarded copies only,
  // within a tick's budget of its own; a refused copy charges no group. Read only where a job asks.
  void layout_look(const proto::GameThread& gt, std::span<const LayoutAsk> asks, std::span<const LayoutNear> near,
                   std::span<LayoutValue> out);
  // The two stores of tables alone, in ticks of their own (package 52; layout_look.hpp): the proofs that phase A makes,
  // a stretch a call, of what `before` does not hold as answered already; and one name, by a kind's row or by its
  // number, as a snapshot looks it up. For a build whose other groups are not whole yet. Read only where a job asks.
  StoreProofs stores_proof(const proto::GameThread& gt, const StoreProofs& before);
  StoreName kind_name(const proto::GameThread& gt, std::uint32_t kind);
  StoreName number_name(const proto::GameThread& gt, std::int32_t number);
  // And an item's, by its kind and its own number (K465): kNoField where the layout names no tables of that kind.
  StoreName item_name(const proto::GameThread& gt, proto::ItemKind kind, std::uint32_t number);
  // The gear by the layout's places, a tick of its own; none without a player in the world. The numbers as they stand,
  // those of a bare place too.
  GearSeen gear_look(const proto::GameThread& gt);
  // The goods of the list in the player's sheet, by the place the job's file gives: read by such a job alone. (Play reads
  // the list by the layout's [wares.own], only to show the player what they have to sell: O285's note of 2027-01-01.)
  // `sheet`: gear_look's. False: a read was refused, or a list behind a pointer has none there.
  bool goods_look(const proto::GameThread& gt, std::uint64_t sheet, const GoodsList& list, std::vector<GoodsSeen>& out);
  // What the player carries, whole, through the layout's `bag`, a tick of its own. False: no player in the world, or the
  // layout has no such list, or a read was refused; `out` is then empty.
  bool bag_look(const proto::GameThread& gt, BagSeen& out);
  // The states of the thousand flags from group * 1000 on, a tick of its own (the sheets' search of a job): 1 read,
  // 0 the game keeps no such group, -1 not now (no store yet, a read refused, or the group is off).
  int flag_group(const proto::GameThread& gt, std::uint32_t group, std::span<std::byte, 125> states);
  // The game's talk record through the layout, as world_alone and snapshot() read it: three guarded copies at the
  // most, and nothing asked where the build places no static for it or the layout binds no row.
  WorldAlone::TalkRead talk_record(const proto::GameThread& gt);
  // The offer to talk through the layout, as world_alone and snapshot() read it: six guarded copies at the most (a
  // static's word and its object, twice; the character's first word and the character), and nothing asked where the
  // build places neither static or the layout binds no row. `spoken`: also whom the character at hand speaks to
  // (two copies more), which only world_alone's caller is told.
  WorldAlone::OfferRead offer_to_talk(const proto::GameThread& gt, bool spoken = false);
  // What a reading of the offer says in the snapshot's words: the kind of act offered, unless the game offers none
  // (all ones); whether the offer is on screen, where that was read as a finite number; and the handle of the
  // character at hand, unless it names no one (nothing or all ones). Each empty where its part was not read.
  // Inline, as talk_into is.
  static void offer_into(const WorldAlone::OfferRead& offer, proto::Ui& ui) noexcept {
    ui.offer_kind.reset();
    ui.offer_shown.reset();
    ui.offer_at_hand.reset();
    if (offer.kind && *offer.kind != 0xFFFF'FFFFu) ui.offer_kind = *offer.kind;
    if (offer.shown && *offer.shown == *offer.shown && *offer.shown <= 3.0e38f && *offer.shown >= -3.0e38f) {
      ui.offer_shown = *offer.shown > 0.0f;
    }
    if (offer.at_hand && offer.at_hand_handle && *offer.at_hand_handle != 0 &&
        *offer.at_hand_handle != ~std::uint64_t{0}) {
      ui.offer_at_hand = proto::ChrHandle{*offer.at_hand_handle};
    }
  }
  // What a reading of the record says in the snapshot's words: who speaks, unless the record names no one (nothing
  // or all ones), and the line's id, unless it holds none (all ones); both empty where the record was not reached.
  // Inline: the read round's portable part uses it without the backend's own library.
  static void talk_into(const WorldAlone::TalkRead& talk, proto::Ui& ui) noexcept {
    ui.talk_speaker.reset();
    ui.talk_line.reset();
    if (!talk.way) return;
    if (talk.speaker && *talk.speaker != 0 && *talk.speaker != ~std::uint64_t{0}) {
      ui.talk_speaker = proto::ChrHandle{*talk.speaker};
    }
    if (talk.line && *talk.line != 0xFFFF'FFFFu) ui.talk_line = *talk.line;
  }
  // Whether a structural group tripped: the task goes inert and reads nothing more (L1).
  [[nodiscard]] bool inert() const noexcept { return inert_; }
  void make_inert() noexcept { inert_ = true; }
  void set_throttled(bool throttled) noexcept { throttled_ = throttled; }
  void set_flag_frame_due(bool due) noexcept { flag_frame_due_ = due; }
  // The summoned spirits' list is read by world_alone only where the caller asks for it (a round's plan): the
  // layout binding its leads is not enough, so that a run that does not use them takes no reads for them.
  // `joined`: and has them among the near ones, before the near list's: the game's own never holds one (rounds 30 to 32).
  void set_summons(bool on, bool joined = false) noexcept {
    summons_ = on;
    summons_near_ = on && joined;
  }
  // The leads for the game's menus by family are read by world_alone only where the caller asks for them (the
  // thirty-fifth round's plan), as the summoned are: a run that does not use them takes no reads for them.
  void set_menu_leads(bool on) noexcept { menu_leads_ = on; }
  // Whether world_alone's call with the fields reads each near character's animation and what it has noticed.
  void set_near_leads(bool on) noexcept { near_leads_ = on; }
  // The npc rows that a job's look for bodies also goes after (bodies_look): eight at most.
  void seek_bodies(std::span<const std::uint32_t> rows) noexcept;
  // How many of the near list's elements world_alone walks (kWalkEntries unless a round asks; kWalkMost at most).
  void set_walk(std::uint32_t entries) noexcept { walk_ = std::clamp<std::uint32_t>(entries, 1, kWalkMost); }
  [[nodiscard]] ReadMode last_mode() const noexcept { return mode_; }
  [[nodiscard]] const GroupBook& book() const noexcept { return book_; }
  [[nodiscard]] GuardedReader& reader() noexcept { return reader_; }
  [[nodiscard]] const GuardedReader& reader() const noexcept { return reader_; }
  [[nodiscard]] const Discovery& discovery() const noexcept { return d_; }
  // Lifecycle messages the reads gave rise to (a group tripped, a playthrough started), in order; at most 16 wait.
  bool pop_lifecycle(proto::Lifecycle& out) noexcept;
  // A watch list replaced by a newer one, for the core to take back (C5); null when none waits.
  std::shared_ptr<const std::vector<std::uint32_t>> take_retired() noexcept;
  // Soft skips (list entries dropped) since the start, by group.
  [[nodiscard]] std::uint64_t soft_skips(proto::Group g) const noexcept { return soft_[static_cast<std::size_t>(g)]; }
  // The near list's elements at the last snapshot, by its bounds; at most kWalkMost of them are looked at, and
  // kWalkEntries characters read.
  [[nodiscard]] std::uint32_t near_all() const noexcept { return near_all_; }
  // How often somebody near was told although the list had left them out for a moment (keep_missed).
  [[nodiscard]] std::uint64_t near_kept() const noexcept { return near_kept_; }
  [[nodiscard]] std::uint64_t vtable_skips() const noexcept { return vtable_skips_; }
  // Where the params are off with GroupWhy::Proof: in what, and at which table (its place among the layout's params).
  // (Set once, on the game thread; any thread may read them.)
  // The place as the last snapshot in the world found it by [place_rows]: its name's number, its kind and how far off.
  [[nodiscard]] const std::optional<NearPlace>& near_place() const noexcept { return near_place_; }
  [[nodiscard]] const std::optional<NearArea>& near_area() const noexcept { return near_area_; }
  // The words of the game's own talk and the flags its script asks about (en/proto/talk_read.hpp; O267), by the
  // layout's [talk_words]: one ask at a time, answered over the readings that follow, some of it in each, last of all
  // they do and only from what the budget has left. False while the ask before is still being answered.
  // An ask for lines or answers with no ids makes the proofs of the sheet and the tables, and is answered once.
  // Nothing that goes wrong here counts against a group: the names never wait on the talk's words, nor fall with them.
  // From the first ask on, the snapshot also says what was chosen last in a talk (Ui::talk_entry and talk_choice).
  [[nodiscard]] bool ask_talk(const proto::TalkAsk& ask) noexcept;
  [[nodiscard]] bool talk_busy() const noexcept { return talk_busy_; }
  // What a reading had to tell; no other tells more until these are taken.
  [[nodiscard]] std::span<const proto::TalkTold> talk_told() const noexcept {
    return std::span<const proto::TalkTold>(talk_tolds_).first(talk_told_n_);
  }
  void talk_taken() noexcept { talk_told_n_ = 0; }
  // The same step for a round's own look, outside a snapshot (lodestar_trial.hpp's WordsProof): the caller has seen a
  // world that stands, for no group's tests say so here. With a tick's budget of its own; one place to call it, never
  // beside snapshots.
  void talk_look(const proto::GameThread& gt);
  // Whether the talk's words can be read (any thread may ask), and what failed: the sheet's ParamMiss, or a table's
  // TextMiss with its number.
  struct TalkWordsSeen {
    enum class State : std::uint8_t { Unasked, Proving, Ready, Off } state = State::Unasked;
    ParamMiss sheet = ParamMiss::None;
    TextMiss text = TextMiss::None;
    std::uint32_t table = 0;
  };
  [[nodiscard]] TalkWordsSeen talk_words() const noexcept;
  // The goods between two rows of the shops' table as they are now, what things are that stand in no shop, and a thing's
  // words (en/proto/wares_read.hpp; O285), by the layout's [wares]: as the talk's words are asked for and told, one ask at a time, behind them in a reading, and
  // again no group's fault where something can't be read.
  [[nodiscard]] bool ask_wares(const proto::WaresAsk& ask) noexcept;
  [[nodiscard]] bool wares_busy() const noexcept { return wares_busy_; }
  [[nodiscard]] std::span<const proto::WaresTold> wares_told() const noexcept {
    return std::span<const proto::WaresTold>(wares_tolds_).first(wares_told_n_);
  }
  void wares_taken() noexcept { wares_told_n_ = 0; }
  // Whether they can be read (any thread may ask), and the first table that failed its proof: 0 the shops' own, else the
  // place of the kind among proto::ItemKind's, from 1.
  struct WaresSeen {
    enum class State : std::uint8_t { Unasked, Proving, Ready, Off } state = State::Unasked;
    ParamMiss miss = ParamMiss::None;
    std::uint32_t table = 0;
  };
  [[nodiscard]] WaresSeen wares_seen() const noexcept;
  // Where the layout has a field of a thing's row (WaresLayout's: "icon", "order", "sell"), by its kind; none of a kind it
  // doesn't know. Of any thread: the layout stays as it was read.
  [[nodiscard]] std::array<std::optional<std::uint32_t>, proto::kItemKinds> ware_places(std::string_view field) const noexcept;
  // Whether it knows where the player's own goods stand. Of any thread, likewise.
  [[nodiscard]] bool knows_own() const noexcept;
  // A round's own look for the place (layout_look.hpp's PlaceSeen), outside a snapshot: the same search, and the length
  // of the name found by its number.
  [[nodiscard]] PlaceSeen place_look(const proto::GameThread& gt);
  // A job's look for characters by their handles (layout_look.hpp), `alone` being the frame's own reading of who is near:
  // through a table whose [chr_sets] is still a lead as well. Within a tick's budget of its own.
  void bodies_look(const proto::GameThread& gt, const WorldAlone& alone, BodiesSeen& out);
  // Where a character's look stands (speech.looks_at) and what stands there, with the two words that tell whose it is:
  // the handle on the character's body and the parts' word that leads to the speech part. For the probe's trials alone
  // (O268), which look at each of them again before they do anything. `at`: a near_ones entry's object. Nothing where
  // the layout binds no row of the way or a word is no address.
  struct LookPlace {
    std::uint64_t handle = 0, handle_at = 0;
    std::uint64_t speech = 0, speech_at = 0;
    std::uint64_t looks = 0, looks_at = 0;
    std::uint64_t player = 0;  // the main player's handle, as world_alone last read it; 0 for not read
    bool dead = false;
  };
  [[nodiscard]] std::optional<LookPlace> look_place(const proto::GameThread& gt, std::uint64_t at);
  // Where a character's heading stands and what stands there (motion.turns and turn_copies.turns), with the words that
  // lead to the two parts, their place and what they do: as look_place, for the probe's trials alone. `copies`: how many
  // places were read, 2 or 4: not every body has the copies. Nothing where the layout binds no row of the way, or the
  // first two hold no heading.
  struct TurnPlace {
    static constexpr std::size_t kCopies = 4;
    std::uint64_t handle = 0;
    std::uint32_t copies = 0;
    std::array<std::uint64_t, kCopies> at{};
    std::array<std::array<float, 4>, kCopies> is{};
    std::uint64_t motion = 0, motion_at = 0, copied = 0, copied_at = 0;
    std::array<float, 3> pos{};
    std::optional<std::int64_t> animation;
  };
  [[nodiscard]] std::optional<TurnPlace> turn_place(const proto::GameThread& gt, std::uint64_t at);
  // Where the compass's switch stands (hud_leads.compass_on) with the byte beside it (compass_cover), what both hold, and
  // the words that lead there: the HUD's static, and the first word of its object. For the probe's trials alone.
  struct SwitchPlace {
    std::uint64_t object = 0, object_at = 0, cls = 0;
    std::uint64_t address = 0, cover = 0;
    std::int64_t is = 0, covered = 0;
  };
  [[nodiscard]] std::optional<SwitchPlace> switch_place(const proto::GameThread& gt);
  // Where the four numbers of a line of the talk's sheet stand ([talk_words.sheet]), for the DLL of the trials alone
  // (O268; line_places.cpp): a round's own look, outside a snapshot. The sheet is proved first, over the looks that ask.
  struct LinePlace {
    std::uint32_t id = 0;
    std::uint64_t id_at = 0, offset = 0, offset_at = 0;  // its number and its data's place, in the sheet's own list
    struct Number {
      std::uint64_t at = 0;
      std::uint32_t is = 0;
    };
    Number text, voice, text_f, voice_f;
  };
  enum class LinesReady : std::uint8_t { Proving, Ready, Off };
  [[nodiscard]] LinesReady lines_ready(const proto::GameThread& gt);
  [[nodiscard]] std::optional<LinePlace> line_place(const proto::GameThread& gt, std::uint32_t id);
  [[nodiscard]] std::uint32_t last_line() const noexcept;  // the sheet's last, once it is proved
  // The line the talk record names now, and nothing else of it: three small copies, for a look at every frame. 0: none,
  // or not read.
  [[nodiscard]] std::uint32_t line_now(const proto::GameThread& gt);
  [[nodiscard]] ParamMiss param_miss() const noexcept {
    return static_cast<ParamMiss>(param_miss_.load(std::memory_order_relaxed) & 0xFF);
  }
  [[nodiscard]] std::uint32_t param_missed() const noexcept { return param_miss_.load(std::memory_order_relaxed) >> 8; }
  // Likewise the text's, and at which table (its number in the game's list; 0 for the count).
  [[nodiscard]] TextMiss text_miss() const noexcept {
    return static_cast<TextMiss>(text_miss_.load(std::memory_order_relaxed) & 0xFF);
  }
  [[nodiscard]] std::uint32_t text_missed() const noexcept { return text_miss_.load(std::memory_order_relaxed) >> 8; }
  // The characters the core tracks (SetTracked), for the render feed.
  [[nodiscard]] std::span<const proto::ChrHandle> tracked() const noexcept { return {tracked_.data(), tracked_count_}; }

 private:
  class Scratch;

  [[nodiscard]] std::uint64_t now_ms() const noexcept;
  void fault(proto::Group g) noexcept;
  void soft(proto::Group g) noexcept;
  // R5: an item's instance, re-read from its static this tick; 0 when null or unresolved.
  [[nodiscard]] std::uint64_t instance(roles::Item item) const noexcept { return inst_[roles::index(item)]; }
  void read_statics(const proto::GameThread& gt);
  // Copies an object of class `c` at `address` into the scratch slot `slot` and checks its vtable against the class's
  // set: nothing on a fault (counted against `g`) or a mismatch (`mismatch` set).
  // `hard` false: a fault is not the group's (the render feed's and the first tick's reads).
  std::optional<ObjView> object(const proto::GameThread& gt, proto::Group g, roles::Cls c, std::uint64_t address,
                                std::size_t slot, bool* mismatch = nullptr, bool hard = true);
  // A singleton's or static's instance, re-read from its static and copied once a tick, and checked (R5's vtable
  // compare, with its three-tick rule).
  std::optional<ObjView> item_object(const proto::GameThread& gt, proto::Group g, roles::Item item, bool hard = true);

  void read_lifecycle(const proto::GameThread& gt, proto::Life& life);
  void read_session(const proto::GameThread& gt, proto::WorldSnapshot& out);
  bool read_player(const proto::GameThread& gt, proto::WorldSnapshot& out);
  // The number at a place of the gear, 0 for none; and which of a hand's slots is the one in use.
  std::uint32_t gear_at(const ObjView& sheet, std::uint32_t place) const;
  std::optional<std::size_t> slot_in_use(const ObjView& sheet, std::size_t slots, roles::Fld which) const;
  void read_world(const proto::GameThread& gt, proto::WorldSnapshot& out);
  void keep_missed(const proto::GameThread& gt, proto::WorldSnapshot& out, std::size_t near);
  void read_ui(const proto::GameThread& gt, proto::WorldSnapshot& out);
  void read_choice(const proto::GameThread& gt, proto::Ui& out);
  void read_page(const proto::GameThread& gt, std::uint64_t things, std::uint64_t first, std::uint64_t end,
                 std::uint32_t step, proto::Ui& out);
  void read_place(const proto::GameThread& gt, proto::WorldSnapshot& out);
  void read_camera(const proto::GameThread& gt, proto::WorldSnapshot& out);
  // The camera as it stands this frame, for the render feed: false where it can't be read or is no camera. A miss is
  // not the group's fault, as the heads' are not: the snapshot's own reading judges the group.
  bool camera_now(const proto::GameThread& gt, proto::RenderFeed& out);
  void read_flags(const proto::GameThread& gt, proto::WorldSnapshot& out);
  void read_requests(const proto::GameThread& gt, proto::WorldSnapshot& out);
  // Which of the game's objects are there, for the log (objects()): each static the build has a place for, looked at
  // once in kObjectsEvery snapshots, with nothing concluded from it and no group charged.
  void look_at_objects(const proto::GameThread& gt);
  // Phase A's tests, of the groups still untested: the cheap ones (`proofs` off), or the texts' and the tables', which
  // take what the tick's budget leaves. Answers whether one still waits.
  bool test_groups(const proto::GameThread& gt, bool proofs);
  // Phase B's tests, of the groups that have not passed them in this world. One that fails is tried again on the next
  // full snapshot. A group that has never passed one is off once it has read wrong in world_readings of a world; one
  // whose objects or values are not there yet, or that passed in an earlier world, is waited for.
  void phase_b(const proto::GameThread& gt, const proto::WorldSnapshot& out);
  bool flags_phase_b(const proto::GameThread& gt);
  // Whether a group is read: it passed phase A's test and is not off. And whether it has been tested at all.
  [[nodiscard]] bool ok(proto::Group g) const noexcept { return book_.state(g) == proto::GroupState::Ok; }
  // Whether the game is far enough on for a test: its title stands, or the player's character does.
  [[nodiscard]] static bool game_up(const proto::Life& life) noexcept {
    return life.screen == proto::Screen::Title || (life.main_player && life.screen != proto::Screen::Loading);
  }
  [[nodiscard]] bool tested(proto::Group g) const noexcept { return book_.state(g) != proto::GroupState::Untested; }
  void playthrough_ready(const proto::WorldSnapshot& out);

  // A character's parts: vitals and motion (world), reaction and grip (combat). Fills `chr`; false on a world fault.
  // Whom a character speaks to, by its speech part, as read; nothing where the layout binds no row of the way.
  std::optional<std::uint64_t> spoken_to(const proto::GameThread& gt, const ObjView& chr);
  // Round 48's leads as read_parts reads them: the number of the animation, and how far it has noticed the player.
  struct BodyLeads {
    std::optional<std::int64_t> animation, noticed;
  };
  enum class Parts : std::uint8_t { Read, Gone, Wrong };  // Gone: one of them is not there, as while a world is unmade
  Parts read_parts(const proto::GameThread& gt, const ObjView& chr_obj, proto::Meter& hp, std::array<float, 3>& pos,
                   std::int32_t* recv_dmg, std::uint8_t* throw_state, bool* reels, proto::Meter* fp, proto::Meter* stamina,
                   BodyLeads* leads = nullptr, bool hard = true);
  std::optional<std::int64_t> animation_of(const proto::GameThread& gt, const ObjView& parts);
  // One character of a snapshot from its object's copy. Skip: it reads as none; Stop: the reading ends. `dist`: the near
  // list's own distance, told where there is no player to measure from.
  enum class Body : std::uint8_t { Read, Skip, Stop };
  Body read_chr(const proto::GameThread& gt, const ObjView& c, const proto::WorldSnapshot& out, float dist, proto::Chr& ch,
                bool hard);
  // A character by its handle, near or not (backend_bodies.cpp; [chr_sets]). kUnread: no table for it, or a copy was
  // refused; kNoSet: its set is not there, or another place's by now; kEmpty: nobody has its slot.
  struct BodyAt {
    enum State : std::uint8_t { kUnread = 0, kNoSet = 1, kEmpty = 2, kFound = 3 };
    State state = kUnread;
    std::uint64_t at = 0;  // where the set says the body stands: whose it is, its own handle tells
  };
  BodyAt body_at(const proto::GameThread& gt, std::uint64_t handle);
  struct SetRecord {
    std::uint32_t block = 0, len = 0;  // len 0: nobody can stand in it
    std::uint64_t slots = 0;
  };
  static constexpr std::uint32_t kPairBytes = 16;       // a pair of the open field's: a handle, and its body's address
  static constexpr std::size_t kSummonedMost = 8;       // the summoned that a snapshot follows
  // The characters' manager as this tick has read and checked it; 0: it has not.
  [[nodiscard]] std::uint64_t manager_at() const noexcept;
  std::optional<SetRecord> set_record(const proto::GameThread& gt, std::uint32_t number);
  std::optional<std::uint32_t> pairs_there(const proto::GameThread& gt);
  // The first pair of `len` whose handle is not below `handle`: `len` where every one is. `hint`: where it was the last
  // time, looked at first (one copy in place of the halving's nine or so), and mended where it moved.
  std::optional<std::uint32_t> first_pair(const proto::GameThread& gt, std::uint64_t handle, std::uint32_t len,
                                          std::uint32_t& hint);
  std::size_t summoned_at(const proto::GameThread& gt, std::span<std::uint64_t> out);
  // Adds the body to the snapshot, with its mark, where it carries that handle. kCalled: and is called to a fight;
  // kWasCalled: and was, until the fight ended, and still stands there. kMissed: one of those near whom the list left
  // out of this reading (keep_missed), told as the list would have.
  // kInvader: and invades, living or just felled.
  enum class Follow : std::uint8_t { kAnyone, kCalled, kWasCalled, kMissed, kInvader };
  bool follow(const proto::GameThread& gt, std::uint64_t at, std::uint64_t handle, proto::WorldSnapshot& out,
              Follow how = Follow::kAnyone);
  // Of those near a reading tells no more than so many.
  [[nodiscard]] std::uint32_t most_near() const noexcept { return throttled_ ? opts_.throttled_keep : opts_.keep; }
  // How near one missed must stand to be told: anywhere while there is room, else nearer than the farthest of those near.
  [[nodiscard]] float room_within(const proto::WorldSnapshot& out) const noexcept;
  void read_followed(const proto::GameThread& gt, proto::WorldSnapshot& out);
  // Those called to a fight stand in the slots of the place it is fought in, and the near list may leave them out. The
  // place is the one that the handle of the great foe's bar names: looked through eight slots a snapshot, while the
  // bar is up and ten seconds after, until two passes have met nobody new, and then by a pass every few seconds, for in
  // some fights people are called one after another. Those met stay a minute after the bar: the game keeps the helpers
  // of a won fight there for some forty seconds (round 53).
  static constexpr std::size_t kCalledMost = 8, kSlotsALook = 8;
  static constexpr std::uint64_t kCalledForMs = 10'000, kStayForMs = 60'000, kSearchAgainMs = 4'000;
  static constexpr std::uint64_t kSearchWithinUs = 300;  // no look in a snapshot that has taken longer than this already
  static constexpr std::uint8_t kQuietPasses = 2;
  struct Called {
    std::uint64_t foe = 0;       // the bar's holder, whose handle names the place; 0: no fight
    std::uint64_t until_ms = 0;  // looked for until then
    std::uint64_t again_ms = 0;  // when the next pass is due after the quiet ones
    std::uint64_t next = 0;      // where the next look begins: a slot, or in the open field a handle
    std::uint32_t pair = 0, first = 0;  // in the open field: that handle's pair, and the first of the foe's block
    std::uint8_t quiet = 0;      // passes that have ended with nobody new since the last one was met
    bool met = false;            // somebody new in the pass under way
    // A job's look alone: every second pass goes through all the pairs of the open field, in whatever block they stand;
    // it looks at four times as many at once and holds twice as many; and the bar's holder is asked for on once the
    // bar has gone.
    bool wide = false, all = false;
    std::uint64_t bar = 0;
    std::array<std::uint64_t, 2 * kCalledMost> who{};
    std::array<bool, 2 * kCalledMost> there{};  // called, by the last look while the bar was up
    std::size_t n = 0;
    // A job's look for the characters of these rows, in place of those called to a fight; and for those of an
    // invader's type (round 71's lead), of whom it meets half as many as it has room for.
    std::array<std::uint32_t, 8> rows{};
    std::size_t rows_n = 0, others = 0;
    bool invaders = false;  // a snapshot's look for those who invade, in place of those called (read_invaders)
    [[nodiscard]] std::size_t most() const noexcept {
      return invaders ? kInvadersMost : wide ? 2 * kCalledMost : kCalledMost;
    }
    [[nodiscard]] std::uint32_t a_look() const noexcept {
      return wide ? 4 * kSlotsALook : invaders ? 2 * kSlotsALook : kSlotsALook;
    }
  };
  void look_for_the_called(const proto::GameThread& gt, Called& fight);
  // Those who invade: the near list leaves each out from the moment they come until they are sent home, for some four
  // seconds after their fall as well (round 72, three of three), while their handle stays the same before, during and
  // after. So a snapshot looks at sixteen bodies more of the place that the nearest stands in, or the player, first
  // those of that block and every second pass all of the open field; and whoever is switched on and of a type of the
  // table's (ChrSets::invaders) is told from then on, kInvadersMost at once, for as long as both hold and for
  // kNearKeptMs more, in which the near list has them back.
  static constexpr std::size_t kInvadersMost = 4;
  void read_invaders(const proto::GameThread& gt, proto::WorldSnapshot& out);
  [[nodiscard]] bool invades(std::int64_t type) const noexcept;
  static void meet(Called& fight, std::uint64_t handle) noexcept;
  // A body's own handle, and whether it is called to a fight, by one copy; nothing where it is refused. `leads`: by
  // fields that the table doesn't call confirmed too, as a job's look may.
  struct Stands {
    std::uint64_t handle = 0;
    bool called = false;
    std::uint32_t kind = 0;  // its row, where `leads` asks for it and the table places it (0: not read)
    std::uint32_t type = 0;
  };
  std::optional<Stands> stands_at(const proto::GameThread& gt, std::uint64_t at, bool leads = false);
  // Whether a job that names rows names this one, and whether it is after this body: by its row or an invader's type.
  static bool names(const Called& job, std::uint32_t row) noexcept;
  static bool sought(const Called& job, const Stands& one) noexcept;
  // Whether the fields that tell a called one of an ordinary type can be asked.
  [[nodiscard]] bool call_told(bool leads) const noexcept;
  // Whether the table places the field and calls it confirmed, by its own status or its class's.
  [[nodiscard]] bool confirmed(roles::Fld f) const noexcept;
  // Where a character's head is and how far over that it ends, or nothing: a body whose joints the layout doesn't tell
  // ([joints]), no table, or what stands there is no neck and head of such a body standing at `feet`. `turn` is the
  // body's own, all noughts where it isn't known: only a table in the body's axes asks for it.
  struct HeadAt {
    std::array<float, 3> at{};
    float crown_m = 0;
  };
  std::optional<HeadAt> head_joint(const proto::GameThread& gt, const ObjView& chr, const std::array<float, 3>& feet,
                                   const std::array<float, 4>& turn);
  [[nodiscard]] bool joints_told(bool own_axes) const noexcept;
  std::optional<std::uint64_t> joint_table(const proto::GameThread& gt, std::optional<std::uint64_t> figure,
                                           bool own_axes);
  // The Tarnished's own outline into `out` (RenderFeed::figure), whose body is a `model` and stands at `feet`.
  void figure_now(const proto::GameThread& gt, std::int64_t model, const std::array<float, 3>& feet,
                  proto::RenderFeed& out);
  // Who the player's sheet says the character is, from the reading's copy of it: noted, and told once it has held.
  void note_identity(const ObjView& sheet, const proto::Player& player);
  // Text and params (readers.cpp).
  bool text_lookup(const proto::GameThread& gt, std::uint32_t table, std::uint32_t id, proto::TextEntry& out);
  // The units of a table's text by its id, copied into `room`: none on a fault of the read or one longer than the room;
  // a span that begins nowhere where the table, the entry or the text isn't there.
  std::optional<std::span<const std::byte>> text_units(const proto::GameThread& gt, std::uint32_t table, std::uint32_t id,
                                                       std::span<std::byte> room);
  StoreName name_of(const proto::GameThread& gt, std::int32_t number,
                    bool place = false);  // in the layout's tables of names, or of places', in their order
  StoreName name_in(const proto::GameThread& gt, const std::vector<std::uint32_t>* tables, std::int32_t number);
  // Where a text table stands: nothing on a fault of the read, 0 where there is none (yet), or none of that number.
  std::optional<std::uint64_t> text_table(const proto::GameThread& gt, std::uint32_t table);
  // A text table's header, its places as addresses. Nothing where it is not one, or on a fault of the read: `read` says which.
  struct TextHead {
    std::int64_t groups = 0;
    std::uint64_t at = 0, groups_at = 0, entries_at = 0, end = 0;  // `end`: nothing of the table lies there or behind
  };
  std::optional<TextHead> text_head(const proto::GameThread& gt, std::uint64_t at, bool& read);
  // A row's fields. False on a fault of the read. `seen` says whether the game's table has the row, or that nothing
  // could be asked of it (the layout reads no such param, or the table is not there).
  enum class RowSeen : std::uint8_t { Unread, Missing, Found };
  bool param_lookup(const proto::GameThread& gt, proto::ParamKind kind, std::uint32_t id, proto::ParamRowInfo& out,
                    RowSeen& seen);
  // The flags' tree as a look finds it (a flag frame's, a place's: its head is read once in each). A tree with another
  // head, root or size than the last one's is another tree: what was remembered of its nodes is forgotten.
  struct FlagTree {
    std::uint64_t at = 0, head = 0, root = 0, count = 0, holder = 0;
    friend bool operator==(const FlagTree&, const FlagTree&) = default;
  };
  std::optional<FlagTree> flag_tree(const proto::GameThread& gt, const ObjView& flags);
  // Where a group's flags are: at the node remembered for it, if that still says so, or else by the way from the root.
  // With `moved` it goes that way whatever is remembered, and says there whether it led to another node.
  std::optional<std::uint64_t> flag_block(const proto::GameThread& gt, const FlagTree& tree, std::uint32_t group,
                                          bool* moved = nullptr);
  std::optional<std::uint64_t> flag_block(const proto::GameThread& gt, const ObjView& flags, std::uint32_t group);
  std::optional<std::uint64_t> flag_block_at(const FlagTree& tree, const ObjView& node) const;
  // Too little is left of this reading's copies for `need` more and for what still has to follow.
  [[nodiscard]] bool short_of(std::uint32_t need) const noexcept;
  PhaseA text_phase_a(const proto::GameThread& gt);
  // The proof of every table of names the layout gives, some of it a tick: Failed sets text_miss_.
  PhaseA prove_text(const proto::GameThread& gt);
  struct TextProof;
  enum class TextStep : std::uint8_t { Running, Proved, Absent, Missed };  // Absent: the game has no such table
  // One table's proof, some of it a tick: Missed says why. `read` counts the tick's bytes of proofs.
  TextStep prove_table(const proto::GameThread& gt, TextProof& p, std::uint32_t& read, TextMiss& why);
  PhaseA params_phase_a(const proto::GameThread& gt);
  // The proof of every table the layout names, some of it a tick, and again where a table's block has moved: Failed
  // sets param_miss_. Nothing is looked up before it has passed.
  PhaseA prove_params(const proto::GameThread& gt);
  struct ParamProof;
  // One table's proof: Failed says why in `miss`. `read` counts the tick's bytes of proofs.
  PhaseA prove_rows(const proto::GameThread& gt, ParamProof& p, std::uint32_t& read, ParamMiss& miss);
  // A row's bytes, in the scratch, by its id: false on a fault, or before the table is proved.
  bool row_lookup(const proto::GameThread& gt, ParamProof& p, std::uint32_t id, std::span<const std::byte>& row,
                  RowSeen& seen);
  // The talk's step of a reading (talk_words.cpp).
  void read_talk(const proto::GameThread& gt);
  void read_talk_flags(const proto::GameThread& gt);
  PhaseA prove_talk(const proto::GameThread& gt);
  void talk_off(TalkWordsSeen::State state, ParamMiss sheet, TextMiss text, std::uint32_t table) noexcept;
  // The wares' step of a reading (wares.cpp).
  struct WareTables;
  void read_wares(const proto::GameThread& gt);
  [[nodiscard]] bool wares_room(std::uint32_t need) const noexcept;
  void read_goods(const proto::GameThread& gt);
  void read_ware_words(const proto::GameThread& gt);
  void read_ware_rows(const proto::GameThread& gt);
  void read_ware_things(const proto::GameThread& gt);
  PhaseA prove_wares(const proto::GameThread& gt);
  // What the player carries (own_things.cpp): the next of its list's places, as many as this reading has left for; whether
  // all of it is there, held against the game's own count; and then what of it is told.
  void read_own(const proto::GameThread& gt);
  proto::OwnMiss own_places(const proto::GameThread& gt, bool& whole);
  void mark_worn(const ObjView& sheet);
  // One row told. False where a read failed and the next reading tries it again.
  bool read_good(const proto::GameThread& gt, std::uint32_t row, proto::WaresTold& out);
  // What a thing is by itself, in a shop or out of one. False likewise.
  bool read_thing(const proto::GameThread& gt, proto::ItemKind of, std::uint32_t number, proto::WaresTold& out);
  // The flags from `id` on, the first in the highest bit: nothing where they can't be read or stand in two groups.
  std::optional<std::uint8_t> flag_bits(const proto::GameThread& gt, std::uint32_t id);
  // The first text of these tables under that number, on one line: Read, or None, or Unread.
  enum class WareText : std::uint8_t { Read, None, Unread };
  WareText ware_text(const proto::GameThread& gt, const std::vector<std::uint32_t>& tables, std::uint32_t id,
                     proto::FixedString<proto::kWareText>& out);
  proto::WaresTold& tell_ware(proto::WaresTold::What what) noexcept;
  // Copies enough are left of this reading's for `need` more, and for phase B's while it is still to run.
  [[nodiscard]] bool room_for(std::uint32_t need) const noexcept;
  // The place by the rows of [place_rows] (place_rows.hpp): the tables' own proofs, then the nearest found, once a second.
  bool place_rows_ready(const proto::GameThread& gt);
  // `self`: the main player's object. Whether a place is near, or why it cannot be said.
  PlaceSeen::State find_place(const proto::GameThread& gt, std::uint64_t self);
  // A table's block, down the layout's path: nothing on a fault of the read, 0 where it is not there (yet).
  std::optional<std::uint64_t> param_block(const proto::GameThread& gt, const ParamLayout& pl);
  bool text_phase_b(const proto::GameThread& gt);
  void push_lifecycle(const proto::Lifecycle& l) noexcept;
  void trip(proto::Group g, GroupWhy why) noexcept;
  // Steady reading: a word of the structure this snapshot rests on, and the check that each is still what it was.
  void remember(proto::Group g, std::uint64_t address, std::uint64_t value) noexcept;
  [[nodiscard]] bool structure_held(const proto::GameThread& gt);
  void count_fault(proto::Group g) noexcept;
  // The same for what has stood already for test_misses looks: it needs no second reading, only fault_gap_ms.
  void standing_fault(proto::Group g) noexcept;
  void count_spaced(proto::Group g) noexcept;
  void fill_health(proto::ReadHealth& out) const noexcept;

  SysLayer& sys_;
  const Discovery& d_;
  const roles::Bound& b_;
  BackendOptions opts_;
  GuardedReader reader_;
  GroupBook book_;
  std::unique_ptr<Scratch> scratch_;
  std::array<std::uint64_t, roles::kItemCount> inst_{};
  std::array<std::uint8_t, roles::kItemCount> tick_{};     // this tick: unread, static read, object read, failed, null
  std::array<std::uint8_t, roles::kItemCount> vt_miss_{};  // consecutive vtable mismatches
  std::array<std::uint64_t, proto::kGroupCount> soft_{};
  // Steady reading's state: the structure words of the snapshot being built, the groups that faulted in it and in the
  // one before, and the lifecycle last published and the change waiting for its second sighting.
  struct Word {
    proto::Group group = proto::Group::Session;  // whose reading found it: read again as that group's
    std::uint64_t address = 0;
    std::uint64_t value = 0;
  };
  std::array<Word, 192> words_{};
  std::size_t word_count_ = 0;
  bool building_ = false;
  std::uint16_t faulted_now_ = 0;
  std::uint16_t faulted_before_ = 0;
  bool player_striker_read_ = false;  // this snapshot read who struck the player last, from the talk record
  struct LifeSeen {
    bool known = false;
    bool main_player = false;
    proto::Screen screen = proto::Screen::Unknown;
  };
  LifeSeen life_published_;
  LifeSeen life_waiting_;
  SteadyCounts steady_;
  std::uint64_t vtable_skips_ = 0;
  bool inert_ = false;
  std::array<float, 16> cam_{};  // the last snapshot's view, for the bearings (the render feed reads its own)
  float cam_fov_ = 0.0f;
  float cam_aspect_ = 0.0f;
  bool cam_ok_ = false;
  bool throttled_ = false;
  bool flag_frame_due_ = false;
  std::uint64_t flags_short_ = 0;
  // The nodes the watched groups were found at, a place by the group's number and the next few after it (0: empty). The
  // game's tree has 11,928 of them and the way to one is some thirteen copies long; one remembered costs one.
  // Sixteen places are tried: of the 89 groups that the shipped content asks for, four left two without a place.
  struct FlagSeat {
    std::uint32_t group = 0;
    std::uint64_t node = 0;
  };
  static constexpr std::size_t kFlagSeats = 256, kFlagSeatsTried = 16;
  std::array<FlagSeat, kFlagSeats> flag_seats_{};
  FlagTree flag_tree_;            // the tree that they are of
  std::uint32_t flag_again_ = 0;  // which watched group the next flag frame looks for from the root all the same
  bool summons_ = false, summons_near_ = false;
  bool menu_leads_ = false;
  bool near_leads_ = false;
  // The main player's handle and address as world_alone last read them (0: not read), for foes_look to count the
  // words that name the main player apart; and foes_look's copies. Told to no caller.
  std::uint64_t self_handle_seen_ = 0;
  std::uint64_t self_at_seen_ = 0;
  std::vector<std::byte> foes_bytes_;
  // The account's number as the foes watch's text rule has learned it (TapeSeek::Accounts' own shape).
  std::array<std::uint32_t, 4> foes_accounts_{};
  std::size_t foes_account_n_ = 0;
  std::uint32_t walk_ = kWalkEntries;
  ReadMode mode_ = ReadMode::Dormant;
  std::uint32_t phase_a_ticks_ = 0;
  bool phase_a_done_ = false;
  bool in_world_ = false;        // the last snapshot was in the world
  bool phase_b_pending_ = false; // a playthrough has begun, and not every group has passed phase B in it
  bool ready_told_ = false;      // PlaythroughReady went out for it, naming told_
  bool again_ = false;           // the play time went back: another character's world, begun at the next reading
  std::array<std::uint32_t, proto::kGroupCount> wrong_{};  // each group's full readings of this world that read wrong
  std::uint16_t proved_ = 0;             // the groups that have passed phase B in any world, a bit each
  std::uint32_t untested_readings_ = 0;  // the full snapshots, of any world, with a group still untested
  std::array<std::uint8_t, proto::kGroupCount> misses_{};  // each group's failed tests running (test_misses)
  std::uint8_t text_count_misses_ = 0;   // the text store's count of tables out of all bounds, looks running
  std::array<std::uint64_t, proto::kGroupCount> fault_at_{};  // when each group's last fault was counted (0: never)
  // Who the sheet names: the last reading's, how many readings running said the same, and whom PlaythroughReady named.
  struct Identity {
    std::uint8_t slot = 0, archetype = 0, keepsake = 0;
    std::uint8_t units = 0;  // of the name: 0, there is none (yet)
    bool fair = false;       // the name is 1 to 16 printable units
    std::array<char16_t, 16> name{};
    friend bool operator==(const Identity&, const Identity&) = default;
  };
  Identity seen_as_, told_;
  std::uint32_t seen_as_n_ = 0;
  std::optional<std::uint32_t> odd_screen_, odd_hud_;
  std::uint16_t faulted_tick_ = 0;    // the groups that faulted while this snapshot was read, a bit each
  std::uint32_t objects_known_ = 0;   // look_at_objects: the items with a place in this build, a bit each
  std::uint32_t objects_there_ = 0;   // and those that were not empty at the last look
  std::uint32_t objects_wait_ = 0;    // the snapshots until the next look
  std::uint64_t main_player_ = 0;
  std::optional<std::uint64_t> last_play_time_;
  std::uint64_t pending_gap_ = 0;
  // The characters of the last snapshot's walk, by handle, for the render feed (validated every frame).
  struct Seen {
    std::uint64_t handle = 0;
    std::uint64_t address = 0;
    float dist_m = 0;
  };
  std::array<Seen, proto::kMaxSnapshotChars + 1 + 4 + kSummonedMost + kCalledMost> seen_{};  // (and those followed)
  // Those near as the list last had them, and when: one it leaves out for a moment is looked at there (keep_missed).
  struct Kept {
    Seen who;
    std::uint64_t at_ms = 0;
  };
  std::array<Kept, proto::kMaxSnapshotChars * 2> kept_{};  // those the list has, and those missed
  std::size_t kept_n_ = 0;
  std::uint64_t near_kept_ = 0;
  Called called_, asked_, sought_;  // the snapshot's, a job's look's, and the same look's for the rows that it names
  Called invading_;                 // the snapshot's look for those who invade, and those it has met
  struct Invader {
    std::uint64_t handle = 0, seen_ms = 0;  // and when they were last seen to invade
  };
  std::array<Invader, kInvadersMost> invaders_{};
  std::size_t invaders_n_ = 0;
  // Where in the open field's pairs the ones asked for lately were found, the oldest given up for a new one.
  struct PairHint {
    std::uint64_t handle = 0;
    std::uint32_t at = 0;
  };
  std::array<PairHint, 4 * kCalledMost> pair_hints_{};
  std::size_t pair_hint_next_ = 0;
  std::uint64_t reading_since_us_ = 0;  // when the snapshot under way began
  std::uint64_t odd_slots_ = 0;
  JointCounts joint_looks_{};
  JointSeen joint_seen_{};
  FigureCounts figure_looks_{};
  std::array<float, 2> view_ends_{};
  bool figure_wanted_ = false;  // SetTracked::figure
  std::size_t seen_count_ = 0;
  std::uint32_t near_all_ = 0;
  // The watch list and its order by group (preallocated), the retired lists, the pending look-ups.
  std::shared_ptr<const std::vector<std::uint32_t>> watch_;
  std::uint32_t watch_version_ = 0;
  std::vector<std::uint16_t> watch_order_;  // kMaxWatchFlags entries, sorted by group
  std::size_t watch_count_ = 0;
  std::array<std::shared_ptr<const std::vector<std::uint32_t>>, 4> retired_{};
  struct TextAsk {
    std::uint16_t fmg = 0;
    std::uint32_t id = 0;
  };
  struct ParamAsk {
    proto::ParamKind kind = proto::ParamKind::NpcParam;
    std::uint32_t id = 0;
  };
  std::array<TextAsk, 64> text_asks_{};
  std::size_t text_count_ = 0;
  // A param table's proof, and the ids of its rows as it read them: a look-up searches them here, and reads the one
  // row's reference and its data in the game.
  struct ParamProof {
    const ParamLayout* layout = nullptr;
    std::uint64_t block = 0;
    std::uint32_t first = 0;         // where the first row's data begin
    std::vector<std::uint32_t> ids;  // room for the layout's rows, made with the backend
    std::uint32_t done = 0;          // the rows proved so far
    std::uint8_t misses = 0;         // its failed proofs running (test_misses)
  };
  std::vector<ParamProof> params_;  // one a table, in the layout's order
  std::uint32_t talk_windows_ = 0;  // both stand while a talk's window is up, a list or a question; 0: not named
  std::uint32_t grace_menu_ = 0;    // and this one beside them while it is a grace's own menu
  std::array<std::uint64_t, 3> window_kinds_{};  // the first word of a list's, a question's and a shop's; 0: not named
  std::optional<std::uint32_t> talk_offer_;      // the number that an offer to talk has; none: not named
  std::uint32_t menu_pages_ = 0;    // the open kinds' bits of the game's own pages; 0: the main menu isn't named
  std::uint32_t name_pages_ = 0;    // the open kinds' bits of the pages that show the Tarnished's name; 0: not named
  struct PlaceTable {
    ParamProof proof;
    const FieldLayout *map = nullptr, *pos = nullptr, *name = nullptr, *flag = nullptr, *area = nullptr;
    std::vector<PlaceRow> rows;  // what the place needs of each, once the table is proved
    bool refused = false;        // it failed its proof: let be
  };
  std::vector<PlaceTable> places_;  // the points, then the graces; empty: the layout has no [place_rows]
  std::optional<NearPlace> near_place_;
  std::optional<NearArea> near_area_;
  std::optional<PlaceRow> near_lit_;                 // the nearest lit grace's row
  std::optional<std::array<float, 3>> grace_way_;    // and the way to it, as of this read
  bool place_known_ = false;  // near_place_ and near_area_ hold for place_map_ as of place_ms_, none included
  std::uint32_t place_map_ = 0;
  std::uint64_t place_ms_ = 0;
  PhaseA miss_param(std::size_t table, ParamMiss miss) noexcept;  // Failed, with the reason kept
  std::atomic<std::uint32_t> param_miss_{0};                      // the ParamMiss, and the table's place above it
  // A text table's proof.
  struct TextProof {
    std::uint32_t table = 0;
    std::int64_t done = 0;    // its groups proved so far
    std::int64_t entries = 0;  // the entries that they hold
    std::int32_t last = 0;    // the last one's last id
    bool passed = false;
    bool refused = false;     // not in the form, and an expansion's: left out of every look-up
    bool base = false;        // the last of a list in the layout: the game's own table, which must pass
    std::uint8_t misses = 0;  // its failed proofs running (test_misses): it may be caught while the game fills it
  };
  std::vector<TextProof> texts_;  // one a table of names, made with the backend
  PhaseA miss_text(std::uint32_t table, TextMiss miss) noexcept;
  [[nodiscard]] bool text_refused(std::uint32_t table) const noexcept;
  std::atomic<std::uint32_t> text_miss_{0};  // the TextMiss, and the table's number above it
  // The talk's words: the sheet's proof and the tables', by the layout's [talk_words]; they run once one asks.
  static constexpr std::size_t kTalkTick = 6;  // answers a reading, at most
  struct TalkTables {
    ParamProof sheet;
    const FieldLayout* text = nullptr;
    std::vector<TextProof> lines, answers;
    bool proved = false, off = false;
  };
  std::optional<TalkTables> talk_;  // none: the layout has no [talk_words]
  proto::TalkAsk talk_ask_;
  bool talk_busy_ = false;
  bool talk_asked_ = false;  // once at least
  std::uint64_t window_at_ = 0;    // where the talk's window stood at the last look; 0: none was up
  std::uint32_t window_number_ = 0;
  // A shop's page whose list is being looked through (read_page): which one it is, how far this round of looking is and
  // what it has counted, and what the last whole one found. Of each entry what was read last, none where it can't be told;
  // `same`: how many entries in a row, round after round, have read as the round before.
  struct PageList {
    std::uint64_t first = 0;
    std::uint32_t window = 0;
    std::uint16_t listed = 0;
    std::uint8_t tab = 0;
    std::uint32_t at = 0, filling = 0, same = 0;
    std::uint16_t filled = 0;
    bool counted = false;
    std::array<std::optional<proto::PageThing>, proto::kMostPageThings> things{};
  } page_list_;
  std::size_t talk_at_ = 0;       // the ids answered so far
  std::uint8_t talk_tries_ = 0;   // of the next one
  std::uint32_t talk_set_ = 0;    // the flags read so far that are set
  std::array<proto::TalkTold, kTalkTick> talk_tolds_{};
  std::size_t talk_told_n_ = 0;
  bool talk_alone_ = false;       // talk_look's: no snapshot, and so no group's tests to wait for
  // The wares: the shops' table and the things', by the layout's [wares]; proved once one asks.
  // Answers a reading, at most. It was four for the game's own frame; at ten readings a second the 305 things that a
  // player carried took 8.8 s so (the owner's round of 2027-01-02). wares_room keeps a reading short all the same.
  static constexpr std::size_t kWaresTick = 12;
  static constexpr std::uint32_t kWaresShare = 320;  // copies of a reading after which no further answer is begun
  struct WareTables {
    struct Thing {
      ParamProof sheet;
      const FieldLayout *icon = nullptr, *group = nullptr, *order = nullptr, *sell = nullptr;
      const WaresLayout::Thing* layout = nullptr;
      std::uint32_t kind = 0;
      std::vector<TextProof> texts;  // the tables of its words, short and long
      bool off = false;              // its sheet failed: its goods have no pictures
    };
    ParamProof shop;
    const FieldLayout *thing = nullptr, *kind = nullptr, *price = nullptr, *coin = nullptr, *amount = nullptr,
                      *set = nullptr, *icon = nullptr, *offer = nullptr, *stock = nullptr;
    std::array<std::optional<Thing>, proto::kItemKinds> things;
    bool off = false;
  };
  std::optional<WareTables> wares_;  // none: the layout has no [wares]
  proto::WaresAsk wares_ask_;
  bool wares_busy_ = false;
  std::uint32_t wares_from_ = 0;  // the reading's copies before the wares' own
  std::uint32_t wares_at_ = 0;    // of Goods the row's place in the table, once begun; of Words the texts told; of Things
                                  // those told
  bool wares_begun_ = false;
  std::uint32_t wares_told_all_ = 0;  // goods told of this ask
  std::uint8_t wares_tries_ = 0;      // of the next one
  std::array<proto::WaresTold, kWaresTick> wares_tolds_{};
  std::size_t wares_told_n_ = 0;
  std::atomic<std::uint32_t> wares_seen_{0};  // WaresSeen, packed
  struct OwnHead {
    std::uint64_t at = 0;  // the list
    std::uint32_t len = 0, used = 0;
    friend bool operator==(const OwnHead&, const OwnHead&) = default;
  };
  OwnHead own_head_;
  std::uint32_t own_used_ = 0;          // places met with a thing in them, of those read
  std::vector<proto::OwnThing> own_;    // as many as there can be from the start; never grown on the game's thread
  bool own_whole_ = false;              // read whole: it is being told
  bool quiet_ = false;            // the talk's own step runs, or the wares': a fault is no group's
  bool quiet_hurt_ = false;       // and one there was
  std::atomic<std::uint32_t> talk_seen_{0};  // TalkWordsSeen, packed
  std::array<ParamAsk, 128> param_asks_{};
  std::size_t param_count_ = 0;
  std::array<proto::ChrHandle, 8> tracked_{};
  std::size_t tracked_count_ = 0;
  std::array<proto::Lifecycle, 16> life_{};
  std::size_t life_head_ = 0;
  std::size_t life_count_ = 0;
};

}  // namespace en::gal
