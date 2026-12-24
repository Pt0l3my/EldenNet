#pragma once
// The own-initiative triggers (NPC §9.1; v0.4 slice 2): `barks/triggers.toml`, our own, which says what each event of
// Augur's catalogue starts: the reaction it is (the catalogue's id, `reactions.<id>` in settings.toml), the speaker
// rule that picks who says it (NPC §9.2), the cooldown's scope (§9.4 rule 3), the rule's priority and expiry, the class
// (Combat, Ambient, Autonomous), where its lines come from, the confidence it needs and the death gloat's banner rule.
// The cooldowns and the switches are the player's (`reactions`), never the file's; pacing and ranges likewise.
//
// Checked at load against Augur's registry: `on` names a kind of the catalogue (events.hpp), never a reserved seam;
// `match` names only boolean fields of that kind's payload, as the golden form writes them (golden.hpp's kind_fields);
// the speaker rule is one that kind can answer (a `killer` needs FoeKilled's `by`, a `victim` a victim). A kind that
// Augur does not emit in this build yet (FoeKilled waits for S7) loads, and its rows wait with it. Several rows may
// share an id, one per kind it is on (foe_fell on KilledNear and on FoeKilled); they agree on class and scope. User
// rule files stay off (DESIGN §6.3), so this is the only file. Errors name the file, the line and the key, never a
// value; any error refuses the pack.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/behaviour.hpp"
#include "en/core/content.hpp"
#include "en/core/schedule.hpp"
#include "en/proto/expected.hpp"

namespace en::core {

inline constexpr std::string_view kTriggersPath = "barks/triggers.toml";

enum class SpeakerRule : std::uint8_t {
  Subject,  // the event's subject (`subject`, `victim` and `target` read the actor the kind names)
  Victim,
  Target,
  NearestEngagedRecent,       // engaged with the Tarnished in the last 30 s, ≤ speaker_max_m of it, hostile to it
  NearestSideWitness,         // on the victim's side, ≤ 20 m from the death point
  NearestSubjectSideWitness,  // on the subject's side, ≤ 20 m from it, never the subject
  NearestEngagedWithSubject,  // engaged with the subject and hostile to it, nearest to it
  Killer,                     // FoeKilled's `by`
  NearestSideEngaged,         // on the Tarnished's side, engaged in the last 30 s
  AddresseeOrSideListener,    // a heard line's `to`, else the nearest listener ≤ 16 m on the speaker's side
  NearestWitness,             // the nearest persona that saw the deed, or a companion's moment (O242)
};
inline constexpr std::size_t kSpeakerRuleCount = 11;
[[nodiscard]] const char* to_string(SpeakerRule r) noexcept;  // "subject", "nearest_engaged_recent", ...

enum class Scope : std::uint8_t {
  Speaker,
  Squad,
  SpeakerOther,
  SpeakerStatus,
  SpeakerSubject,
  PersonaStage,
  PersonaItem,
  Global,
};
[[nodiscard]] const char* to_string(Scope s) noexcept;  // "speaker", "squad", "speaker+other", ...

enum class LineSource : std::uint8_t { PoolThenSeed, Seed, Pool, LiveThenSeed };
[[nodiscard]] const char* to_string(LineSource s) noexcept;  // "pool_then_seed", "seed", "pool", "live_then_seed"

struct TriggerLimits {
  float squad_window_s = 10.0f;
  float squad_radius_m = 20.0f;
  std::uint8_t max_labels = 2;
  float quiet_after_conversation_s = 3.0f;
  float persona_suppress_m = 15.0f;  // the fail-closed rule until S3 (DESIGN §8.7)
  float heard_ttl_s = 6.0f;          // a heard line's life (§9.8)

  friend constexpr bool operator==(const TriggerLimits&, const TriggerLimits&) = default;
};

struct Trigger {
  std::string id;                                   // the catalogue's id: a reaction, "addressed" or "autonomy"
  std::optional<Reaction> reaction;                 // empty for those two
  std::size_t kind = 0;                             // the event kind's index (events.hpp)
  std::vector<std::pair<std::string, bool>> match;  // boolean payload fields that must hold
  SpeakerRule speaker = SpeakerRule::Subject;
  float speaker_max_m = 20.0f;
  Scope scope = Scope::Speaker;
  std::uint8_t priority = 5;  // 0 is highest
  float expiry_s = 2.5f;
  LineClass cls = LineClass::Combat;
  LineSource lines = LineSource::PoolThenSeed;
  float min_confidence = 0.0f;
  std::optional<std::uint16_t> until_banner;  // never once this banner shows (player_fell: 5)
  bool bypass_gap = false;                    // both gaps and the window's cap (player_fell)
  std::size_t line = 0;

  friend bool operator==(const Trigger&, const Trigger&) = default;
};

class Triggers {
 public:
  Triggers() = default;
  // The file, held to its schema and checked against Augur's registry (above).
  [[nodiscard]] static proto::Expected<Triggers, std::vector<ContentError>> parse(const ContentFile& file);
  // From the pack's other files: the file's rows, or none when the pack has no such file.
  [[nodiscard]] static proto::Expected<Triggers, std::vector<ContentError>> from(std::span<const ContentFile> others);

  [[nodiscard]] const TriggerLimits& limits() const noexcept { return limits_; }
  [[nodiscard]] std::span<const Trigger> rows() const noexcept { return rows_; }
  // The rows on an event kind, in file order.
  [[nodiscard]] std::vector<const Trigger*> on(std::size_t kind) const;
  // The first row of an id.
  [[nodiscard]] const Trigger* find(std::string_view id) const noexcept;

 private:
  TriggerLimits limits_;
  std::vector<Trigger> rows_;
};

// The allowance a reaction needs (NPC §9.1's catalogue; §1.4): `combat` for the combat reactions, `status_reactions`
// for the four status ones, `npc_to_npc` for greet_npc and answer, and so on; `reactions` for idle and the witness
// remarks.
[[nodiscard]] Allow allowance_of(Reaction r) noexcept;

}  // namespace en::core
