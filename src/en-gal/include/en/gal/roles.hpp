#pragma once
// What the game-access layer reads, by roles of our own (ARCH §6.1): the items discovery finds, the classes of the
// layout the read groups use and the fields they read, each under a label of ours. No name of the game is here: the
// game's names (the singletons' runtime-class names, the RTTI classes, the task group's name) and every offset and
// pattern come from gal/'s files, keyed by these labels (O27, O48, O89; WHY§123):
// - patterns.toml: the function and the statics by item label (`id = "register_task"`, `id = "save_data"`), and the
//   FD4 idiom as `id = "fd4_idiom"`, with its `path_suffix`;
// - the layout: a class per label (`[class.characters]`), whose `singleton` key names the FD4 singleton behind an item
//   and whose `rtti` key names the class its objects' vtables must have, and the fields below by name.
// A field is checked by its kind (a whole number of any width, a pointer, a bit, ...), not one exact type, so a layout
// says what the game holds and the reader widens it.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "en/gal/layout.hpp"
#include "en/proto/snapshot.hpp"

namespace en::gal::roles {

// ---- Items: what discovery finds (ARCH §6.1: 5 AOB items, 11 FD4 singletons) ----

enum class Item : std::uint8_t {
  RegisterTask,  // a function, by pattern: called once, to register our task (boot)
  ModuleHandle,  // a static, by pattern: non-null once the game is up (readiness)
  SaveData,      // a static, by pattern: play time, deaths, the player's sheet and the settings
  GameState,     // a static, by pattern: the save slot and the talk camera
  FieldArea,     // a static, by pattern: the place's id
  TaskHub,       // FD4 singletons from here on: the task hub, whose instance register_task takes
  Characters,    // the characters near the player, the main player and the player set
  Session,       // the online session's state
  EventFlags,    // the event flags
  Hud,           // the HUD's state, the banner and the boss bars
  Menus,         // the screen state and the talk popup
  Loading,       // the loading screens' counter (optional within ui)
  WorldClock,    // the time of day
  Camera,        // the view
  ParamStore,    // the param tables
  Messages,      // the text tables
  TalkWorld,     // a static, by the build's table alone: the talks' object, whose pointer leads to the talk record
  SpeechA,       // a static, by the build's table alone: the object that holds the offer's kind and whether it shows
  SpeechB,       // a static, by the build's table alone: the object that holds the character the offer is with
};
inline constexpr std::size_t kItemCount = 19;

enum class ItemKind : std::uint8_t { Function, Static, Singleton };

struct ItemInfo {
  std::string_view label;
  ItemKind kind;
  bool required;  // ARCH §3.2: missing after the last retry → banner; an optional item only turns its group off
  std::uint32_t id;  // its number in Lodestar's catalogue (gal/ids.toml; ids.hpp)
};

[[nodiscard]] const ItemInfo& info(Item item) noexcept;
[[nodiscard]] constexpr std::size_t index(Item item) noexcept { return static_cast<std::size_t>(item); }

inline constexpr std::string_view kFd4IdiomId = "fd4_idiom";
// The same finder's recipe in recipes.toml: the accessor as a shape, with no byte of the game (proposal 0005 §6; O102).
// Where the recipe is given, the idiom is neither needed nor read.
inline constexpr std::string_view kAccessorRecipeId = "accessor";

// ---- Classes of the layout, by label ----

enum class Cls : std::uint8_t {
  TaskHub, TaskGroup, Characters, NearEntry, PlayerSlot, Character, PlayerCharacter, Parts, Vitals, Motion,
  Reaction, Grip, SaveData, Settings, PlayerData, ItemId, GameState, FieldArea, Session, Hud, BossBar, Menus,
  Popup, Loading, WorldClock, Camera, View, EventFlags, FlagNode, Messages, Fmg, FmgGroup, ParamStore, ParamTable,
  ParamRow, Summons, SummonSlot, TalkWorld, TalkRecord, SpeechA, SpeechB, Speech,
  HudLeads,
  GripNode,
  Animation,
  Figure, FigurePose, FigureRig,
  Turn, TurnCopies,
  Windows, Window, WindowList, WindowQuestion,
  WindowGoods, GoodsCells, WindowKinds, KindsRow, AmountDesk, AmountBox, Amount, PageThings, PageThing,
  Bag, BagRow,
};
inline constexpr std::size_t kClsCount = static_cast<std::size_t>(Cls::BagRow) + 1;

[[nodiscard]] std::string_view label(Cls c) noexcept;
// The class an item's instance has (the singletons' and the statics'); nothing for the function.
[[nodiscard]] std::optional<Cls> class_of(Item item) noexcept;

// ---- Fields ----

// What a field may be: a whole number of any width (u8 to u64, i32, bool8, handle), a pointer, a bit, a float, three
// floats, sixteen floats, UTF-16 text, an array, or a DL vector or map header.
enum class Kind : std::uint8_t { Int, Ptr, Bit, F32, Vec3, Vec4, Mat4, Text, Array, Vector, Map };

enum class Fld : std::uint8_t {
  HubGroups, HubGroupCount, GroupName,
  MainPlayer, ByDistance, PlayerSet, PlayerSetLen, NearChr, NearDistance, SlotChr,
  ChrHandle, ChrParam, ChrModel, ChrEntity, ChrType, ChrTeam, ChrBlock, ChrOnScreen, ChrDead, ChrLastHit, ChrParts,
  PlayerLockedOn, PlayerRide,
  PartsVitals, PartsMotion, PartsReaction, PartsGrip,
  Hp, MaxHp, Fp, MaxFp, Stamina, MaxStamina, Pos, RecvDmg, Reels, Throw,
  PlayTime, Deaths, NgLevel, BossFight, SavePlayerData, SaveSettings, Subtitles,
  Level, Archetype, Body, Keepsake, Runes, Name, Role, MyWorld, Gear, ItemValue,
  SaveSlot, TalkCam, PlaceId, Lobby,
  HudState, Banner, BossBars, BarHandle, BarNameId, BarDamage,
  Screen, OpenKinds, Popup, PopupTalk, LoadCounter, Hour, Minute,
  View, ViewMatrix, ViewFov, ViewAspect,
  Divisor, FlagMap, HolderBase, NodeLeft, NodeParent, NodeRight, NodeKey, NodeMode, NodeValue,
  MsgTables, MsgCount, FmgGroupCount, FmgSize, FmgOffsetsOff, FgOffsetIndex, FgFirst, FgLast,
  PtRowCount, PtDataOff, PtDataEnd, PtType, PrId, PrData,
  SubtitleTalk, SubtitleEvent,
  SummonList, SummonGroups, SummonCount, SummonHead, SummonSlots, SummonChr,
  TalkRecordPtr, TalkSpeaker, TalkLastSpeaker, TalkLine,
  TalkFade, OfferKind, OfferShown, AtHand, PartsSpeech, SpokenTo, LooksAt,
  // The leads for the game's menus that the thirty-fifth round kept (roles.cpp; Engine's K264): in this order,
  // kMenuLeadCount of them.
  MenuUp, NpcMenu, HudLeadState,
  // Who felled a character: a death's, never a blow's (package 50's lead; roles.cpp).
  ChrFelledBy,
  // Round 39's leads: which of its three slots each hand uses, and who struck the player last (roles.cpp).
  LeftSlot, RightSlot, PlayerStruckBy,
  // How the weapons are held: one in each hand, or one in both (round 45's tape; roles.cpp).
  HowHeld,
  // The main player's place in its own map, and that map's number (round 40's tapes; roles.cpp).
  MapPos, MapId,
  // What the grab's part leads to, which holds the throw's state (round 39's tape; roles.cpp).
  GripNodeAt,
  // What a character is doing, by its animation's number, and whether it has noticed the player (round 48's tapes;
  // roles.cpp).
  PartsAnimation, AnimationNumber, Noticed,
  // Whether the game has the body switched on: loaded and near is not there (round 51's tapes; roles.cpp).
  ChrSwitchedOn,
  // Where the head of the common human body is: the way to the table of its joints, and the two at its top (round 55's
  // tapes; roles.cpp).
  ChrFigure, FigurePoseAt, PoseJoints,
  // The second way, to a table in the body's own axes, and the turn that brings those into the world's (round 60's
  // file; roles.cpp).
  FigureRigAt, RigJoints, BodyTurn,
  // The compass's heading, and a switch beside it that is LIKELY its own (round 38's tape; the owner's O280; roles.cpp).
  CompassHeading, CompassOn,
  // And a byte beside the switch that is not 0 while a menu is open (round 65's tape).
  CompassCover,
  // Where a body's heading stands: in the part that moves it, and copies in another part (the owner's "Try turning
  // people", 2026-12-27; roles.cpp).
  Turns, PartsTurnCopies, TurnsCopied,
  // The window a talk opens, a list or a question: how many lines it has, which is lit, and what was chosen (round 66's
  // tapes; roles.cpp).
  MenuWindows, WindowUp, WindowAt, WindowChoice, WindowKind, WindowListAt, WindowQuestionAt, ListCount, ListLit,
  QuestionCount, QuestionLit,
  // A shop's page: the lit place and how many stand in a row; the kind of things shown; the box that asks how many; and
  // the page's own list of what it shows, with the number, the handle and how many of each (rounds 73 to 76).
  WindowGoodsAt, GoodsCellsAt, GoodsLit, GoodsColumns, GoodsRows, WindowKindsAt, KindsRowAt, KindsLit, KindsCount,
  MenuAmounts, AmountBoxAt, AmountAt, AmountMost, AmountNumber, AmountLeast, AmountStep, GoodsCount, PageThingsAt,
  ThingsFirst, ThingsEnd, ThingMany, ThingNumber, ThingHandle, MenuBox,
  // The control that stands on top in the menus, and what holds it: a box's while one is up (rounds 73, 74 and 76).
  MenuTop, MenuTopHolder,
  // What the player carries: the list's rows, how many it has room for, how many are in use, and the handles of what is
  // worn; of a row its handle, the thing and how many (rounds 44 to 47; roles.cpp).
  BagRooms, BagRows, BagUsed, BagWorn, RowHandle, RowThing, RowMany,
};
inline constexpr std::size_t kFldCount = static_cast<std::size_t>(Fld::RowMany) + 1;
inline constexpr std::size_t kMenuLeadCount =
    static_cast<std::size_t>(Fld::HudLeadState) - static_cast<std::size_t>(Fld::MenuUp) + 1;

// The read group a field serves; `boot` for the task's own check.
struct Use {
  bool boot = false;
  proto::Group group = proto::Group::Session;
};

struct FieldSpec {
  Cls cls;
  std::string_view name;
  Kind kind;
  Use use;
  bool optional;  // its group runs without it (the field reads as absent)
};

[[nodiscard]] const FieldSpec& spec(Fld f) noexcept;
// Whether a release has to read an optional field all the same (roles.cpp says why at each).
[[nodiscard]] bool release_must(Fld f) noexcept;
[[nodiscard]] constexpr std::size_t index(Fld f) noexcept { return static_cast<std::size_t>(f); }
[[nodiscard]] bool kind_matches(Kind kind, FieldType type) noexcept;

// The enum tables the groups map raw values through (ARCH §6.3), each with the names it may give.
enum class Enum : std::uint8_t { Lobby, Role, Screen, Hud, Body, Ride, Hold };
inline constexpr std::size_t kEnumCount = 7;
struct EnumSpec {
  std::string_view table;
  Fld field;
  std::span<const std::string_view> names;
};
[[nodiscard]] const EnumSpec& spec(Enum e) noexcept;

// ---- Groups ----

// The items a group needs (besides the classes and fields of its own); `Loading` is optional within ui.
[[nodiscard]] std::span<const Item> items_of(proto::Group g) noexcept;

// The layout bound to the roles: each class and field found once, at discovery, so that nothing on the game thread
// looks a name up.
class Bound {
 public:
  explicit Bound(const Layout& layout) noexcept;
  [[nodiscard]] const ClassLayout* cls(Cls c) const noexcept { return cls_[static_cast<std::size_t>(c)]; }
  [[nodiscard]] const FieldLayout* field(Fld f) const noexcept { return fld_[index(f)]; }
  // Whether the layout has the field at all, though it may be of a kind the reader can't use (field() is null then).
  [[nodiscard]] bool carries(Fld f) const noexcept;
  [[nodiscard]] const EnumTable* table(Enum e) const noexcept { return enum_[static_cast<std::size_t>(e)]; }
  // A class's copy size (or stride, for an element class): what one guarded copy of its object takes.
  [[nodiscard]] std::uint32_t size_of(Cls c) const noexcept;
  [[nodiscard]] std::uint32_t stride_of(Cls c) const noexcept;
  // Why the group cannot run on this layout: a field missing or of the wrong kind, a class without a size, an enum
  // table missing or naming a value the snapshot does not know. Nothing when it can.
  struct Gap {
    std::string_view where;  // a class's or field's label
    const char* problem;
  };
  [[nodiscard]] std::optional<Gap> gap(proto::Group g) const noexcept;
  [[nodiscard]] std::optional<Gap> boot_gap() const noexcept;

 private:
  std::array<const ClassLayout*, kClsCount> cls_{};
  std::array<const FieldLayout*, kFldCount> fld_{};
  std::array<const EnumTable*, kEnumCount> enum_{};
  bool param_list_ = false;  // the layout says where the param tables' list is (params needs it)
  bool fmg_ = false;         // it has the text tables' own table (text needs it)
};

}  // namespace en::gal::roles
