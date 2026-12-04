#pragma once
// The checks record (WHY§689's "S3 passed" record, extended for v0.4: WHY§752; v0.4 slice 1): what the game has shown,
// one file per game build, `checks/<build>.toml` with the build's key from gal/builds.toml ("2.7.2.0-ww"). Our own
// content, verified as the flag catalogue's aliases are (MEM §6.3): an entry holds only when `verified = true` with its
// evidence, and an item of evidence that starts "ci:" makes it the eval's alone, holding in the Eval realm and never in
// the game's. **Unknown means held**: an entry that is missing, not verified, or for another build reads as not passed,
// and every gate that reads it holds its lines (NPC §9.4). It is not a setting: the player cannot change it.
//
// It holds, per build:
// - `[s3]`: `observer`, the native-talk and scripted-line observer (DESIGN §8.9 rule 1; "S3 passed"), and `detector`,
//   one entry per kind key ("card:godrick_soldier", "persona:kale", "boss:<family lo>", "named:<row>", "merchant",
//   "invader", "summon:npc"): its scripted-line detector verified;
// - `[s7]`: `npc_last_hit_by` (an NPC attacker's `last_hit_by`), `team_pairs` (teams.toml's team-pair table) and
//   `turned`;
// - `[s8]`: `status`, one entry per status of DESIGN §9.9 by its name ("poison", "scarlet_rot", ...), and `sleep`, the
//   sleep or senseless signal, one entry per kind key;
// - `[conceal]`: `crouching` and `invisible`, the concealment reads (ARCH §8.7);
// - `[s1]`: `invader` and `spirit_summon`, the signals of built-in rules (b) and (d), each with the `chr_type` values
//   it found (NPC §1.4: S1 settles them).
// What the design keeps elsewhere stays there: the per-kind `scripted` result (card files, persona form rows,
// types.toml's `[[boss]]` and `[[named]]`), the card ranges' verification (each card's `match`) and the bindings'.
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/identity.hpp"  // Realm
#include "en/proto/expected.hpp"

namespace en::core {

inline constexpr std::string_view kChecksFolder = "checks/";

// A verification as the content records it (MEM §6.3): it holds when verified, and a `ci:` one in the Eval realm only.
struct Verification {
  bool verified = false;
  bool ci = false;

  [[nodiscard]] bool holds(Realm realm) const noexcept { return verified && (!ci || realm == Realm::Eval); }
  friend bool operator==(const Verification&, const Verification&) = default;
};

// One build's record.
struct ChecksRecord {
  std::string build;  // the file's stem, as `build` inside it says
  Verification s3_observer;
  std::map<std::string, Verification, std::less<>> s3_detector;  // by kind key
  Verification s7_npc_last_hit_by;
  Verification s7_team_pairs;
  Verification s7_turned;
  std::map<std::string, Verification, std::less<>> s8_status;  // by status name
  std::map<std::string, Verification, std::less<>> s8_sleep;   // by kind key
  Verification conceal_crouching;
  Verification conceal_invisible;
  Verification s1_invader;
  std::vector<std::uint8_t> invader_chr_types;  // what S1 found, read only once verified
  Verification s1_spirit_summon;
  std::vector<std::uint8_t> spirit_summon_chr_types;

  friend bool operator==(const ChecksRecord&, const ChecksRecord&) = default;
};

// A check by its place in the record, for the gates: "s3.observer", "s3.detector.<kind key>", "s7.npc_last_hit_by",
// "s7.team_pairs", "s7.turned", "s8.status.<status>", "s8.sleep.<kind key>", "conceal.crouching", "conceal.invisible",
// "s1.invader", "s1.spirit_summon".
class Checks {
 public:
  Checks() = default;
  // Moves that never throw, as an Expected's value needs (expected.hpp): MSVC's map makes a node of its own when it is
  // moved, so its move constructor is not noexcept there, and a defaulted one of ours would not be either.
  Checks(const Checks&) = default;
  Checks& operator=(const Checks&) = default;
  Checks(Checks&&) noexcept = default;
  Checks& operator=(Checks&&) noexcept = default;
  ~Checks() = default;
  // Every `checks/*.toml` of the pack's other files. Errors name the file, the line and the key, never a value.
  [[nodiscard]] static proto::Expected<Checks, std::vector<ContentError>> parse(std::span<const ContentFile> others);

  // The record for a build (its key, "2.7.2.0-ww"); an empty one, where everything is unknown, for a build without one.
  [[nodiscard]] const ChecksRecord& record(std::string_view build) const noexcept;
  // Whether a check has passed for a build, in a realm: unknown is false.
  [[nodiscard]] bool passed(std::string_view build, std::string_view check, Realm realm) const noexcept;
  [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }

 private:
  std::vector<ChecksRecord> records_;
  ChecksRecord empty_;  // a build without a record: everything unknown
};

// The same for one record.
[[nodiscard]] bool passed(const ChecksRecord& r, std::string_view check, Realm realm) noexcept;

}  // namespace en::core
