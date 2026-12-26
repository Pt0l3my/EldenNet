#pragma once
// NPC types and allowances (NPC §1.4; DESIGN §7.6; O38; v0.4 slice 1): `identity/types.toml`, our own catalogue of the
// types of NPC, each with an id, a label in our words (at most 32 characters), a kind, tags and a `match`, and the
// shipped allowances per kind or type; its per-boss (`[[boss]]`, keyed by NpcParam family) and other named records
// (`[[named]]`, by row or family), which hold only S3's `scripted` result and carry no name; and the allowance
// resolver over it and the player's `allow` tables (behaviour.hpp). Pure: the content loader hands the text over.
//
// A type's `match` reuses speech.toml's keys (`persona`, `param`, `range`, `model`), names a card (`card = id`) or a
// kind rule in code (`rule = boss | invader | summon_npc | summon_spirit | mount`, who.hpp). Every tag is a lead until
// its spike verifies it. Card types are listed like any other, one per enabled card (a lint), the fallback's included.
// Persona, character and other named slots come from the content and the game, never from this file.
//
// **Allowances only narrow.** Precedence: the profile slot (`persona:`, `character:`, `mine:`) > the other named slot
// (`named:<param>`) > the type > the live kind (boss, summon, invader while the state holds) > the base kind > the
// shipped default here (looked up by the type, then the live kind, then the base kind). `reactions` resolves per
// catalogue id: a level's `reactions.<id>` first, then that level's `reactions` as a whole. Nothing set reads off.
// `unknown` is locked off, and `actions` and `gestures` never turn on (O41). A voice source (speech.toml's `may_speak`,
// a card's `speech`) is not an allowance: turning `dialogue` on gives a creature nothing to say.
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/behaviour.hpp"
#include "en/core/cards.hpp"
#include "en/core/content.hpp"
#include "en/proto/expected.hpp"

namespace en::core {

inline constexpr std::string_view kTypesPath = "identity/types.toml";

// What a type matches (speech.toml's keys, a card, or a kind rule in code).
struct TypeMatch {
  enum class Kind : std::uint8_t { Persona, Param, Range, Model, Card, Rule };
  Kind kind = Kind::Rule;
  std::string name;      // Persona: its id; Card: the card's id; Rule: the rule's name
  std::uint32_t lo = 0;  // Param (lo == hi), Range
  std::uint32_t hi = 0;
  std::uint32_t model = 0;

  friend bool operator==(const TypeMatch&, const TypeMatch&) = default;
};

// Whether those of a type live, or live in death (types.toml's `life`): the line of a fall tells it to one whose persona
// `tells_dead`, and to nobody else. Unsaid: the type has no `life`, and no line says a word of it.
enum class Life : std::uint8_t { Unsaid, Living, InDeath };

struct NpcType {
  std::string id;     // "creature:troll", "card:godrick_soldier", "boss", "mount", ...
  std::string label;  // our own words
  NpcKind kind = NpcKind::Unknown;
  std::map<std::string, std::string, std::less<>> tags;  // race, faction: words of the file's [tags] (leads)
  Life life = Life::Unsaid;
  TypeMatch match;
  std::size_t line = 0;

  friend bool operator==(const NpcType&, const NpcType&) = default;
};

// A per-boss or other named record: S3's `scripted` result for a row or a family, and nothing else.
struct ScriptedRecord {
  std::uint32_t lo = 0;
  std::uint32_t hi = 0;
  Scripted scripted = Scripted::Unknown;

  friend bool operator==(const ScriptedRecord&, const ScriptedRecord&) = default;
};

// Who a speaker is to the allowances: its slots and types from the most specific.
struct AllowSlots {
  std::string profile;          // "persona:<id>", "character:<id>" or "mine:<id>"; empty: none
  std::string named;            // "named:<param>"; empty: none
  std::string type;             // a type of types.toml, or the persona's slot; "unknown" when unresolved
  std::optional<NpcKind> live;  // boss, summon or invader while the state holds
  NpcKind kind = NpcKind::Unknown;

  friend bool operator==(const AllowSlots&, const AllowSlots&) = default;
};

// A persona's: its own slot, of the kind `named`.
[[nodiscard]] AllowSlots persona_slots(std::string_view id);
// A character profile's, across every NPC it binds (NPC §4.7): its own slot, of the kind `named` too.
[[nodiscard]] AllowSlots character_slots(std::string_view id);
[[nodiscard]] AllowSlots own_slots(std::string_view id);  // "mine:<id>", a character of the player's own

// identity/types.toml's `[tags]` (O193): the words a `race` or a `faction` tag may take, each a list of distinct words.
// The one reader of that table: TypeTable reads its own through it, and the knowledge model reads it alone (proposal
// 0009: its `race:` and `faction:` selectors and [[belongs.also]] rows), so both check against the same words.
class TagWords {
 public:
  TagWords() = default;
  // Moves that never throw, as TypeTable's (MSVC's map).
  TagWords(const TagWords&) = default;
  TagWords& operator=(const TagWords&) = default;
  TagWords(TagWords&&) noexcept = default;
  TagWords& operator=(TagWords&&) noexcept = default;
  ~TagWords() = default;
  // The catalogue file's [tags] alone: its errors are the file's TOML and [tags]' own, never the rest's (TypeTable
  // reports those). A file with no [tags] gives no words.
  [[nodiscard]] static proto::Expected<TagWords, std::vector<ContentError>> parse(const ContentFile& file);

  [[nodiscard]] bool has(std::string_view key, std::string_view word) const noexcept;
  [[nodiscard]] std::span<const std::string> words(std::string_view key) const noexcept;  // empty when none

 private:
  friend class TypeTable;
  std::map<std::string, std::vector<std::string>, std::less<>> words_;
};

class TypeTable {
 public:
  TypeTable() = default;
  // Moves that never throw, as an Expected's value needs (expected.hpp): MSVC's map makes a node of its own when it is
  // moved, so its move constructor is not noexcept there, and a defaulted one of ours would not be either.
  TypeTable(const TypeTable&) = default;
  TypeTable& operator=(const TypeTable&) = default;
  TypeTable(TypeTable&&) noexcept = default;
  TypeTable& operator=(TypeTable&&) noexcept = default;
  ~TypeTable() = default;
  // `cards`: the loaded cards (a card type names an enabled card, and each enabled card has its type).
  [[nodiscard]] static proto::Expected<TypeTable, std::vector<ContentError>> parse(const ContentFile& file,
                                                                                   const CardSet& cards);

  [[nodiscard]] std::span<const NpcType> types() const noexcept { return types_; }
  [[nodiscard]] const NpcType* type(std::string_view id) const noexcept;
  // The type of a card, by its id.
  [[nodiscard]] const NpcType* card_type(std::string_view card) const noexcept;
  // The type of a character that resolved to no persona and no card, by its row and model (most specific first: param,
  // then the narrowest range, then the model), else by the kind rule that holds for it (`rules`, in kKindRules' names).
  [[nodiscard]] const NpcType* match(std::uint32_t param, std::uint32_t model,
                                     std::span<const std::string_view> rules) const noexcept;
  // The shipped allowances for a kind's name or a type's id; null when the file sets none.
  [[nodiscard]] const AllowSet* shipped(std::string_view kind_or_type) const noexcept;
  // S3's scripted result for a boss's or another named NPC's row; Unknown when no record covers it.
  [[nodiscard]] Scripted boss_scripted(std::uint32_t param) const noexcept;
  [[nodiscard]] Scripted named_scripted(std::uint32_t param) const noexcept;
  // What a card's own word is for this row: the row's record where it has one, so that a row the game gives a voice is
  // never taken for silent with the rest of its card.
  [[nodiscard]] Scripted card_scripted(std::uint32_t param, Scripted card) const noexcept;
  // The row a boss's or another named NPC's checks are keyed by ("boss:<row>", "named:<row>"): its record's first
  // row, or its own when no record covers it.
  [[nodiscard]] std::uint32_t boss_family(std::uint32_t param) const noexcept;
  [[nodiscard]] std::uint32_t named_family(std::uint32_t param) const noexcept;
  // The catalogue's words for tags (its `[tags]`: `race` and `faction`, each a list of words; O193). A type's tags and
  // a persona's are among them, so the settings page can group named characters with the types.
  [[nodiscard]] bool tag_word(std::string_view key, std::string_view word) const noexcept;
  [[nodiscard]] const TagWords& tag_words() const noexcept { return tag_words_; }

 private:
  std::vector<NpcType> types_;
  TagWords tag_words_;
  std::map<std::string, AllowSet, std::less<>> shipped_;
  std::vector<ScriptedRecord> bosses_;
  std::vector<ScriptedRecord> named_;
};

// Whether a speaker may do `key` (for `Allow::Reactions`, the reaction `reaction`), by the precedence above over the
// player's `allow` tables and the shipped defaults.
[[nodiscard]] bool allowed(const TypeTable& types, const AllowTable& player, const AllowSlots& who, Allow key,
                           std::optional<Reaction> reaction = std::nullopt);

// The same answer with where it stands, for the page that shows what a row inherits (PAGES §4.6.4): the level's key as
// settings.toml's `[allow."…"]` writes it ("kind:humanoid", a type, a slot), and whether it is the shipped default's.
// `by` is empty when no level says, or the kind is locked: off.
struct AllowAnswer {
  bool on = false;
  std::string by;
  bool shipped = false;

  friend bool operator==(const AllowAnswer&, const AllowAnswer&) = default;
};
[[nodiscard]] AllowAnswer allow_answer(const TypeTable& types, const AllowTable& player, const AllowSlots& who,
                                       Allow key, std::optional<Reaction> reaction = std::nullopt);

}  // namespace en::core
