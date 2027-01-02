#pragma once
// What the game task reads, as plain data (ARCH §7.1, DESIGN §5.2): the WorldSnapshot it builds every 250 ms of game
// time and the parts it is made of, with the read groups' health (ARCH §6.7) and the capabilities discovery found
// (ARCH §6.8). Every field is fixed-capacity and heap-free, so the task fills a preallocated snapshot on the game
// thread (R6) and the core copies it out of the slot (C1); the whole snapshot is trivially copyable.
//
// The types are our own, and so are the enums' names: the raw values the game holds reach them only through the
// layout's enum tables (ARCH §6.3), and an enum's Unknown means "not read". Each type has a JSON form (to_json and
// from_json, below; game_json.cpp) for recordings and replays (ARCH §7.5).
#include <array>
#include <bitset>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>

#include <nlohmann/json.hpp>

#include "en/proto/fixed.hpp"

namespace en::proto {

// ---- Identities ----

// A character's handle (the game's packed field-instance handle, read as 64 bits): what crosses the boundary in place
// of a pointer (DESIGN §2.3). It names a character only while that character is in the snapshot.
struct ChrHandle {
  std::uint64_t raw = 0;

  friend constexpr auto operator<=>(const ChrHandle&, const ChrHandle&) = default;
};

// A map block, mAA_BB_CC_DD, packed by us as 0xAABBCCDD: the area in the top byte, then the block, the region and the
// index.
struct BlockId {
  std::uint32_t packed = 0;

  [[nodiscard]] static constexpr BlockId of(std::uint8_t area, std::uint8_t block, std::uint8_t region,
                                            std::uint8_t index) noexcept {
    return BlockId{(std::uint32_t{area} << 24) | (std::uint32_t{block} << 16) | (std::uint32_t{region} << 8) |
                   std::uint32_t{index}};
  }
  [[nodiscard]] constexpr std::uint8_t area() const noexcept { return static_cast<std::uint8_t>(packed >> 24); }
  [[nodiscard]] constexpr std::uint8_t block() const noexcept { return static_cast<std::uint8_t>(packed >> 16); }
  [[nodiscard]] constexpr std::uint8_t region() const noexcept { return static_cast<std::uint8_t>(packed >> 8); }
  [[nodiscard]] constexpr std::uint8_t index() const noexcept { return static_cast<std::uint8_t>(packed); }

  friend constexpr auto operator<=>(const BlockId&, const BlockId&) = default;
};

// A build's place in builds.toml (ARCH §6.3): the index of its [[build]] entry.
struct BuildKey {
  std::uint16_t index = 0;

  friend constexpr auto operator<=>(const BuildKey&, const BuildKey&) = default;
};

// A key of regions.toml (NPC §9.5), such as "limgrave": lower-case ASCII letters, digits and '_', at most 32 bytes.
// The game knows no regions: the core finds the key from the block and the place (regions.toml maps both), so the
// task leaves it empty.
using RegionKey = FixedString<32>;

// ---- Enums: our own names; the layout maps the game's raw values to them (ARCH §6.3) ----

enum class MultiplayRole : std::uint8_t { Unknown, Host, Cooperator, Invader, Other };
enum class LobbyState : std::uint8_t { Unknown, None, Hosting, Joined, Other };
enum class Screen : std::uint8_t { Unknown, InGame, Loading, Title };
enum class HudState : std::uint8_t { Unknown, HideAll, ShowAll, PopupMenu, Default };
enum class BodyType : std::uint8_t { Unknown, A, B };
// How the weapons are held: one in each hand, or the right or the left hand's in both.
enum class Hold : std::uint8_t { Unknown, OneEach, RightInBoth, LeftInBoth };

// DESIGN §9.9's seven statuses, and their flag set (bit i is the status of value i). Empty until S8 verifies them.
enum class Status : std::uint8_t { Frostbite, Poison, ScarletRot, Sleep, Hemorrhage, Madness, DeathBlight };
inline constexpr std::size_t kStatusCount = 7;
enum class StatusSet : std::uint8_t { None = 0 };
template <>
struct FlagSetTraits<StatusSet> {
  static constexpr StatusSet all = static_cast<StatusSet>((1u << kStatusCount) - 1);
};
[[nodiscard]] constexpr StatusSet bit_of(Status s) noexcept {
  return static_cast<StatusSet>(1u << static_cast<unsigned>(s));
}

// The params the task reads rows of (ARCH §6.1, §6.9).
enum class ParamKind : std::uint8_t { NpcParam, BonfireWarpParam, WorldMapPlaceNameParam, SpEffectParam };

// ---- Read groups and their health (ARCH §6.7, DESIGN §4.3) ----

// The eleven breaker groups. Session, world and player are structural: one that fails or trips takes the ladder to L1.
enum class Group : std::uint8_t { Session, World, Combat, Player, Flags, Text, Ui, Place, Camera, Params, Status };
inline constexpr std::size_t kGroupCount = 11;
[[nodiscard]] constexpr bool structural(Group g) noexcept {
  return g == Group::Session || g == Group::World || g == Group::Player;
}

enum class GroupSet : std::uint16_t { None = 0 };
template <>
struct FlagSetTraits<GroupSet> {
  static constexpr GroupSet all = static_cast<GroupSet>((1u << kGroupCount) - 1);
};
[[nodiscard]] constexpr GroupSet bit_of(Group g) noexcept {
  return static_cast<GroupSet>(1u << static_cast<unsigned>(g));
}

// Untested until phase A has run; Ok once it passed; Tripped when a self-test failed or the breaker tripped (3 hard
// faults in 60 s), which is for the session.
enum class GroupState : std::uint8_t { Untested, Ok, Tripped };

struct GroupHealth {
  GroupState state = GroupState::Untested;
  bool phase_b = false;     // phase B has passed in this playthrough (its first in-world snapshots)
  std::uint8_t faults = 0;  // hard faults this tick, saturating at 255

  friend constexpr bool operator==(const GroupHealth&, const GroupHealth&) = default;
};

struct ReadHealth {
  std::array<GroupHealth, kGroupCount> groups{};  // by Group's value
  std::uint32_t task_us_last = 0;                 // the last task invocation's time, µs
  std::uint32_t task_us_p99 = 0;                  // the 99th percentile of the C13 histogram, µs
  // Whether this build has a place for last_hit_by. Where it has none, an empty last_hit_by is "not known", never "no
  // one" (Engine's K355).
  bool strikers_known = true;
  // Whether the player's own last_hit_by was read in this snapshot, from the game's talk record (Engine's K401): a
  // build may have that and no place for the others'. It says who struck last and never when. False until it is read.
  bool player_striker_known = false;

  [[nodiscard]] constexpr GroupHealth& of(Group g) noexcept { return groups[static_cast<std::size_t>(g)]; }
  [[nodiscard]] constexpr const GroupHealth& of(Group g) const noexcept { return groups[static_cast<std::size_t>(g)]; }

  friend constexpr bool operator==(const ReadHealth&, const ReadHealth&) = default;
};

// What the game backend can read (ARCH §6.8): the groups whose items discovery resolved and whose phase-A self-tests
// passed. The ladder level is the core's, from these, ReadHealth and the provider's health.
struct Capabilities {
  GroupSet groups = GroupSet::None;

  friend constexpr bool operator==(const Capabilities&, const Capabilities&) = default;
};

// ---- The snapshot's parts (ARCH §7.1: units and sources) ----

struct Meter {
  std::uint32_t cur = 0;
  std::uint32_t max = 0;

  friend constexpr bool operator==(const Meter&, const Meter&) = default;
};

struct Session {
  MultiplayRole role = MultiplayRole::Unknown;  // Unknown at the title, where none can be read
  bool is_my_world = false;
  LobbyState lobby = LobbyState::Unknown;
  std::uint8_t player_set_len = 0;  // the player set's entries that are not of an NPC type (DESIGN §3.4)
  bool anticheat = false;           // C14
  bool ersc_loaded = false;         // C14
  // Which of the three the game's table carries (DESIGN §3.4, O230): one it does not carry is never read, and says
  // nothing; one it does carry must read as solo. True until the reader says otherwise, so nothing passes by default.
  bool carries_role = true;
  bool carries_my_world = true;
  bool carries_lobby = true;

  friend constexpr bool operator==(const Session&, const Session&) = default;
};

struct Life {
  bool main_player = false;
  Screen screen = Screen::Unknown;
  std::optional<std::uint32_t> load_counter;  // from an optional item: empty without it

  friend constexpr bool operator==(const Life&, const Life&) = default;
};

// The kinds of the game's items whose names lie in tables of their own (K465): a number names nothing without its kind.
// Arrows and bolts are weapons here, as they are in the game's tables.
enum class ItemKind : std::uint8_t { Goods, Weapon, Armour, Talisman, Ash };
inline constexpr std::size_t kItemKinds = 5;

// A shop's page that is up, buying and selling alike (which of the two, the script's row of talk_entry says), by the
// page's own list (leads, rounds 73 to 76). Empty while none is up, and as talk_entry is. No recording carries it.
struct ShopPage {
  std::uint16_t cells = 0;   // on the page shown, those below the edge too; where a group of things begins a row of its
                             // own, the empty ones before it count
  std::uint16_t lit = 0;     // which of them is lit, from 0, row by row
  std::uint16_t listed = 0;  // the entries of the page's own list: as many as the cells, or what stands where is not told
  std::uint16_t filled = 0;   // of those entries the ones that hold a thing, once all were looked through (`counted`)
  bool counted = false;
  std::uint8_t across = 0;    // how many stand in one row; 0: not told
  std::uint8_t tab = 0xFF;    // which kind of things is shown, from 0, in the order of proto::kWareTabs; 0xFF: not told
  bool box = false;           // a box is up over it, the one that asks how many among them
  bool told = false;          // what stands in the lit cell is known: this thing, or nothing at all (`many` 0)
  ItemKind kind = ItemKind::Goods;
  std::uint32_t number = 0;   // the thing's own, a weapon's with its level
  std::uint32_t one = 0;      // its handle, by which the player's list has it (OwnThing); 0: none
  std::uint32_t many = 0;
  std::optional<std::uint32_t> pieces = {};  // what the box that asks how many says

  friend constexpr bool operator==(const ShopPage&, const ShopPage&) = default;
};
// What stands in one cell of a shop's page (Ui::shop_page). For no log.
struct PageThing {
  std::uint32_t thing = 0;  // its kind in the four highest bits, as ItemKind, and its number below; 0: an empty cell
  std::uint32_t one = 0;    // its handle, by which the player's list has it (OwnThing); 0: none

  friend constexpr bool operator==(const PageThing&, const PageThing&) = default;
};
inline constexpr std::size_t kMostPageThings = 400;
[[nodiscard]] constexpr std::uint32_t page_thing(ItemKind kind, std::uint32_t number) noexcept {
  return (static_cast<std::uint32_t>(kind) << 28) | (number & 0x0FFF'FFFFu);
}

struct Ui {
  HudState hud = HudState::Unknown;
  std::optional<std::uint16_t> banner;         // empty when 0 or -1
  std::optional<std::uint32_t> popup_talk_id;  // the popup's; empty when negative
  bool talk_cam = false;                       // the talk camera's id is not -1
  // The game's own setting, off only where the game was read and says so: a build may have no place for it, and a line is
  // then shown as the game shows its own by default.
  std::optional<bool> subtitles_on;
  // The game's own record of the talk under way, where the layout binds it (WHY§1309): who speaks, and the id of
  // the line being spoken (the game's own number for the line, none of its words). Each is empty where the record
  // holds none or was not read.
  std::optional<ChrHandle> talk_speaker;
  std::optional<std::uint32_t> talk_line;
  // A line of the game's own stands on the screen as a subtitle, a talk's or an event's (WHY§1748). It outlasts the
  // record's speaker by up to half a second, once by almost four, so the talk is over when both are. False where the
  // build places neither.
  bool subtitle = false;
  // The game's own offer of an act with a character at hand (the prompt to talk to one, and its like), where the
  // build places the offer's two objects and the layout binds their rows (confirmed by the thirty-fourth round):
  // the kind of act offered, by the game's own number, empty where it offers none; whether the offer is on screen,
  // empty where that was not read; and the character the offer is with, empty where there is none. From the end of
  // a talk the offer is gone until the game lets the player act again.
  std::optional<std::uint32_t> offer_kind;
  std::optional<bool> offer_shown;
  std::optional<ChrHandle> offer_at_hand;
  // Whether that act is to talk: where the build names the number that a talk has (enum.offer); empty where it doesn't,
  // and where nothing is offered. No recording carries it.
  std::optional<bool> offer_talk;
  // A talk's window is up: a person's list, or a question inside a talk (WHY§2095). Empty where the build doesn't tell.
  std::optional<bool> talk_window;
  // A page of the game's menus that shows the Tarnished's name is up (the status page or the system page): for the
  // pictures of a test's panel (O265), which are never taken under one. Empty where it was not read or the build names
  // neither. No recording carries it.
  std::optional<bool> name_page;
  // One of the game's own pages is up: the main menu, one of its pages, the map, a grace's menu. What stands in the
  // world beside somebody goes for as long (the owner, 2027-01-01). Empty as name_page is.
  std::optional<bool> menu_page;
  // The number that a talk's script gave the entry chosen last in a person's list, from the choice on, through a shop,
  // the entry's words and the list that comes back after them (WHY§2095); kNoEntry while a list is up with nothing
  // chosen, and from a question inside a talk on, its answer included; 0 when neither was (rounds 56, 63 and 64; a
  // lead). Empty where the build doesn't name it, and until the talk's words are asked for (ErBackend::ask_talk).
  static constexpr std::uint32_t kNoEntry = 0xFFFF'FFFF;
  std::optional<std::uint32_t> talk_entry;
  // What was chosen in the talk's window itself, a second lead (Lodestar's round 66): kNoEntry while one is up with
  // nothing chosen, a question's as well; then the number that the script gave the entry or the answer, 0 for leaving,
  // which stands until the next window. talk_entry keeps a shop's number after the shop, over the list that comes back;
  // this one doesn't. Empty as that one is. No recording carries it.
  std::optional<std::uint32_t> talk_choice;
  // The lines of the window that a talk has up, a list's entries or a question's answers, and which of them is lit, from
  // 0 (leads, round 66). The two kinds keep theirs in places of their own, so each is told by itself, and only where what
  // stands there can be one: a window of the other kind may have anything there. Empty while none is up, and as
  // talk_entry is. No recording carries them, nor the kind, which is told only where the build's layout names the
  // class (`window.kind`'s enum) and the lines are that kind's alone. The kind is the window's: a question can come in the
  // list's too (round 71), and is a List here.
  struct Lines {
    std::uint8_t count = 0;
    std::uint8_t lit = 0;

    friend constexpr bool operator==(const Lines&, const Lines&) = default;
  };
  static constexpr std::uint32_t kMostLines = 40;  // the longest list a script makes has a dozen
  enum class Window : std::uint8_t { List, Question };
  std::optional<Lines> talk_list, talk_question;
  std::optional<Window> talk_kind;
  // Where in the game's image the window's class lies, counted from its start, for the log: a class that the layout
  // doesn't name yet is told by it. Empty where nothing there leads into the image.
  std::optional<std::uint32_t> talk_class;
  // Which window that is: another number for each that comes up, never 0. As it was while none is up.
  std::uint32_t talk_window_number = 0;
  using Page = ShopPage;
  static constexpr std::uint32_t kMostCells = 4096;  // the player's whole list has room for fewer
  static constexpr std::uint8_t kNoTab = 0xFF, kMostTabs = 32;
  std::optional<Page> shop_page;
  // All that stands on that page, in its own order: as many as its cells, or none until each of them was looked at
  // since the page, its tab and its list are these; and none where there are more of them than fit.
  FixedVector<PageThing, kMostPageThings> page_things = {};

  friend constexpr bool operator==(const Ui&, const Ui&) = default;
};

// The number that an item's name goes by: a weapon's own number has its level in its last two digits, and the name's has
// nothing there.
[[nodiscard]] constexpr std::uint32_t item_name_id(ItemKind kind, std::uint32_t number) noexcept {
  return kind == ItemKind::Weapon ? number - number % 100 : number;
}

// The weapon in each hand and the four pieces worn, by their own numbers; 0: not read, or none. Their names come through
// ResolveText (DESIGN §4.5), by item_name_id. A weapon in both hands leaves the other hand's number as it is: that one is
// on the back, and `hold` says so.
struct Gear {
  std::uint32_t right_weapon = 0;
  std::uint32_t left_weapon = 0;
  std::uint32_t head = 0;
  std::uint32_t chest = 0;
  std::uint32_t hands = 0;
  std::uint32_t legs = 0;
  Hold hold = Hold::Unknown;

  friend constexpr bool operator==(const Gear&, const Gear&) = default;
};

struct Player {
  ChrHandle handle;
  std::uint16_t level = 0;
  std::uint8_t archetype = 0;
  BodyType body = BodyType::Unknown;
  Meter hp, fp, stamina;  // the data module
  std::uint32_t runes_held = 0;
  std::uint32_t deaths = 0;
  std::uint64_t play_time_ms = 0;  // widened
  std::uint8_t ng_lvl = 0;
  std::uint8_t save_slot = 0;
  bool dead = false;    // the dead bit
  bool riding = false;  // ride state 5
  std::optional<ChrHandle> locked_on;
  std::optional<ChrHandle> last_hit_by;
  std::optional<ChrHandle> felled_by;    // who felled it, where the build tells (a death's, never a blow's)
  std::uint8_t throw_state = 0;  // the throw module
  bool reels = false;            // a blow has it reeling, where the build tells
  bool roundtable = false;       // the Roundtable's effect in the list (ARCH §7.1)
  StatusSet statuses = StatusSet::None;
  BlockId block;
  std::array<float, 3> pos{};  // the physics position, m
  Gear gear;
  bool boss_flag = false;  // the game's boss-fight flag, the cross-check

  friend constexpr bool operator==(const Player&, const Player&) = default;
};

// What a place's name is of: a point of the map, or a grace.
enum class PlaceKind : std::uint8_t { Point, Grace };

// Where the nearest lit grace stands (O242), whatever else is nearer: as a character's place is told, from the player
// and in the snapshot's own metres.
struct NearGrace {
  float m = 0;            // how far off it is
  float bearing_deg = 0;  // against the camera's forward; NaN without the camera
  std::array<float, 3> pos{};

  friend constexpr bool operator==(const NearGrace&, const NearGrace&) = default;
};

struct Place {
  // The number of the place's name: of the nearest point of the map within reach that the character has found, else of
  // the nearest lit grace within reach (Engine's K439 and K478). Empty: neither is near; never a guess.
  std::optional<std::uint32_t> place_id;
  RegionKey region;                       // regions.toml's key; the core's (see RegionKey)
  bool legacy = false;                    // area < 30
  bool overworld = false;                 // area 60 or 61
  std::optional<PlaceKind> place_kind{};  // with place_id, where the reader knows it
  std::optional<float> place_m{};         // likewise: how far off it is, m
  // The number of the area's name at the nearest grace on the same map, lit or not, and how far off that grace is,
  // whatever the distance. A key for the core from the game's numbers to regions.toml's: never shown, never a place found.
  std::optional<std::uint32_t> area_id{};
  std::optional<float> area_m{};
  std::optional<NearGrace> grace{};  // the nearest lit grace, where one is near and the player's own place is known

  friend constexpr bool operator==(const Place&, const Place&) = default;
};

struct Clock {
  std::uint8_t h = 0;
  std::uint8_t m = 0;

  friend constexpr bool operator==(const Clock&, const Clock&) = default;
};

// The camera as the Camera group read it at this snapshot, only a reading that passed ARCH §6.7's checks (WHY§960):
// its transform, rows of row vectors (rows 0 to 2 its right, up and forward axes in the world, row 3 its place), the
// picture's whole vertical angle in radians (WHY§1159) and the view's own aspect. The render feed carries the same
// reading (ARCH §7.4); the snapshot's lets the journey's pictures frame a character at the snapshot that saw the moment,
// with no character tracked (S14.3.e).
struct CameraView {
  std::array<float, 16> view{};
  float fov_rad = 0;
  float aspect = 0;

  friend constexpr bool operator==(const CameraView&, const CameraView&) = default;
};

struct BossBar {
  ChrHandle handle;
  std::int32_t name_id = 0;
  std::int32_t damage_taken = 0;

  friend constexpr bool operator==(const BossBar&, const BossBar&) = default;
};

struct Boss {
  bool active = false;  // bars non-empty, or the player's boss_flag
  FixedVector<BossBar, 3> bars;

  friend constexpr bool operator==(const Boss&, const Boss&) = default;
};

// Chr::kind of an NPC called to a fight by its sign (ER01 §5.2): a phantom of them, not the body they live in.
inline constexpr std::uint8_t kChrTypeWhiteSummonNpc = 19;

struct Chr {
  ChrHandle handle;
  std::uint32_t param = 0;  // its NpcParam row
  std::uint32_t model = 0;
  std::uint32_t entity = 0;
  std::uint8_t kind = 0;  // the character's type, raw
  std::uint8_t team = 0;  // the live team
  Meter hp;
  bool dead = false;
  std::optional<ChrHandle> last_hit_by;
  std::optional<ChrHandle> felled_by;  // who felled it, where the build tells: last_hit_by is a blow's
  std::int32_t recv_dmg_type = 0;
  std::uint8_t throw_state = 0;
  bool reels = false;     // a blow has it reeling, where the build tells
  float dist_m = 0;       // |pos - player.pos|, computed by us
  float bearing_deg = 0;  // against the camera's forward; NaN without the camera
  bool on_screen = false;
  StatusSet statuses = StatusSet::None;
  std::optional<bool> asleep;  // empty until S8
  // It rests in a pose (sits, lies or leans), and it has noticed the player: each empty where the build's table has no
  // confirmed place for it, and of the dead.
  std::optional<bool> rests;
  std::optional<bool> noticed;
  // Switched off by the game: loaded, and not there. Empty where not read; the core fills it then (en-core's There).
  std::optional<bool> off;
  // Not among those the game lists as near: found by its handle, since a great foe's bar, the talk or the set of the
  // summoned names it (Engine's K767), or since it invades (K1491). It may stand anywhere, and may have fallen.
  bool followed = false;
  // Called to the great foe's fight under way, by the reader's own sign for it: a helper called there may keep an
  // ordinary type all along, and then only the team tells (Lodestar's round 53). `is_called` asks for either.
  bool called = false;
  BlockId block;
  std::array<float, 3> pos{};

  friend constexpr bool operator==(const Chr&, const Chr&) = default;
};

// Whether this body is one called to a fight, by its type or by the reader's word: a phantom of whoever it is.
[[nodiscard]] constexpr bool is_called(const Chr& c) noexcept { return c.called || c.kind == kChrTypeWhiteSummonNpc; }

// The watched event flags (MEM §6.2): bit i answers the watch list's id i; `valid` is 0 where the id's group does not
// exist, and the id then reads false (ARCH §6.9).
inline constexpr std::size_t kMaxWatchFlags = 2048;
struct FlagFrame {
  std::uint32_t watch_version = 0;
  std::bitset<kMaxWatchFlags> bits;
  std::bitset<kMaxWatchFlags> valid;

  friend bool operator==(const FlagFrame&, const FlagFrame&) = default;
};

// An answer to ResolveText: the sanitised UTF-8 text, or empty when the id has none.
struct TextEntry {
  std::uint16_t fmg = 0;
  std::uint32_t id = 0;
  std::optional<FixedString<256>> text;

  friend constexpr bool operator==(const TextEntry&, const TextEntry&) = default;
};

// One field of a param row: its index among the layout's fields for that param, and its value, widened.
struct ParamField {
  std::uint8_t index = 0;
  std::int64_t value = 0;

  friend constexpr bool operator==(const ParamField&, const ParamField&) = default;
};

struct ParamRowInfo {
  ParamKind param = ParamKind::NpcParam;
  std::uint32_t id = 0;
  FixedVector<ParamField, 8> fields;  // empty: the game's table was read and has no such row

  friend constexpr bool operator==(const ParamRowInfo&, const ParamRowInfo&) = default;
};

// ---- The snapshot ----

inline constexpr std::size_t kMaxSnapshotChars = 32;
inline constexpr std::size_t kMaxNewText = 16;
inline constexpr std::size_t kMaxNewParams = 32;

struct WorldSnapshot {
  std::uint64_t seq = 0;      // +1 per snapshot the task builds
  std::uint64_t mono_ms = 0;  // QPC at the start of the build
  bool gap = false;           // an unread snapshot was overwritten, or the budget ran out (ARCH §6.5)
  BuildKey build;
  ReadHealth health;
  Session session;
  Life life;
  Ui ui;
  std::optional<Player> player;  // empty when main_player is null
  std::optional<Place> place;
  std::optional<Clock> clock;
  std::optional<CameraView> camera;  // empty unless the Camera group read and passed its checks this snapshot
  Boss boss;
  FixedVector<Chr, kMaxSnapshotChars> chars;            // nearest first
  std::optional<FlagFrame> flags;                       // every 4th snapshot
  FixedVector<TextEntry, kMaxNewText> new_text;         // answers to ResolveText
  FixedVector<ParamRowInfo, kMaxNewParams> new_params;  // answers to ResolveParams

  friend bool operator==(const WorldSnapshot&, const WorldSnapshot&) = default;
};

// ---- Names, as the JSON forms write them ----

const char* to_string(MultiplayRole v) noexcept;
const char* to_string(LobbyState v) noexcept;
const char* to_string(Screen v) noexcept;
const char* to_string(HudState v) noexcept;
const char* to_string(BodyType v) noexcept;
const char* to_string(Hold v) noexcept;
const char* to_string(Status v) noexcept;
const char* to_string(ParamKind v) noexcept;
const char* to_string(PlaceKind v) noexcept;  // "point", "grace"
const char* to_string(Group v) noexcept;  // lower case, as the design writes them: "session", "world", ...
const char* to_string(GroupState v) noexcept;

// ---- JSON forms (game_json.cpp) ----
// Every field under its own name; an absent optional is null; a handle, a block and a build key are integers; a flag
// set is an array of names; a float that is not finite is null, and null reads back as NaN; a flag frame's bit sets
// are hex strings (bit i is bit i % 8 of byte i / 8, trailing zero bytes left out). Reading refuses unknown fields, a
// value of the wrong type or range, and a container past its capacity, with the path and the problem (ProtoError).

void to_json(nlohmann::json& j, ChrHandle v);
void from_json(const nlohmann::json& j, ChrHandle& v);
void to_json(nlohmann::json& j, BlockId v);
void from_json(const nlohmann::json& j, BlockId& v);
void to_json(nlohmann::json& j, BuildKey v);
void from_json(const nlohmann::json& j, BuildKey& v);
void to_json(nlohmann::json& j, MultiplayRole v);
void from_json(const nlohmann::json& j, MultiplayRole& v);
void to_json(nlohmann::json& j, LobbyState v);
void from_json(const nlohmann::json& j, LobbyState& v);
void to_json(nlohmann::json& j, Screen v);
void from_json(const nlohmann::json& j, Screen& v);
void to_json(nlohmann::json& j, HudState v);
void from_json(const nlohmann::json& j, HudState& v);
void to_json(nlohmann::json& j, BodyType v);
void from_json(const nlohmann::json& j, BodyType& v);
void to_json(nlohmann::json& j, Hold v);
void from_json(const nlohmann::json& j, Hold& v);
void to_json(nlohmann::json& j, Status v);
void from_json(const nlohmann::json& j, Status& v);
void to_json(nlohmann::json& j, StatusSet v);
void from_json(const nlohmann::json& j, StatusSet& v);
void to_json(nlohmann::json& j, ParamKind v);
void from_json(const nlohmann::json& j, ParamKind& v);
void to_json(nlohmann::json& j, Group v);
void from_json(const nlohmann::json& j, Group& v);
void to_json(nlohmann::json& j, GroupSet v);
void from_json(const nlohmann::json& j, GroupSet& v);
void to_json(nlohmann::json& j, GroupState v);
void from_json(const nlohmann::json& j, GroupState& v);

void to_json(nlohmann::json& j, const GroupHealth& v);
void from_json(const nlohmann::json& j, GroupHealth& v);
void to_json(nlohmann::json& j, const ReadHealth& v);
void from_json(const nlohmann::json& j, ReadHealth& v);
void to_json(nlohmann::json& j, const Capabilities& v);
void from_json(const nlohmann::json& j, Capabilities& v);
void to_json(nlohmann::json& j, const Meter& v);
void from_json(const nlohmann::json& j, Meter& v);
void to_json(nlohmann::json& j, const Session& v);
void from_json(const nlohmann::json& j, Session& v);
void to_json(nlohmann::json& j, const Life& v);
void from_json(const nlohmann::json& j, Life& v);
void to_json(nlohmann::json& j, const Ui& v);
void from_json(const nlohmann::json& j, Ui& v);
void to_json(nlohmann::json& j, const Gear& v);
void from_json(const nlohmann::json& j, Gear& v);
void to_json(nlohmann::json& j, const Player& v);
void from_json(const nlohmann::json& j, Player& v);
void to_json(nlohmann::json& j, const Place& v);
void from_json(const nlohmann::json& j, Place& v);
void to_json(nlohmann::json& j, const Clock& v);
void from_json(const nlohmann::json& j, Clock& v);
void to_json(nlohmann::json& j, const CameraView& v);
void from_json(const nlohmann::json& j, CameraView& v);
void to_json(nlohmann::json& j, const BossBar& v);
void from_json(const nlohmann::json& j, BossBar& v);
void to_json(nlohmann::json& j, const Boss& v);
void from_json(const nlohmann::json& j, Boss& v);
void to_json(nlohmann::json& j, const Chr& v);
void from_json(const nlohmann::json& j, Chr& v);
void to_json(nlohmann::json& j, const FlagFrame& v);
void from_json(const nlohmann::json& j, FlagFrame& v);
void to_json(nlohmann::json& j, const TextEntry& v);
void from_json(const nlohmann::json& j, TextEntry& v);
void to_json(nlohmann::json& j, const ParamField& v);
void from_json(const nlohmann::json& j, ParamField& v);
void to_json(nlohmann::json& j, const ParamRowInfo& v);
void from_json(const nlohmann::json& j, ParamRowInfo& v);
void to_json(nlohmann::json& j, const WorldSnapshot& v);
void from_json(const nlohmann::json& j, WorldSnapshot& v);

}  // namespace en::proto
