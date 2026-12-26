#pragma once
// Who may speak (NPC §1.3, §1.4, §2.2, §2.3; DESIGN §7.2, §7.5, §7.6; v0.4 slice 1): the full resolution of a character
// of the snapshot to a persona, a card or nothing, speech.toml's precedence and the built-in rules over it, its NPC
// type, and the cache that keeps each handle's answer. Pure; built once per content load, beside the directory.
//
// Resolution, in order (§2.3): 1. the persona's exact NpcParam row; 2. its non-zero entity id, then a verified
// character binding (NPC §4.5: its row, its entity id, or the boss bar it holds now, under rule (f)); 3. a card's verified param, range or model (O162: an
// unverified match never resolves); 4. the fallback card for a hostile character of a humanoid model; 5. nothing.
// Then speech.toml (speech_table.hpp), then the built-in rules, in code, which no entry overrides:
// - (a) a boss-bar holder speaks only combat lines while its bar shows (its live kind is boss);
// - (b) a character of the invader class (S1's signal, the checks record) is mute, but for one a character profile
//   binds, which speaks only combat lines;
// - (c) a persona's summon row, and a summoned NPC (`chr_type` 19) a character profile binds, speak only combat lines
//   and keep their `may_remember`; any other summoned NPC is mute;
// - (d) a spirit summon (S1's signal) and the player's mount (model 8000, ER05 §3) are perceived and mute;
// - (e) an unresolved, non-hostile character with a runtime NpcName gets `nothing_to_say` (no names are read before
//   S2, so none does yet);
// - (f) no character profile binds a spirit summon or the mount (`may_bind_character`).
// A signal S1 has not verified matches no one: before S1 no character is known as an invader or a spirit summon, so
// such a character resolves as any other does (a hostile humanoid as the fallback card, whose combat lines its
// `scripted = "unknown"` holds).
//
// The cache (§2.3): one entry per handle, valid while its key is unchanged (row, entity, model, `chr_type`, the bar it
// holds and the bar's name id, the hostile bit for humanoid models, the content's generation); 256 entries, the least
// recently used replaced; cleared on loading, at the title and on every content load. Unresolved answers are kept too.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "en/core/cards.hpp"
#include "en/core/checks.hpp"
#include "en/core/content.hpp"
#include "en/core/identity.hpp"
#include "en/core/npc_types.hpp"
#include "en/core/speech_lint.hpp"
#include "en/core/speech_table.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/snapshot.hpp"

namespace en::core {


struct Target {
  struct Persona {
    std::size_t index = 0;  // in the directory's pack
    std::string form;
    bool character = false;  // a character profile's (NPC §4.5), which is a record of the same pack
    friend bool operator==(const Persona&, const Persona&) = default;
  };
  struct Card {
    std::size_t index = 0;  // in the card set
    std::uint8_t variant = 0;
    friend bool operator==(const Card&, const Card&) = default;
  };
  struct Unresolved {
    friend bool operator==(const Unresolved&, const Unresolved&) = default;
  };
  std::variant<Unresolved, Persona, Card> v;

  friend bool operator==(const Target&, const Target&) = default;
};

enum class IdPath : std::uint8_t {
  None, Param, Entity, CardParam, CardRange, CardModel, Fallback, CharParam, CharEntity, CharBar, Presence
};
enum class Rule : std::uint8_t { None, BossBar, Invader, Summon, SpiritOrMount, NothingToSay };
[[nodiscard]] const char* to_string(IdPath p) noexcept;  // "none", "param", "entity", "card_param", ...
[[nodiscard]] const char* to_string(Rule r) noexcept;    // "none", "a", "b", "c", "d", "e"

struct Resolved {
  Target target;
  bool perceivable = false;
  bool may_speak = false;     // a voice source: AND-ed later with the stage's chat and every allowance and gate
  bool may_remember = false;  // always false for a card
  bool combat_only = false;   // rules (a) and (c): no conversation and no calm line
  Hint hint = Hint::None;
  IdPath path = IdPath::None;
  bool verified = false;   // the persona's row or entity, or the card's match, as its record says
  Rule rule = Rule::None;  // the built-in rule that decided last
  std::string brief;       // speech.toml's, for "nearby others" when no persona or card names it
  AllowSlots slots;        // for the allowances (npc_types.hpp)

  friend bool operator==(const Resolved&, const Resolved&) = default;
};

// What the snapshot says of a character beyond its Chr: the bar it holds, and whether its runtime name is read.
struct Sighting {
  bool bar_holder = false;
  std::int32_t bar_name_id = 0;
  bool has_name = false;  // a runtime NpcName (S2): none before text is read
};

struct IdKey {
  std::uint32_t param = 0;
  std::uint32_t entity = 0;
  std::uint32_t model = 0;
  std::uint8_t kind = 0;  // chr_type
  bool called = false;    // to a great foe's fight, whatever its type
  bool bar_holder = false;
  std::int32_t bar = 0;
  bool hostile_for_fallback = false;  // the hostile bit, kept for humanoid models only
  bool named_friendly = false;        // rule (e)'s inputs
  std::uint32_t gen = 0;

  friend bool operator==(const IdKey&, const IdKey&) = default;
};

class IdCache {
 public:
  static constexpr std::size_t kCapacity = 256;
  [[nodiscard]] const Resolved* get(proto::ChrHandle h, const IdKey& key) noexcept;
  void put(proto::ChrHandle h, const IdKey& key, Resolved r);
  void clear() noexcept { entries_.clear(); }
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }

 private:
  struct Entry {
    proto::ChrHandle handle;
    IdKey key;
    Resolved resolved;
    std::uint64_t used = 0;
  };
  std::vector<Entry> entries_;  // a vector, not a hash map: en-core's order replays bit for bit (ARCH §2.4)
  std::uint64_t tick_ = 0;
};

class Identity {
 public:
  Identity() = default;
  // Moves that never throw, as an Expected's value needs (expected.hpp): MSVC's map makes a node of its own when it is
  // moved, so its move constructor is not noexcept there, and a defaulted one of ours would not be either.
  Identity(const Identity&) = default;
  Identity& operator=(const Identity&) = default;
  Identity(Identity&&) noexcept = default;
  Identity& operator=(Identity&&) noexcept = default;
  ~Identity() = default;
  // Everything but the personas, from the pack's other files: the speech table, the cards, the types and the checks
  // records, each held to its schema and lints; any error refuses the pack. `lexicon` is the pack's (the seed rules),
  // `hostile_teams` teams.toml's set, `gen` the content's generation (the cache's key).
  [[nodiscard]] static proto::Expected<Identity, std::vector<ContentError>> build(
      const ContentPack& pack, const Lexicon& lexicon, Realm realm, std::span<const std::uint8_t> hostile_teams,
      std::uint32_t gen, std::vector<ContentError>& warnings);

  // The resolution of a character (above), through the cache. `build` is the game build's key for the checks record.
  [[nodiscard]] Resolved resolve(const proto::Chr& c, const Sighting& seen, std::string_view build,
                                 IdCache& cache) const;
  // The same without the cache.
  [[nodiscard]] Resolved resolve_now(const proto::Chr& c, const Sighting& seen, std::string_view build) const;

  [[nodiscard]] const SpeechTable& speech() const noexcept { return speech_; }
  [[nodiscard]] const CardSet& cards() const noexcept { return cards_; }
  // The identity pack's check (pack_check.hpp), which every resolution follows from then on; the cache is the caller's
  // to empty.
  void apply(const PackCheck& check) { personas_.apply(check); }
  template <class StageOf>
  bool at_stages(StageOf&& stage_of) { return personas_.at_stages(stage_of); }
  // The player's layers over the cards, merged after the shipped cards' lints (profile.hpp's apply_card_layers).
  void layer_cards(std::span<const PersonaLayer> layers, const Lexicon& lexicon, std::vector<LayerFinding>& findings);
  // The cards of the personas who fight (cards.hpp's persona_bark_card), in the pack's persona order, their seeds held
  // to the seed rules at load; and persona P's, if P fights.
  [[nodiscard]] std::span<const Card> persona_cards() const noexcept { return persona_cards_; }
  [[nodiscard]] const Card* persona_card(std::size_t persona) const noexcept;
  [[nodiscard]] const TypeTable& types() const noexcept { return types_; }
  [[nodiscard]] const Checks& checks() const noexcept { return checks_; }
  [[nodiscard]] Realm realm() const noexcept { return realm_; }
  [[nodiscard]] std::uint32_t gen() const noexcept { return gen_; }
  void set_gen(std::uint32_t gen) noexcept { gen_ = gen; }  // the core's, as it takes the content
  [[nodiscard]] bool loaded() const noexcept { return loaded_; }

  // Rule (f): whether a character profile may bind this character at all (never a spirit summon or the mount).
  [[nodiscard]] bool may_bind_character(const proto::Chr& c, std::string_view build) const noexcept;
  // On a side that is against the Tarnished; and a spirit the Tarnished called up. Block 9 says both (here.hpp).
  [[nodiscard]] bool hostile(std::uint8_t team) const noexcept;
  [[nodiscard]] bool spirit_summon(const proto::Chr& c, std::string_view build) const noexcept;

 private:
  [[nodiscard]] IdKey key_of(const proto::Chr& c, const Sighting& seen) const noexcept;
  [[nodiscard]] bool invader(const proto::Chr& c, std::string_view build) const noexcept;

  IdentityIndex personas_;
  struct Profile {
    std::string id;
    bool character = false;
    bool speaks = true;  // a character's `speech` (NPC §4.5)
    bool own = false;    // the player's own (S15.1.c)
  };
  std::vector<Profile> profiles_;  // by the pack's persona index
  SpeechTable speech_;
  CardSet cards_;
  std::vector<Card> persona_cards_;
  std::vector<std::size_t> persona_card_of_;  // by the pack's persona index: its index in persona_cards_, or npos
  TypeTable types_;
  Checks checks_;
  Realm realm_ = Realm::Game;
  std::vector<std::uint8_t> hostile_teams_;
  std::uint32_t gen_ = 0;
  bool loaded_ = false;
};

}  // namespace en::core
