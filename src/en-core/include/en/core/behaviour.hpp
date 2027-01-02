#pragma once
// The player's behaviour settings the core reads (ARCH §11.5; DESIGN §11.4; S11.3.d; v0.4 slice 1): `settings.toml`'s
// `features` switches and `range` table, and since v0.4 its `pacing`, `reactions`, `autonomy`, `allow."…"` and `pools`
// tables, with their defaults and bounds. The shell parses the file (strictly: an unknown key, a wrong type or a value
// out of its bounds refuses the whole file, and the defaults are used) and hands the core what it read;
// `Core::set_behaviour` takes effect at the next step (ARCH §11.6). Pure: no I/O.
//
// What v0.2 acts on, as far as the design gives it for the first conversation:
// - `features.chat` (default on): off, the talk key opens nothing and shows no hint, and an open conversation ends at
//   the next step (`closed`);
// - `features.self_awareness` (default on): off, block 9 has no "you, now" line (NPC §7.3; O35). With no statuses
//   before S8, `status_awareness` adds nothing yet (DESIGN §9.9).
// - `features.light_check` (default on until the owner settles it, O224): off, no reply is checked against the light
//   check's keys (DESIGN §10.4).
// - `features.callout` (default on): off, the talk key on a common character opens nothing and shows no hint (NPC §9.7).
// - `features.at_graces` and `features.in_doll` (default on; O242): off, the companion who has no body at a lit grace, or
//   the one who travels with the Tarnished, is not there: no talk opens, nothing is said and no call is made for them
//   (companions.hpp). What they remember is kept.
// The other switches (barks, speak_up, memory, labels, npc_to_npc) and the ranges belong to lines an NPC starts itself,
// memory and the labels (v0.3 to v0.6): they are carried, checked and read where those are built. The
// conversation's own reach is NPC §5.2's, fixed (a 25° cone within 8 m, else the nearest within 5 m), not `talk_m`,
// which bounds a line an NPC starts towards the Tarnished (DESIGN §8.9).
//
// v0.4 (slice 1) reads the pacing tables into the core: `reactions.news.cooldown_s` is the news cue's cooldown (O30;
// it replaces the 60 s constant), and the allowance resolver (npc_types.hpp) reads `allow`. The scheduler (slice 2)
// reads `pacing`, the rest of `reactions` and `autonomy`; the pools (slice 9) read `pools`. Until then they are carried
// and checked. Slice 4 reads `features.speak_up` and `range.talk_m` for a persona's own lines (own_lines.hpp):
// a line towards the Tarnished is asked for and said within `talk_m`, and from within it they hear the Tarnished: the one
// distance for all three (the owner, 2026-12-26).
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace en::core {

struct Features {
  bool chat = true;
  bool barks = true;
  bool speak_up = true;
  bool callout = true;
  bool memory = true;
  bool labels = true;
  bool npc_to_npc = true;
  bool self_awareness = true;
  bool status_awareness = true;
  // The light check (O224; light_check.hpp): on, a persona's reply is checked against its keys. On until the owner
  // settles the default after the fair test (O224's note; L1 §6): it costs a few hashes where it does not fire.
  bool light_check = true;
  // The companions with no body (companions.hpp), each by where it is: at a lit grace, and, travelling with the
  // Tarnished, in a doll (O242), in her ashes and in her stone (O252).
  bool at_graces = true;
  bool in_doll = true;
  bool in_ashes = true;
  bool in_stone = true;
  // A fighter's line as the fight goes, one call for one line (O262; fight_lines.hpp). Off: its written lines, and those
  // written ahead.
  bool fight_lines = true;
  // The game's own talk in the person's own words (O267; taken_lines.hpp): the player's yes, for the game's words go to
  // their model with it (O264). Off until they turn it on, in a test build too.
  bool game_talks = false;
  // What a person's own list holds now (talk_rows.hpp; O285): told to them, and shown in the chat box.
  bool offers = true;
  // The game's own question or list answered by what the Tarnished says (O286; game_question.hpp): the answers in the
  // chat box, and the line that fits lit and chosen. Off until it has been seen in play.
  bool game_answers = false;
  // "Buy" on our own screen buys one piece on the game's page in one go (O286's note of 2027-01-01; purchase.hpp),
  // where else it only opens that page. It needs the one above. Off until it has been seen in play.
  bool buy_here = false;
  // The one talked with turns to the Tarnished (O261; turning.hpp), where they are known to stand free. It is the one
  // place in the game's memory that EldenNet changes, by a file of its own: off until a build carries that file.
  bool turns = false;

  friend constexpr bool operator==(const Features&, const Features&) = default;
};

struct Bounds {
  float lo = 0;
  float hi = 0;
};

struct WholeBounds {
  std::uint32_t lo = 0;
  std::uint32_t hi = 0;
};

// `range` (metres): who may start a line at all (NPC §9.4): towards the Tarnished, overheard, and in a fight.
struct Ranges {
  float talk_m = 25.0f;
  float hear_m = 20.0f;
  float fight_m = 40.0f;

  static constexpr Bounds kTalk{3.0f, 30.0f};
  static constexpr Bounds kHear{8.0f, 30.0f};
  static constexpr Bounds kFight{10.0f, 40.0f};

  friend constexpr bool operator==(const Ranges&, const Ranges&) = default;
};

// `pacing` (NPC §9.4's three rules): the gap between any two own-initiative lines and between two Combat-class lines of
// one fighting group (seconds), and each class's cap in the rolling window: a minute, fixed since 2026-12-23 (its
// labels say "a minute"; until then settings.toml's `pacing.window_s`, which is read and does nothing now).
struct Pacing {
  float gap_s = 2.5f;
  float group_gap_s = 8.0f;
  std::uint32_t fight_max = 6;
  std::uint32_t idle_max = 2;  // O14's "sparse"
  std::uint32_t talk_max = 4;

  static constexpr Bounds kGap{0.5f, 10.0f};
  static constexpr Bounds kGroupGap{0.0f, 30.0f};
  static constexpr std::uint32_t kWindowS = 60;
  static constexpr WholeBounds kFightMax{0, 20};
  static constexpr WholeBounds kIdleMax{0, 8};
  static constexpr WholeBounds kTalkMax{0, 12};

  friend constexpr bool operator==(const Pacing&, const Pacing&) = default;
};

// The reaction catalogue (NPC §9.1), every motive but `autonomy`, in its order: `reactions.<id>` in settings.toml.
enum class Reaction : std::uint8_t {
  Engaged,
  StruckHard,
  LowHp,
  AllyFell,
  FoeFell,
  PlayerFell,
  FoeFled,
  FoeHealed,
  StatusSelf,
  StatusPlea,
  StatusWarn,
  StatusFoe,
  Idle,
  GreetPlayer,
  GreetNpc,
  Answer,
  StageTalk,
  News,
  SawKill,
  SawVictory,
};
inline constexpr std::size_t kReactionCount = 20;
inline constexpr std::array<std::string_view, kReactionCount> kReactionIds = {
    "engaged",    "struck_hard", "low_hp",      "ally_fell",   "foe_fell",   "player_fell", "foe_fled",
    "foe_healed", "status_self", "status_plea", "status_warn", "status_foe", "idle",        "greet_player",
    "greet_npc",  "answer",      "stage_talk",  "news",        "saw_kill",   "saw_victory"};
[[nodiscard]] constexpr std::string_view to_string(Reaction r) noexcept {
  return kReactionIds[static_cast<std::size_t>(r)];
}
[[nodiscard]] std::optional<Reaction> reaction_of(std::string_view id) noexcept;

struct ReactionSetting {
  bool on = true;
  std::uint32_t cooldown_s = 0;  // seconds of play, within Reactions::cooldown(id)

  friend constexpr bool operator==(const ReactionSetting&, const ReactionSetting&) = default;
};

// `[reactions]`: each id's switch and cooldown, the catalogue's defaults (ARCH §11.5).
struct Reactions {
  std::array<ReactionSetting, kReactionCount> by_id = {{
      {true, 20},  {true, 20}, {true, 60},  {true, 20}, {true, 20}, {true, 0},   {true, 30},
      {true, 30},  {true, 30}, {true, 45},  {true, 20}, {true, 20}, {true, 90},  {true, 600},
      {true, 300}, {true, 20}, {true, 300}, {true, 60}, {true, 60}, {true, 600},
  }};

  // A wait is 1,800 s at most, and 300 s for what a fight or a status brings: whoever wants one of those rarer than that
  // turns it off, and a slider to 1,800 keeps its 20 to 60 s at the very foot.
  [[nodiscard]] static constexpr WholeBounds cooldown(Reaction r) noexcept {
    return {0, r <= Reaction::StatusFoe ? 300u : 1800u};
  }
  static constexpr std::uint32_t kCooldownOnce = 21600;  // the most until 2026-12-23: a file's wait above its most is that

  [[nodiscard]] const ReactionSetting& at(Reaction r) const noexcept { return by_id[static_cast<std::size_t>(r)]; }
  [[nodiscard]] ReactionSetting& at(Reaction r) noexcept { return by_id[static_cast<std::size_t>(r)]; }

  friend constexpr bool operator==(const Reactions&, const Reactions&) = default;
};

// `autonomy`: whether the autonomy motive speaks (the tick itself still runs, DESIGN §9.8), and its period; and the time
// between the thoughts of a companion who is always with the Tarnished (O242), who would else have one at every period of
// a whole journey: counted from when the two last spoke, whatever about.
struct Autonomy {
  bool enabled = true;
  std::uint32_t period_s = 120;
  std::uint32_t with_you_s = 600;

  static constexpr WholeBounds kPeriod{30, 1800};
  static constexpr WholeBounds kWithYou{60, 3600};

  friend constexpr bool operator==(const Autonomy&, const Autonomy&) = default;
};

// `pools`: generated pool batches per session; 0, the default since the owner's word of 2026-12-25 (O262), has none
// written in quiet moments, and "Write lines now" stands apart from it (NPC §9.5, O23). The design gives no upper bound;
// 600 is ours (impl).
struct Pools {
  std::uint32_t max_jobs_per_session = 0;

  static constexpr WholeBounds kMaxJobs{0, 600};

  friend constexpr bool operator==(const Pools&, const Pools&) = default;
};

// `knowledge` (proposal 0010 §2.2 point 3): the knowledge lines a turn shows at most, the standing lines within them.
// Until the pick scores by the situation, a turn shows at most seven (four standing, three by topic): a lower value
// narrows them, the topic lines first.
struct KnowledgeLimits {
  std::uint32_t lines = 10;

  static constexpr WholeBounds kLines{4, 16};

  friend constexpr bool operator==(const KnowledgeLimits&, const KnowledgeLimits&) = default;
};

// `replies`: the most words of a reply, for everybody alike (the owner, 2027-01-02: "we only need a global one"). A
// character has a limit of their own only where the player gave them one (Persona::reply_words_max).
struct ReplyLimits {
  std::uint32_t words_max = 60;

  static constexpr WholeBounds kWords{10, 80};

  friend constexpr bool operator==(const ReplyLimits&, const ReplyLimits&) = default;
};

// `memory` (O283; proposal 0023 §5.5): how many memories a reply holds at most, the few that are always there for their
// weight among them.
struct MemoryLimits {
  std::uint32_t lines = 8;

  static constexpr WholeBounds kLines{3, 16};

  friend constexpr bool operator==(const MemoryLimits&, const MemoryLimits&) = default;
};

// The allowance keys (NPC §1.4's table), in its order. `actions` and `gestures` are seams: shown as "later version",
// never on (O41).
enum class Allow : std::uint8_t {
  Dialogue,
  Tts,
  GreetPlayer,
  NpcToNpc,
  Autonomy,
  Reactions,
  Combat,
  BossFight,
  StatusReactions,
  News,
  StageTalk,
  SelfAwareness,
  StatusAwareness,
  Actions,
  Gestures,
};
inline constexpr std::size_t kAllowCount = 15;
inline constexpr std::array<std::string_view, kAllowCount> kAllowKeys = {
    "dialogue",         "tts",        "greet_player",     "npc_to_npc", "autonomy",   "reactions",
    "combat",           "boss_fight", "status_reactions", "news",       "stage_talk", "self_awareness",
    "status_awareness", "actions",    "gestures"};
[[nodiscard]] constexpr std::string_view to_string(Allow a) noexcept { return kAllowKeys[static_cast<std::size_t>(a)]; }
[[nodiscard]] std::optional<Allow> allow_of(std::string_view key) noexcept;

// What one `[allow."<kind|type|slot>"]` table (or one of types.toml's shipped defaults) sets: each key it names, and
// `reactions` either as a whole (`reactions = false`) or per catalogue id (`reactions = { greet_npc = false }`).
struct AllowSet {
  std::array<std::optional<bool>, kAllowCount> keys{};
  std::map<Reaction, bool> reactions;

  [[nodiscard]] bool empty() const noexcept;
  friend bool operator==(const AllowSet&, const AllowSet&) = default;
};

// `allow`'s tables by their key: "kind:<kind>", a type ("card:vulgar_militia", "creature:troll", "boss", ...) or a slot
// ("persona:<id>", "character:<id>", "mine:<id>", "named:<param>"), as allow_key_form() accepts them.
using AllowTable = std::map<std::string, AllowSet, std::less<>>;

// The kinds of NPC (NPC §1.4), fixed in code. `unknown` is listed and never adjustable.
enum class NpcKind : std::uint8_t { Named, Merchant, Humanoid, Creature, Boss, Invader, Summon, Mount, Unknown };
inline constexpr std::size_t kNpcKindCount = 9;
inline constexpr std::array<std::string_view, kNpcKindCount> kNpcKinds = {
    "named", "merchant", "humanoid", "creature", "boss", "invader", "summon", "mount", "unknown"};
[[nodiscard]] constexpr std::string_view to_string(NpcKind k) noexcept {
  return kNpcKinds[static_cast<std::size_t>(k)];
}
[[nodiscard]] std::optional<NpcKind> npc_kind_of(std::string_view name) noexcept;

// Whether `key` has the form of an allowance table's key (ARCH §11.5): "kind:" and a kind but `unknown`; a slot's or a
// type's prefix (persona, character, mine, named, card, creature, merchant, summon) and a slug, `named:` a row number;
// or a bare type of its own (boss, invader, mount). Whether it names something of the loaded content is the core's to
// see; one that names nothing changes nothing.
[[nodiscard]] bool allow_key_form(std::string_view key) noexcept;

// `safety.level` (O17): `faithful` keeps the game's dark themes, with no sexual content and no slur; `gentle` holds
// back graphic gore too. Each checked in what a model writes and in the lines kept from it (speech_lint.hpp).
enum class Safety : std::uint8_t { Faithful, Gentle };
inline constexpr std::array<std::string_view, 2> kSafetyLevels = {"faithful", "gentle"};

// How far a build goes with the game's own talk in the person's own words (O267; taken_lines.hpp).
enum class TakenWay : std::uint8_t {
  Off,
  Dry,    // made, read and counted; nothing shown, said or hidden
  After,  // the person's version comes after the game's own line
  Over,   // and in its place
};

struct Behaviour {
  Features features;
  TakenWay game_talk = TakenWay::Off;
  Ranges range;
  Pacing pacing;
  Reactions reactions;
  Autonomy autonomy;
  Pools pools;
  KnowledgeLimits knowledge;
  MemoryLimits memory;
  ReplyLimits replies;
  Safety safety = Safety::Faithful;
  AllowTable allow;

  // What is done with the game's own talk: nothing without the player's yes, whatever the build or debug.game_talk says.
  [[nodiscard]] TakenWay talk_way() const noexcept { return features.game_talks ? game_talk : TakenWay::Off; }

  friend bool operator==(const Behaviour&, const Behaviour&) = default;
};

// The first value out of its bounds, by its key ("range.talk_m", "reactions.idle.cooldown_s", "allow.<key>"), or
// nothing when all are in bounds (a value that is not a number is out of bounds; an `allow` key of the wrong form, or
// one that turns `actions` or `gestures` on, is too). Never the value itself.
[[nodiscard]] std::optional<std::string> check_behaviour(const Behaviour& b);

}  // namespace en::core
