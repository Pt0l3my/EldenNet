#pragma once
// Identity (NPC §2; O45): which persona a character of the snapshot is, matched by id to its data. A character binds
// by its NpcParam row (`npc_params`), else by a non-zero entity id (`entity_ids`, the disambiguator for overhauls that
// swap rows); nothing is matched by name. The directory joins that index to the content pack and works out each
// persona's active stage (NPC §3.2) from v0.1's predicates (predicates.hpp).
//
// A `test_only` persona is never put in the game's index (NPC §2.1): in `Realm::Game`, the realm the DLL builds, its
// rows are left out whatever they hold, an override's included, so it never resolves in game. `Realm::Eval` (the
// self-test, the eval and the tests) keeps them. The tests bind the test persona to an invented character of the fake
// game through an overrides folder of their own (DESIGN §11.4; WHY§364 (1): tests/scenarios/talk/overrides/), whose
// index gives the persona that character's row and keeps it `test_only`; so the binding lives in a test fixture, and
// holds only in the Eval realm.
//
// A character profile (NPC §4.5, §2.3 step 2) binds by a verified NpcParam row or entity id, after every persona, and
// by the boss bar it holds now; an unverified binding of a character's binds no one, as if there were no profile
// (nothing speaks on an unverified binding). The player's mount is never one (built-in rule (f), who.hpp).
//
// A character of the player's own (profile.hpp; S15.1.c) comes between the two: after every persona and before a shipped
// character, and only for one who agrees with every number its `seen` records hold.
//
// A row that names its `expect_name_id` is held to the live row's (pack_check.hpp, NPC §2.6): one that misses binds no
// one, and one not answered yet leaves its character silent. The name on screen is the game's own (names.hpp, §2.7).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "en/augur/rules.hpp"  // PredicateId
#include "en/core/content.hpp"
#include "en/core/pack_check.hpp"
#include "en/core/predicates.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {

inline constexpr std::uint32_t kMountModel = 8000;  // the player's mount's character id (ER05 §3)
using proto::kChrTypeWhiteSummonNpc;

enum class Realm : std::uint8_t {
  Game,  // the DLL in the game: test_only personas never resolve
  Eval,  // the self-test, the eval and the tests: they do
};

// How a character resolved to a persona (NPC §2.3's paths, as v0.2 has them).
struct Binding {
  std::size_t persona = 0;  // the persona's index in the directory's pack
  std::string form;         // the row's form: default, summon, ...
  bool verified = false;    // the row, entity id or bar is verified
  enum class Path : std::uint8_t { Param, Entity, Bar, Presence } path = Path::Param;
  bool character = false;   // a character profile's (NPC §4.5)
  Pose pose = Pose::Stands;  // the row's

  friend bool operator==(const Binding&, const Binding&) = default;
};

class IdentityIndex {
 public:
  IdentityIndex() = default;
  [[nodiscard]] static IdentityIndex build(const ContentPack& pack, Realm realm);

  // A persona by the exact NpcParam row, then by a non-zero entity id (nothing else binds a persona); then a character
  // the same way.
  [[nodiscard]] std::optional<Binding> resolve(const proto::Chr& chr) const;
  // The character bound to the boss bar this one holds (`name_id`, the bar's), whose row agrees where the binding
  // names one.
  [[nodiscard]] std::optional<Binding> resolve_bar(const proto::Chr& chr, std::int32_t name_id) const;
  // The rows that name a name id, in the file's order, and what their check found (NPC §2.6), which the two above
  // follow from then on.
  [[nodiscard]] const std::vector<CheckedRow>& checks() const noexcept { return checks_; }
  void apply(const PackCheck& check);
  // The rows a persona has only between two of its stages (NpcParamRow's from_stage and until_stage: a body it takes on
  // or leaves behind). `stage_of` gives a persona's active stage; true when a row was gained or lost. Before the first
  // call every persona stands at its first stage, so a body still to come is no one's.
  template <class StageOf>
  bool at_stages(StageOf&& stage_of) {
    bool moved = false;
    for (Staged& r : staged_) {
      const std::size_t now = stage_of(r.persona);
      const bool away = now < r.from || now >= r.until;
      moved = moved || away != r.away;
      r.away = away;
    }
    return moved;
  }
  // Whether a persona or a character of the files would be here but for the check: held while its row waits for its
  // answer, or a persona of a failed pack. So is a body that is not its persona's at this stage. No card stands in for
  // one.
  [[nodiscard]] bool silenced(const proto::Chr& chr) const;
  [[nodiscard]] Realm realm() const noexcept { return realm_; }
  [[nodiscard]] std::size_t rows() const noexcept {
    return by_param_.size() + by_entity_.size() + character_by_param_.size() + character_by_entity_.size() +
           by_bar_.size() + own_.size();
  }

 private:
  Realm realm_ = Realm::Game;
  std::unordered_map<std::uint32_t, Binding> by_param_;
  std::unordered_map<std::uint32_t, Binding> by_entity_;
  std::unordered_map<std::uint32_t, Binding> character_by_param_;
  std::unordered_map<std::uint32_t, Binding> character_by_entity_;
  struct Bar {
    std::uint32_t name_id = 0;
    std::uint32_t expect_param = 0;  // 0: any holder
    Binding binding;
  };
  std::vector<Bar> by_bar_;  // in the index's order
  struct Own {  // the player's own characters, a record each, in the files' order
    SeenRecord seen;
    Binding binding;
  };
  std::vector<Own> own_;
  std::vector<CheckedRow> own_refused_;
  // The first of the player's own whom `chr`, holding the bar `bar` (0: none), agrees with.
  [[nodiscard]] const Binding* own_of(const proto::Chr& chr, std::uint32_t bar) const;
  std::vector<CheckedRow> checks_;
  std::vector<std::uint32_t> refused_;  // sorted: rows that bind no one
  std::vector<std::uint32_t> held_;     // sorted: rows whose answer is awaited
  bool personas_off_ = false;           // a failed pack
  struct Staged {
    std::uint32_t param = 0;
    std::size_t persona = 0;
    std::size_t from = 0, until = 0;  // the stages' places in the file: at `from`, no more at `until`
    bool away = false;                // not the persona's at the stage last told
  };
  std::vector<Staged> staged_;  // few: only the rows that name a stage
};

// What the core knows of its personas: the content pack, the index built from it for a realm, and each stage's `when`
// compiled. Built once per content load; the conversation reads it.
class Directory {
 public:
  Directory() = default;
  [[nodiscard]] static Directory build(ContentPack pack, Realm realm, const Predicates& predicates);

  [[nodiscard]] const ContentPack& pack() const noexcept { return pack_; }
  [[nodiscard]] const IdentityIndex& index() const noexcept { return index_; }
  void apply(const PackCheck& check) { index_.apply(check); }
  template <class StageOf>
  bool at_stages(StageOf&& stage_of) { return index_.at_stages(stage_of); }
  [[nodiscard]] std::size_t size() const noexcept { return pack_.personas.size(); }
  [[nodiscard]] const Persona& persona(std::size_t i) const { return pack_.personas[i]; }
  [[nodiscard]] std::optional<std::size_t> find(std::string_view id) const noexcept;

  // NPC §3.2: the last stage in file order whose `when` holds. A `when` v0.1's predicates cannot evaluate (flag(),
  // boss(), stage() and region() are refused until the catalogue) is Unknown: such a stage is inactive if it shows
  // anything of its own (PersonaStage::shows: a showing field, or the NPC's knowledge file naming the stage), and
  // active if it only restricts. The base stage's `when` is "true".
  [[nodiscard]] std::size_t active_stage(std::size_t persona, const Predicates& predicates,
                                         const PredicateFacts& facts) const;

 private:
  ContentPack pack_;
  IdentityIndex index_;
  std::vector<std::vector<std::optional<augur::PredicateId>>> when_;  // per persona, per stage: none when Unknown
};

}  // namespace en::core
