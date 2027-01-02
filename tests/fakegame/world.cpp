// The fake game's world: every singleton (published in its static), the actors and their parts, the phases (title,
// loading, world), the program's own four tasks, and the moves of statics on request (ARCH §6.6's R5 has something to
// meet). All values are invented.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <new>
#include <span>
#include <utility>
#include <vector>

#include "program.hpp"

// --- The invented classes' virtual functions (each answers a constant of its own) ------------------------------------
namespace FG {
void TaskUnit::attach(void*) {}
std::uint32_t TaskUnit::query() { return 0x51; }
std::uint32_t TaskLoomImp::loom_kind() const { return 0x101; }
void Actor::think(float) {}
std::uint32_t Actor::actor_kind() const { return 0x201; }
void PlayerActor::think(float) {}
std::uint32_t PlayerActor::actor_kind() const { return 0x202; }
std::uint32_t NpcActor::actor_kind() const { return 0x203; }
void BeastActor::think(float) {}
std::uint32_t BeastActor::actor_kind() const { return 0x204; }
std::uint32_t Saddle::seats() const { return 1; }
std::uint32_t MountActor::actor_kind() const { return 0x205; }
std::uint32_t MountActor::seats() const { return 2; }
std::uint32_t Prop::prop_kind() const { return 0x301; }
std::uint32_t Tombstone::tomb_kind() const { return 0xDEAD; }
std::uint32_t HeroSheet::sheet_kind() const { return 0x401; }
std::uint32_t SaveLedgerImp::ledger_kind() const { return 0x402; }
std::uint32_t RunWardenImp::warden_kind() const { return 0x403; }
std::uint32_t FieldPlotImp::plot_kind() const { return 0x404; }
std::uint32_t ActorRosterImp::roster_kind() const { return 0x405; }
std::uint32_t LobbyWardenImp::lobby_kind() const { return 0x406; }
std::uint32_t SpeakPart::speak_kind() const { return 0x40F; }
std::uint32_t TurnPart::turn_kind() const { return 0x410; }
std::uint32_t MenuDeskImp::menu_kind() const { return 0x407; }
std::uint32_t GaugeBoardImp::gauge_kind() const { return 0x408; }
std::uint32_t VeilKeeperImp::veil_kind() const { return 0x409; }
std::uint32_t SkyClockImp::sky_kind() const { return 0x40A; }
std::uint32_t EyeRigImp::eye_kind() const { return 0x40B; }
std::uint32_t MarkLedgerImp::mark_kind() const { return 0x40C; }
std::uint32_t TableVaultImp::vault_kind() const { return 0x40D; }
std::uint32_t PhraseBookImp::phrase_kind() const { return 0x40E; }

// The program's own tasks, one per group it uses.
class ClockTask final : public TaskUnit {
 public:
  void run(const FrameInfo* frame) override;
};
class MotionTask final : public TaskUnit {
 public:
  void run(const FrameInfo* frame) override;
};
class SettleTask final : public TaskUnit {
 public:
  void run(const FrameInfo* frame) override;
};
class MenuTask final : public TaskUnit {
 public:
  void run(const FrameInfo* frame) override;
};
}  // namespace FG

std::uint32_t Decoy::Actor::decoy_kind() const { return 0x501; }

namespace fakegame {
namespace {

constexpr char16_t kHeroName[] = u"Test Wanderer";  // invented
constexpr float kPi = 3.14159265f;

struct NpcMotion {
  float radius;
  float angle;
  float speed;
};

// What the player carries with --own-things: two weapons of one number, one of them worn, a third of the same, and one
// made stronger; each with its place, its handle, its number with its kind in the four highest bits, and how many.
struct Carried {
  std::uint32_t row, handle, number, many;
};
constexpr std::array<Carried, 8> kThings{{{12, 0xB000'0834, 0x4000'0834, 14},
                                          {300, 0xB000'1001, 0x4000'1001, 3},
                                          {17, 0xA000'044C, 0x2000'044C, 1},
                                          {41, 0x8080'0032, 3'000'000, 1},
                                          {44, 0x8080'0033, 3'000'000, 1},
                                          {60, 0x8080'0040, 3'010'003, 1},
                                          {7, 0x8080'0031, 3'000'000, 1},
                                          {150, 0x9080'0033, 0x1000'2774, 1}}};
constexpr std::size_t kInHand = 6, kOnHead = 7;  // of kThings: worn, and on no page that sells
// The selling page's cells: three of the first kind, two empty ones to the row's end, and the weapons.
constexpr std::array<std::int8_t, 8> kOnPage{0, 1, 2, -1, -1, 3, 4, 5};
// --list-marker's lines for a page's first cell.
constexpr std::uint32_t kBuying = 301, kSelling = 401, kStallPage = 501, kStallMore = 511;
// The page that shows goods of make_table_vault's first eight, which a person has for sale: by their place among them, in
// the order of their sheet's numbers for that. The other one has the one that is sold out as well.
constexpr std::array<std::uint32_t, 4> kOnStall{0, 1, 6, 2};
constexpr std::array<std::uint32_t, 5> kOnStallMore{0, 1, 4, 6, 2};

struct WorldState {
  std::vector<std::pair<void**, void*>> held;  // --late-statics: the statics that hold nothing now, and their objects
  std::uint8_t* compass = nullptr;  // --view-turns: the block of 64 KiB that begins with the board
  std::uint8_t* strip = nullptr;    // --view-turns: the strip three pointers behind it
  std::uint8_t* desk = nullptr;     // --list-marker: the block that begins with the menu desk
  std::array<std::uint8_t*, 2> windows{};  // --list-marker: where a list's window is made, one place and the other in turn
  std::uint32_t opened = 0, listed = 0;    // --list-marker: how often one was, and what it shows (0: none)
  std::uint8_t* gone = nullptr;            // --list-marker: the window that went in the last frame
  std::uint8_t* keeper = nullptr;          // --list-marker with a shop's page: the windows' keeper, an object of its own
  std::uint8_t* bag = nullptr;             // --own-things: the places of what the player carries
  std::uint32_t sold = 0;                  // --own-things: one thing has been sold
  std::uint32_t talk_up = 0;        // --talk-windows: 1 a list is up, 2 a question, for MenuTask's HUD later in the frame
  std::uint8_t* hud_kid = nullptr;  // --wide-hud: the block behind the board that names the first bar's character
  Phase phase = Phase::Boot;
  std::uint64_t phase_frames = 0;
  std::uint64_t world_frames = 0;
  std::uint32_t generation = 0;
  std::uint32_t near_how = 0;  // --near-list: how the list of who is near stands
  FG::PlayerActor* player = nullptr;
  std::vector<FG::Actor*> npcs;
  std::vector<NpcMotion> motion;
  std::vector<FG::ActorParts*> parts;
  std::vector<FG::Prop*> props;
  Decoy::Actor* decoy = nullptr;
  float player_angle = 0.0f;
  float clock_s = 0.0f;
  float world_s = 0.0f;  // seconds in the world
  bool retitled = false; // the game went back to its title once (--retitle-at-s)
  bool looks[2] = {false, false};  // --offer: whether the two with a speech part look at the player now
  std::uint32_t look_frames[2] = {0, 0};
  FG::Actor* at_hand = nullptr;  // --prompt: the character a talk is offered or held with now
  std::array<std::uint32_t, 6> stripped{};  // --strip-spans: what an emptied slot held; 0: it is not emptied
  bool died = false;     // the player died (--die-at-s) and the world has not loaded again yet
  bool reborn = false;   // and it has
  bool levelled = false; // the hero gained its level (--level-at-s): the most of its focus stays ten more
  bool online = false;
  WorldStats stats;
  FG::ClockTask clock_task;
  FgTaskBench motion_bench{};            // spike.10: the motion task is made in the bench, a member of it
  FG::MotionTask* motion_task = nullptr;
  FG::SettleTask settle_task;
  FG::MenuTask menu_task;
  // Groups 0, 7 and 4321, and --foe-flag's group where the option is given.
  std::uint8_t* flag_blocks[4] = {nullptr, nullptr, nullptr, nullptr};
};

WorldState& state() {
  static WorldState w;
  static_assert(sizeof(FG::MotionTask) <= sizeof(FgTaskBench::task) && alignof(FG::MotionTask) <= 8);
  if (w.motion_task == nullptr) w.motion_task = new (w.motion_bench.task) FG::MotionTask();  // made in the bench
  return w;
}

void* alloc_block(std::size_t size) {
  return VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

template <class T, class... A>
T* make(A&&... args) {
  return new (alloc_block(sizeof(T))) T(std::forward<A>(args)...);
}

// What becomes of an object's old place once it has moved (--move-mode): poisoned (a Tombstone, whose vtable no
// layout expects), freed (any read of it faults) or kept as it was. These classes own nothing, so the old object's
// life ends as its storage is reused or released, with no destructor to run.
template <class T>
void retire(T* old, const void* moved_to) {
  WorldState& w = state();
  switch (options().move_mode) {
    case MoveMode::Keep:
      return;
    case MoveMode::Poison: {
      std::memset(static_cast<void*>(old), 0, sizeof(T));
      auto* tomb = new (static_cast<void*>(old)) FG::Tombstone();
      // SAFETY: an address kept as a number, for a reader to see where the object went.
      tomb->moved_to = reinterpret_cast<std::uintptr_t>(moved_to);
      ++w.stats.poisoned;
      return;
    }
    case MoveMode::Free:
      VirtualFree(static_cast<void*>(old), 0, MEM_RELEASE);
      ++w.stats.freed;
      return;
  }
}

template <class T>
T* relocate(T* old) {
  T* moved = make<T>(*old);
  retire(old, moved);
  return moved;
}

template <class T>
void move_static(void*& slot) {
  if (auto* old = static_cast<T*>(slot)) slot = relocate(old);
}

template <class T>
T* get(void* (*accessor)()) {
  return static_cast<T*>(accessor());
}

std::uint64_t make_handle(std::uint32_t index, std::uint32_t generation) {
  return (std::uint64_t{0xFA} << 56) | (std::uint64_t{generation} << 24) | index;
}

// --sets: the lower half's bits 20 to 27 are the set's number, those below them the slot; the upper half is the block.
constexpr std::uint32_t kSetPlace = 0, kSetSummoned = 0x71, kSetField = 0x73, kSetSlots = 64;
constexpr std::uint32_t kPlaceBlock = 0x0A00'0000, kFieldBlock = 0x3C2A'2600;
std::uint64_t set_handle(std::uint32_t index) {
  const bool summoned = index == 7;
  const std::uint32_t set = summoned ? kSetSummoned : options().sets == 1 ? kSetPlace : kSetField;
  const std::uint32_t block = summoned ? 0xFFFF'FFFF : options().sets == 1 ? kPlaceBlock : kFieldBlock;
  return (std::uint64_t{block} << 32) | (0x1000'0000u | set << 20 | (summoned ? 5 : 3 * index));
}

// The sets themselves, in the roster's own page past its fields (the harness's table has the same places).
struct SetHead {  // 0x20 bytes
  std::uint32_t number, block, len, spare;
  FG::PlayerSlot* slots;
  std::uint64_t spare2;
};
struct Sets {
  SetHead with_records[4];  // the sets 0x6F to 0x72
  SetHead places[1];        // +0x80: the set 0
  std::uint32_t pairs_len;  // +0xA0: all ones while there is no world
  std::uint32_t spare[3];
  struct {
    std::uint64_t handle;
    FG::Actor* actor;
  } pairs[FG::kMaxNear];  // +0xB0
};
constexpr std::size_t kSetsAt = 0x200;
static_assert(sizeof(FG::ActorRosterImp) <= kSetsAt && kSetsAt + sizeof(Sets) <= 0x1000);

void fill_sets(FG::ActorRosterImp* roster, const std::vector<FG::Actor*>& npcs) {
  // SAFETY: the roster has a page to itself (make), zeroed, and its fields end before kSetsAt.
  auto* sets = reinterpret_cast<Sets*>(reinterpret_cast<std::uint8_t*>(roster) + kSetsAt);
  const auto head = [](SetHead& h, std::uint32_t number, std::uint32_t block) {
    if (h.slots == nullptr) h.slots = static_cast<FG::PlayerSlot*>(alloc_block(sizeof(FG::PlayerSlot) * kSetSlots));
    h.number = number;
    h.block = block;
    h.len = kSetSlots;
  };
  for (std::uint32_t i = 0; i < 4; ++i) head(sets->with_records[i], 0x6F + i, 0xFFFF'FFFF);
  head(sets->places[0], options().sets == 1 ? kSetPlace : 0xFFFF'FFFF, kPlaceBlock);
  std::uint32_t pairs = 0;
  // Who stands in which slot is worked out first and written whole: a look between two writes then never finds a slot
  // empty whose body only stays where it was.
  FG::Actor* summoned[kSetSlots] = {};
  FG::Actor* placed[kSetSlots] = {};
  for (FG::Actor* npc : npcs) {
    const auto low = static_cast<std::uint32_t>(npc->a.handle);
    const std::uint32_t set = low >> 20 & 0xFF, slot = low & 0xFFFFF;
    if (set == kSetField) {
      sets->pairs[pairs].handle = npc->a.handle;
      sets->pairs[pairs++].actor = npc;
    } else {
      (set == kSetSummoned ? summoned : placed)[slot] = npc;
    }
  }
  for (std::uint32_t i = 0; i < kSetSlots; ++i) {
    sets->with_records[2].slots[i].actor = summoned[i];
    sets->places[0].slots[i].actor = placed[i];
  }
  sets->pairs_len = npcs.empty() ? 0xFFFF'FFFF : pairs;
}

FG::ActorParts* make_parts(std::int32_t max_hp, std::int32_t hp) {
  auto* parts = make<FG::ActorParts>();
  parts->vitals = make<FG::VitalsPart>();
  parts->motion = make<FG::MotionPart>();
  parts->react = make<FG::ReactPart>();
  parts->grip = make<FG::GripPart>();
  parts->grip->node = make<FG::GripNode>();
  *parts->vitals = FG::VitalsPart{max_hp, hp, 90, 80, 120, 110, 0, 0};
  parts->motion->pos[3] = 1.0f;
  parts->react->recv_dmg_type = 0;
  parts->grip->node->throw_state = 0;
  void* const more[11] = {fg_static_taskloom, fg_static_roster, fg_static_lobby, fg_static_marks,
                          fg_static_gauges,   fg_static_menu,   fg_static_veil,  fg_static_sky,
                          fg_static_eye,      fg_static_tables, fg_static_phrases};
  for (std::size_t i = 0; i < 11; ++i) parts->more[i] = more[i];
  // --quick-turns: the part that moves the body stands at the holder's 0x68 too, as in the game.
  static_assert(offsetof(FG::ActorParts, more) + 8 * sizeof(void*) == 0x68);
  if (!options().quick_turns.empty()) parts->more[8] = parts->motion;
  return parts;
}

void free_parts(FG::ActorParts* parts) {
  if (options().move_mode != MoveMode::Free) return;  // kept (or left for the poisoned actor to point at)
  VirtualFree(parts->vitals, 0, MEM_RELEASE);
  VirtualFree(parts->motion, 0, MEM_RELEASE);
  VirtualFree(parts->react, 0, MEM_RELEASE);
  VirtualFree(parts->grip->node, 0, MEM_RELEASE);
  VirtualFree(parts->grip, 0, MEM_RELEASE);
  if (parts->anim != nullptr) VirtualFree(parts->anim, 0, MEM_RELEASE);
  VirtualFree(parts, 0, MEM_RELEASE);
}

// --- The flag store, the text tables and the param tables (invented contents; fakegame.hpp has their layouts) ---
constexpr std::uint32_t kFlagGroups[3] = {0, 7, 4321};
constexpr std::uint32_t kFlagsAlways[] = {100, 4321010};
constexpr std::uint32_t kFlagWorld = 7005;  // set while in the world

// --foe-flag's group (the flag's number over a thousand); nothing without the option.
std::uint32_t foe_flag_group() { return options().foe_flag.empty() ? 0 : options().foe_flag[0] / 1000; }

void set_flag(std::uint32_t id, bool on) {
  WorldState& w = state();
  for (int g = 0; g < 4; ++g) {
    const std::uint32_t group = g < 3 ? kFlagGroups[g] : foe_flag_group();
    if ((g == 3 && group == 0) || id / 1000 != group || w.flag_blocks[g] == nullptr) continue;
    std::uint8_t& byte = w.flag_blocks[g][(id % 1000) / 8];
    const auto bit = static_cast<std::uint8_t>(1u << (7 - id % 8));
    byte = on ? static_cast<std::uint8_t>(byte | bit) : static_cast<std::uint8_t>(byte & ~bit);
  }
}

// --flag-set's flag: of the second group, in the holder's fourth block (byte 15 of it, bit 4).
constexpr std::uint32_t kFlagLate = 7123;
void set_late_flag() { set_flag(kFlagLate, true); }

// Links records in the order of their groups into a balanced tree; answers its root.
FG::FlagNode* balanced(std::span<FG::FlagNode> records, FG::FlagNode* parent, FG::FlagNode* head) {
  if (records.empty()) return head;
  const std::size_t mid = records.size() / 2;
  FG::FlagNode& n = records[mid];
  n.parent = parent;
  n.left = balanced(records.first(mid), &n, head);
  n.right = balanced(records.subspan(mid + 1), &n, head);
  return &n;
}

FG::MarkLedgerImp* make_flag_store() {
  WorldState& w = state();
  auto* marks = make<FG::MarkLedgerImp>();
  auto* holder = static_cast<std::uint8_t*>(alloc_block(125 * 4));
  auto* own = static_cast<std::uint8_t*>(alloc_block(125));
  auto* head = make<FG::FlagNode>();
  auto* n0 = make<FG::FlagNode>();
  auto* n7 = make<FG::FlagNode>();
  auto* n4321 = make<FG::FlagNode>();
  // SAFETY: the block's address kept as a number, as a mode-2 descriptor holds it.
  const std::uint64_t own_at = reinterpret_cast<std::uintptr_t>(own);
  *head = FG::FlagNode{n0, n7, n4321, 0, 0, 0};
  *n7 = FG::FlagNode{n0, head, n4321, 7, 1, 3};  // mode 1: the block's index in the holder (the fourth block)
  *n0 = FG::FlagNode{head, n7, head, 0, 1, 0};
  *n4321 = FG::FlagNode{head, n7, head, 4321, 2, own_at};
  // --big-tree N: N more records, groups 4322 on, a chain down the right of the last record: each one's right is
  // the next larger (the last one's the head), its left the head, its parent the next smaller; the head's right,
  // the largest, is the chain's end.
  const std::uint32_t more = std::min<std::uint32_t>(options().big_tree, 32'000);
  if (more != 0) {
    auto* extra = static_cast<FG::FlagNode*>(alloc_block(sizeof(FG::FlagNode) * more));
    for (std::uint32_t i = 0; i < more; ++i) {
      FG::FlagNode* smaller = i == 0 ? n4321 : &extra[i - 1];
      FG::FlagNode* larger = i + 1 == more ? head : &extra[i + 1];
      extra[i] = FG::FlagNode{head, smaller, larger, 4322 + i, 1, 1};
    }
    n4321->right = &extra[0];
    head->right = &extra[more - 1];
  }
  // --foe-flag: one record more, for the flag's group, with a block of its own: the right of the first record below 7,
  // the left of the last between 7 and 4321, its right above.
  std::uint32_t foe = 0;
  if (const std::uint32_t group = foe_flag_group(); group != 0) {
    auto* block = static_cast<std::uint8_t*>(alloc_block(125));
    auto* n = make<FG::FlagNode>();
    // SAFETY: the block's address kept as a number, as a mode-2 descriptor holds it.
    FG::FlagNode* const above = group < 7 ? n0 : n4321;
    *n = FG::FlagNode{head, above, head, group, 2, reinterpret_cast<std::uintptr_t>(block)};
    (group > 7 && group < 4321 ? above->left : above->right) = n;
    if (group > 4321) head->right = n;
    w.flag_blocks[3] = block;
    foe = 1;
  }
  marks->map_head = head;
  marks->map_count = 3 + more + foe;
  if (options().full_tree && more == 0) {
    // The game's 11,928 records and ours: their groups 89 apart, up to those of the areas; each names the holder's
    // second block, which reads clear.
    std::map<std::uint32_t, std::pair<std::uint32_t, std::uint64_t>> groups;  // mode, value
    for (std::uint32_t k = 0; k < 11'928; ++k) groups[k * 89] = {1, 1};
    for (const FG::FlagNode* n : {n0, n7, n4321}) groups[n->key] = {n->mode, n->value};
    if (foe != 0) groups[foe_flag_group()] = {2, reinterpret_cast<std::uintptr_t>(w.flag_blocks[3])};
    const std::span<FG::FlagNode> records(
        static_cast<FG::FlagNode*>(alloc_block(sizeof(FG::FlagNode) * groups.size())), groups.size());
    std::size_t i = 0;
    for (const auto& [group, held] : groups) {
      records[i++] = FG::FlagNode{head, head, head, group, held.first, held.second};
    }
    head->parent = balanced(records, head, head);
    head->left = &records.front();
    head->right = &records.back();
    marks->map_count = groups.size();
  }
  marks->holder = holder;
  w.flag_blocks[0] = holder;
  w.flag_blocks[1] = holder + 125 * 3;
  w.flag_blocks[2] = own;
  for (const std::uint32_t id : kFlagsAlways) set_flag(id, true);
  return marks;
}

// One text table of groups of consecutive ids from their firsts, with the string `text_of` gives an id (none: its entry
// stays nothing).
template <class TextOf>
FG::PhraseTable* make_phrase_table(std::span<const std::pair<std::int32_t, std::int32_t>> groups, const TextOf& text_of) {
  std::uint32_t ids = 0;
  std::size_t strings = 0;
  for (const auto& [first, n] : groups) {
    ids += static_cast<std::uint32_t>(n);
    for (std::int32_t id = first; id < first + n; ++id) strings += 2 * (text_of(id).size() + 1);
  }
  const std::size_t entries_at = sizeof(FG::PhraseTable) + sizeof(FG::PhraseGroup) * groups.size();
  const std::size_t size = entries_at + 8 * std::size_t{ids} + strings;
  auto* base = static_cast<std::byte*>(alloc_block(size));
  auto* entries = reinterpret_cast<std::uint64_t*>(base + entries_at);
  auto* table = new (base) FG::PhraseTable{
      0, static_cast<std::uint32_t>(size), 0, static_cast<std::uint32_t>(groups.size()), ids, 0, entries, 0};
  std::byte* at = base + entries_at + 8 * std::size_t{ids};
  std::int32_t index = 0;
  std::size_t g = 0;
  for (const auto& [first, n] : groups) {
    const FG::PhraseGroup group{index, first, first + n - 1, 0};
    std::memcpy(base + sizeof(FG::PhraseTable) + sizeof group * g++, &group, sizeof group);
    for (std::int32_t id = first; id < first + n; ++id, ++index) {
      const std::u16string s = text_of(id);
      if (s.empty()) continue;
      entries[index] = static_cast<std::uint64_t>(at - base);
      std::memcpy(at, s.data(), 2 * s.size());
      at += 2 * (s.size() + 1);
    }
  }
  return table;
}

// A table of one group of consecutive ids from `first`, each with its string, and one more id with none.
FG::PhraseTable* make_phrases(std::int32_t first, std::initializer_list<const char16_t*> names) {
  const std::pair<std::int32_t, std::int32_t> group{first, static_cast<std::int32_t>(names.size()) + 1};
  return make_phrase_table(std::span(&group, 1), [&](std::int32_t id) {
    const auto i = static_cast<std::size_t>(id - first);
    return i < names.size() ? std::u16string(names.begin()[i]) : std::u16string();
  });
}

// A text table of several groups (for the tables' survey, which learns a table's shape from its
// groups): each a first id and how many; every seventh id has no string, the others an invented one.
FG::PhraseTable* make_phrase_groups(std::initializer_list<std::pair<std::int32_t, std::int32_t>> groups) {
  return make_phrase_table(std::span(groups.begin(), groups.size()), [](std::int32_t id) {
    std::u16string s;
    if (id % 7 == 0) return s;
    s = u"Invented phrase";
    for (std::int32_t i = 0; i < id % 5; ++i) s += u" and more";
    return s;
  });
}

FG::PhraseBookImp* make_phrase_book() {
  auto* book = make<FG::PhraseBookImp>();
  auto** tables = static_cast<FG::PhraseTable**>(alloc_block(sizeof(void*) * FG::kPhraseTables));
  tables[FG::kNpcNameTable] = make_phrases(1100, {u"Ash Warden", u"Brine Keeper", u"Cinder Monk"});
  tables[FG::kPlaceNameTable] = make_phrases(6100100, {u"Quiet Vale"});
  tables[3] = make_phrases(500, {u"Lantern Oil"});
  // Four more, for the tables' survey alone: nothing else reads them.
  tables[1] = make_phrase_groups({{100, 12}, {200, 1}, {300, 40}, {1000, 3}});
  tables[4] = make_phrase_groups({{10, 5}, {20, 5}, {90, 20}});
  tables[12] = make_phrase_groups({{5000, 2}, {5010, 2}, {5020, 2}, {5030, 300}, {9000, 1}});
  tables[20] = make_phrase_groups({{7000, 64}, {8000, 64}, {9100, 64}});  // the last: the bars' numbers (9100 on)
  if (options().shop) {  // --shop: the goods' names, short words and long ones
    tables[14] = make_phrases(2100, {u"Copper kettle", u"Storm lantern", u"Tide almanac", u"Sealed letter", u"Last loaf",
                                     u"Odd parcel", u"Bell without a tongue"});
    tables[10] = make_phrases(2100, {u"Boils water anywhere.", u"Burns in any wind."});
    tables[11] = make_phrases(2100, {u"A kettle beaten out of one sheet.\nIts maker signed it twice.", u"Made for the ferries.",
                                     u"The tides of nine harbours."});
  }
  if (options().items) {  // --items: the numbers of the sheet's gear and of its goods (an id that seven divides has none)
    tables[14] = make_phrase_groups({{2000, 3}});
    tables[15] = make_phrase_groups({{1000, 10}, {2000, 20}});
    tables[16] = make_phrase_groups({{1100000, 2}, {2200000, 1}});
    tables[17] = make_phrase_groups({{3300000, 1}, {3301000, 1}, {3302000, 1}, {3303000, 1}});
    tables[18] = make_phrase_groups({{4400, 5}});
  }
  book->shelves = static_cast<void**>(alloc_block(sizeof(void*)));
  book->shelves[0] = tables;
  book->shelf_count = 1;
  book->count = static_cast<std::int32_t>(FG::kPhraseTables);
  return book;
}

// One sheet's block, with room for `n` rows of `size` bytes: its header, its references as `id_of` gives the ids, and
// behind the rows its own name.
template <class IdOf>
std::uint8_t* make_sheet(std::uint32_t n, std::uint32_t size, std::string_view name, IdOf&& id_of) {
  const std::uint32_t data = sizeof(FG::ParamSheet) + n * sizeof(FG::ParamRowRef), end = data + n * size;
  auto* block = static_cast<std::uint8_t*>(alloc_block(end + name.size() + 1));
  auto* head = new (block) FG::ParamSheet{};
  head->row_count = static_cast<std::uint16_t>(n);
  head->data_end = end;
  head->type_off = end;
  std::memcpy(block + end, name.data(), name.size());
  head->data_off = data;
  auto* refs = reinterpret_cast<FG::ParamRowRef*>(block + sizeof(FG::ParamSheet));
  for (std::uint32_t i = 0; i < n; ++i) refs[i] = FG::ParamRowRef{id_of(i), 0, data + std::uint64_t{size} * i, end};
  return block;
}

// --line-sheet: the lines' sheet as the game holds it, and as it was made.
struct LineSheet {
  std::uint8_t* rows = nullptr;
  const FG::ParamRowRef* refs = nullptr;
  std::uint32_t n = 0, bytes = 0;
  std::vector<std::uint8_t> made;
  std::uint32_t changed = 0;  // of its words, at the frame before

  [[nodiscard]] std::uint32_t word(std::uint32_t row, std::uint32_t off) const {
    std::uint32_t v = 0;
    std::memcpy(&v, rows + std::size_t{row} * bytes + off, sizeof v);
    return v;
  }
  void spoken(std::uint32_t id) const {
    for (std::uint32_t i = 0; i < n; ++i) {
      if (refs[i].id != id) continue;
      // 0 none, 1 the row's own, 2 another number.
      const auto told = [&](std::uint32_t off) {
        const std::uint32_t is = word(i, off);
        return is == 0xFFFF'FFFFu ? 0 : std::memcmp(&is, made.data() + std::size_t{i} * bytes + off, sizeof is) == 0 ? 1 : 2;
      };
      fakegame::status("spoken text=%d voice=%d other=%d heard=%u", told(0x4), told(0x8), told(0xC),
                       word(i, 0x8));  // our own row's places
    }
  }
  // How long the line stands: as its voice's sound (--talk-run), nothing where that leads to none.
  [[nodiscard]] std::uint32_t lasts(std::uint32_t id, std::uint32_t own_ms) const {
    for (std::uint32_t i = 0; i < n; ++i) {
      if (refs[i].id != id) continue;
      const std::uint32_t voice = word(i, 0x8);
      if (std::memcmp(&voice, made.data() + std::size_t{i} * bytes + 0x8, sizeof voice) == 0) return own_ms;
      const auto& sounds = options().sounds;
      for (std::size_t k = 0; k + 1 < sounds.size(); k += 2) {
        if (sounds[k] == voice) return sounds[k + 1];
      }
      return 0;
    }
    return own_ms;
  }
  void frame() {
    std::uint32_t now = 0;
    if (std::memcmp(rows, made.data(), made.size()) != 0) {
      for (std::size_t i = 0; i < made.size(); i += 4) now += std::memcmp(rows + i, made.data() + i, 4) != 0 ? 1u : 0u;
    }
    if (now != changed) fakegame::status("sheet changed=%u last=%d", now, word(n - 1, 0x4) == 0xFFFF'FFFFu ? 1 : 0);
    changed = now;
  }
};
LineSheet g_lines;
const FG::ShopRow* g_shop_rows = nullptr;    // --shop: the two sheets' rows, for a page that takes runes
const FG::GoodsRow* g_goods_rows = nullptr;

// --talk-run: the talk as the game holds one, a line after another, each as long as its sound.
struct TalkRun {
  std::size_t at = 0, pressed = 0;
  std::uint64_t from_ms = 0, line_ms = 0;  // of the world: the talk's beginning, and the line's
  std::uint32_t lasts = 0;
  bool on = false, over = false;

  // The line said now, 0 for none.
  std::uint32_t step(std::uint64_t now_ms) {
    const auto& run = options().talk_run;
    const auto begin = [&](std::uint64_t ms) {  // the next one that lasts at all
      for (; 2 * at + 1 < run.size(); ++at) {
        const std::uint32_t id = run[2 * at], own = run[2 * at + 1];
        if (id != 0) g_lines.spoken(id);
        lasts = id == 0 ? own : g_lines.lasts(id, own);
        fakegame::status("talk_line n=%zu line=%u ms=%u at_ms=%llu", at + 1, id, lasts,
                         static_cast<unsigned long long>(ms - from_ms));
        line_ms = ms;
        if (lasts != 0) return;
      }
      over = true;
      fakegame::status("talk_over at_ms=%llu", static_cast<unsigned long long>(ms - from_ms));
    };
    if (over) return 0;
    if (!on) {
      on = true;
      from_ms = now_ms;
      begin(now_ms);
    }
    const auto& press = options().talk_press_ms;
    const bool key = pressed < press.size() && now_ms - from_ms >= press[pressed];
    if (key) ++pressed;
    if (!over && ((key && run[2 * at] != 0) || now_ms - line_ms >= lasts)) {
      ++at;
      begin(now_ms);
    }
    return over ? 0 : run[2 * at];
  }
};
TalkRun g_run;

// What stands in one cell of a shop's page: where it is among the player's things, its number in its list (a row of the
// shops' sheet, or its handle), what it is, and how many. Nothing in an empty one.
struct OnPage {
  std::uintptr_t at = 0;
  std::uint32_t number = 0, thing = 0, many = 0;
};
// The page's window as show_page tells of it, with these cells, the light on one of them and the kind over them.
void lay_page(std::uint8_t* window, std::span<const OnPage> all, std::uint32_t lit_cell, std::uint32_t kind, bool made) {
  const auto cells = static_cast<std::uint32_t>(all.size());
  const auto put = [](std::uint8_t* to, const auto& v) { std::memcpy(to, &v, sizeof v); };
  // SAFETY: a block's address kept as a number, as an object's pointer field holds it.
  const auto address = [](const void* p) { return reinterpret_cast<std::uintptr_t>(p); };
  std::uint8_t *const goods = window + 0x500, *const lit = window + 0x580, *const kinds = window + 0x700, *const row = window + 0x740,
                      *const list = window + 0x900;
  if (made) {
    std::memset(window, 0, 0x1000);
    put(window, address(&fg_static_gauges));
    put(window + 0x28, address(goods));
    put(goods + 0x10, address(lit));
    put(window + 0x48, address(kinds));
    put(kinds + 0x8, address(row));
    put(window + 0x60, address(list));
    put(goods + 0x20, address(window + 0x600));  // and the list's head: where it begins and where it ends
    put(window + 0x618, address(list));
    put(window + 0x620, address(list + std::size_t{0x20} * cells));
    put(lit + 0x24, cells);
    put(lit + 0x1C, 5u);
    put(lit + 0x20, 5u);
    put(row + 0x8, 5u);
    for (std::uint32_t c = 0; c < cells; ++c) {
      const OnPage& one = all[c];
      put(list + std::size_t{0x20} * c, one.at);
      put(list + std::size_t{0x20} * c + 0x8, one.number);
      put(list + std::size_t{0x20} * c + 0x10, one.thing);
      put(list + std::size_t{0x20} * c + 0x18, one.many);  // (right behind the number the two would be an address)
    }
  }
  const OnPage one = lit_cell < cells ? all[lit_cell] : OnPage{};
  put(lit + 0x18, lit_cell);
  put(lit + 0x40, one.number);
  put(lit + 0x48, one.at);
  put(row + 0x4, kind);
}

// --stall: the page that takes the keys. Its odd ways: 1, each good costs a rune more than its row says; 2, the light goes
// two places to the right; 3, another good is bought than the lit one; 4, it stands still.
struct Stall {
  static constexpr std::array<std::uint32_t, 12> kGoods{8, 9, 10, 0, 11, 12, 13, 6, 1, 2, 14, 15};  // of make_table_vault's
  static constexpr std::array<std::int8_t, 8> kOwn{1, 2, 0, -1, -1, 3, 4, 5};                       // of kThings
  static constexpr std::uint32_t kAcross = 5;
  bool up = false, sells = false;
  std::uint32_t lit = 0, opened = 0, done = 0;
  std::array<std::uint8_t*, 2> windows{};
  std::vector<OnPage> cells;

  [[nodiscard]] std::uint8_t* window() const noexcept { return windows[opened % 2]; }

  void open(bool to_sell) {
    up = true;
    sells = to_sell;
    lit = done = 0;
    for (auto*& one : windows) {
      if (one == nullptr) one = static_cast<std::uint8_t*>(alloc_block(0x1000));
    }
    ++opened;
    fill();
    lay_page(window(), cells, lit, 0, true);
    status("stall what=up sells=%d cells=%zu", sells ? 1 : 0, cells.size());
  }

  // Whether it still stands, after what was pressed since the last frame.
  bool step(const ListKeys& k) {
    const auto n = static_cast<std::uint32_t>(cells.size());
    const std::uint32_t before = lit, odd = options().stall_odd;
    for (std::uint32_t i = 0; i < k.right; ++i) lit = (lit + (odd == 2 ? 2 : 1)) % n;
    for (std::uint32_t i = 0; i < k.left; ++i) lit = (lit + n - 1) % n;
    for (std::uint32_t i = 0; i < k.down; ++i) lit = lit + kAcross < n ? lit + kAcross : lit % kAcross;
    for (std::uint32_t i = 0; i < k.up; ++i) lit = lit >= kAcross ? lit - kAcross : lit + (n - 1 - lit) / kAcross * kAcross;
    if (odd == 4) lit = before;
    if (k.up + k.down + k.left + k.right != 0) status("stall what=lit cell=%u", lit);
    bool again = false;
    for (std::uint32_t i = 0; i < k.choose; ++i) again = choose() || again;
    if (again) fill();
    if (k.back != 0) {
      up = false;
      status("stall what=closed done=%u cell=%u", done, lit);
      return false;
    }
    if (lit != before || again) lay_page(window(), cells, lit, 0, again);
    return true;
  }

 private:
  // The place among the player's things that one of kThings has.
  static std::uint8_t* place(const Carried& thing) { return state().bag + 24 * std::size_t{thing.row}; }

  void fill() {
    cells.clear();
    if (!sells) {
      for (const std::uint32_t g : kGoods) cells.push_back({0, g < 8 ? 100 + g : 300 + 7 * g, 0x4000'0000 + 2100 + g, 1});
      return;
    }
    for (const std::int8_t t : kOwn) {
      OnPage& one = cells.emplace_back();
      if (t < 0) continue;
      const Carried& thing = kThings[static_cast<std::size_t>(t)];
      std::uint32_t many = 0;
      std::memcpy(&many, place(thing) + 8, sizeof many);
      // SAFETY: a block's address kept as a number, as an object's pointer field holds it.
      if (many != 0) one = {reinterpret_cast<std::uintptr_t>(place(thing)), thing.handle, thing.number, many};
    }
  }

  bool choose() {
    auto* const ledger = static_cast<FG::SaveLedgerImp*>(fg_static_save_ledger);
    if (ledger == nullptr || ledger->f.hero == nullptr || lit >= cells.size() || cells[lit].thing == 0) return false;
    auto& runes = ledger->f.hero->h.runes;
    const std::uint32_t odd = options().stall_odd, at = odd == 3 ? (lit + 1) % static_cast<std::uint32_t>(cells.size()) : lit;
    const std::uint32_t good = cells[at].thing - 0x4000'0000 - 2100;  // (a sheet's row, for what the two sheets tell)
    if (!sells) {
      const auto price = static_cast<std::uint32_t>(g_shop_rows[good].price) + (odd == 1 ? 1u : 0u);
      const bool pays = runes >= price;
      if (pays) runes -= price;
      if (pays) ++done;
      status("stall what=%s cell=%u price=%u runes=%u", pays ? "bought" : "too_dear", at, price, runes);
      return false;  // what it has for sale has no end
    }
    const auto thing = std::ranges::find(kThings, cells[at].number, &Carried::handle);
    if (thing == kThings.end() || good >= 40) return false;
    std::uint32_t many = 0;
    std::memcpy(&many, place(*thing) + 8, sizeof many);
    --many;
    std::memcpy(place(*thing) + 8, &many, sizeof many);
    const auto sum = static_cast<std::uint32_t>(g_goods_rows[good].sell);
    runes += sum;
    ++done;
    status("stall what=sold cell=%u price=%u runes=%u left=%u", at, sum, runes, many);
    return true;
  }
};
Stall g_stall;

// --talk-keys: the talk's windows, one after the other, taking the keys the game read for them. On the game's own
// thread alone, as the reading is.
struct TalkWindows {
  ListKeys keys;              // read since the last frame
  std::size_t at = 0;         // which window, from 0
  std::uint32_t lit = 0;
  std::uint32_t chosen = 0;   // the last one's, once it has gone
  std::uint32_t others = 0;   // presses of any other key that the game saw while one was up
  float from = 0.0f, gone = -10.0f;
  bool up = false, over = false;
  bool page = false;          // --stall: one of its lines opened the page, and it still stands
  std::uint32_t act = 0;      // ... and which
  std::size_t said = 0;       // how many of --talk-says were typed
  float now = 0.0f;

  // Whether one is up at `s`, the world's seconds, with what its keys did.
  bool step(float s) {
    constexpr float kBetween = 1.5f;
    const auto& v = options().talk_windows;
    const ListKeys k = std::exchange(keys, ListKeys{});
    now = s;
    if (over || (at + 1) * 5 > v.size()) return false;
    const std::uint32_t* const w = &v[at * 5];
    if (page) {
      if (g_stall.step(k)) return false;
      page = false;  // the list is up again, with the line lit that opened it
      up = true;
      from = s;
      status("talk_window n=%zu what=again line=%u", at + 1, lit + 1);
      return true;
    }
    if (!up) {
      if (s < static_cast<float>(w[3]) || s < gone + kBetween) return false;
      up = true;
      lit = others = 0;
      from = s;
      status("talk_window n=%zu what=up kind=%u lines=%u", at + 1, w[0], w[1]);
      return true;  // what was pressed before it came up is none of its own
    }
    others += k.other + k.left + k.right + k.back;
    const std::uint32_t lines = w[1];
    for (std::uint32_t i = 0; i < k.down; ++i) lit = lit + 1 < lines ? lit + 1 : w[0] == 1 ? 0 : lit;
    for (std::uint32_t i = 0; i < k.up; ++i) lit = lit > 0 ? lit - 1 : w[0] == 1 ? lines - 1 : 0;
    if (k.up + k.down != 0) status("talk_window n=%zu what=lit line=%u", at + 1, lit + 1);
    const bool late = s >= from + static_cast<float>(w[4] - w[3]);
    if (k.choose == 0 && !late) return true;
    const std::size_t number = numbers_before() + lit;
    chosen = k.choose != 0 && number < options().talk_keys.size() ? options().talk_keys[number] : 0;
    status("talk_window n=%zu what=%s line=%u chosen=%u others=%u ms=%u", at + 1, k.choose != 0 ? "chosen" : "left",
           lit + 1, chosen, others, static_cast<unsigned>((s - from) * 1000.0f));
    up = false;
    const auto& stall = options().stall;
    if (const auto it = std::ranges::find(stall, chosen); k.choose != 0 && it != stall.end()) {
      page = true;
      act = chosen;
      g_stall.open(it != stall.begin());
      return false;
    }
    gone = s;
    ++at;
    over = (at + 1) * 5 > v.size();
    return false;
  }
  // What the player types now: the text of the window that is up, once, two seconds after it came.
  const std::wstring* says() {
    const auto& says = options().talk_says;
    if (!up || said > at || now < from + 2.0f) return nullptr;
    said = at + 1;
    return at < says.size() && says[at] != L"-" ? &says[at] : nullptr;
  }

 private:
  [[nodiscard]] std::size_t numbers_before() const {
    std::size_t n = 0;
    for (std::size_t i = 0; i < at; ++i) n += options().talk_windows[i * 5 + 1];
    return n;
  }
};
TalkWindows g_windows;

// --talk-waits: the talk's own clock, which stands just before its first talk until E is pressed while that is offered.
struct TalkClock {
  float behind = 0.0f;  // the world's, in seconds
  bool begun = false;

  float now(float s, std::uint32_t pressed) {
    const auto& o = options();
    if (!o.talk_waits || o.talk_spans.empty() || begun) return s - behind;
    const float from = static_cast<float>(o.talk_spans[0]);
    if (pressed != 0 && s - behind >= from - 6.0f) {
      begun = true;
      behind = s - from;
      status("talk_key what=begun at_ms=%u", static_cast<unsigned>(s * 1000.0f));
    } else if (s - behind >= from - 0.01f) {
      behind = s - (from - 0.01f);
    }
    return s - behind;
  }
};
TalkClock g_talk_clock;

// --save-rests: one save, 832 KiB: the plain part, the sealed one, zeros.
void write_save(const std::wstring& file, std::uint32_t number, std::uint64_t seal) {
  std::vector<std::uint8_t> bytes(832u * 1024u, 0);
  for (std::size_t i = 0; i < 64u * 1024u; i += 16) bytes[i] = static_cast<std::uint8_t>(number + i / 4096);
  std::uint64_t x = seal * 0x9E37'79B9'7F4A'7C15ull + 1;
  for (std::size_t i = 64u * 1024u; i < 704u * 1024u; i += 8) {
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    const std::uint64_t v = x * 0x2545'F491'4F6C'DD1Dull;
    std::memcpy(bytes.data() + i, &v, 8);
  }
  std::ofstream out(std::filesystem::path(file), std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  out.close();
  fakegame::status("saved n=%u ok=%d", number, out ? 1 : 0);
}

FG::TableVaultImp* make_table_vault() {
  auto* vault = make<FG::TableVaultImp>();
  const auto put = [&](std::uint32_t slot, const std::uint8_t* block) {
    auto* inner = make<FG::SheetCase>();
    inner->next = block;
    auto* shelf = make<FG::SheetCase>();
    shelf->next = inner;
    vault->list[slot].shelf = shelf;
  };
  constexpr std::uint32_t kRows = 24;  // six of the actors' kinds (fill_actor), and more that never stand anywhere
  std::uint8_t* npcs = make_sheet(kRows, sizeof(FG::NpcRow), "ACTOR_KIND_ROWS", [](std::uint32_t i) {
    return i < 6 ? 81000 + 100 * (i + 1) : 90000 + i;  // the actors' npc_param_ids first
  });
  for (std::uint32_t i = 0; i < kRows; ++i) {
    auto* row = new (npcs + sizeof(FG::ParamSheet) + kRows * sizeof(FG::ParamRowRef) + i * sizeof(FG::NpcRow)) FG::NpcRow{};
    row->name_id = static_cast<std::int32_t>(i < 6 ? 1100 + (i + 1) % 3 : 8000 + i);  // (8008, 8015, 8022: no string)
    row->team = static_cast<std::uint8_t>(10 + (i + 1) % 3);
    row->height = i == 0 ? 2.1f : 1.75f + 0.05f * static_cast<float>(i);  // the first is taller than most
  }
  put(FG::kNpcSheetSlot, npcs);
  // Two that a job's sheets are searched in. The resting places: a flag's number (the first six are of a group the
  // game keeps, and 7005 is set in the world), a text's (table 12), the map as the four bytes of its number, the
  // highest first, and where each stands, fifteen metres apart on a line through the player's ground; and a number of
  // their area's name, one to eight of them, which no table of text has. And the lines,
  // each with the number of its text (table 20).
  constexpr std::uint32_t kPlaces = 64, kPlaceBytes = 0x30, kLineRows = 700, kLineBytes = 0x10;
  const auto rows_of = [](std::uint8_t* block, std::uint32_t n) {
    return block + sizeof(FG::ParamSheet) + n * sizeof(FG::ParamRowRef);
  };
  std::uint8_t* const places = make_sheet(kPlaces, kPlaceBytes, "INVENTED_PLACES_ST", [](std::uint32_t i) { return 1 + i; });
  for (std::uint32_t i = 0; i < kPlaces; ++i) {
    std::uint8_t* const row = rows_of(places, kPlaces) + i * kPlaceBytes;
    const std::uint32_t flag = 7000 + i, text = 5030 + i;
    const std::uint8_t map[4] = {0x0A, 0x1B, 0, 0};
    const float at[3] = {15.0f * static_cast<float>(i), 12.0f, 200.0f};
    std::memcpy(row, &flag, 4);
    std::memcpy(row + 0x08, &text, 4);
    std::memcpy(row + 0x10, map, 4);
    std::memcpy(row + 0x14, at, sizeof at);
    const std::uint32_t area = 3'000'000 + i / 8;
    std::memcpy(row + 0x20, &area, 4);
  }
  put(4, places);
  std::uint32_t last_line = 0;
  std::uint8_t* const lines = make_sheet(kLineRows, kLineBytes, "INVENTED_LINES_ST", [&](std::uint32_t i) {
    return last_line = i < 20 ? 7000 + i : std::max(500'000 + i * (1 + i % 3), last_line + 1);  // (the talk's are 7001 on)
  });
  for (std::uint32_t i = 0; i < kLineRows; ++i) {
    const std::uint32_t text = 7000 + i % 64;
    std::memcpy(rows_of(lines, kLineRows) + i * kLineBytes + 4, &text, 4);
    if (options().line_sheet) {  // the voice, and both for the other body
      const std::uint32_t voice = 40'000 + i, text_f = 7000 + (i + 1) % 64, voice_f = 50'000 + i;
      std::uint8_t* const row = rows_of(lines, kLineRows) + i * kLineBytes;
      std::memcpy(row + 0x0, &text_f, 4);
      std::memcpy(row + 0x8, &voice, 4);
      std::memcpy(row + 0xC, &voice_f, 4);
    }
  }
  if (options().line_sheet) {
    g_lines.rows = rows_of(lines, kLineRows);
    g_lines.refs = reinterpret_cast<const FG::ParamRowRef*>(lines + sizeof(FG::ParamSheet));
    g_lines.n = kLineRows;
    g_lines.bytes = kLineBytes;
    g_lines.made.assign(g_lines.rows, g_lines.rows + std::size_t{kLineRows} * kLineBytes);
  }
  put(7, lines);
  if (options().shop) {
    constexpr std::uint32_t kShopRows = 60, kGoods = 40;
    std::uint8_t* const shops = make_sheet(kShopRows, sizeof(FG::ShopRow), "INVENTED_SHOPS_ST", [](std::uint32_t i) {
      return i < 8 ? 100 + i : 300 + 7 * i;
    });
    struct Good {
      std::int32_t price;
      std::uint32_t stock, offer;
      std::int16_t amount;
      std::uint8_t kind, coin;
      std::uint16_t set;
    };
    // Flags: 7005 is set in the world, 100 always; 7700 and those from 7600 on never.
    constexpr Good kStall[] = {{40, 0, 0, -1, 3, 0, 1},    {2000, 7600, 0, 3, 3, 0, 1}, {15, 0, 7005, -1, 3, 0, 5},
                               {90, 0, 7700, -1, 3, 0, 1}, {5, 100, 0, 1, 3, 0, 1},     {60, 0, 0, -1, 9, 0, 1},
                               {3, 0, 0, -1, 3, 2, 1},     {12, 0, 0, -1, 3, 0, 1}};
    for (std::uint32_t i = 0; i < kShopRows; ++i) {
      const Good& g = i < std::size(kStall) ? kStall[i] : kStall[0];
      new (rows_of(shops, kShopRows) + i * sizeof(FG::ShopRow))
          FG::ShopRow{static_cast<std::int32_t>(2100 + i), g.price, -1, g.stock, g.offer, g.amount, 0, g.kind, g.coin, 0, g.set,
                      {}, -1, {}};
    }
    put(FG::kShopSlot, shops);
    g_shop_rows = reinterpret_cast<const FG::ShopRow*>(rows_of(shops, kShopRows));
    std::uint8_t* const goods = make_sheet(kGoods, sizeof(FG::GoodsRow), "INVENTED_GOODS_ST", [](std::uint32_t i) { return 2100 + i; });
    for (std::uint32_t i = 0; i < kGoods; ++i) {
      auto* const row = new (rows_of(goods, kGoods) + i * sizeof(FG::GoodsRow)) FG::GoodsRow{};
      row->icon = static_cast<std::uint16_t>(i == 0 ? 30 : i == 1 ? 7 : 900 + i);  // two that an invented game has
      // The stall's own stand in the table's order; the others are of six groups, and the last group comes first.
      row->group = static_cast<std::uint8_t>(i == 2 ? 12 : i < 8 ? 0 : 20 + i % 6);
      row->order = static_cast<std::int32_t>(i < 8 ? 1 + i : 1000 * (6 - i % 6) + i);
      row->sell = std::array{10, 20, -1, 10, 0, 50, 5, 10}[i % 8];
    }
    put(FG::kGoodsSlot, goods);
    g_goods_rows = reinterpret_cast<const FG::GoodsRow*>(rows_of(goods, kGoods));
  }
  // Three more, for the tables' survey alone: invented rows of a constant size, by rising ids.
  const std::array<std::array<std::uint32_t, 4>, 3> more{{{0, 12, 0x20, 10}, {1, 200, 0x40, 1000}, {2, 9, 0x18, 70000}}};
  for (const auto& [slot, n, size, first] : more) {
    std::uint32_t last = first - 1;
    put(slot, make_sheet(n, size, "INVENTED_SHEET_ST", [&, begin = first](std::uint32_t i) {
          return last = std::max(begin + i * (1 + i % 3), last + 1);
        }));
  }
  vault->table_count = FG::kSheets;
  return vault;
}

void set_screen(std::int32_t screen) {
  if (auto* menu = get<FG::MenuDeskImp>(fg_get_menu)) menu->screen_state = screen;
}

void apply_session() {
  WorldState& w = state();
  if (auto* lobby = get<FG::LobbyWardenImp>(fg_get_lobby)) lobby->lobby_state = w.online ? 12 : 10;
  if (auto* ledger = static_cast<FG::SaveLedgerImp*>(fg_static_save_ledger); ledger && ledger->f.hero) {
    ledger->f.hero->h.multiplay_role = w.online ? 3 : 2;
    ledger->f.hero->h.is_my_world = w.online ? 0 : 1;
  }
}

void fill_actor(FG::Actor& a, std::uint32_t index, std::uint32_t generation, FG::ActorParts* parts) {
  a.a.entity_id = 20000 + index;
  a.a.model = options().joints.empty() ? 0x1100 + 0x10 * (index % 5) : 0;  // --joints: the common human body
  if (options().joints.size() == 3 && options().joints[2] == 1 && index != 0) a.a.model = FG::kFrameModel;
  a.a.handle = options().sets != 0 && index != 0 ? set_handle(index) : make_handle(index, generation);
  a.a.npc_param_id = index == 0 ? 0 : 81000 + 100 * index;
  // --near-rig: the third of a kind that can speak; with --joints too of none, and only the offered talk tells it.
  if (index == 3 && !options().near_rig.empty() && options().joints.empty()) a.a.npc_param_id = 523'990'000;
  if (index != 0 && index <= options().near_rows.size()) a.a.npc_param_id = options().near_rows[index - 1];  // --near-rows
  a.a.chr_type = index == 0 ? 0 : 2 + static_cast<std::int32_t>(index % 2);
  a.a.block_id = 0x0A1B0000u | (options().one_block ? 0u : index);  // --one-block: the player's (program.hpp)
  a.a.team = static_cast<std::uint8_t>(index == 0 ? 1 : 10 + index % 3);
  if (index != 0 && index == options().foe_actor) a.a.team = 6;  // --foe-actor: a hostile team (program.hpp)
  a.a.flags = static_cast<std::uint8_t>((1u << FG::kActorOnScreenBit) | (1u << FG::kActorOnBit));
  a.a.parts = parts;
}

// --near-visit: the body of one who invades, as it is at this second of the world.
void visit(FG::ActorFields& a) {
  const std::vector<std::uint32_t>& at = options().near_visit;
  const auto past = [&](std::size_t i) { return state().world_s >= static_cast<float>(at[i]); };
  const std::int32_t type = past(2) ? 9 : past(0) ? 21 : 5;
  if (a.chr_type != type) status("near_visit type=%d", type);
  a.chr_type = type;
  a.team = type == 21 ? 16 : 27;
  const auto on = static_cast<std::uint8_t>(1u << FG::kActorOnBit);
  a.flags = static_cast<std::uint8_t>(past(0) ? a.flags | on : a.flags & ~on);
  if (past(1)) {
    a.parts->vitals->hp = 0;
    a.flags = static_cast<std::uint8_t>(a.flags | (1u << FG::kActorDeadBit));
  }
}

// `how`: --near-list's (program.hpp); 0, the list as the game leaves it.
void rebuild_near(std::uint32_t how = 0) {
  WorldState& w = state();
  auto* roster = get<FG::ActorRosterImp>(fg_get_roster);
  if (roster == nullptr) return;
  FG::NearEntry* begin = roster->f.near_begin;
  std::size_t n = 0;
  if (w.player != nullptr) {
    const float* pp = w.player->a.parts->motion->pos;
    // --screen-from-s, --screen-to-s: while the tester looks around, a character is on screen for two seconds and
    // off for two, each in its own turn; at any other time by its distance.
    const bool looking = options().screen_to_s != 0 && w.world_s >= static_cast<float>(options().screen_from_s) &&
                         w.world_s < static_cast<float>(options().screen_to_s);
    std::uint32_t index = 0;
    for (FG::Actor* npc : w.npcs) {
      const float* p = npc->a.parts->motion->pos;
      const float dx = p[0] - pp[0], dy = p[1] - pp[1], dz = p[2] - pp[2];
      const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
      const bool apart = index + 1 == options().near_apart;
      const std::vector<std::uint32_t>& invader = options().near_left;
      if (apart && !invader.empty()) {
        npc->a.chr_type = static_cast<std::int32_t>(invader[0]);
        npc->a.team = static_cast<std::uint8_t>(invader[1]);
      }
      const bool visits = apart && !options().near_visit.empty();
      if (visits) visit(npc->a);
      const bool fallen = npc == w.npcs[0] && (npc->a.flags & (1u << FG::kActorDeadBit)) != 0;
      const auto before = [&](const std::vector<std::uint32_t>& who, float later) {
        return who.empty() || w.world_s < static_cast<float>(who[2]) + later;
      };
      const bool away = apart && (visits ? before(options().near_visit, 0.2f) : before(invader, 0.0f));
      const bool left_out = options().sets != 0 && (index == 6 || (fallen && !options().bar_span.empty()) || away);
      if (!left_out && (!options().summons_apart || npc->a.chr_type != 19)) {
        begin[n++] = FG::NearEntry{npc, npc == w.at_hand ? -1.0f : d, 0};  // the game's own way with the one at hand
      }
      const bool on = looking ? (static_cast<std::uint32_t>(w.world_s / 2.0f) + index) % 2 == 0 : d < 30.0f;
      npc->a.flags = static_cast<std::uint8_t>(on ? (npc->a.flags | (1u << FG::kActorOnScreenBit))
                                                  : (npc->a.flags & ~(1u << FG::kActorOnScreenBit)));
      ++index;
    }
  }
  std::sort(begin, begin + n, [](const FG::NearEntry& l, const FG::NearEntry& r) { return l.distance < r.distance; });
  if (how == 1 && n > 1) {
    begin[n - 1].distance = 90.0f;
    std::rotate(begin, begin + n - 1, begin + n);
  }
  for (std::size_t k = 0; how == 3 && k < n; ++k) begin[k].distance = -1.0f;
  roster->f.near_end = how == 2 ? begin : begin + n;
  if (options().sets != 0) fill_sets(roster, w.npcs);
}

// --near-rig: a body's joints and the mark over its head, made at the first call.
void pose_rig(FG::Actor& actor, bool sits) {
  if (actor.a.rig == nullptr) {
    actor.a.rig = make<FG::Rig>();
    actor.a.rig->joints = static_cast<FG::RigJoint*>(static_cast<void*>(make<std::array<FG::RigJoint, FG::kRigJoints>>()));
    actor.a.rig->mark = make<FG::RigMark>();
    actor.a.parts->motion->turns[0][3] = 1.0f;  // its turn, the four numbers before its place: none, (0, 0, 0, 1)
  }
  const float head = sits ? 0.85f : 1.6f;
  for (std::uint32_t k = 0; k < FG::kRigJoints; ++k) {
    const float up = k == FG::kRigHead ? head : 0.04f * head * static_cast<float>(std::min(k, 24u));
    actor.a.rig->joints[k] = {{0.02f, up, 0.05f, 1.0f}, {0.0f, 0.6f, 0.0f, 0.8f}, {1.0f, 1.0f, 1.0f, 1.0f}};
  }
  const float* pos = actor.a.parts->motion->pos;
  float* at = actor.a.rig->mark->at;
  at[0] = pos[0] + 0.05f, at[1] = pos[1] + head + 0.1f, at[2] = pos[2] + 0.02f, at[3] = 1.0f;
}

// The player's limbs, which their outline is read from: how far to the right of the middle and how high over the feet.
struct Limb {
  std::uint32_t joint;
  float aside, up;
};
constexpr std::array<Limb, 14> kLimbs{{{18, 0.0f, 0.95f},
                                       {21, 0.0f, 1.17f},
                                       {23, -0.18f, 1.3f},
                                       {27, -0.27f, 1.03f},
                                       {29, -0.3f, 0.8f},
                                       {51, 0.18f, 1.3f},
                                       {55, 0.27f, 1.03f},
                                       {57, 0.3f, 0.8f},
                                       {99, -0.1f, 0.9f},
                                       {102, -0.1f, 0.46f},
                                       {104, -0.1f, 0.22f},
                                       {112, 0.1f, 0.9f},
                                       {115, 0.1f, 0.46f},
                                       {117, 0.1f, 0.22f}}};
void place_limbs(FG::Actor& actor, float turn) {
  const float* pos = actor.a.parts->motion->pos;
  const float c = std::cos(turn), s = std::sin(turn);
  for (const Limb& l : kLimbs) {
    actor.a.figure->stance->joints[l.joint] = {{{c, 0.0f, s, pos[0] + 0.03f + c * l.aside},
                                                {0.0f, 1.0f, 0.0f, pos[1] + l.up},
                                                {-s, 0.0f, c, pos[2] + 0.02f - s * l.aside}}};
  }
}

// --joints: where a body's joints are in the world now, the table made at the first call.
void place_joints(FG::Actor& actor, bool sits, float turn) {
  if (actor.a.figure == nullptr) {
    actor.a.figure = make<FG::Figure>();
    actor.a.figure->stance = make<FG::Stance>();
    actor.a.figure->stance->joints = static_cast<FG::StanceJoint*>(
        static_cast<void*>(make<std::array<FG::StanceJoint, FG::kStanceJoints>>()));
  }
  // The same figure once more where the game's own body has it, for a walk that enters by that pointer alone (package
  // 68's job): past a small body's end, in the page of its own that every body here has (alloc_block).
  static_assert(sizeof(FG::PlayerActor) <= 0x1000 && FG::kFigureInGame + sizeof(void*) <= 0x1000);
  std::memcpy(static_cast<std::byte*>(static_cast<void*>(&actor)) + FG::kFigureInGame, &actor.a.figure, sizeof(void*));
  const float* pos = actor.a.parts->motion->pos;
  const float head = sits ? 0.65f : 1.48f, c = std::cos(turn), s = std::sin(turn);
  for (std::uint32_t k = 0; k < FG::kStanceJoints; ++k) {
    const float up = k == FG::kStanceHead   ? head
                     : k == FG::kStanceNeck ? head - 0.105f
                                            : 0.01f * static_cast<float>(k);
    actor.a.figure->stance->joints[k] = {{{c, 0.0f, s, pos[0] + 0.03f}, {0.0f, 1.0f, 0.0f, pos[1] + up},
                                          {-s, 0.0f, c, pos[2] + 0.02f}}};
  }
}

bool g_body_turned = false;
bool g_body_away = false;       // anywhere but at rest
bool g_compass_away = false;    // --compass-switch: off, and not by the game
std::uint32_t g_compass_out = 0;       // so many times so far, and the world's frame of the last
std::uint64_t g_compass_out_at = 0;
std::uint32_t g_body_out = 0;  // so many times it has got an eighth round away

// --turns: the third character near in the middle of the player's circle, their back to the player at first, and the
// four places of their body's heading, read and brought up to the body as drawn once a frame (program.hpp).
void turn_body(FG::Actor& actor, std::uint32_t how, std::uint64_t frame) {
  FG::ActorParts* const parts = actor.a.parts;
  auto* const part = static_cast<FG::TurnPart*>(parts->more[6]);
  constexpr std::array<float, 4> kRest{0.0f, 0.70710677f, 0.0f, 0.70710677f};  // a quarter round
  static const void* whose = nullptr;
  static std::array<float, 4> drawn{}, last{};  // the body as drawn now, and in the frame before
  static int told = 0;
  static bool counted = false;
  float* const pos = parts->motion->pos;
  pos[0] = 100.0f, pos[1] = 12.0f, pos[2] = 200.0f;
  const auto put = [](float (&to)[4], const std::array<float, 4>& is) { std::copy(is.begin(), is.end(), to); };
  const bool follows = whose == part && (how == 1 || how == 4);
  if (whose != part) {
    whose = part;
    drawn = last = kRest;
    told = 0;
    put(part->turns[1], kRest);
  } else if (follows) {
    std::copy_n(parts->motion->turns[0], 4, drawn.begin());
  } else if (how == 3 && !std::equal(last.begin(), last.end(), part->turns[1])) {
    std::copy_n(part->turns[1], 4, drawn.begin());
  }
  // Not written back where it was just read: one who turned them meanwhile would find the way of a moment ago.
  if (!follows) put(parts->motion->turns[0], drawn);
  put(parts->motion->turns[1], how == 1 || how == 4 ? last : drawn);
  constexpr std::array<float, 4> kNone{};
  put(part->turns[0], how == 4 ? kNone : drawn);
  put(part->turns[1], how == 4 ? kNone : how == 1 ? last : drawn);
  last = drawn;
  float off = 2.0f * (std::atan2(drawn[1], drawn[3]) - std::atan2(kRest[1], kRest[3])) * 180.0f / kPi;
  off -= 360.0f * std::round(off / 360.0f);
  const int now = static_cast<int>(std::lround(off));
  g_body_away = drawn != kRest;
  if (std::abs(now) >= 45 && !counted) ++g_body_out;
  counted = g_body_away && (counted || std::abs(now) >= 45);
  g_body_turned = std::abs(now) >= 45;
  if (std::abs(now - told) >= 15 || (now == 0 && told != 0 && drawn == kRest)) {
    told = now;
    status("faces who=3 off=%d frame=%llu", now, static_cast<unsigned long long>(frame));
  }
}

// --joints S,E,1: the same for a body of the second table, which turns about its own feet with its joints.
void place_frame(FG::Actor& actor, bool sits, float turn) {
  if (actor.a.figure == nullptr) {
    actor.a.figure = make<FG::Figure>();
    actor.a.figure->frame = make<FG::Frame>();
    actor.a.figure->frame->joints =
        static_cast<FG::RigJoint*>(static_cast<void*>(make<std::array<FG::RigJoint, FG::kStanceJoints>>()));
  }
  const std::array<float, 4> turned{0.0f, std::sin(turn / 2.0f), 0.0f, std::cos(turn / 2.0f)};
  std::copy(turned.begin(), turned.end(), actor.a.parts->motion->turns[0]);  // 0x20 before its place, as in the game
  const float head = sits ? 0.65f : 1.48f;
  for (std::uint32_t k = 0; k < FG::kStanceJoints; ++k) {
    const float up = k == FG::kStanceHead   ? head
                     : k == FG::kStanceNeck ? head - 0.105f
                                            : 0.01f * static_cast<float>(k);
    actor.a.figure->frame->joints[k] = {{0.0f, up, 0.25f, 1.0f}, {0.0f, 0.6f, 0.0f, 0.8f}, {1.0f, 1.0f, 1.0f, 1.0f}};
  }
}

void spawn() {
  WorldState& w = state();
  ++w.generation;
  w.player = make<FG::PlayerActor>();
  fill_actor(*w.player, 0, w.generation, make_parts(1200, 1100));
  if (w.levelled) w.player->a.parts->vitals->max_fp += 10;
  if (w.levelled && fakegame::options().level_both) w.player->a.parts->vitals->max_stamina += 8;
  w.player->p.mount_state = 0;
  w.parts.push_back(w.player->a.parts);
  const std::uint32_t count = std::min<std::uint32_t>(options().actors, FG::kMaxNear - 1);
  for (std::uint32_t i = 0; i < count; ++i) {
    const auto max_hp = static_cast<std::int32_t>(400 + 150 * i);
    const std::int32_t hp = i == 3 ? 0 : max_hp - static_cast<std::int32_t>(37 * i);
    FG::ActorParts* parts = make_parts(max_hp, hp);
    FG::Actor* npc = nullptr;
    switch (i % 4) {
      case 0: npc = make<FG::NpcActor>(); break;
      case 1: npc = make<FG::BeastActor>(); break;
      case 2: npc = make<FG::MountActor>(); break;
      default: npc = make<FG::Actor>(); break;
    }
    fill_actor(*npc, i + 1, w.generation, parts);
    // --offer: the two characters the talks are held with have a speech part of their own (the parts' 0x50).
    if (options().offer && (i == 2 || i == 3)) parts->more[5] = make<FG::SpeakPart>();
    if (options().turns != 0 && i == 2) parts->more[6] = make<FG::TurnPart>();  // --turns: the parts' 0x58
    if (hp == 0) npc->a.flags = static_cast<std::uint8_t>(npc->a.flags | (1u << FG::kActorDeadBit));
    w.npcs.push_back(npc);
    w.parts.push_back(parts);
    const float ring = options().near_ring ? 2.0f + 2.0f * static_cast<float>(i)   // --near-ring (program.hpp)
                                           : static_cast<float>(options().ring_from) + 3.0f * static_cast<float>(i);
    w.motion.push_back(NpcMotion{ring, 0.7f * static_cast<float>(i), 0.3f + 0.05f * static_cast<float>(i)});
  }
  auto* roster = get<FG::ActorRosterImp>(fg_get_roster);
  roster->f.main_player = w.player;
  roster->f.players[0] = FG::PlayerSlot{w.player, 0};
  roster->f.player_count = 1;
  rebuild_near();
}

void despawn() {
  WorldState& w = state();
  if (auto* roster = get<FG::ActorRosterImp>(fg_get_roster)) {
    roster->f.main_player = nullptr;
    roster->f.players[0] = FG::PlayerSlot{nullptr, 0};
    roster->f.player_count = 0;
    roster->f.near_end = roster->f.near_begin;
  }
  w.at_hand = nullptr;
  if (auto* gauges = static_cast<FG::GaugeBoardImp*>(fg_static_gauges)) gauges->prompt_for = nullptr;
  for (FG::Actor* npc : w.npcs) retire(npc, nullptr);
  if (w.player != nullptr) retire(w.player, nullptr);
  for (FG::ActorParts* parts : w.parts) free_parts(parts);
  w.npcs.clear();
  w.motion.clear();
  w.parts.clear();
  w.player = nullptr;
}

// --late-statics (program.hpp): the statics that hold nothing until a save is loaded, and those that hold nothing only
// in the program's first moments.
void** late_static(std::size_t i) {
  static void** const kLate[] = {&fg_static_roster,  &fg_static_gauges, &fg_static_run_warden, &fg_static_sky,
                                 &fg_static_lobby,   &fg_static_marks,  &fg_static_menu,       &fg_static_veil,
                                 &fg_static_eye,     &fg_static_tables, &fg_static_phrases,    &fg_static_field_plot};
  return i < sizeof kLate / sizeof kLate[0] ? kLate[i] : nullptr;
}
constexpr std::size_t kLateUntilAWorld = 4;  // the first four: until a save is loaded

void hold_statics(std::size_t n) {
  for (std::size_t i = 0; i < n && late_static(i) != nullptr; ++i) {
    void** const slot = late_static(i);
    if (*slot == nullptr) continue;
    state().held.emplace_back(slot, *slot);
    *slot = nullptr;
  }
}

// Back in their places: all of them, or those that the title already has.
void give_statics(bool all) {
  std::vector<std::pair<void**, void*>> kept;
  for (const auto& [slot, object] : state().held) {
    bool late = false;
    for (std::size_t i = 0; i < kLateUntilAWorld; ++i) late = late || late_static(i) == slot;
    if (late && !all) {
      kept.emplace_back(slot, object);
    } else {
      *slot = object;
    }
  }
  state().held = std::move(kept);
  status("statics %s", all ? "all" : "title");
}

void enter(Phase phase, std::uint64_t frame) {
  WorldState& w = state();
  if (options().late_statics != 0 && phase != Phase::Title && !w.held.empty()) give_statics(phase == Phase::World);
  if (phase == Phase::Loading || (phase == Phase::Title && w.retitled)) despawn();  // back at the title: no world
  w.phase = phase;
  w.phase_frames = 0;
  // --slot-by-state: the save's slot is known only in the world.
  if (options().slot_by_state && fg_static_run_warden != nullptr) {
    const std::int32_t slot = w.retitled ? 2 : static_cast<std::int32_t>(options().first_slot);
    static_cast<FG::RunWardenImp*>(fg_static_run_warden)->f.save_slot = phase == Phase::World ? slot : -1;
    // --slot-copy: another object, of another class, holds the same number in the world.
    if (options().slot_copy && fg_static_field_plot != nullptr) {
      static_cast<FG::FieldPlotImp*>(fg_static_field_plot)->f.spare[1] =
          phase == Phase::World ? static_cast<std::uint32_t>(slot) : 0u;
    }
  }
  set_flag(kFlagWorld, phase == Phase::World);
  switch (phase) {
    case Phase::Title:
      set_screen(1);
      if (options().late_statics != 0) hold_statics(w.retitled ? kLateUntilAWorld : ~std::size_t{0});
      break;
    case Phase::Loading: set_screen(2); ++w.stats.loads; break;
    case Phase::World:
      spawn();
      hub_world_loaded();  // spike.12: the words the world adds to the manager's map, at its first load
      set_screen(4);
      w.world_frames = 0;
      break;
    case Phase::Boot: break;
  }
  if (phase == Phase::World) {
    status("phase world frame=%llu player=%p actors=%zu", static_cast<unsigned long long>(frame),
           static_cast<const void*>(w.player), w.npcs.size());
  } else {
    status("phase %s frame=%llu", phase_name(phase), static_cast<unsigned long long>(frame));
  }
}

void go_online(std::uint64_t frame) {
  state().online = true;
  apply_session();
  status("session online frame=%llu", static_cast<unsigned long long>(frame));
}

}  // namespace

const char* phase_name(Phase p) {
  switch (p) {
    case Phase::Boot: return "boot";
    case Phase::Title: return "title";
    case Phase::Loading: return "loading";
    case Phase::World: return "world";
  }
  return "?";
}

Phase world_phase() { return state().phase; }
float world_seconds() { return state().phase == Phase::World ? state().world_s : 0.0f; }
WorldStats world_stats() { return state().stats; }

void world_publish_hinstance(HINSTANCE instance) { (void)fg_boot_publish_instance(instance); }

namespace {

// --own-things: whether the head piece is on, by its handle and its number, as the game keeps both.
void wear_head(std::uint8_t* sheet, bool on) {
  const std::uint32_t handle = on ? kThings[kOnHead].handle : 0, number = on ? kThings[kOnHead].number & 0x0FFF'FFFFu : 10'000;
  std::memcpy(sheet + 0x340 + 4 * 12, &handle, 4);
  std::memcpy(sheet + 0x398 + 4 * 12, &number, 4);
}

void fill_bag(std::uint8_t* sheet) {
  constexpr std::uint32_t kRooms = 2688, kMore = 300, kMoreFrom = 700;
  std::uint8_t* const bag = static_cast<std::uint8_t*>(alloc_block(std::size_t{24} * kRooms));
  std::memset(bag, 0, std::size_t{24} * kRooms);
  state().bag = bag;
  const auto place = [&](const Carried& one) {
    const std::array<std::uint32_t, 3> words{one.handle, one.number, one.many};
    std::memcpy(bag + 24 * std::size_t{one.row}, words.data(), sizeof words);
  };
  for (const Carried& one : kThings) place(one);
  for (std::uint32_t i = 0; i < kMore; ++i) place({kMoreFrom + 2 * i, 0xB000'2000u + i, 0x4000'2000u + i, 1 + i % 9});
  std::memset(sheet + 0x340, 0, 4 * 22);
  std::memset(sheet + 0x398, 0xFF, 4 * 22);
  std::memcpy(sheet + 0x340 + 4, &kThings[kInHand].handle, 4);
  std::memcpy(sheet + 0x398 + 4, &kThings[kInHand].number, 4);
  wear_head(sheet, true);
  const std::uint32_t rooms = kRooms, used = static_cast<std::uint32_t>(kThings.size()) + kMore;
  std::memcpy(sheet + 0x414, &rooms, 4);
  std::memcpy(sheet + 0x418, &bag, sizeof bag);
  std::memcpy(sheet + 0x420, &used, 4);
}

}  // namespace

void world_create_singletons() {
  hub_create();
  auto* roster = make<FG::ActorRosterImp>();
  auto* entries = static_cast<FG::NearEntry*>(alloc_block(sizeof(FG::NearEntry) * FG::kMaxNear));
  roster->f.near_begin = entries;
  roster->f.near_end = entries;
  roster->f.near_cap = entries + FG::kMaxNear;
  roster->f.players = static_cast<FG::PlayerSlot*>(alloc_block(sizeof(FG::PlayerSlot) * 4));
  roster->f.summons = static_cast<std::uint64_t*>(alloc_block(sizeof(std::uint64_t) * 8));
  roster->f.allies = static_cast<FG::PlayerSlot*>(alloc_block(sizeof(FG::PlayerSlot) * 4));
  fg_static_roster = roster;
  fg_static_lobby = make<FG::LobbyWardenImp>();
  fg_static_marks = make_flag_store();
  if (const std::uint32_t wide = options().wide_hud; wide != 0) {
    // --wide-hud: the board at the start of a block of 64 KiB; from 0x1000 on, words that point to blocks of 1 KiB.
    auto* room = static_cast<std::uint8_t*>(alloc_block(0x10000));
    fg_static_gauges = new (room) FG::GaugeBoardImp();
    auto* kids = static_cast<std::uint8_t*>(alloc_block(std::size_t{wide} * 0x400));
    for (std::uint32_t i = 0; i < wide; ++i) {
      // SAFETY: a block's address kept as a number, as an object's pointer field holds it.
      const auto at = reinterpret_cast<std::uintptr_t>(kids + std::size_t{i} * 0x400);
      std::memcpy(room + 0x1000 + std::size_t{8} * i, &at, sizeof at);
      const std::uint32_t number = 7 + i;  // something small in each
      std::memcpy(kids + std::size_t{i} * 0x400 + 0x10, &number, sizeof number);
    }
    state().hud_kid = kids + 5 * 0x400;
  } else if (!options().view_turns.empty()) {
    // --view-turns: the board, then a film (0x1078, beside the heading), its clip (0x40, with the size of its room beside
    // it) and the clip's strip (0x18).
    auto* room = static_cast<std::uint8_t*>(alloc_block(0x10000));
    fg_static_gauges = new (room) FG::GaugeBoardImp();
    std::array<std::uint8_t*, 3> behind{};
    for (auto*& one : behind) one = static_cast<std::uint8_t*>(alloc_block(0x200));
    std::uint8_t* from = room;
    for (std::size_t i = 0; i < behind.size(); ++i) {
      // SAFETY: a block's address kept as a number, as an object's pointer field holds it.
      const auto at = reinterpret_cast<std::uintptr_t>(behind[i]);
      std::memcpy(from + std::array{0x1078, 0x40, 0x18}[i], &at, sizeof at);
      from = behind[i];
    }
    const std::array<float, 2> size{1920.0f, 1080.0f};
    std::memcpy(behind[1] + 0x30, size.data(), sizeof size);
    if (options().compass_switch != 0) {
      const float across = -140.0f, down = -8700.0f;  // in twentieths, as two rows of four hold them
      std::memcpy(behind[1] + 0x8C, &across, sizeof across);
      std::memcpy(behind[1] + 0x9C, &down, sizeof down);
    }
    state().compass = room;
    state().strip = behind[2];
  } else {
    fg_static_gauges = make<FG::GaugeBoardImp>();
  }
  if (!options().list_marker.empty()) {
    state().desk = static_cast<std::uint8_t*>(alloc_block(0x4000));
    for (auto*& one : state().windows) one = static_cast<std::uint8_t*>(alloc_block(0x1000));
    for (std::size_t i = 1; i < options().list_marker.size() && state().keeper == nullptr; i += 2) {
      if (options().list_marker[i] >= kBuying) state().keeper = static_cast<std::uint8_t*>(alloc_block(0x1000));
    }
  }
  auto* menu = state().desk != nullptr ? new (state().desk) FG::MenuDeskImp() : make<FG::MenuDeskImp>();
  menu->popup = make<FG::PopupState>();
  fg_static_menu = menu;
  fg_static_veil = make<FG::VeilKeeperImp>();
  fg_static_sky = make<FG::SkyClockImp>();
  auto* eye = make<FG::EyeRigImp>();
  eye->view = make<FG::ViewData>();
  for (int i = 0; i < 4; ++i) eye->view->matrix[i * 5] = 1.0f;  // identity rotation
  eye->view->fov = 0.9f;
  eye->view->aspect = 16.0f / 9.0f;
  if (options().no_camera) eye->view = nullptr;  // --no-camera: the camera holds no view, so its group reads nothing
  fg_static_eye = eye;
  fg_static_tables = make_table_vault();
  fg_static_phrases = make_phrase_book();
  // The decoys' statics hold objects of their own, so that each would resolve if its site were believed.
  // --day-book: a plain block in the first decoy's place, which the clock's task keeps the time in.
  fg_static_duplicata_a = options().day_book ? alloc_block(0x40) : static_cast<void*>(make<FG::Prop>());
  fg_static_duplicata_b = make<FG::Prop>();
  fg_static_strayling = make<FG::Prop>();

  // The AOB statics: the ledger (with the hero sheet and the settings), the warden and the plot.
  // --wide-sheet: each of the two lies at the start of 68 KiB that is full of small numbers after it (every 32-bit
  // field from 1 to 5,000), as the game's objects lie among others in its heap.
  const auto wide = [](std::size_t own) {
    constexpr std::size_t kZone = 0x11000;
    auto* zone = static_cast<std::uint8_t*>(alloc_block(kZone));
    for (std::size_t at = (own + 7) & ~std::size_t{7}; at + 4 <= kZone; at += 4) {
      const std::uint32_t v = static_cast<std::uint32_t>(at / 4 % 5000 + 1);
      std::memcpy(zone + at, &v, 4);
    }
    return static_cast<void*>(zone);
  };
  auto* hero = options().wide_sheet ? new (wide(sizeof(FG::HeroSheet))) FG::HeroSheet() : make<FG::HeroSheet>();
  hero->h.level = 12;
  hero->h.runes = 4321;
  hero->h.archetype = 3;
  hero->h.body = 1;
  hero->h.keepsake = 2;
  hero->h.hold = 1;
  for (std::size_t i = 0; i + 1 < sizeof kHeroName / sizeof kHeroName[0]; ++i) hero->h.name[i] = kHeroName[i];
  const std::uint32_t gear[6] = {1100000, 2200000, 3300000, 3301000, 3302000, 3303000};
  std::copy(std::begin(gear), std::end(gear), std::begin(hero->h.gear));
  if (options().items && options().wide_sheet) {
    hero->h.gear[0] += 3;  // the third level: no part of the name's number
    constexpr std::uint32_t kGoods = 4u << 28;
    const std::uint32_t list[8][2] = {{kGoods | 1003, 5}, {kGoods | 2001, 1}, {0, 0}, {kGoods | 1008, 2},
                                      {1u << 28 | 123, 1}, {0xFFFF'FFFF, 0}, {kGoods | 8000, 9}, {kGoods | 2004, 1}};
    auto* at = reinterpret_cast<std::uint8_t*>(hero) + 0xB14;
    std::memset(at, 0, 8 * 24);
    for (std::size_t i = 0; i < 8; ++i) std::memcpy(at + 24 * i, list[i], 8);
    if (!options().bag.empty()) {
      constexpr std::uint32_t kRoom = 2688, kUsed = 853;
      auto* bag = static_cast<std::uint8_t*>(alloc_block(std::size_t{24} * kRoom));
      std::memset(bag, 0, std::size_t{24} * kRoom);
      for (std::uint32_t i = 0; i < kRoom; ++i) {
        const std::uint32_t entry[2] = {i >= kUsed ? 0xFFFF'FFFF : i % 3 == 2 ? kGoods | (i == 2 ? 2001 : i == 5 ? 1003 : 3000 + i) : (i % 3) << 28 | (500 + i),
                                        i >= kUsed ? 0u : i == 2 ? 11u : i == 5 ? 6u : 1u};
        std::memcpy(bag + 24 * std::size_t{i} + 4, entry, 8);
      }
      const std::uint32_t counts[2] = {kRoom, kUsed};
      auto* sheet = reinterpret_cast<std::uint8_t*>(hero);
      std::memcpy(sheet + 0x414, &counts[0], 4);
      std::memcpy(sheet + 0x418, &bag, sizeof bag);
      std::memcpy(sheet + 0x420, &counts[1], 4);
    }
  }
  if (!options().own_things.empty() && options().wide_sheet) fill_bag(reinterpret_cast<std::uint8_t*>(hero));
  if (options().wide_sheet && options().shop && options().sack_s != 0) {  // --sack
    constexpr std::uint32_t kRoom = 300, kGoods = 4u << 28;
    constexpr std::array<std::uint32_t, 3> kHas[] = {{3, kGoods | 2100, 3},  {4, kGoods | 2101, 1},   {7, kGoods | 2102, 1},
                                                     {8, 1100000, 1},        {20, kGoods | 2103, 12}, {21, kGoods | 2104, 2},
                                                     {22, kGoods | 2105, 1}, {180, kGoods | 2106, 1}, {299, kGoods | 2107, 1}};
    auto* const sack = static_cast<std::uint8_t*>(alloc_block(std::size_t{24} * kRoom));
    std::memset(sack, 0, std::size_t{24} * kRoom);
    for (const auto& [place, thing, many] : kHas) {
      const std::uint32_t entry[3] = {0x8080'0100u + place, thing, many};
      std::memcpy(sack + 24 * std::size_t{place}, entry, sizeof entry);
    }
    auto* const sheet = reinterpret_cast<std::uint8_t*>(hero);
    const std::uint32_t counts[2] = {kRoom, static_cast<std::uint32_t>(std::size(kHas))};
    std::memcpy(sheet + 0x414, &counts[0], 4);
    std::memcpy(sheet + 0x418, &sack, sizeof sack);
    std::memcpy(sheet + 0x420, &counts[1], 4);
  }
  auto* ledger = options().wide_sheet ? new (wide(sizeof(FG::SaveLedgerImp))) FG::SaveLedgerImp()
                                      : make<FG::SaveLedgerImp>();
  ledger->f.hero = hero;
  ledger->f.settings = make<FG::SettingsBlock>();
  ledger->f.settings->show_subtitles = 1;
  ledger->f.ng_level = 0;
  ledger->f.play_time_ms = options().play_time_s * 1000u;  // --play-time-s: a later session of the save
  (void)fg_save_ledger_swap(ledger);
  auto* warden = make<FG::RunWardenImp>();
  warden->f.save_slot = options().slot_by_state ? -1 : 2;
  warden->f.talk_cam_param_id = -1;
  fg_static_run_warden = warden;
  auto* plot = make<FG::FieldPlotImp>();
  plot->f.place_id = 6100100;
  fg_static_field_plot = plot;
  if (options().field_mirror) fg_field_plot_mirror = plot;

  WorldState& w = state();
  w.online = options().online;
  apply_session();
  for (int i = 0; i < 2; ++i) {
    w.props.push_back(make<FG::Prop>());
    w.props.back()->id = 900 + static_cast<std::uint64_t>(i);
  }
  w.decoy = make<Decoy::Actor>();
}

void world_register_tasks() {
  WorldState& w = state();
  FG::TaskUnit* const tasks[4] = {&w.clock_task, w.motion_task, &w.settle_task, &w.menu_task};
  const std::uint32_t shift = options().shift_groups;
  const std::uint32_t groups[4] = {0 + shift, 4 + shift, kStandinBase + shift, 7 + shift};
  hub_register_builtins(tasks, groups, &w.motion_bench);
}

void world_frame_begin(std::uint64_t frame) {
  WorldState& w = state();
  const Options& o = options();
  if (w.phase == Phase::Boot) enter(Phase::Title, frame);
  switch (w.phase) {
    case Phase::Title:
      if (o.late_statics != 0 && !w.retitled && w.phase_frames == o.late_statics) give_statics(false);
      // The first title lasts --title-frames; the second (--retitle-at-s) --retitle-for-s seconds.
      if (!o.stay_title &&
          w.phase_frames >= (w.retitled ? std::uint64_t{o.retitle_for_s} * std::max<std::uint32_t>(o.fps, 1) : o.title_frames)) {
        enter(Phase::Loading, frame);
      }
      break;
    case Phase::Loading:
      if (auto* veil = get<FG::VeilKeeperImp>(fg_get_veil)) ++veil->load_counter;
      if (w.phase_frames >= o.load_frames) enter(Phase::World, frame);
      break;
    case Phase::World:
      ++w.world_frames;
      if (o.retitle_at_s != 0 && !w.retitled && w.world_s >= static_cast<float>(o.retitle_at_s)) {
        w.retitled = true;
        enter(Phase::Title, frame);
      } else if (w.died && !w.reborn && w.world_s >= static_cast<float>(o.die_at_s) + 3.0f) {
        w.reborn = true;  // the dead player's world goes, and a new one loads with a new player
        enter(Phase::Loading, frame);
      } else if ((o.reload_every != 0 && w.world_frames % o.reload_every == 0) ||
                 std::find(o.reload_at.begin(), o.reload_at.end(), script_frame(frame)) != o.reload_at.end()) {
        enter(Phase::Loading, frame);
      } else if (o.move_every != 0 && w.world_frames % o.move_every == 0) {
        world_move_all();
      }
      break;
    case Phase::Boot:
      break;
  }
  if (o.online_at != 0 && frame == o.online_at && !w.online) go_online(frame);
  ++w.phase_frames;
}

void world_move_all() {
  WorldState& w = state();
  const void* roster_before = fg_static_roster;
  const void* player_before = w.player;
  move_static<FG::TaskLoomImp>(fg_static_taskloom);
  move_static<FG::ActorRosterImp>(fg_static_roster);
  move_static<FG::LobbyWardenImp>(fg_static_lobby);
  move_static<FG::MarkLedgerImp>(fg_static_marks);
  move_static<FG::GaugeBoardImp>(fg_static_gauges);
  move_static<FG::MenuDeskImp>(fg_static_menu);
  move_static<FG::VeilKeeperImp>(fg_static_veil);
  move_static<FG::SkyClockImp>(fg_static_sky);
  move_static<FG::EyeRigImp>(fg_static_eye);
  move_static<FG::TableVaultImp>(fg_static_tables);
  move_static<FG::PhraseBookImp>(fg_static_phrases);
  move_static<FG::RunWardenImp>(fg_static_run_warden);
  move_static<FG::FieldPlotImp>(fg_static_field_plot);
  if (options().field_mirror) fg_field_plot_mirror = fg_static_field_plot;
  if (auto* old = static_cast<FG::SaveLedgerImp*>(fg_static_save_ledger)) {
    auto* moved = make<FG::SaveLedgerImp>(*old);
    if (moved->f.hero != nullptr) moved->f.hero = relocate(moved->f.hero);
    (void)fg_save_ledger_swap(moved);
    retire(old, moved);
  }
  if (w.player != nullptr) {
    w.player = relocate(w.player);
    auto* roster = get<FG::ActorRosterImp>(fg_get_roster);
    roster->f.main_player = w.player;
    roster->f.players[0].actor = w.player;
  }
  ++w.stats.moves;
  status("moved n=%u roster=%p->%p player=%p->%p mode=%s", w.stats.moves, roster_before,
         static_cast<const void*>(fg_static_roster), player_before, static_cast<const void*>(w.player),
         options().move_mode == MoveMode::Poison ? "poison" : options().move_mode == MoveMode::Free ? "free" : "keep");
}

void world_build_for_describe() {
  world_create_singletons();
  spawn();
}

std::vector<ClassSample> class_samples() {
  WorldState& w = state();
  std::vector<ClassSample> out;
  auto add = [&out](const char* name, const char* mangled, const void* object, std::uint32_t offset, bool actor,
                    const char* bases) {
    if (object != nullptr) out.push_back(ClassSample{name, mangled, object, offset, actor, bases});
  };
  add("FG::TaskLoomImp", ".?AVTaskLoomImp@FG@@", fg_static_taskloom, 0, false, "");
  add("FG::ActorRosterImp", ".?AVActorRosterImp@FG@@", fg_static_roster, 0, false, "");
  add("FG::LobbyWardenImp", ".?AVLobbyWardenImp@FG@@", fg_static_lobby, 0, false, "");
  add("FG::MarkLedgerImp", ".?AVMarkLedgerImp@FG@@", fg_static_marks, 0, false, "");
  add("FG::GaugeBoardImp", ".?AVGaugeBoardImp@FG@@", fg_static_gauges, 0, false, "");
  add("FG::MenuDeskImp", ".?AVMenuDeskImp@FG@@", fg_static_menu, 0, false, "");
  add("FG::VeilKeeperImp", ".?AVVeilKeeperImp@FG@@", fg_static_veil, 0, false, "");
  add("FG::SkyClockImp", ".?AVSkyClockImp@FG@@", fg_static_sky, 0, false, "");
  add("FG::EyeRigImp", ".?AVEyeRigImp@FG@@", fg_static_eye, 0, false, "");
  add("FG::TableVaultImp", ".?AVTableVaultImp@FG@@", fg_static_tables, 0, false, "");
  add("FG::PhraseBookImp", ".?AVPhraseBookImp@FG@@", fg_static_phrases, 0, false, "");
  add("FG::SaveLedgerImp", ".?AVSaveLedgerImp@FG@@", fg_static_save_ledger, 0, false, "");
  add("FG::RunWardenImp", ".?AVRunWardenImp@FG@@", fg_static_run_warden, 0, false, "");
  add("FG::FieldPlotImp", ".?AVFieldPlotImp@FG@@", fg_static_field_plot, 0, false, "");
  if (auto* ledger = static_cast<FG::SaveLedgerImp*>(fg_static_save_ledger)) {
    add("FG::HeroSheet", ".?AVHeroSheet@FG@@", ledger->f.hero, 0, false, "");
  }
  add("FG::PlayerActor", ".?AVPlayerActor@FG@@", w.player, 0, true, "FG::Actor");
  for (FG::Actor* npc : w.npcs) {
    switch (npc->actor_kind()) {
      case 0x201: add("FG::Actor", ".?AVActor@FG@@", npc, 0, true, ""); break;
      case 0x203: add("FG::NpcActor", ".?AVNpcActor@FG@@", npc, 0, true, "FG::Actor"); break;
      case 0x204: add("FG::BeastActor", ".?AVBeastActor@FG@@", npc, 0, true, "FG::NpcActor,FG::Actor"); break;
      case 0x205: {
        auto* mount = static_cast<FG::MountActor*>(npc);
        add("FG::MountActor", ".?AVMountActor@FG@@", mount, 0, true, "FG::NpcActor,FG::Actor,FG::Saddle");
        const auto* saddle = static_cast<const FG::Saddle*>(mount);
        // SAFETY: the distance between two subobjects of one live object, as a number.
        const auto offset = static_cast<std::uint32_t>(reinterpret_cast<const std::byte*>(saddle) -
                                                       reinterpret_cast<const std::byte*>(mount));
        add("FG::MountActor@FG::Saddle", ".?AVMountActor@FG@@", mount, offset, true,
            "FG::NpcActor,FG::Actor,FG::Saddle");
        break;
      }
      default: break;
    }
  }
  if (!w.props.empty()) add("FG::Prop", ".?AVProp@FG@@", w.props.front(), 0, false, "");
  add("Decoy::Actor", ".?AVActor@Decoy@@", w.decoy, 0, false, "");
  add("FG::ClockTask", ".?AVClockTask@FG@@", &w.clock_task, 0, false, "FG::TaskUnit");
  add("FG::MotionTask", ".?AVMotionTask@FG@@", w.motion_task, 0, false, "FG::TaskUnit");
  add("FG::SettleTask", ".?AVSettleTask@FG@@", &w.settle_task, 0, false, "FG::TaskUnit");
  add("FG::MenuTask", ".?AVMenuTask@FG@@", &w.menu_task, 0, false, "FG::TaskUnit");
  static FG::Tombstone tomb;
  add("FG::Tombstone", ".?AVTombstone@FG@@", &tomb, 0, false, "");
  // Remove repeats of one class (several actors share theirs), keeping the first.
  std::vector<ClassSample> unique;
  for (const ClassSample& s : out) {
    const bool seen = std::any_of(unique.begin(), unique.end(),
                                  [&s](const ClassSample& u) { return std::strcmp(u.name, s.name) == 0; });
    if (!seen) unique.push_back(s);
  }
  return unique;
}

bool body_turned() { return g_body_turned; }
void talk_keys(const ListKeys& keys) { g_windows.keys = keys; }
const std::wstring* talk_says_now() { return g_windows.says(); }
std::size_t talk_window_now() { return g_windows.at + 1; }
bool compass_away() { return g_compass_away; }
bool sheet_changed() { return g_lines.rows != nullptr && g_lines.changed != 0; }

InPicture player_joint(std::uint32_t joint, float radius_m, float width, float height) {
  const WorldState& w = state();
  const auto* const eye = static_cast<const FG::EyeRigImp*>(fg_static_eye);
  if (w.player == nullptr || w.player->a.figure == nullptr || w.player->a.figure->stance == nullptr || eye == nullptr ||
      eye->view == nullptr || joint >= FG::kStanceJoints) {
    return {};
  }
  const auto& row = w.player->a.figure->stance->joints[joint].row;
  const float* const m = eye->view->matrix;  // to the right, up, ahead and where it is, four numbers each
  const auto along = [&](int axis) {
    float sum = 0.0f;
    for (int i = 0; i < 3; ++i) sum += (row[i][3] - m[12 + i]) * m[4 * axis + i];
    return sum;
  };
  const float ahead = along(2);
  if (ahead <= 0.1f) return {};
  const float pixels = height / 2.0f / std::tan(eye->view->fov / 2.0f) / ahead;  // a metre, at that distance
  return {true, width / 2.0f + along(0) * pixels, height / 2.0f - along(1) * pixels, radius_m * pixels, ahead};
}

}  // namespace fakegame

// --- The program's own tasks ------------------------------------------------------------------------------------------------
using fakegame::Phase;

void FG::ClockTask::run(const FrameInfo* frame) {
  auto& w = fakegame::state();
  if (w.phase == Phase::World) {
    if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger)) {
      ledger->f.play_time_ms += static_cast<std::uint32_t>(frame->dt * 1000.0f + 0.5f);
    }
    w.clock_s += frame->dt * static_cast<float>(fakegame::options().clock_rate);  // a game minute a second, unless asked
    const float before = w.world_s;
    w.world_s += frame->dt;
    // --pass-time: time is let pass twice, five hours and then three, late enough that a watch begun late on a busy
    // machine has seen the clock rise a few times before (at 14 s a Debug run took the first jump for the clock's own
    // pace, 2026-12-26), and far enough apart that both never fall between two of its readings: the longer searches
    // keep it waiting for 12 to 20 s once (with the jumps at 22 and 34 s it took the two for one, 2026-12-27).
    // --flag-set: one flag is set, once.
    if (fakegame::options().pass_time) {
      if (before < 22.0f && w.world_s >= 22.0f) w.clock_s += 5.0f * 3600.0f;
      if (before < 48.0f && w.world_s >= 48.0f) w.clock_s += 3.0f * 3600.0f;
    }
    if (fakegame::options().flag_set && before < 30.0f && w.world_s >= 30.0f) fakegame::set_late_flag();
    // --foe-flag ID,S[,E]: the flag is set at the world's second S and, where given, cleared at E.
    if (const auto& foe = fakegame::options().foe_flag; foe.size() >= 2) {
      const auto at = [&](std::uint32_t s) { return before < static_cast<float>(s) && w.world_s >= static_cast<float>(s); };
      if (at(foe[1])) fakegame::set_flag(foe[0], true);
      if (foe.size() == 3 && at(foe[2])) fakegame::set_flag(foe[0], false);
    }
    // --hit-at-s, --heal-at-s: the player loses 200 of its health, and has it back. --hit-at-frame: at a frame, for a
    // case whose checks read set frames (a slow machine's seconds and frames don't keep step).
    const auto crossed = [&](std::uint32_t at) {
      return at != 0 && before < static_cast<float>(at) && w.world_s >= static_cast<float>(at);
    };
    if (w.player != nullptr && (crossed(fakegame::options().hit_at_s) ||
                                (fakegame::options().hit_at_frame != 0 && frame->frame == fakegame::options().hit_at_frame))) {
      w.player->a.parts->vitals->hp -= 200;
    }
    if (w.player != nullptr && crossed(fakegame::options().heal_at_s)) w.player->a.parts->vitals->hp += 200;
    // --kill-at-s: the first character near dies: its health goes to nothing and its dead bit is set, and it names
    // the player as who struck it last and who felled it. --live-at-s: it lives again and names no one.
    if (!w.npcs.empty() && crossed(fakegame::options().kill_at_s)) {
      FG::ActorFields& a = w.npcs[0]->a;
      a.parts->vitals->hp = 0;
      a.flags = static_cast<std::uint8_t>(a.flags | (1u << FG::kActorDeadBit));
      a.last_hit_by = a.felled_by = w.player != nullptr ? w.player->a.handle : 0;
    }
    if (!w.npcs.empty() && crossed(fakegame::options().live_at_s)) {
      FG::ActorFields& a = w.npcs[0]->a;
      a.parts->vitals->hp = a.parts->vitals->max_hp;
      a.flags = static_cast<std::uint8_t>(a.flags & ~(1u << FG::kActorDeadBit));
      a.last_hit_by = a.felled_by = 0;
    }
    // --hit-foe-at F: the player strikes the hostile actor (--foe-actor): its health down a tenth, its last hit the
    // player's (the barks' cases). --fell-foe-at F: it dies by the player's hand.
    if (const fakegame::Options& o = fakegame::options();
        w.player != nullptr && o.foe_actor != 0 && o.foe_actor <= w.npcs.size()) {
      FG::ActorFields& foe = w.npcs[o.foe_actor - 1]->a;
      const auto now = static_cast<unsigned long long>(frame->frame);
      const std::uint64_t scripted = fakegame::script_frame(frame->frame);
      if (o.hit_foe_at != 0 && scripted == o.hit_foe_at) {
        foe.parts->vitals->hp -= foe.parts->vitals->max_hp / 10;
        foe.last_hit_by = w.player->a.handle;
        fakegame::status("foe_hit frame=%llu actor=%u", now, o.foe_actor);
      }
      if (o.fell_foe_at != 0 && scripted == o.fell_foe_at) {
        foe.parts->vitals->hp = 0;
        foe.flags = static_cast<std::uint8_t>(foe.flags | (1u << FG::kActorDeadBit));
        foe.last_hit_by = foe.felled_by = w.player->a.handle;
        fakegame::status("foe_felled frame=%llu actor=%u", now, o.foe_actor);
      }
    }
    // --near-blows: one near strikes another, or the player does.
    {
      const std::vector<std::uint32_t>& blows = fakegame::options().near_blows;
      for (std::size_t i = 0; i + 2 < blows.size(); i += 3) {
        const std::uint32_t by = blows[i + 1], on = blows[i + 2];
        if (!crossed(blows[i]) || on == 0 || on > w.npcs.size() || by > w.npcs.size() || w.player == nullptr) continue;
        FG::ActorFields& a = w.npcs[on - 1]->a;
        a.parts->vitals->hp = std::max(1, a.parts->vitals->hp - a.parts->vitals->max_hp / 10);
        a.last_hit_by = by == 0 ? w.player->a.handle : w.npcs[by - 1]->a.handle;
        fakegame::status("near_blow by=%u on=%u", by, on);
      }
    }
    // --near-life: what one near is doing, and whether it has noticed the player.
    {
      const std::vector<std::uint32_t>& life = fakegame::options().near_life;
      for (std::size_t i = 0; i + 3 < life.size(); i += 4) {
        if (!crossed(life[i]) || life[i + 1] == 0 || life[i + 1] > w.npcs.size()) continue;
        FG::ActorParts* const parts = w.npcs[life[i + 1] - 1]->a.parts;
        if (parts->anim == nullptr) parts->anim = fakegame::make<FG::AnimPart>();
        parts->anim->number = static_cast<std::int32_t>(life[i + 2]);
        parts->vitals->noticed = static_cast<std::int32_t>(life[i + 3]);
        fakegame::status("near_life who=%u anim=%u noticed=%u", life[i + 1], life[i + 2], life[i + 3]);
      }
    }
    // --near-off: one near whom the game switches off, or on again: loaded, on the list, and not there.
    {
      const std::vector<std::uint32_t>& off = fakegame::options().near_off;
      for (std::size_t i = 0; i + 2 < off.size(); i += 3) {
        if (!crossed(off[i]) || off[i + 1] == 0 || off[i + 1] > w.npcs.size()) continue;
        FG::ActorFields& a = w.npcs[off[i + 1] - 1]->a;
        const auto bit = static_cast<std::uint8_t>(1u << FG::kActorOnBit);
        a.flags = static_cast<std::uint8_t>(off[i + 2] != 0 ? a.flags | bit : a.flags & ~bit);
        fakegame::status("near_off who=%u on=%u", off[i + 1], off[i + 2]);
      }
    }
    // --block-at-s, --block-at-frame: the player crosses into another block.
    if (w.player != nullptr && crossed(fakegame::options().block_at_s)) w.player->a.block_id = 0x0A1C0000u;
    if (w.player != nullptr && fakegame::options().block_at_frame != 0 &&
        frame->frame == fakegame::options().block_at_frame) {
      w.player->a.block_id = 0x0A1C0000u;
      fakegame::status("block_crossed frame=%llu", static_cast<unsigned long long>(frame->frame));
    }
    // The tour's world (--menu-from-s and the rest; program.hpp).
    {
      const fakegame::Options& t = fakegame::options();
      // A state holds within its one span (from, to) or within any pair of its list.
      const auto within = [&](std::uint32_t from, std::uint32_t to, const std::vector<std::uint32_t>& spans) {
        if (to != 0 && w.world_s >= static_cast<float>(from) && w.world_s < static_cast<float>(to)) return true;
        for (std::size_t i = 0; i + 1 < spans.size(); i += 2) {
          if (w.world_s >= static_cast<float>(spans[i]) && w.world_s < static_cast<float>(spans[i + 1])) return true;
        }
        return false;
      };
      if (t.menu_to_s != 0 || !t.menu_spans.empty()) {
        fakegame::set_screen(within(t.menu_from_s, t.menu_to_s, t.menu_spans) ? 8 : 4);
      }
      if (w.player != nullptr && (t.mount_to_s != 0 || !t.mount_spans.empty())) {
        w.player->p.mount_state = within(t.mount_from_s, t.mount_to_s, t.mount_spans) ? 3 : 0;
      }
      if (w.player != nullptr && (t.lock_to_s != 0 || !t.lock_spans.empty())) {
        w.player->p.locked_on =
            within(t.lock_from_s, t.lock_to_s, t.lock_spans) && !w.npcs.empty() ? w.npcs.front()->a.handle : 0;
      }
      // --level-at-s: a level gained: the sheet's level one more, the most of the focus ten more.
      if (w.player != nullptr && crossed(t.level_at_s)) {
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          ledger->f.hero->h.level += t.level_both ? 2 : 1;
        }
        w.player->a.parts->vitals->max_fp += 10;
        if (t.level_both) w.player->a.parts->vitals->max_stamina += 8;
        w.levelled = true;
      }
      // --items: one more of the first of the goods, once.
      if (t.items && t.wide_sheet && w.world_s >= 10.0f) {
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          const std::uint32_t six = 6;
          std::memcpy(reinterpret_cast<std::uint8_t*>(ledger->f.hero) + 0xB18, &six, 4);
        }
      }
      // --hands: how the weapons are held.
      for (std::size_t k = 0; t.wide_sheet && k + 1 < t.hands.size(); k += 2) {
        if (!crossed(t.hands[k])) continue;
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          std::memcpy(reinterpret_cast<std::uint8_t*>(ledger->f.hero) + 0x324, &t.hands[k + 1], 4);
          ledger->f.hero->h.hold = t.hands[k + 1];
        }
      }
      // --bag: one fewer of its first goods, and of its second.
      for (std::size_t k = 0; k < t.bag.size(); ++k) {
        if (!crossed(t.bag[k])) continue;
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          std::uint8_t* bag = nullptr;
          std::memcpy(&bag, reinterpret_cast<std::uint8_t*>(ledger->f.hero) + 0x418, sizeof bag);
          const std::uint32_t left = k == 0 ? 10 : 5;
          std::memcpy(bag + 24 * (k == 0 ? 2 : 5) + 8, &left, 4);
        }
      }
      if (const auto& own = t.own_things; t.wide_sheet && own.size() == 3) {
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          auto* const sheet = reinterpret_cast<std::uint8_t*>(ledger->f.hero);
          const float now = w.world_s * 10;
          fakegame::wear_head(sheet, now < static_cast<float>(own[0]) || now >= static_cast<float>(own[1]));
          if (w.sold == 0 && now >= static_cast<float>(own[2])) {
            w.sold = 1;
            const std::uint32_t left = fakegame::kThings[0].many - 1;
            std::memcpy(w.bag + 24 * std::size_t{fakegame::kThings[0].row} + 8, &left, 4);
            ledger->f.hero->h.runes += 25;
          }
        }
      }
      // --sack: the first of its goods is gone.
      if (t.sack_s != 0 && t.shop && t.wide_sheet && crossed(t.sack_s)) {
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          auto* const sheet = reinterpret_cast<std::uint8_t*>(ledger->f.hero);
          std::uint8_t* sack = nullptr;
          std::memcpy(&sack, sheet + 0x418, sizeof sack);
          std::memset(sack + 24 * 3, 0, 24);
          std::uint32_t used = 0;
          std::memcpy(&used, sheet + 0x420, 4);
          --used;
          std::memcpy(sheet + 0x420, &used, 4);
        }
      }
      // --strip-spans: a slot of the gear emptied for a while.
      if (const auto& spans = fakegame::options().strip_spans; !spans.empty()) {
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          auto& gear = ledger->f.hero->h.gear;
          for (std::uint32_t k = 0; k < std::size(gear); ++k) {
            bool off = false;
            for (std::size_t i = 0; i + 2 < spans.size(); i += 3) {
              off = off || (spans[i + 2] == k && w.world_s >= static_cast<float>(spans[i]) &&
                            w.world_s < static_cast<float>(spans[i + 1]));
            }
            if (off && w.stripped[k] == 0) {
              w.stripped[k] = std::exchange(gear[k], 0xFFFF'FFFFu);
            } else if (!off && w.stripped[k] != 0) {
              gear[k] = std::exchange(w.stripped[k], 0u);
            }
          }
        }
      }
      // --slot-spans: a hand's other slot for a while.
      if (const auto& spans = fakegame::options().slot_spans; !spans.empty()) {
        if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger); ledger != nullptr && ledger->f.hero != nullptr) {
          std::uint32_t slots[2] = {0, 0};
          for (std::size_t i = 0; i + 2 < spans.size(); i += 3) {
            if (w.world_s >= static_cast<float>(spans[i]) && w.world_s < static_cast<float>(spans[i + 1])) slots[spans[i + 2] & 1] = 1;
          }
          ledger->f.hero->h.left_slot = slots[0];
          ledger->f.hero->h.right_slot = slots[1];
        }
      }
      // --throw-spans: the player holds the first character near.
      if (const auto& spans = fakegame::options().throw_spans; !spans.empty() && w.player != nullptr && !w.npcs.empty()) {
        std::uint8_t mine = 0;
        for (std::size_t i = 0; i + 1 < spans.size(); i += 2) {
          const float from = static_cast<float>(spans[i]), to = static_cast<float>(spans[i + 1]);
          if (w.world_s >= from && w.world_s < to) mine = w.world_s < from + 0.5f ? 1 : w.world_s >= to - 0.5f ? 5 : 3;
        }
        w.player->a.parts->grip->node->throw_state = mine;
        w.npcs[0]->a.parts->grip->node->throw_state = mine != 0 ? 4 : 0;
      }
      // --summon-span, --invader-span: the near characters' types, and the roster's list of summons.
      if (!t.summon_span.empty() || !t.invader_span.empty()) {
        const auto in = [&](const std::vector<std::uint32_t>& span) {
          return span.size() == 2 && w.world_s >= static_cast<float>(span[0]) && w.world_s < static_cast<float>(span[1]);
        };
        const bool summoned = in(t.summon_span) && w.npcs.size() > 5;
        const bool invaded = in(t.invader_span) && w.npcs.size() > 6;
        // Each type in one write: a look may fall between two, and would tell a type that no frame has.
        for (std::size_t i = 0; i < w.npcs.size(); ++i) {
          const bool summon = summoned && (i == 5 || (i == 7 && t.voice));
          w.npcs[i]->a.chr_type = summon ? 19 : invaded && i == 6 ? 8 : 5;
        }
        if (auto* roster = static_cast<FG::ActorRosterImp*>(fg_static_roster);
            roster != nullptr && roster->f.players != nullptr && roster->f.main_player != nullptr) {
          roster->f.players[1] = FG::PlayerSlot{invaded ? w.npcs[6] : nullptr, 0};
          roster->f.player_count = invaded ? 2 : 1;
        }
        if (auto* roster = static_cast<FG::ActorRosterImp*>(fg_static_roster); roster != nullptr && roster->f.summons != nullptr) {
          roster->f.summons[0] = summoned ? w.npcs[5]->a.handle : 0;
          roster->f.summon_count = summoned ? 1 : 0;
        }
        // --far-lists: the summon and the invader listed behind another word of the roster, and the two numbers.
        if (auto* roster = static_cast<FG::ActorRosterImp*>(fg_static_roster);
            t.far_lists && roster != nullptr && roster->f.allies != nullptr) {
          roster->f.allies[0] = FG::PlayerSlot{summoned ? w.npcs[5] : nullptr, 0};
          roster->f.allies[1] = FG::PlayerSlot{invaded ? w.npcs[6] : nullptr, 0};
          roster->f.far_a = summoned ? 2 : 0x40;
          roster->f.far_b = summoned ? 5 : 4;
        }
        // --voice: the list of the summoned, a character at its start and the summoned in its slots, with the two
        // numbers beside the pointer to it.
        if (auto* roster = static_cast<FG::ActorRosterImp*>(fg_static_roster);
            t.voice && roster != nullptr && roster->f.allies != nullptr && !w.npcs.empty()) {
          roster->f.allies[0] = FG::PlayerSlot{w.npcs[0], 0};
          roster->f.allies[1] = FG::PlayerSlot{summoned ? w.npcs[5] : nullptr, 0};
          roster->f.allies[2] = FG::PlayerSlot{summoned && w.npcs.size() > 7 ? w.npcs[7] : nullptr, 0};
          roster->f.far_a = summoned ? 2 : 1;
          roster->f.far_b = summoned ? 3 : 1;
        }
      }
      // --camera-follow: the camera's own transform, behind the player and looking at it.
      if (t.camera_follow && w.player != nullptr) {
        const auto part = [&](const std::vector<std::uint32_t>& span) {  // how far through the span: 0 to 1
          if (span.size() != 2 || span[1] <= span[0]) return -1.0f;
          const float x = (w.world_s - static_cast<float>(span[0])) / static_cast<float>(span[1] - span[0]);
          return x < 0.0f ? -1.0f : std::min(x, 1.0f);
        };
        float heading = 0.4f, pitch = 0.0f;
        if (const float x = part(t.cam_turn); x >= 0.0f) heading += x * 2.2f * fakegame::kPi;
        if (const float x = part(t.cam_look); x >= 0.0f && x < 1.0f) {
          // Up over a quarter of the span, down over half of it, and back: at a look a second, and up to a fifth
          // later, two looks at least fall within the way down of five seconds' swing (check_read_camera).
          pitch = x < 0.25f ? 2.4f * x : x < 0.75f ? 0.6f - 2.4f * (x - 0.25f) : -0.6f + 2.4f * (x - 0.75f);
        }
        if (auto* eye = static_cast<FG::EyeRigImp*>(fg_static_eye); eye != nullptr && eye->view != nullptr) {
          const float* pp = w.player->a.parts->motion->pos;
          const float fx = std::sin(heading) * std::cos(pitch), fy = std::sin(pitch);
          const float fz = std::cos(heading) * std::cos(pitch);
          const float rx = std::cos(heading), ry = 0.0f, rz = -std::sin(heading);
          const float m[16] = {rx, ry, rz, 0, fy * rz - fz * ry, fz * rx - fx * rz, fx * ry - fy * rx, 0, fx, fy, fz, 0,
                               pp[0] - 5 * fx, pp[1] + 1.5f - 5 * fy, pp[2] - 5 * fz, 1};
          std::memcpy(eye->view->matrix, m, sizeof m);
        }
      }
      // --wide-leads: the same states again where the game was seen to keep them (program.hpp).
      if (t.wide_leads) {
        const auto put = [](void* object, std::size_t at, std::uint32_t value) {
          std::memcpy(static_cast<char*>(object) + at, &value, sizeof value);
        };
        std::uint32_t kind = 0;
        for (std::size_t i = 0; i + 1 < t.menu_spans.size(); i += 2) {
          if (w.world_s >= static_cast<float>(t.menu_spans[i]) && w.world_s < static_cast<float>(t.menu_spans[i + 1])) {
            kind = i / 2 < t.menu_kinds.size() ? t.menu_kinds[i / 2] : 1;
          }
        }
        // --system-on-file: the main menu's system page for three seconds from each frame that finds more files
        // matching the pattern than the frame before did.
        if (!t.system_on_file.empty()) {
          static float system_from = -1.0f;
          static int files_before = -1;  // -1: not yet counted
          int files = 0;
          WIN32_FIND_DATAW found;
          const HANDLE search = FindFirstFileW(t.system_on_file.c_str(), &found);
          if (search != INVALID_HANDLE_VALUE) {
            do {
              ++files;
            } while (files < 4096 && FindNextFileW(search, &found) != 0);
            FindClose(search);
          }
          if (files_before >= 0 && files > files_before) system_from = w.world_s;
          files_before = files;
          if (system_from >= 0.0f && w.world_s < system_from + 3.0f) kind = 0x8010;
        }
        const float talk_s = fakegame::g_talk_clock.now(w.world_s, fakegame::g_windows.keys.choose);
        bool talking = false;
        std::size_t talk_n = 0;  // which talk is on, from 1
        float talk_from = 0.0f, talk_to = 0.0f;
        for (std::size_t i = 0; i + 1 < t.talk_spans.size(); i += 2) {
          if (talk_s >= static_cast<float>(t.talk_spans[i]) && talk_s < static_cast<float>(t.talk_spans[i + 1])) {
            talking = true;
            talk_n = i / 2 + 1;
            talk_from = static_cast<float>(t.talk_spans[i]);
            talk_to = static_cast<float>(t.talk_spans[i + 1]);
          }
        }
        std::uint32_t run_line = 0;
        if (!t.talk_run.empty() && fakegame::g_lines.rows != nullptr && talk_n == 1) {
          run_line = fakegame::g_run.step(static_cast<std::uint64_t>(talk_s * 1000.0f));
          talking = !fakegame::g_run.over;
          if (!talking) talk_n = 0;
        }
        if (talking) kind |= 0x40;
        // --families: which family of menu is open (0: none), and the places of the desk, of three blocks behind
        // its words and of the gauge board that tell it (program.hpp).
        std::uint32_t family = 0;
        for (std::size_t i = 0; i + 2 < t.families.size(); i += 3) {
          if (w.world_s >= static_cast<float>(t.families[i + 1]) && w.world_s < static_cast<float>(t.families[i + 2])) {
            family = t.families[i];
          }
        }
        if (!t.families.empty()) {
          const bool npc = family == 1 || family == 2, list = npc || family == 3, system = family == 4 || family == 5;
          const auto put64 = [](void* object, std::size_t at, std::uint64_t value) {
            std::memcpy(static_cast<char*>(object) + at, &value, sizeof value);
          };
          static char* blocks[3] = {nullptr, nullptr, nullptr};
          for (char*& block : blocks) {
            if (block == nullptr) block = static_cast<char*>(fakegame::alloc_block(0x100));
          }
          put(blocks[0], 0x58, family);
          if (npc) put(blocks[0], 0x5C, family == 1 ? 0xFFFF'FFFFu : 1u);  // and stands until the next one
          put(blocks[1], 0x48, list ? 7u : 0u);
          put(blocks[1], 0x8C, npc ? 0xFFFF'FFFFu : 0u);
          put(blocks[2], 0x60, family);
          put(blocks[2], 0x64, system ? 1u : 0u);
          if (auto* desk = static_cast<FG::MenuDeskImp*>(fg_get_menu())) {
            put64(desk, 0x20, list ? 0u : 0x101u);
            put64(desk, 0x38, family != 0 ? (std::uint64_t{5} << 32) | (std::uint64_t{1} << family) : 0u);
            put(desk, 0x48, family);
            // The three the thirty-fifth round kept, as the game's own read there (program.hpp).
            put(desk, 0x4C, ((family != 0 ? 2u : 1u) << 24) | (system ? 1u : 0u));
            put64(desk, 0x80, reinterpret_cast<std::uint64_t>(blocks[0]));
            put64(desk, 0x88, list ? reinterpret_cast<std::uint64_t>(blocks[1]) : 0u);
            put(desk, 0x100, family == 1 ? 0xFFFF'FFFFu : family == 2 ? 1u : 0u);
            put(desk, 0x104, family * 16);
            put64(desk, 0x108, reinterpret_cast<std::uint64_t>(blocks[2]));
          }
          if (auto* gauges = static_cast<FG::GaugeBoardImp*>(fg_get_gauges())) {
            put(gauges, 0x78, 0x40u | (family == 0 ? 3u : family == 4 ? 1u : 0u));
          }
        }
        if (!t.talk_windows.empty()) {
          const auto put64 = [](char* object, std::size_t at, const char* value) {
            std::memcpy(object + at, &value, sizeof value);
          };
          static char* block = nullptr;
          static char* windows[2] = {nullptr, nullptr};
          static char* lines[2] = {nullptr, nullptr};  // the kind's that is up, and the other's
          for (char** const at : {&block, &windows[0], &windows[1], &lines[0], &lines[1]}) {
            if (*at == nullptr) *at = static_cast<char*>(fakegame::alloc_block(0x100));
          }
          std::uint32_t up = 0, chosen = 0;
          bool list = false;
          const auto show = [&](std::size_t n, std::uint32_t lit) {
            const std::uint32_t* const v = &t.talk_windows[n * 5];
            up = 1;
            list = v[0] == 1;
            chosen = 0xFFFF'FFFFu;
            char* const window = windows[n % 2];
            put64(window, 0x0, reinterpret_cast<const char*>(v[0] == 1 ? &fg_static_phrases : &fg_static_lobby));
            put64(window, v[0] == 1 ? 0x80 : 0x40, lines[0]);
            put64(window, v[0] == 1 ? 0x40 : 0x80, lines[1]);
            put(lines[0], 0x18, v[1]);
            put(lines[0], 0x1C, lit);
            put(lines[1], 0x18, 0x3F80'0000u);
            put64(block, 0x10, window);
          };
          if (!t.talk_keys.empty()) {
            if (fakegame::g_windows.step(talk_s)) show(fakegame::g_windows.at, fakegame::g_windows.lit);
            else chosen = fakegame::g_windows.chosen;
            if (fakegame::g_windows.page) {  // --stall: its window in the list's place, and which line led to it
              up = 1;
              list = true;
              chosen = 0xFFFF'FFFFu;
              put64(block, 0x10, reinterpret_cast<const char*>(fakegame::g_stall.window()));
              if (void* const desk = fg_get_menu(); desk != nullptr) put(desk, 0x100, fakegame::g_windows.act);
            }
          } else {
            for (std::size_t i = 0; i + 4 < t.talk_windows.size(); i += 5) {
              const std::uint32_t* const v = &t.talk_windows[i];
              if (talk_s >= static_cast<float>(v[4])) chosen = v[2];
              if (talk_s >= static_cast<float>(v[3]) && talk_s < static_cast<float>(v[4])) show(i / 5, 0);
            }
          }
          put(block, 0x58, up);
          put(block, 0x5C, chosen);
          w.talk_up = up == 0 ? 0u : list ? 1u : 2u;
          if (auto* desk = static_cast<FG::MenuDeskImp*>(fg_get_menu())) put64(reinterpret_cast<char*>(desk), 0x80, block);
        }
        if (t.prompt) {
          // --prompt: who a talk is offered with (before a talk, after it, and over --prompt-spans), in the gauge
          // board's word; nothing there during the talk, and the character stays the one at hand.
          FG::Actor* at_hand = nullptr;
          const auto whom_of = [&](std::size_t n, bool by_list) {
            std::size_t whom = n % 2 == 0 ? 2 : 3;
            if (by_list && n < t.talk_who.size()) whom = t.talk_who[n] == 0 ? 2 : 3;
            return w.npcs.size() > 3 ? w.npcs[whom] : nullptr;
          };
          for (std::size_t i = 0; i + 1 < t.talk_spans.size(); i += 2) {
            if (talk_s >= static_cast<float>(t.talk_spans[i]) - 6.0f &&
                talk_s < static_cast<float>(t.talk_spans[i + 1]) + 3.0f) {
              at_hand = whom_of(i / 2, true);
            }
          }
          for (std::size_t i = 0; i + 1 < t.prompt_spans.size(); i += 2) {
            if (w.world_s >= static_cast<float>(t.prompt_spans[i]) &&
                w.world_s < static_cast<float>(t.prompt_spans[i + 1])) {
              at_hand = whom_of(i / 2, false);
            }
          }
          w.at_hand = at_hand;
          if (auto* gauges = static_cast<FG::GaugeBoardImp*>(fg_get_gauges())) {
            gauges->prompt_for = talking ? nullptr : at_hand;
          }
          // --offer: the offer itself, in the lobby warden's object: its kind and whether it is on screen.
          if (t.offer) {
            if (auto* lobby = static_cast<FG::LobbyWardenImp*>(fg_get_lobby())) {
              const bool shown = at_hand != nullptr && !talking && family == 0;
              lobby->offer_kind = shown ? 3u : 0xFFFF'FFFFu;
              lobby->offer_shown = shown ? 1.0f : 0.0f;
            }
          }
        }
        // --offer: whom each of the two characters speaks to: the main player while it holds the talk.
        if (t.offer && w.npcs.size() > 3) {
          std::size_t whom = talk_n % 2 == 1 ? 2 : 3;
          if (talk_n != 0 && talk_n <= t.talk_who.size()) whom = t.talk_who[talk_n - 1] == 0 ? 2 : 3;
          for (const std::size_t n : {std::size_t{2}, std::size_t{3}}) {
            auto* part = static_cast<FG::SpeakPart*>(w.npcs[n]->a.parts->more[5]);
            part->spoken_to = talking && n == whom && w.player != nullptr ? w.player->a.handle : ~std::uint64_t{0};
            // Whom it is asked to look at: read here, once a frame, and emptied then with --look-emptied.
            const bool looks = w.player != nullptr && part->looks_at == w.player->a.handle;
            bool& was = w.looks[n - 2];
            w.look_frames[n - 2] += looks ? 1u : 0u;
            if (looks != was) {
              fakegame::status("looks who=%zu on=%d frame=%llu frames=%u", n + 1, looks ? 1 : 0,
                               static_cast<unsigned long long>(w.world_frames), w.look_frames[n - 2]);
            }
            was = looks;
            if (t.look_emptied) part->looks_at = ~std::uint64_t{0};
          }
        }
        if (fakegame::g_lines.rows != nullptr) fakegame::g_lines.frame();
        static std::size_t rests = 0;
        if (rests < t.save_rests.size() && w.world_s >= static_cast<float>(t.save_rests[rests])) {
          ++rests;
          std::uint64_t seal = t.save_drifts ? 100 + rests : 1;
          if (t.save_keeps) {
            for (std::size_t i = 0; i < fakegame::g_lines.made.size(); ++i) seal = (seal ^ fakegame::g_lines.rows[i]) * 0x100'0000'01B3ull;
          }
          fakegame::write_save(t.save_file, static_cast<std::uint32_t>(rests), seal);
        }
        // --talk-lines: a line is spoken up to two seconds before the talk's end (--voice: half a second). --voice:
        // the talk's own bit, and no line's bit in a talk held with the subtitles off.
        // And --voice: nothing is spoken for two seconds between a talk's two lines.
        const float mid = (talk_from + talk_to - 2.0f) / 2.0f;
        const bool pause = t.voice && talk_s >= mid - 1.0f && talk_s < mid + 1.0f;
        // --talk-script: the lines as they are given, each with its number, and nothing said between them.
        std::uint32_t scripted = run_line;
        for (std::size_t i = 0; i + 2 < t.talk_script.size(); i += 3) {
          if (talk_s >= static_cast<float>(t.talk_script[i]) && talk_s < static_cast<float>(t.talk_script[i + 1])) {
            scripted = t.talk_script[i + 2];
          }
        }
        const bool line = t.talk_lines && talking &&
                          (t.talk_script.empty() && t.talk_run.empty() ? !pause && talk_s < talk_to - (t.voice ? 0.5f : 2.0f) : scripted != 0);
        const bool muted = talk_n != 0 && (talk_n == t.talk_mute ||
                                           std::find(t.talk_mutes.begin(), t.talk_mutes.end(), talk_n) != t.talk_mutes.end());
        if (line && !(t.voice && muted)) kind |= 0x200;
        if (t.voice && talking) kind |= 0x800;
        if (t.talk_record) {
          // --talk-record: who speaks, which line and who spoke last, in a record behind the phrase book's word.
          static char* record = nullptr;
          static bool was_line = false, was_talking = false;
          static std::uint32_t line_number = 7000;
          static std::uint64_t speaker = ~std::uint64_t{0};
          auto* book = static_cast<FG::PhraseBookImp*>(fg_get_phrases());
          const auto& struck = t.struck_at;
          if (record == nullptr && (talking || !struck.empty()) && book != nullptr) {
            // Its last field, who struck the player, is past the block that the read-only rounds' cases were made with.
            record = static_cast<char*>(fakegame::alloc_block(struck.empty() && t.talk_script.empty() && t.talk_run.empty() ? 0x500 : 0x800));
            const std::uint64_t none = ~std::uint64_t{0};
            std::memcpy(record + 0x4C0, &none, sizeof none);
            std::memcpy(record + 0x4C8, &none, sizeof none);
          }
          if (record != nullptr && book != nullptr) {
            book->talk_record = record;  // again after the statics have moved
            std::size_t whom = talk_n % 2 == 1 ? 2 : 3;
            if (talk_n != 0 && talk_n <= t.talk_who.size()) whom = t.talk_who[talk_n - 1] == 0 ? 2 : 3;
            const std::uint64_t now_speaker = talking && w.npcs.size() > 3 ? w.npcs[whom]->a.handle : ~std::uint64_t{0};
            if (talking) speaker = now_speaker;
            std::memcpy(record + 0x4C0, &now_speaker, sizeof now_speaker);
            if (was_talking && !talking) std::memcpy(record + 0x4C8, &speaker, sizeof speaker);
            if (line && (!was_line || (scripted != 0 && scripted != line_number))) {
              line_number = scripted != 0 ? scripted : line_number + 1;
              std::memcpy(record + 0x4D0, &line_number, sizeof line_number);
              if (fakegame::g_lines.rows != nullptr && run_line == 0) fakegame::g_lines.spoken(line_number);
            }
            if (t.offer && !line) {
              // --offer: no line's number while none is spoken, as the game's record holds it.
              const std::uint32_t no_line = 0xFFFF'FFFFu;
              std::memcpy(record + 0x4D0, &no_line, sizeof no_line);
            }
            // --struck-at: who struck the player last, from the hit on.
            static std::size_t struck_n = 0;
            static float reels_to = 0.0f;
            while (struck_n + 1 < struck.size() && w.world_s >= static_cast<float>(struck[struck_n])) {
              const std::size_t by = struck[struck_n + 1];
              struck_n += 2;
              if (by >= w.npcs.size() || w.player == nullptr) continue;
              std::memcpy(record + 0x508, &w.npcs[by]->a.handle, sizeof(std::uint64_t));
              w.player->a.parts->vitals->hp -= 50;
              reels_to = w.world_s + 0.8f;
            }
            if (w.player != nullptr) w.player->a.parts->react->recv_dmg_type = w.world_s < reels_to ? 1 : 0;
            const float fade = talking ? 1.0f : 0.0f;
            std::memcpy(record + 0x4E0, &fade, sizeof fade);
          }
          was_line = line;
          was_talking = talking;
        }
        if (auto* menu = static_cast<FG::MenuDeskImp*>(fg_get_menu())) {
          // (With --list-marker the list's own state stands there: MenuTask writes it, later in the same frame.)
          if (t.list_marker.empty()) put(menu, 0x1C, kind);
          put(menu, 0x30, talking ? 4242 : 0);
          if (t.talk_lines) {
            // Who is spoken to, and the line's text: words of our own, behind a pointer of the desk's pane.
            static char* pane = nullptr;
            static char16_t* text = nullptr;
            if (pane == nullptr) {
              pane = static_cast<char*>(fakegame::alloc_block(0x400));
              text = static_cast<char16_t*>(fakegame::alloc_block(0x200));
              const char16_t label[] = u"Talk";
              std::memcpy(pane + 0x40, label, sizeof label);
              std::memcpy(pane + 0x20, &text, sizeof text);
              std::memcpy(static_cast<char*>(static_cast<void*>(menu)) + 0xA0, &pane, sizeof pane);
            }
            std::uint32_t who = 0;
            std::size_t whom = talk_n % 2 == 1 ? 2 : 3;  // the near character spoken to
            if (talk_n != 0 && talk_n <= t.talk_who.size()) whom = t.talk_who[talk_n - 1] == 0 ? 2 : 3;
            if (talking && w.npcs.size() > 3) who = w.npcs[whom]->a.entity_id;
            put(menu, 0x90, who);
            static const char16_t* const kLines[2][2] = {{u"The fire keeps well tonight.", u"Bring me iron, not excuses."},
                                                         {u"Quiet in here, is it not?", u"Mind the stairs."}};
            // Written only where the line changes, so that no reader finds it half there twice.
            static const char16_t* shown = nullptr;
            const char16_t* now_shown = nullptr;
            // --voice: the fourth near character's second line runs past a copy of 256 bytes.
            static const char16_t* const kLong =
                u"There was a lamp on the stair once, and a clerk who trimmed it at every dusk; "
                u"when he left, nobody asked where the oil was kept, and so here we sit and squint.";
            const bool second = talk_s >= (talk_from + talk_to - 2.0f) / 2.0f;
            const char16_t* const spoken =
                !line ? nullptr : t.voice && whom == 3 && second ? kLong : kLines[whom == 2 ? 0 : 1][second ? 1 : 0];
            if (!muted) now_shown = spoken;
            if (now_shown != shown) {
              shown = now_shown;
              std::memset(text, 0, 0x200);
              if (shown != nullptr) {
                const std::u16string_view words(shown);
                std::memcpy(text, words.data(), words.size() * sizeof(char16_t));
              }
            }
            if (t.voice) {
              // The words as they are spoken, subtitles or not, behind the pane's second pointer.
              static char16_t* voiced = nullptr;
              static const char16_t* voiced_shown = nullptr;
              if (voiced == nullptr) {
                voiced = static_cast<char16_t*>(fakegame::alloc_block(0x200));
                std::memcpy(pane + 0x28, &voiced, sizeof voiced);
              }
              if (spoken != voiced_shown) {
                voiced_shown = spoken;
                std::memset(voiced, 0, 0x200);
                if (spoken != nullptr) {
                  const std::u16string_view words(spoken);
                  std::memcpy(voiced, words.data(), words.size() * sizeof(char16_t));
                }
              }
              // The subtitle's state: nothing before the first, 3 while one is shown, 1 after.
              static std::uint8_t subtitle = 0;
              subtitle = shown != nullptr ? 3 : subtitle == 3 ? 1 : subtitle;
              std::memcpy(static_cast<char*>(static_cast<void*>(menu)) + 0x94, &subtitle, 1);
              put(menu, 0x98, line ? 4 : 0);
              if (w.player != nullptr) {
                put(w.player, 0x7A0, talking && w.npcs.size() > 3 ? static_cast<std::uint32_t>(w.npcs[whom]->a.handle) : 0);
              }
            }
            if (t.tape) {
              // The tape's guards: an invented account id, its lower half alone, and digits as text.
              constexpr std::uint32_t kAccountLow = 0x03C4B5A6u;
              if (w.player != nullptr) {
                put(w.player, 0x7A8, kAccountLow);
                put(w.player, 0x7AC, std::uint32_t{0x01100001u});
              }
              put(menu, 0xB0, kAccountLow);
              static char* digits = nullptr;
              if (digits == nullptr) {
                digits = static_cast<char*>(fakegame::alloc_block(0x100));
                std::memcpy(digits, "12345678901234567", 17);
                const char16_t wide_digits[] = u"98765432109876543";
                std::memcpy(digits + 0x40, wide_digits, sizeof wide_digits);
                // A path whose folder is named in a script the rule knows only from four units on (Arabic):
                // three units, so that only the taking out of the whole run, from zero to zero, removes them.
                const char16_t path[] = u"Games\\\u0627\u0644\u0633\\Saved";
                std::memcpy(digits + 0x80, path, sizeof path);
                std::memcpy(pane + 0x30, &digits, sizeof digits);
              }
              if (t.tape_page) {
                // --tape-page: a block where the address itself reads as text, pointed to twice from the desk.
                static char* paged = nullptr;
                static bool asked = false;
                if (!asked) {
                  asked = true;
                  auto* const block = static_cast<char*>(
                      VirtualAlloc(reinterpret_cast<void*>(std::uintptr_t{0x4E2D'4E01'0000ull}), 0x10000,
                                   MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
                  if (block != nullptr) {
                    paged = block + 0x4E08;
                    const std::uint32_t seven = 7;
                    std::memcpy(paged + 0x10, &seven, sizeof seven);
                    char* const desk_bytes = static_cast<char*>(static_cast<void*>(menu));
                    const std::uint32_t units = 0x4E00'4E00u;
                    std::memcpy(desk_bytes + 0xC0, &paged, sizeof paged);
                    std::memcpy(desk_bytes + 0xCC, &units, sizeof units);
                    std::memcpy(desk_bytes + 0xD0, &paged, sizeof paged);
                  }
                }
              }
              // The talk's own object: there only while the talk goes on, a new one for each talk.
              static char* talk_obj = nullptr;
              static std::size_t talk_obj_n = 0;
              static bool line_before = false;
              char* const desk = static_cast<char*>(static_cast<void*>(menu));
              if (talking && talk_obj_n != talk_n) {
                talk_obj_n = talk_n;
                talk_obj = static_cast<char*>(fakegame::alloc_block(0x100));
                std::memcpy(talk_obj + 0x08, &who, sizeof who);
                std::memcpy(desk + 0xA8, &talk_obj, sizeof talk_obj);
                line_before = false;
              } else if (!talking && talk_obj != nullptr) {
                talk_obj = nullptr;
                std::memcpy(desk + 0xA8, &talk_obj, sizeof talk_obj);
              }
              if (talk_obj != nullptr && line && !line_before) {
                std::uint32_t lines = 0;
                std::memcpy(&lines, talk_obj + 0x10, 4);
                ++lines;
                std::memcpy(talk_obj + 0x10, &lines, 4);
              }
              line_before = line;
            }
          }
        }
        if (auto* veil = static_cast<FG::VeilKeeperImp*>(fg_get_veil())) put(veil, 0x44, veil->load_counter);
        if (w.player != nullptr) {
          put(w.player, 0x790, w.player->p.mount_state != 0 ? 1 : 0);
          put(w.player, 0x538, w.player->a.parts->vitals->hp == 0 ? 1u << 28 : 0);
        }
      }
      // --travels: the other place, the first, the other, ... in turn.
      for (std::size_t i = 0; i < t.travels.size(); ++i) {
        if (!crossed(t.travels[i])) continue;
        auto* plot = static_cast<FG::FieldPlotImp*>(fg_static_field_plot);
        auto* veil = static_cast<FG::VeilKeeperImp*>(fg_get_veil());
        if (plot != nullptr) plot->f.place_id = i % 2 == 0 ? 6100200 : 6100100;
        if (veil != nullptr) ++veil->load_counter;
      }
      if (w.player != nullptr && (t.exert_to_s != 0 || !t.exert_spans.empty()) && w.player->a.parts->vitals->hp > 0) {
        // Spent a little more each quarter of a second, and whole again when the tester stops.
        FG::VitalsPart* v = w.player->a.parts->vitals;
        const auto spent = within(t.exert_from_s, t.exert_to_s, t.exert_spans)
                               ? static_cast<std::int32_t>(w.world_s * 4.0f) % 8
                               : 0;
        v->fp = v->max_fp - spent * 3;
        v->stamina = v->max_stamina - spent * 7;
      }
      auto* plot = static_cast<FG::FieldPlotImp*>(fg_static_field_plot);
      auto* veil = static_cast<FG::VeilKeeperImp*>(fg_get_veil());
      // --tour-noise: the wide zone's fields from 0x400 to 0x2000 after the save ledger read 100 more at the
      // other place.
      const auto noise = [&](bool there) {
        auto* zone = static_cast<std::uint8_t*>(fg_static_save_ledger);
        if (!t.tour_noise || !t.wide_sheet || zone == nullptr) return;
        for (std::size_t at = 0x400; at + 4 <= 0x2000; at += 4) {
          const std::uint32_t v = static_cast<std::uint32_t>(at / 4 % 5000 + 1) + (there ? 100u : 0u);
          std::memcpy(zone + at, &v, 4);
        }
      };
      if (crossed(t.travel_at_s)) {
        if (plot != nullptr) plot->f.place_id = 6100200;
        if (veil != nullptr) ++veil->load_counter;
        noise(true);
      }
      if (crossed(t.travel_back_at_s)) {
        if (plot != nullptr) plot->f.place_id = 6100100;
        if (veil != nullptr) ++veil->load_counter;
        noise(false);
      }
    }
    // --die-at-s: the player dies. Its health goes to nothing and its dead bit stays clear: the bit is the
    // world's characters' alone, as the twentieth round found in the game (WHY§656). The ledger counts the death
    // and the sheet's runes are lost at once; the world loads again three seconds on (step_phase).
    if (w.player != nullptr && crossed(fakegame::options().die_at_s)) {
      w.player->a.parts->vitals->hp = 0;
      if (!w.npcs.empty()) w.player->a.last_hit_by = w.player->a.felled_by = w.npcs[0]->a.handle;
      if (auto* ledger = static_cast<SaveLedgerImp*>(fg_static_save_ledger)) {
        ++ledger->f.death_count;
        if (ledger->f.hero != nullptr) ledger->f.hero->h.runes = 0;
      }
      w.died = true;
    }
  }
  if (auto* sky = static_cast<SkyClockImp*>(fg_get_sky())) {
    const auto total = static_cast<std::uint64_t>(w.clock_s) + 9 * 3600;
    sky->clock = ((total / 3600) % 24) << 32 | ((total / 60) % 60) << 16 | (total % 60);
    sky->hours = static_cast<float>(total % 86400) / 3600.0f;
    if (fakegame::options().day_book && fg_static_duplicata_a != nullptr) {
      auto* book = static_cast<std::uint64_t*>(fg_static_duplicata_a);
      book[2] = sky->clock;
      book[3] = sky->clock;
    }
  }
}

// --quick-turns: the player on their feet, a little further round in every frame of a span.
void turn_quickly(FG::Actor& player, float world_s, float dt) {
  constexpr float kQuickTurn = 3.0f;  // radians a second: half round in about one
  static float heading = 0.0f;
  const std::vector<std::uint32_t>& spans = fakegame::options().quick_turns;
  float (&turns)[2][4] = player.a.parts->motion->turns;
  std::copy_n(turns[0], 4, turns[1]);
  for (std::size_t i = 0; i + 1 < spans.size(); i += 2) {
    const float from = static_cast<float>(spans[i]) / 10.0f, to = static_cast<float>(spans[i + 1]) / 10.0f;
    if (world_s >= from && world_s < to) heading += kQuickTurn * dt;
  }
  turns[0][0] = turns[0][2] = 0.0f;
  turns[0][1] = std::sin(heading / 2.0f);
  turns[0][3] = std::cos(heading / 2.0f);
}

void FG::MotionTask::run(const FrameInfo* frame) {
  auto& w = fakegame::state();
  if (w.phase != Phase::World || w.player == nullptr) return;
  // --walk-from-s, --walk-to-s: the player moves only between those seconds of the world.
  const fakegame::Options& o = fakegame::options();
  const bool walks = o.quick_turns.empty() &&
                     ((o.walk_from_s == 0 && o.walk_to_s == 0) ||
                      (w.world_s >= static_cast<float>(o.walk_from_s) && w.world_s < static_cast<float>(o.walk_to_s)));
  if (!o.quick_turns.empty()) turn_quickly(*w.player, w.world_s, frame->dt);
  if (o.walk_turn == 0) {
    if (walks) w.player_angle += (o.turns != 0 ? 0.3f : 0.05f) * frame->dt;
  } else if (fakegame::g_body_out == o.walk_turn && fakegame::g_body_away) {
    w.player_angle += 0.3f * frame->dt;  // --walk-turn: round the one who is turned, and back once they stand as at first
  } else {
    w.player_angle = std::max(0.0f, w.player_angle - frame->dt);
  }
  const float round = o.turns != 0 ? 1.5f : 20.0f;  // --turns: about the third character near
  float* pp = w.player->a.parts->motion->pos;
  pp[0] = 100.0f + round * std::cos(w.player_angle);
  pp[1] = 12.0f;
  pp[2] = 200.0f + round * std::sin(w.player_angle);
  std::memcpy(w.player->p.map_pos, pp, sizeof w.player->p.map_pos);  // one map, whose origin is the world's
  w.player->p.map_id = w.player->a.block_id;
  for (std::size_t i = 0; i < w.npcs.size(); ++i) {
    fakegame::NpcMotion& m = w.motion[i];
    const bool stopped = o.ring_stops_s != 0 && w.world_s >= static_cast<float>(o.ring_stops_s);
    if (o.near_rig.empty() && !stopped) m.angle += m.speed * frame->dt;
    if (m.angle > 2.0f * fakegame::kPi) m.angle -= 2.0f * fakegame::kPi;
    if (i == 0 && !o.comes_near.empty() && w.world_s > 0.0f) continue;  // placed below alone, and never on the ring
    // The foe ahead too: its place on the ring is ten metres off, near enough to be a danger, and a reading that fell
    // between the two writings took it for one (the call-out's box shut by itself, once in a full check).
    if (o.foe_ahead != 0 && i + 1 == o.foe_actor && w.world_s > 0.0f) continue;
    // And the one whom turn_body places: a look between the two found them ten metres off, and let go of them.
    if (o.turns != 0 && i == 2) continue;
    float* p = w.npcs[i]->a.parts->motion->pos;
    p[0] = pp[0] + m.radius * std::cos(m.angle);
    p[1] = pp[1];
    p[2] = pp[2] + m.radius * std::sin(m.angle);
  }
  if (o.turns != 0 && w.npcs.size() > 2) fakegame::turn_body(*w.npcs[2], o.turns, w.world_frames);
  // --near-rig S,E: where everybody's joints and the mark over the head are now.
  if (!o.near_rig.empty()) {
    const bool sits = w.world_s >= static_cast<float>(o.near_rig[0]) && w.world_s < static_cast<float>(o.near_rig[1]);
    fakegame::pose_rig(*w.player, sits);
    for (std::size_t i = 0; i < w.npcs.size(); ++i) fakegame::pose_rig(*w.npcs[i], i == 0);
  }
  // --foe-ahead M: the hostile actor (--foe-actor) in the middle of the view, M metres from the player.
  if (o.foe_ahead != 0 && o.foe_actor != 0 && o.foe_actor <= w.npcs.size()) {
    if (const auto* eye = static_cast<FG::EyeRigImp*>(fg_static_eye); eye != nullptr && eye->view != nullptr) {
      const float fx = eye->view->matrix[8], fz = eye->view->matrix[10];
      const float len = std::max(0.001f, std::sqrt(fx * fx + fz * fz));
      float* p = w.npcs[o.foe_actor - 1]->a.parts->motion->pos;
      p[0] = pp[0] + static_cast<float>(o.foe_ahead) * fx / len;
      p[2] = pp[2] + static_cast<float>(o.foe_ahead) * fz / len;
    }
  }
  // --comes-near M,F,V: the first character near in the middle of the view, from M metres off, nearer from frame F on.
  if (!o.comes_near.empty() && !w.npcs.empty()) {
    if (const auto* eye = static_cast<FG::EyeRigImp*>(fg_static_eye); eye != nullptr && eye->view != nullptr) {
      static float off = 0.0f;
      if (frame->frame <= o.comes_near[1] || off == 0.0f) off = static_cast<float>(o.comes_near[0]);
      else off = std::max(2.0f, off - static_cast<float>(o.comes_near[2]) * frame->dt);
      const float fx = eye->view->matrix[8], fz = eye->view->matrix[10];
      const float len = std::max(0.001f, std::sqrt(fx * fx + fz * fz));
      float* p = w.npcs[0]->a.parts->motion->pos;
      p[0] = pp[0] + off * fx / len;
      p[2] = pp[2] + off * fz / len;
    }
  }
  // --joints S,E: where everybody's joints are now.
  if (!o.joints.empty()) {
    const bool sits = w.world_s >= static_cast<float>(o.joints[0]) && w.world_s < static_cast<float>(o.joints[1]);
    fakegame::place_joints(*w.player, false, w.world_s);
    fakegame::place_limbs(*w.player, w.world_s);
    for (std::size_t i = 0; i < w.npcs.size(); ++i) {
      const auto place = o.joints.size() == 3 && o.joints[2] == 1 ? fakegame::place_frame : fakegame::place_joints;
      place(*w.npcs[i], sits && i == 0, w.world_s);
    }
  }
  // --lock-on-at F[,G]: the player locked on to the foe (--foe-actor), or to the first NPC, from frame F, until frame G;
  // a line at each change.
  if (!o.lock_on_at.empty()) {
    const std::uint64_t scripted = fakegame::script_frame(frame->frame);
    const bool on = !w.npcs.empty() && scripted >= o.lock_on_at[0] &&
                    (o.lock_on_at.size() < 2 || scripted < o.lock_on_at[1]);
    const std::size_t whom = o.foe_actor != 0 && o.foe_actor <= w.npcs.size() ? o.foe_actor - 1 : 0;
    const std::uint64_t target = on ? w.npcs[whom]->a.handle : 0;
    if (w.player->p.locked_on != target) {
      w.player->p.locked_on = target;
      fakegame::status("lock_on frame=%llu on=%d", static_cast<unsigned long long>(frame->frame), on ? 1 : 0);
    }
  }
  // --near-list: with a line at each change.
  std::uint32_t how = 0;
  const std::uint64_t listed = o.near_list.empty() ? 0 : fakegame::script_frame(frame->frame);
  for (std::size_t i = 0; i + 2 < o.near_list.size(); i += 3) {
    if (listed >= o.near_list[i] && listed < o.near_list[i + 1]) how = o.near_list[i + 2];
  }
  if (w.near_how != how) {
    w.near_how = how;
    fakegame::status("near_list frame=%llu how=%u qpc_ms=%llu", static_cast<unsigned long long>(frame->frame), how,
                     static_cast<unsigned long long>(fakegame::qpc_ms()));
  }
  fakegame::rebuild_near(how);
}

void FG::SettleTask::run(const FrameInfo* frame) {
  auto& w = fakegame::state();
  auto* gauges = static_cast<GaugeBoardImp*>(fg_get_gauges());
  if (gauges == nullptr) return;
  if (const auto& spans = fakegame::options().bar_span; !spans.empty()) {
    // --bar-span: the first bar names a character only within a span, and no one outside every span.
    gauges->bars[0] = GaugeBar{0, -1, 0};
    for (std::size_t i = 0; i + 2 < spans.size() && w.phase == Phase::World; i += 3) {
      if (w.world_s < static_cast<float>(spans[i]) || w.world_s >= static_cast<float>(spans[i + 1])) continue;
      if (spans[i + 2] >= w.npcs.size()) continue;
      gauges->bars[0] = GaugeBar{w.npcs[spans[i + 2]]->a.handle, 9100 + static_cast<std::int32_t>(spans[i + 2]),
                                 static_cast<std::int32_t>(frame->frame % 500)};
    }
  } else if (w.phase == Phase::World && !w.npcs.empty() && !fakegame::options().calm) {
    gauges->bars[0] = GaugeBar{w.npcs.back()->a.handle, 9100, static_cast<std::int32_t>(frame->frame % 500)};
    if (frame->frame % 120 == 0) w.npcs.front()->a.last_hit_by = w.player != nullptr ? w.player->a.handle : 0;
  } else {
    gauges->bars[0] = GaugeBar{0, -1, 0};
  }
  // --wide-hud: the block behind the board names the first bar's character too, with its name's number.
  if (w.hud_kid != nullptr) std::memcpy(w.hud_kid + 0x48, &gauges->bars[0], 12);
}

namespace {

// --compass-switch 1: the switch once more, by way of the part of the board that it lies in (0x38 in the one at 0x1038),
// from a function of its own, as the game LIKELY sets it: what a survey that follows a part's address is to find.
__declspec(noinline) void set_part(std::uint8_t* part, std::uint8_t on) {
  volatile std::uint8_t* const at = part + 0x38;
  *at = on;
}

// --view-turns: the heading at this second of the world, the switch, and the strip's place: four units a degree, from 640
// on, beginning again after a whole turn; and something small beside it that counts on whatever the view does.
void turn_the_view(float world_s, bool shown) {
  auto& w = fakegame::state();
  const auto& at = fakegame::options().view_turns;
  float degrees = static_cast<float>(at[1]);
  for (std::size_t i = 2; i < at.size(); i += 2) {
    const float from = static_cast<float>(at[i - 2]) / 10, to = static_cast<float>(at[i]) / 10;
    if (world_s < from) break;
    const float part = to > from ? std::min(1.0f, (world_s - from) / (to - from)) : 1.0f;
    degrees = static_cast<float>(at[i - 1]) + part * (static_cast<float>(at[i + 1]) - static_cast<float>(at[i - 1]));
  }
  const float heading = std::fmod(degrees, 360.0f), place = 640.0f - 4.0f * heading;
  bool drawn = shown;
  const auto& off = fakegame::options().hud_off;
  for (std::size_t i = 0; i + 1 < off.size(); i += 2) {
    const float at_ds = world_s * 10;
    if (at_ds >= static_cast<float>(off[i]) && at_ds < static_cast<float>(off[i + 1])) drawn = false;
  }
  const std::uint8_t on = drawn ? 1 : 0;
  std::memcpy(w.compass + 0x1074, &heading, sizeof heading);
  static int was = -1, wanted = -1;
  const std::uint32_t how = fakegame::options().compass_switch;
  if (how != 0) {
    std::uint8_t is = 0;
    std::memcpy(&is, w.compass + 0x1070, 1);
    if (is != was && w.phase == Phase::World) {
      was = is;
      fakegame::status("compass shown=%d wanted=%d frame=%llu", is, wanted, static_cast<unsigned long long>(w.world_frames));
    }
    const bool away = wanted == 1 && is == 0;
    if (away && !fakegame::g_compass_away) {
      ++fakegame::g_compass_out;
      fakegame::g_compass_out_at = w.world_frames;
    }
    fakegame::g_compass_away = away;
    const std::uint8_t covered = w.phase == Phase::World && !shown ? 1 : 0;
    std::memcpy(w.compass + 0x1068, &covered, 1);
  }
  if (how != 2 || on != wanted) std::memcpy(w.compass + 0x1070, &on, 1);
  if (how == 1) set_part(w.compass + 0x1038, on);
  wanted = on;
  std::memcpy(w.strip + 0x20, &place, sizeof place);
  if (!off.empty()) {
    const std::uint8_t flags = drawn ? 0x53 : 0x51;
    const float share = drawn ? 1.0f : 0.0f;
    std::memcpy(w.strip + 0x30, &flags, 1);
    std::memcpy(w.strip + 0x34, &share, sizeof share);
  }
  std::uint32_t count = 0;
  std::memcpy(&count, w.strip + 0x28, sizeof count);
  ++count;
  std::memcpy(w.strip + 0x28, &count, sizeof count);
}

}  // namespace

namespace {

// --list-marker, a shop's page (package 79): a window of its own kind, which leads to the cells (the lit one, counted with
// the empty ones, five a row) and to the row of small pictures over them (the lit kind), as the game's two leads do. Beside the lit
// cell stand the good's own numbers, and behind the window the page's own list of what it shows, which stands still: for
// buying a row of the shops' sheet and the number of what it sells, for selling a handle, a number and the thing's place in
// what the player carries.
void show_page(std::uint8_t* window, std::uint32_t line, bool made) {
  using fakegame::kBuying, fakegame::kSelling, fakegame::kOnPage, fakegame::kThings, fakegame::Carried;
  using fakegame::kStallPage, fakegame::kStallMore;
  using Shown = fakegame::OnPage;
  const bool stall = line >= kStallPage, sells = line >= kSelling && !stall;
  const std::span<const std::uint32_t> on_stall =
      line >= kStallMore ? std::span<const std::uint32_t>(fakegame::kOnStallMore) : fakegame::kOnStall;
  const std::uint32_t cell = line - (line >= kStallMore ? kStallMore : stall ? kStallPage : sells ? kSelling : kBuying);
  const std::uint32_t cells = static_cast<std::uint32_t>(stall ? on_stall.size() : sells ? kOnPage.size() : 18);
  auto& w = fakegame::state();
  // SAFETY: a block's address kept as a number, as an object's pointer field holds it.
  const auto address = [](const void* p) { return reinterpret_cast<std::uintptr_t>(p); };
  const auto shown = [&](std::uint32_t c) {
    Shown one;
    if (stall) return c < cells ? Shown{0, 100 + on_stall[c], 0x4000'0000 + 2100 + on_stall[c], 1} : one;
    if (!sells) return Shown{0, 300 + 7 * (42 + c), 0x4000'0000 + 2100 + 42 + c, 1};  // (make_table_vault's shops)
    if (c >= cells || kOnPage[c] < 0) return one;
    const Carried& thing = kThings[static_cast<std::size_t>(kOnPage[c])];
    return Shown{address(w.bag + 24 * std::size_t{thing.row}), thing.handle, thing.number, thing.many};
  };
  std::vector<Shown> all;
  for (std::uint32_t c = 0; c < cells; ++c) all.push_back(shown(c));
  fakegame::lay_page(window, all, cell, cell < 5 ? 0 : 1, made);
}

// --list-marker: a list's window as the game might keep one: 0x200 behind the desk, with what may say that it is seen (a
// byte at 0x51, a share at 0x54) and the words beside the list; its control (0x30) with the marked line's number, its
// place in the picture and the marked entry (with its own numbers at 0x80, 0xA0 and 0xA4), how many entries there are (0x54) and where the first begins and the last ends
// (0x88, 0x90); and the five entries (0x20), each with a switch of its own. A question's window has another control (0x38),
// with the marked answer (0x20) and how many there are (0x24). The first word of either tells which it is. The keeper of
// the windows, which the desk points to at 0x208: the last window (0x10), whether one is up (0x40), and the chosen
// entry's own number (0x48): all ones until one is chosen, then nothing for the list's last entry, which leaves, and
// else the entry's place from 1.
// --amount-box: the box that asks how many pieces, three pointers behind the desk, and its number; none of them once it is
// gone. Answers whether it is up.
bool ask_how_many(std::uint8_t* desk, float world_s) {
  std::uint32_t number = 0;
  const auto& at = fakegame::options().amount_box;
  for (std::size_t i = 0; i < at.size() && world_s * 10 >= static_cast<float>(at[i]); i += 2) number = at[i + 1];
  if (at.empty()) return false;
  const std::array<std::uintptr_t, 3> to{reinterpret_cast<std::uintptr_t>(desk + 0x3200),
                                         reinterpret_cast<std::uintptr_t>(desk + 0x3300),
                                         reinterpret_cast<std::uintptr_t>(desk + 0x3400)};
  const std::uintptr_t first = number != 0 ? to[0] : 0;
  const std::array<std::int32_t, 4> box{14, static_cast<std::int32_t>(number), 1, 10};  // the most, the number, the least, a step
  std::memcpy(desk + 0x3210, &to[1], sizeof to[1]);
  std::memcpy(desk + 0x3300, &to[2], sizeof to[2]);
  std::memcpy(desk + 0x3420, box.data(), sizeof box);
  std::memcpy(desk + 0x218, &first, sizeof first);
  return number != 0;
}

void show_list(std::uint8_t* desk, float world_s, bool in_world) {
  constexpr std::uint32_t kWindowAt = 0x200, kControl = 0x400, kRows = 0x800, kRow = 0x40, kEntries = 5, kShop = 100;
  constexpr std::uint32_t kKeeperAt = 0x208, kKeeper = 0x3000, kQuestion = 0x600, kFirstAnswer = 201, kAnswers = 2;
  static constexpr std::uint64_t kKinds[2] = {0x1157, 0xA5C3};  // where a list's and a question's first word leads
  auto& w = fakegame::state();
  const auto& at = fakegame::options().list_marker;
  std::uint32_t line = 0;
  for (std::size_t i = 0; in_world && i < at.size() && world_s * 10 >= static_cast<float>(at[i]); i += 2) line = at[i + 1];
  std::uint8_t* const keeper = w.keeper != nullptr ? w.keeper : desk + kKeeper;
  if (w.opened == 0 && w.listed == 0) {  // nothing was up yet
    const std::uintptr_t to = reinterpret_cast<std::uintptr_t>(keeper);
    std::memcpy(desk + kKeeperAt, &to, sizeof to);
  }
  // A window that has gone holds other things from the next frame on, as its last pointer still leads there.
  if (auto* gone = std::exchange(w.gone, nullptr); gone != nullptr) std::memset(gone, 0xCD, 0x1000);
  if (line == w.listed) return;
  if (line >= fakegame::kBuying || w.listed >= fakegame::kBuying) {
    if (line != 0) {
      const bool made = w.listed == 0;
      if (made) ++w.opened;
      std::uint8_t* const window = w.windows[w.opened % 2];
      show_page(window, line, made);
      const std::uintptr_t to = reinterpret_cast<std::uintptr_t>(window);
      const std::uint32_t up = 1;
      const std::int32_t none = -1;
      const std::uint32_t entry = line >= fakegame::kSelling && line < fakegame::kStallPage ? 2 : 1;
      std::memcpy(desk + 0x210, &entry, sizeof entry);  // which entry of the person's list led here
      std::memcpy(keeper + 0x10, &to, sizeof to);
      std::memcpy(keeper + 0x40, &up, sizeof up);
      if (made) std::memcpy(keeper + 0x48, &none, sizeof none);
    } else {
      const std::uint32_t up = 0;
      const std::int32_t one = 1;
      std::memcpy(keeper + 0x40, &up, sizeof up);
      std::memcpy(keeper + 0x48, &one, sizeof one);
      w.gone = w.windows[w.opened % 2];
    }
    w.listed = line;
    return;
  }
  const bool asks = line >= kFirstAnswer, asked = w.listed >= kFirstAnswer;
  std::uint8_t* window = w.windows[w.opened % 2];
  const auto put = [](std::uint8_t* to, const auto& v) { std::memcpy(to, &v, sizeof v); };
  // SAFETY: a block's address kept as a number, as an object's pointer field holds it.
  const auto address = [](const std::uint8_t* p) { return reinterpret_cast<std::uintptr_t>(p); };
  if ((line == 0 && w.listed != kShop) || line == kShop) {
    const auto place = static_cast<std::int32_t>(asked ? w.listed - kFirstAnswer + 1 : w.listed);
    put(keeper + 0x48, line == kShop ? 1 : !asked && w.listed == kEntries ? 0 : place);
  }
  if (line == 0) {
    put(desk + kWindowAt, std::uintptr_t{0});
    put(keeper + 0x40, 0u);
    w.gone = window;
  } else if (w.listed == 0) {
    window = w.windows[++w.opened % 2];
    std::memset(window, 0, 0x1000);
    put(window, address(reinterpret_cast<const std::uint8_t*>(&kKinds[asks ? 1 : 0])));
    put(keeper + 0x10, address(window));
    put(keeper + 0x40, 1u);
  }
  if (line != 0 && line != kShop && (w.listed == 0 || w.listed == kShop)) put(keeper + 0x48, -1);
  if (asks) {
    put(window + 0x38, address(window + kQuestion));
    put(window + kQuestion + 0x20, line - kFirstAnswer);
    put(window + kQuestion + 0x24, kAnswers);
    put(desk + kWindowAt, address(window));
    w.listed = line;
    return;
  }
  if (line != 0 && w.listed == 0) {
    put(window + 0x30, address(window + kControl));
    put(window + kControl + 0x20, address(window + kRows));
    put(window + kControl + 0x54, kEntries);
    put(window + kControl + 0x88, address(window + kRows));
    put(window + kControl + 0x90, address(window + kRows + std::size_t{kRow} * kEntries));
    put(desk + kWindowAt, address(window));
  }
  if (line != 0) {
    put(window + 0x51, static_cast<std::uint8_t>(line != kShop));
    put(window + 0x54, line != kShop ? 1.0f : 0.0f);
  }
  if (line != 0 && line != kShop) {
    const std::uint32_t n = line - 1;
    put(window + kControl + 0x40, n);
    put(window + kControl + 0x48, 312.0f + 36.5f * static_cast<float>(n));
    put(window + kControl + 0x28, address(window + kRows + std::size_t{kRow} * n));
    for (std::uint32_t i = 0; i < kEntries; ++i) put(window + kRows + std::size_t{kRow} * i + 0x12, static_cast<std::uint8_t>(i == n));
    const std::array<char16_t, 4> words{static_cast<char16_t>(u'a' + n), u'x', static_cast<char16_t>(u'k' + n), u'\0'};
    put(window + 0x80, words);
    // And as a shop's page might: the lit good's row and its thing, by their own numbers, what it costs, and where its row
    // stands, between two boundaries of eight.
    put(window + kControl + 0x80, 100'525 + n * (n + 1) / 2);
    put(window + kControl + 0xA0, 0x4000'06A4 + n * 110);
    put(window + kControl + 0xA4, 600 + n * 200);
    put(window + kControl + 0xA8, address(w.windows[(w.opened + 1) % 2] + 4 + std::size_t{56} * n));
  }
  w.listed = line;
}

}  // namespace

void FG::MenuTask::run(const FrameInfo* frame) {
  auto& w = fakegame::state();
  bool own = false;  // a menu of the game's own is up
  if (auto* gauges = static_cast<GaugeBoardImp*>(fg_get_gauges())) {
    gauges->hud_state = w.phase == Phase::World ? 3 : 0;
    const auto& up = fakegame::options().own_menu;  // --own-menu
    for (std::size_t i = 0; i + 1 < up.size(); i += 2) {
      if (w.phase == Phase::World && frame->frame >= up[i] && frame->frame < up[i + 1]) gauges->hud_state = 1;
    }
    const auto& map = fakegame::options().map_up;  // --map-up
    for (std::size_t i = 0; i + 1 < map.size(); i += 2) {
      const float at_ds = w.world_s * 10;
      if (w.phase != Phase::World || at_ds < static_cast<float>(map[i]) || at_ds >= static_cast<float>(map[i + 1])) continue;
      gauges->hud_state = 1;
    }
    if (const std::uint32_t nth = fakegame::options().compass_menu; nth != 0 && fakegame::g_compass_out == nth) {
      const std::uint64_t since = w.world_frames - fakegame::g_compass_out_at;
      if (w.phase == Phase::World && since >= 30 && since < 90) gauges->hud_state = 1;
    }
    // Nothing of the HUD shows under a talk's list, as in the game (WHY 1404), and a pop-up's state under a question.
    if (w.phase == Phase::World && w.talk_up != 0) gauges->hud_state = w.talk_up == 1 ? 0 : 2;
    if (w.compass != nullptr) turn_the_view(w.phase == Phase::World ? w.world_s : 0.0f, gauges->hud_state == 3);
    own = gauges->hud_state == 1;
  }
  if (auto* menu = static_cast<MenuDeskImp*>(fg_get_menu_popup_site()); menu != nullptr && menu->popup != nullptr) {
    if (w.desk != nullptr) {
      show_list(w.desk, w.world_s, w.phase == Phase::World);
      const bool asks = ask_how_many(w.desk, w.phase == Phase::World ? w.world_s : 0.0f);
      menu->wide[1] = asks ? 0x4u : w.listed != 0 && w.listed != 100 ? 0x80004u : 0u;  // the open kinds of a person's list
    } else if (!fakegame::options().hud_off.empty()) {
      menu->wide[1] = own ? 0x100u : 0u;  // and of the map
    } else if (w.talk_up != 0) {
      menu->wide[1] = w.talk_up == 1 ? 0x80004u : 0x4u;  // a list's; for a question what all others of the game's have
    } else if (!fakegame::options().talk_windows.empty()) {
      menu->wide[1] = 0;
    }
    menu->popup->talk_id = w.phase == Phase::World && !fakegame::options().calm && frame->frame % 600 < 60 ? 7100 : -1;
  }
  (void)fg_run_warden_slot();
  (void)fg_field_plot_place();
  (void)fg_get_roster_near();
  (void)fg_get_marks();
  (void)fg_get_tables();
  (void)fg_get_phrases();
  (void)fg_get_eye();
}

// The FD4-style accessors' log: a singleton was used before its static was set (asm.cpp). Counted; with --verbose,
// the first time for each site is a status line.
extern "C" void fg_fd4_unset(const char* path, const char* name, std::uint32_t site) {
  auto& w = fakegame::state();
  ++w.stats.fd4_unset;
  static std::uint32_t seen[8]{};
  const std::uint32_t bit = site % 256;
  if (fakegame::options().verbose && (seen[bit / 32] & (1u << (bit % 32))) == 0) {
    seen[bit / 32] |= 1u << (bit % 32);
    fakegame::status("fd4-unset name=%s site=%u path_ok=%d", name, site,
                     std::strlen(path) >= 14 && std::strcmp(path + std::strlen(path) - 14, "FD4Singleton.h") == 0);
  }
}
