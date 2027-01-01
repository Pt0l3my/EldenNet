#pragma once
// A focused job's readings through the build's table (a job file's [seek] fields; Engine's K303 and WHY§614: a held
// reading is confirmed only once EldenNet's own reader reads it through the table). Until now each confirmation was a
// change of the program; here the job file names fields of the contract by their own labels, and ErBackend::layout_look
// reads each as the snapshot would: the item's static, the pointers the layout names, the object's copy at the
// layout's size with its class's check, and the field out of that copy. Nothing here knows an offset.
// - A field is a number, a bit, a fraction or a pointer. Text has no way through here: a job file that names a text is
//   refused, and so is a reading whose bytes would touch the character's name (the layout says where that lies).
// - A pointer is told as there or not, an address never. One alone, window.kind, is told by its place in the game's own
//   image, counted from the image's start: that says of which class the window is, without the class's name. A handle is told by whom it names: no one, the main player,
//   a character near by the number of its kind, or another. The main player's handle is written nowhere.
// - LayoutWatch keeps what was read as stands: a value from one look to another, by the marks passed.
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/gal/roles.hpp"

namespace en::gal {

// One field asked for: of a class that stands in an array, the element's place.
struct LayoutAsk {
  roles::Fld field = roles::Fld::SaveSlot;
  std::uint32_t element = 0;
  friend bool operator==(const LayoutAsk&, const LayoutAsk&) = default;
};

// What code says of a field, whatever a file asks.
struct LayoutRule {
  std::uint32_t elements = 0;  // elements that may be asked; 1: the class stands alone; 0: not to be read this way
  bool needs_word = false;     // of the character's own sheet or save: the owner's word (K315)
};
[[nodiscard]] LayoutRule layout_rule(roles::Fld field) noexcept;
// "class.field", or "class.field[2]" where the class stands in an array: nothing where it is no field of the contract
// or none that may be read this way. And the label of an ask.
[[nodiscard]] std::optional<LayoutAsk> layout_ask(std::string_view label) noexcept;
[[nodiscard]] std::string label(const LayoutAsk& ask);

struct LayoutValue {
  enum State : std::uint8_t {
    kUnbound = 0,  // the build's table does not place it, or its bytes would touch the character's name
    kAway = 1,     // nothing stands behind a word on the way: the title, a menu that is not up
    kFailed = 2,   // a copy was refused, or an object was of another class
    kRead = 3,
  };
  enum What : std::uint8_t {
    kNumber = 0,    // the value, a signed one widened to 64 bits; a fraction as its 32 bits
    kThere = 1,     // a pointer: 1 where it holds an address, 0 for none
    kNoOne = 2,     // a handle: nothing, or all ones (the value: 0, or 1 for all ones)
    kSelf = 3,      // a handle: the main player's
    kNear = 4,      // a handle: a character near, the value the number of its kind
    kAnother = 5,   // a handle: another's, not told
    kFraction = 6,
    kInImage = 7,   // window.kind alone: the place in the game's image that the pointer leads to, from its start
  };
  std::uint8_t state = kUnbound;
  std::uint8_t what = kNumber;
  std::uint64_t value = 0;
  friend bool operator==(const LayoutValue&, const LayoutValue&) = default;
};

// A character near, as the world's last looks told it: for a handle's answer.
struct LayoutNear {
  std::uint64_t handle = 0;
  std::uint32_t kind = 0;
};

// A character near, for the tally of whom felled_by names (a job that asks character.felled_by): the handle keys the
// tally and is written nowhere.
struct LayoutFelled {
  std::uint64_t handle = 0;
  std::uint32_t kind = 0, entity = 0;
  bool dead = false;
  std::uint8_t who = LayoutValue::kNoOne;  // kNoOne, kSelf, kNear or kAnother
  std::uint32_t who_kind = 0;              // kNear: the number of its kind
};

// The animations in which a character rests in a pose (sits, lies or leans): round 48's tapes, on soldiers, a sellsword
// and beasts. Not sleep: that is not told apart yet.
[[nodiscard]] constexpr bool rests_in_a_pose(std::int64_t animation) noexcept {
  return animation >= 700 && animation <= 799;
}

// A character near, for the tally of round 48's two leads and round 51's (a job that asks animation.number,
// vitals.noticed or character.switched_on): the handle keys the tally and is written nowhere. Nothing: not read.
struct LayoutNearLead {
  std::uint64_t handle = 0;
  std::uint32_t kind = 0, entity = 0;
  bool dead = false;
  std::optional<std::int64_t> animation, noticed;
  std::optional<bool> switched_on = std::nullopt;
};

// A character by its handle, near or not (the build's [chr_sets]; Engine's K767 and K771), as a job with
// [seek] bodies = true asks for it ten times a second: the holders of the great foes' bars, the talk's speaker, those on
// the set of the summoned, and whoever in the slots of the fight's place is called to a fight. The handle keys the tally
// and is written nowhere.
struct BodySeen {
  // kBar: while the bar is up, and from then on by the same handle. kCalledElsewhere: called, and of another block than
  // the fight's place. kSought: of a row that the job names ([seek] bodies_of), or of an invader's
  // type, in whatever set it stands. kLocked: whom the player's lock names, where the job names rows.
  enum How : std::uint8_t {
    kBar = 1, kTalk = 2, kSummoned = 3, kCalled = 4, kCalledElsewhere = 5, kSought = 6, kLocked = 7
  };
  enum State : std::uint8_t {
    kUnread = 0,   // the table places no sets, or a copy was refused
    kNoSet = 1,    // the set its handle names is not there, or is another place's by now
    kEmpty = 2,    // nobody has its slot
    kFound = 3,    // a body that carries that very handle (of one near: at the near list's own address)
    kAnother = 4,  // a body that does not
  };
  static constexpr std::uint32_t kNotRead = 0xFFFF'FFFFu;
  std::uint64_t handle = 0;
  std::uint8_t how = 0, state = kUnread;
  bool near_too = false;  // the near list has it as well
  // kFound: of the body itself. Its health: 0 none, 1 some, 2 all of it, 3 not read.
  std::uint32_t kind = 0, entity = 0, type = kNotRead, team = 0;
  bool dead = false;
  std::uint8_t health = 3;
  std::optional<bool> switched_on = std::nullopt;  // as the table has it, lead or not
  // For the recording alone, which follows whoever the near list leaves out; the tally tells neither. kFound: where
  // the body stands in memory, and how far it is from the player, in metres (negative: not told).
  std::uint64_t at = 0;
  float distance = -1.0f;
};

struct BodiesSeen {
  static constexpr std::size_t kMost = 4 + 16 + 16 + 16 + 1, kNearAsked = 8;
  std::array<BodySeen, kMost> ones{};
  std::size_t n = 0;
  // The eight nearest, each asked for by its handle as well: how many ended in each state, those of a place with a set
  // of its own first, and then those of the open field.
  std::array<std::array<std::uint32_t, 5>, 2> of_near{};
};

// EldenNet's own reader on the game's two stores of tables, through the build's table alone (package 52): how far the
// proof of each has come, which a snapshot makes before its first look-up there, and what refused it.
struct StoreProofs {
  enum State : std::uint8_t {
    kUnplaced = 0,  // the build's table places too little of the store, or its group is off
    kLater = 1,     // not proved yet: the store is not there, or the proof goes on
    kPassed = 2,
    kFailed = 3,
  };
  struct One {
    std::uint8_t state = kUnplaced;
    std::uint8_t miss = 0;    // TextMiss or ParamMiss; of a text that passed: an expansion's table was left out for it
    std::uint32_t table = 0;  // at which table (a text's number in the game's list; a param's place in the layout)
    friend bool operator==(const One&, const One&) = default;
  };
  One text, params;
  friend bool operator==(const StoreProofs&, const StoreProofs&) = default;
};

// A name looked up there by its number, and the number by a kind's row where the layout says which field holds it.
struct StoreName {
  enum State : std::uint8_t {
    kLater = 0,     // not answered yet
    kNoField = 1,   // the build's table does not place the field that holds a kind's name's number
    kNoRow = 2,     // the kind has no row
    kNoNumber = 3,  // the number is nothing or less: it has no name
    kNoText = 4,    // none of the layout's tables of names has a string for it
    kFound = 5,
  };
  std::uint8_t state = kLater;
  std::int32_t number = 0;
  std::uint32_t table = 0;  // kFound: the table's number in the game's list
  std::uint32_t units = 0;  // kFound: the string's length in UTF-16 units; the string itself is let go at once
  friend bool operator==(const StoreName&, const StoreName&) = default;
};

// The gear as EldenNet's own reader finds it by the layout's places: each place's kind and number (0: nothing there),
// and whether it is the slot that its hand uses.
struct GearSeen {
  struct One {
    std::uint8_t place = 0;
    proto::ItemKind kind = proto::ItemKind::Weapon;
    bool held = false;
    std::uint32_t number = 0;
  };
  std::uint64_t sheet = 0;  // where the player's sheet stands; 0: none was read. Told to no report
  std::array<One, 22> ones{};
  std::size_t n = 0;
};

// A list of goods of the player's sheet, as a job's file gives it: where its first entry stands, the step and the
// number of entries; in the sheet itself, or behind the pointer that the sheet holds at `at` (0: in the sheet). An
// entry's first word is the item's number under its kind's four bits, and its second how many.
struct GoodsList {
  static constexpr std::uint32_t kMost = 3072, kKindGoods = 4;
  std::uint32_t off = 0, step = 0, len = 0, at = 0;
  friend bool operator==(const GoodsList&, const GoodsList&) = default;
};
struct GoodsSeen {
  std::uint32_t entry = 0, bits = 0, number = 0, count = 0;
  friend bool operator==(const GoodsSeen&, const GoodsSeen&) = default;
};

// What the player carries, by EldenNet's own reader through the layout's `bag` (ErBackend::bag_look): every row of the
// list in use. Key things have a list of their own, which this is not.
struct BagThing {
  std::uint32_t row = 0;     // its place in the list, from 0
  std::uint32_t handle = 0;  // the row's own number: a lead, the same for as long as the player has the thing
  std::uint32_t thing = 0;   // the thing's number, with its kind in the four highest bits: 0 a weapon, 1 armour, 2 a
                             // talisman, 4 a good, 8 an ash; a weapon's upgrade in its last two digits
  std::uint32_t many = 0;
  bool worn = false;  // worn or in a hand's slot, by the handles of the gear's places
  friend bool operator==(const BagThing&, const BagThing&) = default;
};
struct BagSeen {
  static constexpr std::uint32_t kMost = 4096;  // (the list has room for 2,688)
  std::uint64_t at = 0;                         // where the list stands; told to no report
  std::uint32_t rooms = 0, step = 0;            // the rows it has room for, and the bytes of one
  std::vector<BagThing> things;
  std::uint32_t used = 0;  // as the game counts them
  bool whole = false;      // the things are as many as that, before the rows were read and after
  bool worn_known = false;
};

// Where the player stands, by EldenNet's own reader (place_rows.hpp), as a round's look finds it.
struct PlaceSeen {
  enum State : std::uint8_t {
    kUnplaced = 0,  // the build's table does not place the two tables of places, or a group it needs is off
    kLater = 1,     // the tables are not proved yet
    kNowhere = 2,   // no player, or no place in a map
    kNone = 3,      // no found place within reach
    kFound = 4,
  };
  std::uint8_t state = kUnplaced;
  bool grace = false;               // kFound: a grace's name, not a point's
  StoreName name;                   // kFound: by the number, the table and the length of its text; never the text
  std::uint32_t decimetres = 0;     // kFound: how far off
  std::int32_t area = 0;            // kNone and kFound: the area's name's number at the nearest grace; 0: none
  std::uint32_t area_decimetres = 0;
};

namespace lodestar {

// What StoresWatch tells (the report's `store_reads`). `proofs`: 6 numbers, the text's state, miss and table and the
// params'. `names`: 7 numbers each: 1 a kind that stood near, 2 a foe's bar, 3 an item; the kind (an item's: 0 goods, 1 a
// weapon, 2 armour, 3 a talisman, 4 an ash); the answer (StoreName::State); the name's number; the table; the string's
// length; and the ticks that it took.
struct StoresFound {
  std::uint32_t ticks = 0;
  std::vector<std::uint32_t> proofs, names;
  std::uint32_t names_more = 0;  // names asked beyond the watch's room
  // Where the player stood, 13 numbers a stand, a new one at each press and each change: milliseconds of its first and
  // its last look since the watch's first; the presses passed; its looks; PlaceSeen::State; 1 a point of the map, 2 a
  // grace, 0 none; the name's number; how that was answered (StoreName::State), its table and its text's length; how
  // far off it was at the first look, in decimetres; the area's name's number at the nearest grace, lit or not; and how
  // far off that was.
  std::vector<std::uint32_t> places;
  std::uint32_t places_more = 0;  // stands beyond the watch's room
  // The gear at each press and at each change, 5 numbers a place: the presses passed, the place, the kind, 1 the slot in
  // use, and the item's own number (0: nothing there). And the goods of the job's list, 5 numbers an entry: the presses
  // passed, the entry, its kind's bits, the item's number and how many; whole at the first look, and at each press the
  // entries that are not as they were (three times 0: nothing there any more). What is no goods is counted alone, in
  // the 3 numbers of `goods_entries`: the entries the last look found in use, the goods among them, the last one's own.
  std::vector<std::uint32_t> gear, goods;
  std::array<std::uint32_t, 3> goods_entries{};
  std::uint32_t gear_looks = 0, goods_looks = 0, items_more = 0;  // looks that read them; rows beyond the watch's room
};

// The names a job's round asks EldenNet's own reader for. The reading thread's, but for found().
class StoresWatch {
 public:
  static constexpr std::size_t kMaxNames = 640, kMaxPlaces = 512, kMaxGearRows = 22 * 40, kMaxGoodsRows = 512 * 16;
  static constexpr std::uint64_t kEveryUs = 50'000, kPlaceEveryUs = 500'000;
  struct Ask {
    std::size_t row = 0;
    bool bar = false, item = false;
    std::uint32_t kind = 0;   // of an item: its proto::ItemKind
    std::int32_t number = 0;  // of a bar, or an item's own
  };
  void want_kind(std::uint32_t kind) noexcept;
  void want_bar(std::int32_t number, std::uint32_t kind) noexcept;
  void want_item(proto::ItemKind kind, std::uint32_t number) noexcept;
  // What a look read of the gear: kept where it differs from the last one kept or a press has passed since, and the
  // numbers in it wanted by name.
  void gear(std::uint32_t presses, const GearSeen& seen);
  // And of the job's list of goods, by entry: the first look whole, then at each press what is not as it was when last
  // kept. Answers whether an entry holds fewer of its item than at the look before, or none.
  bool goods(std::uint32_t presses, std::span<const GoodsSeen> seen);
  // Whether a tick is due: while a store's proof goes on, or a name waits for one that has passed.
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;
  // The next name to look up, once the stores it needs are proved; nothing where none waits.
  [[nodiscard]] std::optional<Ask> next() const noexcept;
  void ticked(std::uint64_t now_us, const StoreProofs& proofs) noexcept;
  void answer(std::size_t row, const StoreName& name) noexcept;
  // The look for the player's place: due at each press and twice a second; and what one found.
  [[nodiscard]] bool place_due(std::uint64_t now_us, std::uint32_t presses) const noexcept;
  void place(std::uint64_t now_us, std::uint32_t presses, const PlaceSeen& seen) noexcept;
  [[nodiscard]] StoresFound found() const;

 private:
  struct Row {
    bool bar = false;
    std::uint32_t kind = 0;
    StoreName name;
    std::uint32_t ticks = 0;
    bool item = false;
  };
  void want(const Row& row) noexcept;
  struct Stand {
    std::uint32_t from_ms = 0, to_ms = 0, presses = 0, looks = 0;
    PlaceSeen seen;  // as at its first look, but for the name's answer
  };
  std::array<Row, kMaxNames> rows_{};
  std::array<Stand, kMaxPlaces> places_{};
  std::size_t places_n_ = 0;
  std::uint32_t places_more_ = 0, place_presses_ = 0;
  std::uint64_t place_began_us_ = 0, place_due_us_ = 0;
  std::vector<std::uint32_t> gear_, goods_;
  std::vector<GoodsSeen> goods_last_, goods_kept_;  // the goods of the last look, and of the last one that was kept
  std::array<std::uint32_t, 3> goods_entries_{};
  GearSeen gear_last_;
  std::uint32_t gear_presses_ = 0, goods_presses_ = 0, gear_looks_ = 0, goods_looks_ = 0, items_more_ = 0;
  std::size_t n_ = 0;
  std::uint32_t more_ = 0, ticks_ = 0;
  std::uint64_t due_us_ = 0;
  StoreProofs proofs_{{StoreProofs::kLater, 0, 0}, {StoreProofs::kLater, 0, 0}};
  mutable std::mutex mutex_;
};

// What the watch tells (the report's `layout_reads`). `rows`: 9 numbers a field asked, in the job's order: its number
// in the contract (roles::Fld), the element, its state at the last look, the looks that read it, that found nothing,
// that failed and that the table does not place it, its changes (to another value than the last one read, or from
// nothing to the first), and the stands beyond its share. `stands`: 9 numbers each: the field's row, the marks passed
// when it began, milliseconds of its first and its last look since the watch's first, its looks, its state, what the
// value is (LayoutValue::What; 0 where it was not read), and the value's low and high halves. `felled`: 9 numbers a
// state of a character near: which character (from 1, in the order they were met), the number of its kind, its
// entity's, its dead bit, whom its felled_by names (LayoutValue::What), that one's kind where it is near, the looks,
// and milliseconds of the first and the last of them. `felled_more`: readings that found no row. `leads`: 10 numbers
// a state of a character near: which character (from 1, a count of its own), the number of its kind, its entity's,
// its dead bit, the number of its animation while it rests in a pose (0: it does not; all ones: not read), how far it
// has noticed the player (all ones: not read), 1 where the game has it switched on (0: it has not; all ones: not
// read), the looks, and milliseconds of the first and the last of them. `leads_more`: readings that found no row.
// `bodies`: 14 numbers a state of a character asked for by its handle: which character (from 1, a count of its own),
// how it came to be asked for (BodySeen::How), the state, 1 where the near list has it too, its kind, its entity's
// number, its type and its team (all ones: not read), its dead bit, its health, whether it is switched on (as in
// `leads`), the looks, and milliseconds of the first and the last of them. `bodies_near`: BodiesSeen::of_near, summed
// over the looks. `bodies_odd`: slots of a fight's place whose body did not carry the slot's own handle. `bodies_sets`: by
// character, as `bodies` counts them, the number of the set that its handle names.
struct LayoutFound {
  std::uint32_t looks = 0;
  std::vector<std::uint32_t> looks_by;
  std::vector<std::uint32_t> rows, stands, felled, leads;
  std::uint32_t felled_looks = 0, felled_more = 0, leads_looks = 0, leads_more = 0;
  std::vector<std::uint32_t> bodies, bodies_near;
  std::uint32_t bodies_looks = 0, bodies_more = 0, bodies_odd = 0;
  std::vector<std::uint32_t> bodies_sets;
  std::uint64_t bodies_most_us = 0;  // the longest of its looks
  std::uint64_t took_us = 0, most_us = 0;
};

class LayoutWatch {
 public:
  static constexpr std::size_t kMaxFields = 64, kStandsEach = 512, kMaxStands = 8192, kMaxFelled = 1024,
                               kMaxLeads = 4096, kMaxBodies = 2048, kBodyColumns = 14;
  static constexpr std::uint32_t kSpans = 16;
  static constexpr std::uint64_t kEveryUs = 50'000;
  // kMaxFields at most; and by the mark that ends a span (0: the first), how long after it a change still counts for
  // that span too, in milliseconds.
  // `bodies`: the job asks for characters by their handles.
  explicit LayoutWatch(std::vector<LayoutAsk> asks, const std::array<std::uint32_t, kSpans>& late_ms = {},
                       bool bodies = false);
  ~LayoutWatch();
  LayoutWatch(const LayoutWatch&) = delete;
  LayoutWatch& operator=(const LayoutWatch&) = delete;

  void mark() noexcept;  // the next span begins; any thread
  [[nodiscard]] std::span<const LayoutAsk> asks() const noexcept;
  [[nodiscard]] bool due(std::uint64_t now_us) const noexcept;  // the reading thread's
  // One look's answers, as many as were asked. The reading thread's; it allocates nothing.
  void look(std::uint64_t now_us, std::span<const LayoutValue> values, std::uint64_t took_us) noexcept;
  // Whether the job asks character.felled_by: then felled() takes each frame's characters near. The reading thread's.
  [[nodiscard]] bool wants_felled() const noexcept;
  void felled(std::uint64_t now_us, std::span<const LayoutFelled> ones) noexcept;
  // Likewise whether the job asks animation.number, vitals.noticed or character.switched_on, and each frame's
  // characters near.
  [[nodiscard]] bool wants_leads() const noexcept;
  void leads(std::uint64_t now_us, std::span<const LayoutNearLead> ones) noexcept;
  // Likewise whether the job asks for characters by their handles, and each frame's look for them; `odd`: the reader's
  // count of slots passed over, since the run's start.
  [[nodiscard]] bool wants_bodies() const noexcept;
  void bodies(std::uint64_t now_us, const BodiesSeen& seen, std::uint64_t odd, std::uint64_t took_us) noexcept;
  // The spans in which a field changed, a bit each: another value than the last one read, or the first one where
  // nothing had stood before. A field's first value otherwise is no change.
  [[nodiscard]] std::uint32_t moved(std::size_t field) const noexcept;
  [[nodiscard]] LayoutFound found() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace lodestar
}  // namespace en::gal
