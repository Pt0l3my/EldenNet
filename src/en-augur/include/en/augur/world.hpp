#pragma once
// The world model (ARCH §8.2, §8.7, §8.9 step 1): the last processed snapshot as trackers (one per character, dropped
// after 2 s absent; the Tarnished; the world), each with its detector states and a short history; the engagement
// machine for each pair of the Tarnished and a hostile character, with its squads; the combat state; the stance
// towards each viewer; and what the boss outcome reads. A dropped snapshot never fakes an edge: every derivation
// compares with the last *processed* snapshot.
//
// Game-neutral: what the game's values mean (the hostile teams, the victory banners, the throw states of a critical
// hit, the open world's areas) comes in as WorldFacts, which en-core supplies.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/augur/detectors.hpp"
#include "en/augur/events.hpp"
#include "en/augur/rules.hpp"
#include "en/augur/signals.hpp"
#include "en/augur/types.hpp"
#include "en/proto/snapshot.hpp"

namespace en::augur {

class AugurCtx;

// The game's meanings, as en-core knows them (teams.toml, DESIGN §5.3, §6.5, ARCH §8.8).
struct WorldFacts {
  // The live teams that are hostile to the Tarnished. No list is known to be whole: whoever strikes them is a foe too
  // (WorldModel::hostile).
  std::vector<std::uint8_t> hostile_teams;
  std::uint8_t no_team = 0;  // the live team that names no side: a foe's may read so for a moment (WorldModel::hostile)
  std::vector<std::uint16_t> victory_banners;  // a boss fight's Victory evidence
  std::uint8_t crit_player_throw = 0;          // CritLanded: the Tarnished's throw state ...
  std::uint8_t crit_victim_throw = 0;          // ... while the victim's is this one
  std::vector<std::uint8_t> open_world_areas;  // the same area means the same area byte here, else the same block
};

// The bounds of §8.7 and §8.10.
inline constexpr std::size_t kMaxTrackers = 256;
// How long a foe stays one while its live team names no side. Seen in play: 48, 0 and 48 again within 3.6 s.
inline constexpr Mono kSideGapMs = 10'000;
inline constexpr Mono kTrackerDropMs = 2000;
inline constexpr Mono kEngageTimeoutMs = 12000;
inline constexpr float kEngageEndM = 30.0f;
inline constexpr float kNearM = 8.0f;
inline constexpr float kLockClosingM = 20.0f;
inline constexpr float kLockClosingShrinkM = 3.0f;
inline constexpr Mono kLockClosingMs = 2000;
inline constexpr Mono kFledWindowMs = 5000;
inline constexpr float kFledGrowM = 15.0f;
inline constexpr float kFledBeyondM = 25.0f;
inline constexpr Mono kSquadRecentMs = 10000;
inline constexpr float kSquadJoinM = 20.0f;
inline constexpr Mono kCombatSignalMs = 8000;
inline constexpr Mono kHardWindowMs = 3000;
inline constexpr float kHardFraction = 0.30f;
inline constexpr float kWitnessM = 20.0f;   // AllyDied's witnesses; an unseen attack's reach; KilledNear's witnesses
inline constexpr float kTalkWithM = 3.0f;   // a native talk's persona (DESIGN §6.5)
inline constexpr float kFoughtBesideM = 40.0f;  // FoughtBeside: a persona within the combat radius at a Victory
inline constexpr float kConfGate = 0.6f;     // gating and barks use only engagements of this confidence or more
// PersonaAway's dwell (DESIGN §6.5): the Tarnished within this of a last-seen point, or range.talk_m where that is less,
// in its block, without perceiving its persona, this long.
inline constexpr float kAwayNearM = 8.0f;
inline constexpr Mono kAwayDwellMs = 1000;
// IdleNear's check (DESIGN §6.5; ARCH §8.2's Timer; v0.4): `idle_due` is true for a card in the whole second of its
// phase, once every 30 s (the phase its handle's splitmix64 mod 30), while it is alive, unengaged (below the gate's
// confidence), on screen and 8 to 30 m from the Tarnished: 30 m is range.hear_m's upper bound, and the scheduler holds
// the line to the player's setting. Any other character is not sampled.
inline constexpr std::uint64_t kIdlePeriodS = 30;
inline constexpr float kIdleNearM = 8.0f;
inline constexpr float kIdleFarM = 30.0f;
[[nodiscard]] std::uint64_t idle_phase(ChrHandle h) noexcept;

// The player's settings Augur reads (DESIGN §6.5, §8.9; NPC §9.9): `range.talk_m` (CameNear's radius, an enter_radius
// with `range = "talk_m"`, and AutonomyTick's ring for personas), `range.hear_m` (its ring for cards) and
// `autonomy.period_s`. The core passes them on every step; the defaults are the settings' own.
struct Tuning {
  float talk_m = 25.0f;
  std::uint32_t autonomy_period_s = 120;
  float hear_m = 20.0f;
  friend constexpr bool operator==(const Tuning&, const Tuning&) = default;
};
// AutonomyTick's check (NPC §9.9; v0.4): `autonomy_due` is true for a persona, or a card's character, in the whole
// second of its phase, once every `autonomy.period_s` (the phase its handle's splitmix64 mod the period), while it is
// alive and within `range.talk_m` of the Tarnished (a persona) or `range.hear_m` (a card's, and only out of a fight),
// whatever `autonomy.enabled` says (the scheduler reads the switch). Any other character is not sampled.
[[nodiscard]] std::uint64_t autonomy_phase(ChrHandle h, std::uint32_t period_s) noexcept;

// A small ring of the newest N items, oldest first.
template <class T, std::size_t N>
class Ring {
 public:
  void push(const T& v) noexcept {
    items_[(start_ + size_) % N] = v;
    if (size_ < N) {
      ++size_;
    } else {
      start_ = (start_ + 1) % N;
    }
  }
  [[nodiscard]] std::size_t size() const noexcept { return size_; }
  [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
  [[nodiscard]] const T& operator[](std::size_t i) const noexcept { return items_[(start_ + i) % N]; }
  [[nodiscard]] const T& back() const noexcept { return (*this)[size_ - 1]; }
  void clear() noexcept { start_ = size_ = 0; }

 private:
  std::array<T, N> items_{};
  std::size_t start_ = 0;
  std::size_t size_ = 0;
};

struct HistSample {
  Mono t = 0;
  float hp_frac = 0;  // NaN-free: 0 when max is 0
  float dist = 0;     // the Tarnished's distance (a character's); 0 for the Tarnished
};

// One transition of the engagement machine on this step (§8.7).
struct EngTransition {
  bool engaged = true;  // false: disengaged
  EngageVia via = EngageVia::Hit;
  float conf = 0;
  DisengageWhy why = DisengageWhy::Timeout;
  bool fled = false;
  SquadId squad = 0;
  std::optional<ChrHandle> foe;  // whom the fight is with; none: the Tarnished
};

struct Engagement {
  bool on = false;
  float conf = 0;
  EngageVia via = EngageVia::Hit;
  Mono since = 0;
  Mono last_activity = 0;  // the last exchange or lock-on
  SquadId squad = 0;
  bool rearm = false;  // after a Timeout, Near and lock-on start it again only once neither holds (impl)
  std::optional<ChrHandle> foe;  // whom the fight is with; none: the Tarnished
};

struct Tracker {
  ChrHandle handle;
  bool present = false;  // in the last processed snapshot
  Mono last_seen = 0;
  proto::Chr chr;  // as last processed
  Subject subject;
  bool has_prev = false;
  std::uint32_t prev_hp = 0;
  bool hp_delta_valid = false;
  float hp_delta = 0;  // (prev hp − hp) / max
  // It has struck the Tarnished: a foe from then on, whatever its team. Never a persona, whose side is its team's and
  // its story's, nor one called to the Tarnished's side.
  bool struck_player = false;
  std::optional<Mono> foe_team_at;  // when its live team was last a hostile one
  Ring<HistSample, 32> hist;
  Engagement eng;
  std::optional<EngTransition> transition;  // this step's
  std::vector<DetState> det;                // by rule index
};

struct PlayerTrack {
  bool present = false;
  bool ever = false;
  Mono last_seen = 0;
  proto::Player p;
  bool has_prev = false;
  std::uint32_t prev_hp = 0;
  bool hp_delta_valid = false;
  float hp_delta = 0;
  Ring<HistSample, 32> hist;
  std::vector<DetState> det;
};

// Between two parts of one talk the game's record names no speaker for 0.07 to 0.15 s (Lodestar's rounds 45 and 46):
// a talk has ended once nothing of it has been seen for this long.
inline constexpr Mono kTalkHoldMs = 1000;

struct WorldTrack {
  bool has_snapshot = false;
  Mono t = 0;
  proto::Ui ui;
  proto::Boss boss;
  std::optional<proto::Place> place;
  std::optional<Mono> native_talk_since;  // while a native talk is up, and for kTalkHoldMs after
  std::optional<Mono> native_talk_off;    // the first snapshot without it since: its end, once the hold is over
  std::optional<Mono> native_talk_started;  // the last one's start, kept after it ends (NativeTalkEnded's held_ms)
  // The talk record's speaker in the snapshot before this one: who spoke the line that a change of the line's id
  // ends (NativeLineHeard's Ended).
  std::optional<proto::ChrHandle> line_speaker_before;
  std::vector<DetState> det;
};

// One last-seen point PersonaAway watches (DESIGN §6.5), as en-core gave it this step: once due (the Tarnished near it
// for kAwayDwellMs without perceiving its persona) it is counted in `away_due`, and once its PersonaAway is emitted it
// never fires again at that point. A point that moves (a new meeting or PersonaSeen) is watched afresh.
struct AwayWatch {
  AwayPoint point;
  std::optional<Mono> near_since;
  bool due = false;
  bool fired = false;
};

struct Squad {
  SquadId id = 0;
  SideId side;  // the same card, or the same live team for a character that is no card (§8.7)
  std::vector<ChrHandle> members;
};

// A boss fight as the outcome reads it: its ordinal in the session, when it started and ended, its bars, and the
// evidence seen since it started.
struct Barred {  // one that a great foe's bar has shown
  ChrHandle handle;
  bool fell = false;  // seen dead since
  // Not among the characters at the last look that showed its bar: a body may leave them at the blow that fells it, with
  // health left and no dead bit (one great foe did, in play), so that its end was not seen.
  bool lost = false;
};

struct BossFight {
  std::uint32_t ordinal = 0;
  Mono started = 0;
  proto::FixedVector<proto::BossBar, 3> bars;
  std::optional<Mono> victory_at;  // a victory banner, or the game's own mark of a great foe's fall (note_great_fall)
  // Everyone a bar of the fight has shown: with all of them dead the fight is won, with a banner or without one (a
  // build may not give the banner's number).
  proto::FixedVector<Barred, 8> foes;
  std::optional<Mono> fell_at;  // when the last of them that stood fell; none while one stands
  std::optional<Mono> died_at;     // a PlayerDied emitted
};

enum class Stance : std::uint8_t { Enemy, Turned, Ally, Bystander };

class WorldModel {
 public:
  explicit WorldModel(WorldFacts facts = {});

  // Fresh detector states for a rule set of n rules (a reload starts every detector again).
  void set_rule_count(std::size_t n);
  // Step 1 of §8.9 for a processed snapshot: trackers, the Tarnished, the world, the engagement machine, squads and
  // the combat state.
  void update(const proto::WorldSnapshot& s, const AugurCtx& ctx);
  // A loading screen (§9: InWorld → Loading): engagements and squads cleared silently, the characters forgotten, every
  // enter_radius re-armed. The Tarnished's and the world's detectors carry on.
  void loading(std::span<const Rule> rules);
  // Records a PlayerDied emitted: the boss outcome's Death evidence, and this death told.
  void note_player_died(Mono t);
  // The game has just marked a great foe as fallen (its flag, which the caller reads): a fight's Victory evidence, while
  // one is on or its outcome waits. Before the snapshot of that moment is processed.
  void note_great_fall() noexcept { great_fall_ = true; }
  // Whether the Tarnished's death has been told and they have not been seen alive since. Its signs come seconds apart
  // (up to 6.0 s after the fall at eight deaths in the owner's game), and whatever comes before they live again is of it.
  [[nodiscard]] bool death_told() const noexcept { return death_told_; }
  // PersonaAway's points that are due and not yet emitted, each marked emitted (the builder's, once per point).
  void take_away_due(std::vector<PersonaId>& out);
  [[nodiscard]] std::span<const AwayWatch> away() const noexcept { return away_; }

  [[nodiscard]] std::span<Tracker> trackers() noexcept { return trackers_; }
  [[nodiscard]] std::span<const Tracker> trackers() const noexcept { return trackers_; }
  [[nodiscard]] Tracker* find(ChrHandle h) noexcept;
  [[nodiscard]] const Tracker* find(ChrHandle h) const noexcept;
  [[nodiscard]] PlayerTrack& player() noexcept { return player_; }
  [[nodiscard]] const PlayerTrack& player() const noexcept { return player_; }
  [[nodiscard]] WorldTrack& world() noexcept { return world_; }
  [[nodiscard]] const WorldTrack& world() const noexcept { return world_; }
  [[nodiscard]] std::span<const Squad> squads() const noexcept { return squads_; }
  [[nodiscard]] const std::optional<BossFight>& fight() const noexcept { return fight_; }
  [[nodiscard]] const WorldFacts& facts() const noexcept { return facts_; }
  [[nodiscard]] Mono now() const noexcept { return world_.t; }
  void set_tuning(const Tuning& t) noexcept { tuning_ = t; }
  [[nodiscard]] const Tuning& tuning() const noexcept { return tuning_; }
  // The persona a native talk is with at the last snapshot: the nearest present, living persona within 3 m while the
  // popup's talk id, the talk camera or the HUD's pop-up menu is up (DESIGN §6.5; S3 picks the signals).
  [[nodiscard]] const std::optional<ChrHandle>& talk_with() const noexcept { return talk_with_; }

  // The samples of §8.3's derivations at the last processed snapshot.
  [[nodiscard]] Value sample(SignalId id, const Tracker& t) const noexcept;
  [[nodiscard]] Value sample_player(SignalId id) const noexcept;
  [[nodiscard]] Value sample_world(SignalId id) const noexcept;

  [[nodiscard]] bool hostile(const proto::Chr& c) const noexcept;
  // Whether its live team names no side: some soldiers' until they notice somebody, and some people's who wait in peace.
  [[nodiscard]] bool sideless(const proto::Chr& c) const noexcept { return c.team == facts_.no_team; }
  // A character's side (§8.7): its card, or its live team when it is no card. The Tarnished's side holds the Tarnished
  // and whoever was called to a fight; S7 is to show which live teams fight beside it.
  [[nodiscard]] static SideId side_of(const Tracker& t) noexcept;
  [[nodiscard]] bool in_combat() const noexcept;
  // When a blow last fell either way, or an engagement last stood: a calm is counted from here.
  [[nodiscard]] const std::optional<Mono>& last_combat_signal() const noexcept { return last_combat_signal_; }
  // A character's combat: engaged with the Tarnished, or with the foe it was called to fight, at the gate's confidence
  // or more.
  [[nodiscard]] static bool combatant(const Tracker& t) noexcept { return t.eng.on && t.eng.conf >= kConfGate; }
  // The highest HP fraction over the last `window` ms minus the current one: how hard the subject was hit.
  [[nodiscard]] static float drop_within(const Ring<HistSample, 32>& hist, Mono now, Mono window) noexcept;
  // The stance of x towards the viewer (§8.7), from what v0.1 can read: no one reads as turned until S7, and only
  // those called to a fight are on the Tarnished's side with it.
  [[nodiscard]] Stance stance(const ActorRef& viewer, const ActorRef& x) const noexcept;
  // Whether the Tarnished is concealed from the viewer (§8.7): never, until crouching and invisibility are verified.
  [[nodiscard]] bool concealed_from(const ActorRef&) const noexcept { return false; }
  // An actor's position and block, if it is the Tarnished or a present character.
  [[nodiscard]] std::optional<std::array<float, 3>> position(const ActorRef& a) const noexcept;
  [[nodiscard]] std::optional<BlockId> block(const ActorRef& a) const noexcept;
  [[nodiscard]] bool same_area(BlockId a, BlockId b) const noexcept;

 private:
  void update_player(const proto::WorldSnapshot& s, Mono t);
  void update_world(const proto::WorldSnapshot& s, Mono t);
  void update_fight(Mono t);  // who the bars have shown, and who of them has fallen
  void update_trackers(const proto::WorldSnapshot& s, Mono t, const AugurCtx& ctx);
  void update_away(Mono t, const AugurCtx& ctx);
  [[nodiscard]] std::optional<ChrHandle> talk_partner() const;
  void update_engagement(Tracker& tr, Mono t);
  void update_called(Tracker& tr, Mono t);
  void end_engagement(Tracker& tr);
  SquadId join_squad(const Tracker& tr, Mono t);
  void leave_squad(Tracker& tr);
  bool hit_by_player(const Tracker& tr) const noexcept;
  bool hit_player(const Tracker& tr) const noexcept;
  bool crit_by_player(const Tracker& tr) const noexcept;

  WorldFacts facts_;
  std::size_t rule_count_ = 0;
  std::vector<Tracker> trackers_;
  PlayerTrack player_;
  WorldTrack world_;
  std::vector<Squad> squads_;
  SquadId next_squad_ = 1;
  std::optional<Mono> last_combat_signal_;
  std::optional<ChrHandle> talk_with_;  // the persona a native talk is with (talking_with), at the last snapshot
  std::vector<AwayWatch> away_;         // PersonaAway's watch, in en-core's order
  std::uint64_t away_due_ = 0;          // how many points have come due (away_due: count_increment fires on it)
  Tuning tuning_;
  bool strikers_known_ = true;  // the last snapshot said who struck whom (ReadHealth)
  std::optional<BossFight> fight_;
  std::uint32_t fights_ = 0;
  bool death_told_ = false;
  bool great_fall_ = false;  // noted, for the next snapshot
};

}  // namespace en::augur
