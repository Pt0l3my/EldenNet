#pragma once
// gal/layouts/<build>.toml (ARCH §6.3, DESIGN §4.3): every offset and per-class copy size of one build, so that a patch
// that only moves fields is a data update. A Layout is read only for the build the gate matched (R7): load_layout()
// takes the BuildProfile, refuses a layout written for another build, and is the only maker of a Layout.
//
// Since schema 2 the file is also the build's table of Lodestar, EldenNet's own address library (proposal 0005 §5):
// [item.<label>] says where each id of gal/ids.toml lies in this build, how it was found and which checks it passed,
// and [provenance] where the table came from. A schema 1 file holds neither.
//
// Validation, at boot and in CI alike (O4): the schema, field types and offsets within their class (off + size ≤ the
// class's copy size, copy sizes ≤ 0x4000), every `to` and `elem` naming a class of the file, every field the read
// groups need present with its type, each enum table total over the range of the fields that use it and naming only
// the snapshot enum's values, and, in a release build, no entry still a `lead`. Nothing here knows the game: what the
// groups need comes from the caller (LayoutNeeds), and the numbers from the derivation round (O89).
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/gal/builds.hpp"
#include "en/gal/ids.hpp"
#include "en/gal/schema.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/wares_read.hpp"

namespace en::gal {

enum class FieldType : std::uint8_t {
  U8,
  U16,
  U32,
  U64,
  I32,
  F32,
  Bool8,
  Bit,
  Bits,  // a run of bits in a little-endian word: { word, shift, width }
  Ptr,
  Handle,
  Vec3f,
  Vec4f,  // a turn: x, y, z and w
  Mat4f,
  Utf16,
  DlVector,
  DlMap,
  Array
};

[[nodiscard]] const char* to_string(FieldType type) noexcept;  // as the file writes it: "u8", "utf16[n]", "array"

// An entry's standing: a lead from the research, or confirmed by the probe and the self-tests. A release build refuses
// any lead; a dev build accepts them, with a warning banner.
enum class LayoutStatus : std::uint8_t { Lead, Confirmed };

struct FieldLayout {
  std::string name;
  std::uint32_t off = 0;
  FieldType type = FieldType::U8;
  std::uint32_t size = 0;             // in bytes: the type's, utf16[n]'s 2n, an array's len × stride
  std::optional<proto::Group> group;  // the read group it belongs to
  bool boot = false;                  // the boot group's (read once, at registration)
  std::optional<std::pair<std::int64_t, std::int64_t>> range;  // a whole-number field's plausible values
  std::uint8_t bit = 0;                                        // a bit field's bit, 0 to 7
  std::uint8_t shift = 0;                                      // a bits field's lowest bit in its word
  std::uint8_t width = 0;                                      // a bits field's number of bits, 1 to 32
  std::string to;                                              // a pointer's class
  std::string enum_table;                                      // a whole-number field's enum table, or a ptr's
  std::string bits_table;                                      // or, for a set of bits, its table of bits' names
  std::string elem;                                            // an array's element class
  std::uint32_t len = 0;                                       // an array's length, utf16[n]'s n
  std::uint32_t stride = 0;                                    // an array's stride
  // A far field (WHY§506): one that lies past its class's copy size, in a large object, and is read at the object's
  // address plus `off` by a copy of its own. `far_at` is where the reader keeps those bytes: past the class's copy,
  // in the object's buffer.
  bool is_far = false;  // (`far` itself is a word of the Windows headers)
  // The field's own status, where it states one: a field the rounds have confirmed in a class that is still a
  // lead (WHY§614), or a lead in a confirmed class. Where it states none, the class's status is the field's.
  std::optional<LayoutStatus> status;
  std::uint32_t far_at = 0;

  // Where the field's bytes lie in the reader's buffer of its object.
  [[nodiscard]] std::uint32_t at() const noexcept { return is_far ? far_at : off; }
};

inline constexpr std::uint32_t kMaxFarOffset = 0x100000;  // a far field's offset lies below this (1 MiB)
inline constexpr std::uint32_t kMaxFarBytes = 32;         // and its copy is no longer than this,
inline constexpr std::uint32_t kMaxFarArray = 0x400;      // or than this where it is an array: a bar's three, a sheet's slots

struct ClassLayout {
  std::string name;
  std::string rtti;                        // the class its objects' vtables must name; empty for none
  std::string singleton;                   // the name its FD4 singleton's runtime class gives (ARCH §6.2); empty for none
  std::optional<std::uint32_t> copy_size;  // the bytes of one guarded copy of an object
  std::optional<std::uint32_t> stride;     // the step between objects in an array or table
  LayoutStatus status = LayoutStatus::Lead;
  std::vector<FieldLayout> fields;
  std::uint32_t far_bytes = 0;             // what its far fields take in the reader's buffer, past the copy

  [[nodiscard]] const FieldLayout* field(std::string_view name) const noexcept;
  // The reader's buffer for one object: the copy, then each far field's own bytes.
  [[nodiscard]] std::uint32_t buffer_size() const noexcept {
    return copy_size.value_or(stride.value_or(0)) + far_bytes;
  }
};

struct EnumTable {
  std::string name;
  std::vector<std::pair<std::int64_t, std::string>> values;  // raw value to the snapshot enum's name, by raw value

  // The name a raw value maps to, or nothing (an implausible value).
  [[nodiscard]] std::optional<std::string_view> name_of(std::int64_t raw) const noexcept;
};

// The names of a field's bits (the twenty-sixth round; Engine's ruling, WHY§833): a field that is a set of bits, a
// kind a bit, has no enum table (those cover a field's whole range) but one of these: a bit to our own name for
// it. A bit with no name is told by its number, never refused.
struct BitsTable {
  std::string name;
  std::vector<std::pair<std::uint32_t, std::string>> values;  // one bit (a power of two) to its name, by bit

  struct Told {
    std::vector<std::string_view> names;  // of the bits set that have a name, lowest bit first
    std::uint32_t unnamed = 0;            // the bits set that have none
  };
  [[nodiscard]] Told tell(std::uint32_t raw) const;
};

struct ParamLayout {
  std::string name;
  std::uint32_t slot = 0;      // its place in the store's list
  std::uint32_t rows = 0;      // with the row's size, the proof that this place holds the table meant (K351): both are
  std::uint32_t row_size = 0;  // tested before the first use
  // The mark of the table's own name (FNV-1a, 32 bits), where the build's table gives it and says where the name stands
  // (param_table's `type`): tested too (Engine's K358). The name itself is written nowhere.
  std::optional<std::uint32_t> type_mark;
  LayoutStatus status = LayoutStatus::Lead;
  std::vector<FieldLayout> fields;

  [[nodiscard]] const FieldLayout* field(std::string_view name) const noexcept;
};

// The two tables of rows by which the reader names the place the player stands at (Engine's K439; place_rows.hpp): the
// map's points and the graces. `[place_rows.points]` and `[place_rows.graces]`, each as a `[param.*]` with these four
// fields: map, the row's square, byte by byte; pos, its place in it; name, its name's number; flag, the event flag set
// once it is found; and of the graces a fifth, area, the number of the area's name. They are proved apart from the tables of `[param.*]`: one that fails costs the place's number alone.
struct PlaceRowsLayout {
  ParamLayout points, graces;
};

// Where the words of the game's own talk are (O267; en/proto/talk_read.hpp): `[talk_words]` with the text tables of its
// lines and of the answers in its lists, an expansion's before the game's own, and `[talk_words.sheet]`, its sheet of
// rows as a `[param.*]` with the one field `text` (i32), the number of the row's words. Proved apart from the names'
// tables and those of `[param.*]`, and when they are first asked for: one that fails costs the talk's words alone.
struct TalkWordsLayout {
  ParamLayout sheet;  // `text`, and where they are known `voice`, `text_f` and `voice_f`: a line's words and its voice
  std::vector<std::uint32_t> lines, answers;
  LayoutStatus status = LayoutStatus::Lead;  // of the tables; the sheet has its own
};

// Where a merchant's goods are (O285; en/proto/wares_read.hpp): `[wares]` with `[wares.shop]`, the table of all shops'
// rows as a `[param.*]`, and for each kind of thing a table such as `[wares.goods]`: the number by which a shop's row
// names the kind, the text tables of its short words and of its long ones, an expansion's before the game's own, and
// `[wares.goods.sheet]`, the kind's own table, with its picture's number. The names are [fmg]'s. Proved when they are first
// asked for, each by itself: a kind that fails has no pictures, and the shops' own table costs the wares alone.
struct WaresLayout {
  struct Thing {
    ParamLayout sheet;       // `icon`, and where they are known `group`: what sort of thing it is, by the game's number;
                             // `order`: where it stands among others, the lower the earlier (0 and below: nowhere);
                             // and `sell`: the runes that a merchant gives for one (below 0 LIKELY: nobody takes it)
    std::uint32_t div = 0, mod = 1;  // else `by_number = [div, mod]`: the group is number / div % mod; 0: there is none
    std::uint32_t kind = 0;  // as the shop's row has it
    proto::WareTab tab = proto::WareTab::Tools;                     // `tab`: where it stands in the window, and `tabs`,
    std::vector<std::pair<std::uint32_t, proto::WareTab>> groups;  // where those of a group do: { keys = [1, 9], ... }
    std::vector<std::uint32_t> infos, words;
  };
  // `thing` and `kind`, and where they are known `price`, `coin`, `amount` (u16, all ones: it never runs out), `set`,
  // `icon`, `offer` (the flag that is set once it is for sale; 0: always) and `stock` (the first of the flags that count
  // what is sold; 0: none does).
  ParamLayout shop;
  std::array<std::optional<Thing>, proto::kItemKinds> things;  // by proto::ItemKind
  // `[wares.own]`, what the player carries: in their sheet (class.player_data) the address of the list at `list`, how many
  // places it has at `len`, and at `used` how many of them hold a thing; and of a place, `step` bytes long, where the
  // thing's own number is (`one`), what it is (`thing`: its number under four bits that say its kind) and how many
  // (`many`). `kinds` names those bits' values, by proto::ItemKind.
  struct Own {
    std::uint32_t list = 0, len = 0, used = 0;
    std::uint32_t step = 0, one = 0, thing = 0, many = 0;
    std::array<std::uint32_t, proto::kItemKinds> kinds{};
    LayoutStatus status = LayoutStatus::Lead;
  };
  static constexpr std::uint32_t kOwnMost = proto::kOwnMost;  // places of the list: the game's has 2,688
  static constexpr std::uint32_t kOwnHead = 64;     // bytes of the sheet that hold its head, at most
  std::optional<Own> own;
  LayoutStatus status = LayoutStatus::Lead;                    // of the kinds' numbers and the tables of words
};

// The registers of register_task's arguments (ARCH §6.4): Windows x64 passes the first four in rcx, rdx, r8 and r9.
enum class ArgRegister : std::uint8_t { Rcx, Rdx, R8, R9 };
[[nodiscard]] const char* to_string(ArgRegister r) noexcept;  // "rcx", "rdx", "r8", "r9"

// Which register carries each of register_task's three arguments: data, as the derivation found it (WHY§123), never a
// fixed order in code. `register_abi = { task = "rcx", instance = "rdx", group = "r8" }`, three different registers.
struct RegisterAbi {
  ArgRegister task = ArgRegister::Rcx;
  ArgRegister instance = ArgRegister::Rdx;
  ArgRegister group = ArgRegister::R8;
  friend constexpr bool operator==(const RegisterAbi&, const RegisterAbi&) = default;
};

struct TaskLayout {
  std::string group_name;  // checked against the game's table on the first tick
  std::uint32_t group_index = 0;
  RegisterAbi register_abi;  // the argument registers S0-A fixes
  std::uint32_t vtable_slots = 0;
  std::uint32_t run_slot = 0;
  std::uint32_t object_size = 0;
  LayoutStatus status = LayoutStatus::Lead;
  // A lead that holds only its group (register_abi, vtable_slots, run_slot and object_size all absent: R1's to find).
  // Discovery is never ready with it, and install_task refuses it.
  bool partial = false;
};

// The text tables, as the game holds them once loaded (package 51; Engine's K387): from the word class.messages gives a
// pointer at each of `hops` in turn leads to the tables' list; a table's groups begin at `groups_at`, always; and its
// header's word for the strings' entries, and each entry, is an address (0: no text).
struct FmgLayout {
  std::string indexing;             // "loaded"
  std::vector<std::uint32_t> hops;
  std::uint32_t groups_at = 0;
  std::uint32_t group_stride = 0;
  std::vector<std::uint32_t> npc_names;    // the tables of NPC names, in the order they are searched (ARCH §6.9)
  std::vector<std::uint32_t> place_names;  // the tables of place names, likewise
  // The tables of the items' names, by proto::ItemKind, likewise (K465); a kind the layout does not name has none. A
  // kind among `leads` is one: a release build refuses it. None of them can turn the text off: a table that is not in
  // the form is left out alone.
  std::array<std::vector<std::uint32_t>, proto::kItemKinds> item_names;
  std::array<bool, proto::kItemKinds> item_leads{};
  LayoutStatus status = LayoutStatus::Lead;
};

// Which of the places of the player's sheet's gear (class.player_data's array) is what (K351, 5): each hand's slots in
// their order, of which left_slot and right_slot say the one in use; the arrows and bolts; the head, the chest, the arms
// and the legs; and the talismans. A layout without it gives no gear. `bare`: the numbers that the game keeps where
// nothing is held or worn (a fist, a bare head and so on): items to the game, and nothing to EldenNet.
struct GearPlaces {
  std::vector<std::uint32_t> left, right, ammo, armour, talismans;
  std::vector<std::uint32_t> bare;
};

// The way to the game's param tables (package 50; Engine's K351), all of it the build's: a list that stands in the store
// itself, a word an entry; from that word a pointer at each of `hops` in turn, the last of them the table's block; and
// in the block the row references, from `refs_off` on (their step is class.param_row's).
struct ParamList {
  std::uint32_t off = 0, step = 0, len = 0;
  std::vector<std::uint32_t> hops;
  std::uint32_t refs_off = 0;
  LayoutStatus status = LayoutStatus::Lead;
};
inline constexpr std::uint32_t kMaxHops = 4;

// How a character's handle leads to its body (round 49). The characters' manager keeps sets of slots, each slot with a
// body's address first. A handle's lower half holds the set's number (kHandleSetBits of them above kHandleSlotBits) and
// the slot; its upper half the block. The sets from `first` on have a record each, `record_step` apart from `records`;
// those below it are places with a block of their own, `block_step` apart from `blocks`, by the same record. The set
// after the last of them, the open field's, has no slot by number: there the manager holds pairs of a handle and its
// body's address, 16 bytes each, in the handles' order from `pairs` on, as many as the word at `pairs_len` says.
struct ChrSets {
  std::uint32_t records = 0, record_step = 0, first = 0, count = 0;
  std::uint32_t blocks = 0, block_step = 0;
  std::uint32_t number = 0, block = 0, slots_len = 0, slots = 0;  // in a set's record: all below kMaxSetRecord
  std::uint32_t slot_step = 0;
  std::uint32_t pairs = 0, pairs_len = 0, most = 0;  // `most`: no set of the game's has more slots, or pairs
  std::uint32_t summoned = 0;                        // the number of the set that holds the player's summoned
  // The types (character.chr_type) that a body has while it invades, when the near list leaves it out (round 72).
  std::vector<std::uint8_t> invaders;
  LayoutStatus status = LayoutStatus::Lead;
};
// The bodies whose joints the reader can tell (round 55), by the number of their model, for the words over somebody's
// head. A body's joints stand in one table, a row of `row_size` bytes each; every body has rows, and a build, of its
// own. So a row here says which joints are the neck and the head, and what holds for whoever wears that body, in
// metres: the neck's length from joint to joint, how high over the feet and how far aside the head can be, and how far
// over its joint the head ends. What a look finds outside of them is no head (ErBackend::head_joint).
//
// The game holds more than one such table. The common body's is read in the world's axes; for two that were met in
// round 60 another one was found, in the body's own axes, with a count of its own: `own_axes` says it is that one.
//
// `rods` are the outline of such a body, where it is known: a rod with round ends from one joint to another, and on
// past the second, with the lengths it can have from joint to joint. All of them hold, or there is no outline.
struct JointRod {
  std::uint32_t from = 0, to = 0;
  float radius_m = 0, past_m = 0, least_m = 0, most_m = 0;
};
struct JointBody {
  std::int64_t model = 0;
  std::uint32_t neck = 0, head = 0;
  bool own_axes = false;
  float neck_from_m = 0, neck_to_m = 0, low_m = 0, high_m = 0, aside_m = 0, crown_m = 0;
  std::vector<JointRod> rods;
  LayoutStatus status = LayoutStatus::Lead;
};
struct JointsLayout {
  std::uint32_t row_size = 0;
  std::vector<JointBody> bodies;  // by model, each once

  [[nodiscard]] const JointBody* of(std::int64_t model) const noexcept;
};
inline constexpr std::uint32_t kMaxJointBodies = 64;

inline constexpr std::uint32_t kHandleSlotBits = 20, kHandleSetBits = 8, kMaxSetRecord = 0x40, kMaxInvaderTypes = 4;

struct DlrfLayout {
  std::uint32_t name_ptr_off = 0;
  LayoutStatus status = LayoutStatus::Lead;
};

// Ids only, never text: known ids the text and params self-tests look up (ARCH §6.7).
struct SelfTestIds {
  std::vector<std::uint32_t> npc_name_ids;
  std::vector<std::uint32_t> place_name_ids;
  std::vector<std::uint32_t> npc_param_ids;
  std::vector<std::uint32_t> npc_heights;  // an NpcParam row, then its height in whole centimetres, and so on
};

// ---- The build's table: where each of Lodestar's ids lies in this build (schema 2; proposal 0005 §5 to §7) ----

// How an id's value was found (proposal 0005 §6.1). A recipe finds one kind of thing: an accessor, an instance's class
// and an invariant find a static; a class recipe a class; a table recipe a table; a relation a function or a static.
enum class Recipe : std::uint8_t { Accessor, Class, InstanceClass, Table, Relation, Invariant };
[[nodiscard]] const char* to_string(Recipe r) noexcept;  // "accessor", "class", "instance_class", ...

// The checks an id passed in the reviewed round (proposal 0005 §7.1).
enum class ItemCheck : std::uint8_t { Placement, Agree, Witness, Digest, Class, SelfTest, SecondSource, Verdict };
[[nodiscard]] const char* to_string(ItemCheck c) noexcept;  // "placement", "agree", "witness", ...

// What a function does with what it is handed, as our own tool judged it (proposal 0005 §7.2). Unknown means no call.
enum class Verdict : std::uint8_t { Adds, Removes, Reads, Unknown };
[[nodiscard]] const char* to_string(Verdict v) noexcept;  // "adds", "removes", "reads", "unknown"

inline constexpr std::size_t kMaxWitnesses = 8;
inline constexpr std::size_t kMaxVtables = 64;
inline constexpr std::size_t kDigestHexDigits = 32;         // a 128-bit digest, as lower-case hex
inline constexpr std::uint32_t kMaxFunctionLength = 1u << 20;

// One id in one build: numbers, our labels and fixed words only, never a byte of the game.
struct ItemEntry {
  std::string label;  // the catalogue's
  std::uint32_t id = 0;
  IdKind kind = IdKind::Static;
  std::uint32_t rva = 0;                 // a static, a function, a table: its offset from the start of the image
  std::uint32_t length = 0;              // a function's length in bytes
  std::uint32_t stride = 0;              // a table's entry size
  std::uint32_t count = 0;               // a table's entries
  std::vector<std::uint32_t> vtables;    // a class: the offsets of its tables of methods, ascending
  std::vector<Recipe> found_by;          // the recipes that gave this value, independently
  std::vector<std::uint32_t> witnesses;  // places in the code that use it, re-checked at every start
  std::string digest;                    // a function: the digest of its code as reviewed; empty for none
  std::optional<Verdict> verdict;        // a function: what it does
  std::vector<ItemCheck> checks;
  LayoutStatus status = LayoutStatus::Lead;

  [[nodiscard]] bool passed(ItemCheck c) const noexcept;
};

// Where a build's table came from (proposal 0005 §5): the tool, the round and the leads, never a path or a name of
// anyone's. The reviewed record is the layout's probe_record.
struct TableProvenance {
  std::string tool;         // the tool's version label
  std::string tool_sha256;  // 64 lower-case hex digits
  std::string round;        // the round's label of ours: "r0c", "l3"
  std::string date;         // YYYY-MM-DD
  std::vector<std::string> leads;
};

inline constexpr std::uint32_t kMaxCopySize = 0x4000;  // ARCH §6.3, and GuardedReader's cap on one copy (§6.5)

class Layout;

// What the read groups need of a layout: the caller's list, so that this file names nothing of the game.
struct FieldNeed {
  std::string_view cls;
  std::string_view field;
  FieldType type = FieldType::U8;
};
struct EnumNeed {
  std::string_view table;
  std::span<const std::string_view> names;  // the snapshot enum's names the table may map to
};
struct LayoutNeeds {
  std::span<const FieldNeed> fields;
  std::span<const EnumNeed> enums;
  std::span<const std::string_view> params;
  bool task = true;  // the [task] table is required
  // The catalogue the table's items must agree with (label, number and kind; no retired id). A file with items is
  // refused without it.
  const Catalogue* ids = nullptr;
};

enum class LayoutMode : std::uint8_t { Release, Dev };

// Reads a layout for the build the gate matched. `file` names the file in the errors.
[[nodiscard]] proto::Expected<Layout, SchemaErrors> load_layout(const BuildProfile& profile, std::string_view text,
                                                                const LayoutNeeds& needs, LayoutMode mode,
                                                                std::string_view file = "layout.toml");

// The checks load_layout makes, on a layout written for the build `entry` describes, without the gate: what
// `eldennet-engine lint --gal` runs over gal/ off game. No Layout is made (R7 keeps that to load_layout and the gate's
// BuildProfile). Empty when the file passes.
[[nodiscard]] SchemaErrors check_layout(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs,
                                        LayoutMode mode, std::string_view file = "layout.toml");

// What a layout that passes is still worth a word on, for the same off-game lint: each note a line of its own,
// named by the file. So far: a bits table that no field names. Empty when the file does not pass (its errors are
// check_layout's to tell) or has nothing to note. No Layout is made here either.
[[nodiscard]] std::vector<std::string> note_layout(const BuildEntry& entry, std::string_view text,
                                                   const LayoutNeeds& needs, LayoutMode mode,
                                                   std::string_view file = "layout.toml");

// How far a layout that passes carries one read group (ARCH §6.8's ladder rests on them): the fields it needs, by name.
// The items are not counted: one the table doesn't hold is looked for at the start.
struct GroupNeeds {
  proto::Group group{};
  std::size_t confirmed = 0;
  std::vector<std::string> leads, missing;  // the fields that are still leads, and those the layout lacks
  std::vector<std::string> without;         // those it lacks and the group runs without
  std::vector<std::string> release;         // of the optional ones, those a release must have and has not confirmed
  std::string rest;                         // what else keeps it from running: an enum table, a size, a whole class
  // Whether the group could run on this layout: in a release no lead counts.
  [[nodiscard]] bool runs(LayoutMode mode) const noexcept {
    return missing.empty() && rest.empty() && (mode == LayoutMode::Dev || (leads.empty() && release.empty()));
  }
};
[[nodiscard]] std::string describe(const GroupNeeds& n);
// Each read group's, in the groups' order; none for a file that does not pass. For the same lint; no Layout is made.
[[nodiscard]] std::vector<GroupNeeds> group_needs(const BuildEntry& entry, std::string_view text,
                                                  const LayoutNeeds& needs, LayoutMode mode,
                                                  std::string_view file = "layout.toml");

class Layout {
 public:
  [[nodiscard]] const std::string& build() const noexcept { return build_; }
  [[nodiscard]] proto::BuildKey build_key() const noexcept { return build_key_; }
  [[nodiscard]] const std::string& derived_from() const noexcept { return derived_from_; }
  [[nodiscard]] const std::string& probe_record() const noexcept { return probe_record_; }
  [[nodiscard]] const std::optional<TaskLayout>& task() const noexcept { return task_; }
  [[nodiscard]] const std::vector<ClassLayout>& classes() const noexcept { return classes_; }
  [[nodiscard]] const std::vector<EnumTable>& enums() const noexcept { return enums_; }
  [[nodiscard]] const std::vector<ParamLayout>& params() const noexcept { return params_; }
  [[nodiscard]] const std::optional<FmgLayout>& fmg() const noexcept { return fmg_; }
  [[nodiscard]] const std::optional<GearPlaces>& gear() const noexcept { return gear_; }
  [[nodiscard]] const std::optional<ChrSets>& chr_sets() const noexcept { return chr_sets_; }
  [[nodiscard]] const std::optional<JointsLayout>& joints() const noexcept { return joints_; }
  [[nodiscard]] const std::optional<ParamList>& param_list() const noexcept { return param_list_; }
  [[nodiscard]] const std::optional<PlaceRowsLayout>& place_rows() const noexcept { return place_rows_; }
  [[nodiscard]] const std::optional<TalkWordsLayout>& talk_words() const noexcept { return talk_words_; }
  [[nodiscard]] const std::optional<WaresLayout>& wares() const noexcept { return wares_; }
  [[nodiscard]] const std::optional<DlrfLayout>& dlrf() const noexcept { return dlrf_; }
  [[nodiscard]] const SelfTestIds& selftest() const noexcept { return selftest_; }
  // Schema 2: the build's table and where it came from. A schema 1 file has neither.
  [[nodiscard]] std::uint32_t schema() const noexcept { return schema_; }
  [[nodiscard]] const std::vector<ItemEntry>& items() const noexcept { return items_; }
  [[nodiscard]] const std::optional<TableProvenance>& provenance() const noexcept { return provenance_; }
  [[nodiscard]] const ItemEntry* find_item(std::string_view label) const noexcept;
  [[nodiscard]] const ItemEntry* find_item(std::uint32_t id) const noexcept;

  [[nodiscard]] const ClassLayout* find_class(std::string_view name) const noexcept;
  [[nodiscard]] const EnumTable* find_enum(std::string_view name) const noexcept;
  [[nodiscard]] const std::vector<BitsTable>& bits() const noexcept { return bits_; }
  [[nodiscard]] const BitsTable* find_bits(std::string_view name) const noexcept;
  // The bits tables no field of the file names: not an error, and worth a note from a lint.
  [[nodiscard]] std::vector<std::string_view> unused_bits() const;
  [[nodiscard]] const ParamLayout* find_param(std::string_view name) const noexcept;
  // Whether any entry is still a lead (a dev build shows a banner then).
  [[nodiscard]] bool has_leads() const noexcept;
  // The largest copy size or stride of any class or row: the scratch buffers' size (ARCH §6.5).
  [[nodiscard]] std::uint32_t max_copy_size() const noexcept;

 private:
  Layout() = default;
  // The one reader, for the build whose key and index are given: load_layout's (from the gate's profile) and
  // check_layout's (from builds.toml's entry, keeping no Layout).
  static proto::Expected<Layout, SchemaErrors> read(const BuildEntry& entry, proto::BuildKey build_key,
                                                    std::string_view text, const LayoutNeeds& needs, LayoutMode mode,
                                                    std::string_view file);
  friend proto::Expected<Layout, SchemaErrors> load_layout(const BuildProfile& profile, std::string_view text,
                                                           const LayoutNeeds& needs, LayoutMode mode,
                                                           std::string_view file);
  friend SchemaErrors check_layout(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs,
                                   LayoutMode mode, std::string_view file);
  friend std::vector<std::string> note_layout(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs,
                                              LayoutMode mode, std::string_view file);
  friend std::vector<GroupNeeds> group_needs(const BuildEntry& entry, std::string_view text, const LayoutNeeds& needs,
                                             LayoutMode mode, std::string_view file);

  std::string build_;
  proto::BuildKey build_key_;
  std::string derived_from_;
  std::string probe_record_;
  std::optional<TaskLayout> task_;
  std::vector<ClassLayout> classes_;
  std::vector<EnumTable> enums_;
  std::vector<BitsTable> bits_;
  std::vector<ParamLayout> params_;
  std::optional<FmgLayout> fmg_;
  std::optional<GearPlaces> gear_;
  std::optional<ChrSets> chr_sets_;
  std::optional<JointsLayout> joints_;
  std::optional<ParamList> param_list_;
  std::optional<PlaceRowsLayout> place_rows_;
  std::optional<TalkWordsLayout> talk_words_;
  std::optional<WaresLayout> wares_;
  std::optional<DlrfLayout> dlrf_;
  SelfTestIds selftest_;
  std::uint32_t schema_ = 1;
  std::vector<ItemEntry> items_;
  std::optional<TableProvenance> provenance_;
};

}  // namespace en::gal
