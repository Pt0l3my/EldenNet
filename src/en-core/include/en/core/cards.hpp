#pragma once
// Archetype cards (NPC §2.2, §4.1–§4.4; DESIGN §7.4; v0.4 slice 1): the kind profiles of generic NPCs. Our own content:
// `identity/archetypes.toml` (the load order, the switches and the fallback), one file per card in `archetypes/`, and
// `identity/humanoid_models.toml` (the models whose hostile characters fall back to the nameless card, and their
// label heights). Pure: the content loader hands the texts over.
//
// A card's `match` is a lead until S1 verifies it (O162): `match.verified` with its evidence, a `ci:` item holding in
// the eval's realm alone. An unverified match never resolves, so before S1 every hostile humanoid is the fallback card
// (its plain lines, no idle remarks, no place names) and every friendly one is unresolved.
//
// `card_hash` (NPC §4.1) is BLAKE3 (en-proto's) over the card's canonical TOML, every field but `seed`, `subjects` and
// `review` (O166's sign-off, which reaches no prompt), first 4 bytes as 8 lower-case hex digits: a change retires the
// card's generated lines (§9.5). The player's card layers come with slice 6 (§4.7); until then a card's hash is its
// file's. A variant is picked by BLAKE3 over the character's entity id (its handle when the entity is 0) and the
// card_hash, weighted (§2.3; BLAKE3, en-proto's one hash family).
//
// Load lints (errors): the schema and caps of §4.1 (16 KB a file); the fallback with no `match` and every other card
// with one; ids unique; card ranges overlapping, or a card's row or range holding a persona's row (§2.2); and the seed
// rules of §4.4 as lints (seed_lint.hpp's words): 1 gender-neutral (seeds and every field), 2 amnesia, 3 "Tarnished" in
// at most one of a key's three seeds and never in a combat seed (opponent-neutral, §9.5 step 11), 4 lexicon-only
// proper nouns, 5 no coinage of `lexicon/signature.toml` (fingerprints only, O161), 6 one breath, 7 context-free
// (`lexicon/context_words.toml`, with each card's exemptions), 8 no friendly greeting outside `greet_npc`, no promise
// and no word of banned.toml's hard lists, 9 three different lines and no seed shared between cards. A shipped card
// seeds all twelve keys of §9.5, the fallback its nine.
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/checks.hpp"  // Verification
#include "en/core/content.hpp"
#include "en/core/speech_lint.hpp"
#include "en/proto/expected.hpp"

namespace en::core {

inline constexpr std::string_view kArchetypesPath = "identity/archetypes.toml";
inline constexpr std::string_view kHumanoidModelsPath = "identity/humanoid_models.toml";
inline constexpr std::string_view kCardFolder = "archetypes/";
inline constexpr std::string_view kContextWordsPath = "lexicon/context_words.toml";
inline constexpr std::string_view kSignaturePath = "lexicon/signature.toml";
inline constexpr std::size_t kCardFileMaxBytes = 16 * 1024;

// The twelve seeded keys (NPC §9.5), the fallback card's nine first.
inline constexpr std::array<std::string_view, 12> kSeedKeys = {"engaged",     "struck_hard", "low_hp",    "ally_fell",
                                                               "foe_fell",    "player_fell", "answer",    "status_self",
                                                               "status_warn", "idle",        "addressed", "greet_npc"};
inline constexpr std::size_t kFallbackSeedKeys = 9;
// The keys whose seeds serve either opponent or the speaker's own side, and so never name the Tarnished: the combat
// keys but `player_fell` (§9.5 step 11), and `answer` and `greet_npc` (rule 8).
[[nodiscard]] bool is_opponent_neutral(std::string_view key) noexcept;
// The combat keys a persona who fights seeds in its [seed] (NPC §9.11), 3 lines each, all of them or none.
inline constexpr std::array<std::string_view, 8> kPersonaCombatKeys = {
    "engaged", "struck_hard", "low_hp", "ally_fell", "foe_fell", "status_self", "status_warn", "answer"};
inline constexpr std::uint8_t kPersonaBarkWordsMax = 10;  // a card's default (§4.1): one breath
inline constexpr std::string_view kPersonaCardPrefix = "persona:";

enum class CardSpeech : std::uint8_t { Barks, SoundsOnly, Silent };
enum class Scripted : std::uint8_t { None, Unknown };
enum class Review : std::uint8_t { Pending, Reviewed };      // O166: the words players read, reviewed on one sheet
[[nodiscard]] const char* to_string(CardSpeech v) noexcept;  // "barks", "sounds_only", "silent"
[[nodiscard]] const char* to_string(Scripted v) noexcept;    // "none", "unknown"

struct CardMatch {
  std::vector<std::uint32_t> params;
  std::vector<std::pair<std::uint32_t, std::uint32_t>> ranges;  // [lo, hi], both included
  std::vector<std::uint32_t> models;
  std::vector<std::pair<std::uint32_t, std::uint32_t>> leads;  // its family's rows not met yet: the fallback card's
  Verification verification;  // S1's (O162): until it holds, the match never resolves

  [[nodiscard]] bool empty() const noexcept { return params.empty() && ranges.empty() && models.empty(); }
  // Whether the row or the model is one of the match's, verified or not, or one of its leads.
  [[nodiscard]] bool covers(std::uint32_t param, std::uint32_t model) const noexcept;
  friend bool operator==(const CardMatch&, const CardMatch&) = default;
};

struct CardVariant {
  std::string id;
  std::uint8_t weight = 1;  // 1 to 5
  std::string temperament;
  std::string yields;
  bool written = false;  // a persona's stage with its written lines alone (PersonaStage::written): no call for one

  friend bool operator==(const CardVariant&, const CardVariant&) = default;
};

struct Card {
  std::string id;
  std::string file;
  ContentOrigin origin = ContentOrigin::Shipped;
  CardMatch match;
  std::string label_fallback;  // our own words, when the runtime NpcName is missing
  CardSpeech speech = CardSpeech::Barks;
  Scripted scripted = Scripted::Unknown;
  Register reg = Register::Colloquial;
  std::uint8_t bark_words_max = 10;
  std::vector<std::string> lexicon;  // the only proper nouns its lines may hold
  bool asks_when_struck = true;      // false: no question from it once the Tarnished struck first (a short line)
  bool ambient = true;
  bool replies = true;
  std::string what_they_are;
  std::string allegiance;
  std::string home;
  std::vector<std::string> knows;
  std::vector<std::string> never;  // validation data only, never rendered (O36)
  std::vector<CardVariant> variants;
  std::map<std::string, std::array<std::string, 3>, std::less<>> seed;  // by kSeedKeys' key
  // A persona's card (NPC §9.11): by variant (its stage id), the combat lines that stage falls back to where they are
  // not the persona's own: a stage's own set, kept by the later stages (Persona::seed_at). Empty on a card.
  std::map<std::string, std::map<std::string, std::array<std::string, 3>, std::less<>>, std::less<>> variant_seed;
  std::string base;  // a character's card (NPC §4.5): the card its bio stands on, whose lines it may speak; else empty
  std::vector<std::string> subjects;
  std::string instructions;
  Review review = Review::Pending;
  std::string hash;       // card_hash, 8 hex digits
  nlohmann::json record;  // the file as it is, tables as objects; with the player's layer's values once merged
  std::optional<PersonaLayer> layer;  // the player's own (NPC §4.5), merged by apply_card_layers
  nlohmann::json shipped;             // with a layer: the file's record without it; else null

  [[nodiscard]] bool may_speak() const noexcept { return speech == CardSpeech::Barks; }
  [[nodiscard]] const nlohmann::json& shipped_record() const noexcept { return layer ? shipped : record; }
  // The seed lines a key of the variant falls back to: the variant's own set where it has one, else the card's.
  [[nodiscard]] const std::array<std::string, 3>* seed_of(std::string_view variant, std::string_view key) const;
  bool operator==(const Card&) const = default;
};

struct HumanoidModel {
  std::uint32_t model = 0;
  float label_height_m = 1.9f;

  friend bool operator==(const HumanoidModel&, const HumanoidModel&) = default;
};

// The lists of context_words.toml (rule 7, NPC §9.5 validation step 7).
enum class ContextKind : std::uint8_t { Time, Daylight, Weather, Place };

struct ContextWord {
  LexiconEntry entry;
  ContextKind kind = ContextKind::Place;
};

// What the seed lints and the pools' validation read beside the cards: the context words, each card's exemptions and
// the buckets' words, and the signature list's fingerprints.
struct SeedWords {
  std::vector<ContextWord> context;                                      // time, daylight, weather and place words
  std::map<std::string, std::vector<LexiconEntry>, std::less<>> exempt;  // by card id: constants of its `home`
  // [bucket]: by a context bucket of NPC §9.5 (dawn, day, dusk, night; fair, rain, snow, fog), the time, daylight or
  // weather words a generated line of a key in that bucket may hold.
  std::map<std::string, std::vector<LexiconEntry>, std::less<>> buckets;
  std::vector<std::string> signature;  // sorted fingerprints (O161)
};

struct CardSet {
  // Moves that never throw, as an Expected's value needs (expected.hpp): MSVC's map makes a node of its own when it is
  // moved, so its move constructor is not noexcept there, and a defaulted one of ours would not be either.
  CardSet() = default;
  CardSet(const CardSet&) = default;
  CardSet& operator=(const CardSet&) = default;
  CardSet(CardSet&&) noexcept = default;
  CardSet& operator=(CardSet&&) noexcept = default;
  ~CardSet() = default;

  std::vector<Card> cards;              // enabled, in archetypes.toml's order
  std::optional<std::size_t> fallback;  // the nameless card's index, unless turned off
  std::vector<HumanoidModel> humanoid;  // humanoid_models.toml
  SeedWords words;

  [[nodiscard]] const Card* find(std::string_view id) const noexcept;
  [[nodiscard]] std::optional<std::size_t> index(std::string_view id) const noexcept;
  [[nodiscard]] bool humanoid_model(std::uint32_t model) const noexcept;
  // Whether a hostile character that matched nothing is the fallback card (NPC §2.3 step 4): one of a humanoid model, or
  // one a card's match covers, which is a lead until S1 (O162). The game's common soldiers each have a model of their
  // own, so the model alone would leave them out.
  [[nodiscard]] bool falls_back(std::uint32_t param, std::uint32_t model) const noexcept;
};

// Reads the cards from the pack's other files (archetypes.toml, the card files, humanoid_models.toml, the context words
// and the signature list), held to their schema and the lints above. `lexicon` is the pack's banned.toml (rule 8);
// `rows` the persona index (§2.2's lint); `disabled` disable.toml's card ids; a disabled id naming no card is a
// warning, as is a card file archetypes.toml does not name.
[[nodiscard]] proto::Expected<CardSet, std::vector<ContentError>> load_cards(std::span<const ContentFile> others,
                                                                             const Lexicon& lexicon,
                                                                             std::span<const PersonaRow> rows,
                                                                             std::span<const std::string> disabled,
                                                                             std::vector<ContentError>& warnings);

// The canonical TOML of a record held as JSON: every value as a dotted key, the keys sorted, arrays inline and tables
// inside them as inline tables, strings in basic form with escapes; one line each, "\n" after each.
[[nodiscard]] std::string canonical_toml(const nlohmann::json& record);
// card_hash over a card's record (`seed`, `subjects` and `review` left out).
[[nodiscard]] std::string card_hash(const nlohmann::json& record);
// The variant of a card for a character: `id` its entity id, or its handle's raw value when the entity is 0.
[[nodiscard]] std::uint8_t pick_variant(const Card& card, std::uint64_t id) noexcept;

// ---- A persona's combat lines (S13.2.a slice 9, part e; NPC §9.5, §9.11) ----
//
// A persona who fights (its [seed] holds kPersonaCombatKeys) speaks combat lines from its seeds and pools, never live.
// Its pools run through the cards' machinery on a card made from the persona: id `persona:{id}`, its pool hash as the
// card's hash, one variant per stage (by the stage's id, so a key's variant is the stage it was made for), its display
// name as the label, its register, kPersonaBarkWordsMax words, its combat seeds, no ambient lines; its lexicon is its
// own name and title and the few names its [seed]'s `lexicon` lets it call on, so a generated line names no one else.
// Its keys are therefore
// `persona:{id}@{persona_hash}/{stage}/{trigger}/{ctx}`, and a changed persona (or player's layer) retires its lines
// as a changed card does.

// NPC §9.5's persona_hash: the persona file's hash, or, with the player's layer, BLAKE3 over both (8 hex digits).
[[nodiscard]] std::string persona_pool_hash(const Persona& p);
// Whether the persona fights: its [seed] holds the combat keys (the content load holds it to all of them or none).
[[nodiscard]] bool persona_fights(const Persona& p);
// The persona's card as above; nothing for a persona who does not fight.
[[nodiscard]] std::optional<Card> persona_bark_card(const Persona& p);
// The persona's id of a persona's card ("blaidd" of "persona:blaidd"); empty for a card of the archetypes.
[[nodiscard]] std::string_view persona_of(const Card& card) noexcept;
// A persona's card held to the seed rules line by line, as a card's seeds are (rules 1 to 9; its other fields are the
// persona's, checked as a persona's), each problem under the persona's file.
[[nodiscard]] std::vector<ContentError> lint_persona_card(const Card& card, const Lexicon& lexicon,
                                                          const SeedWords& words);

}  // namespace en::core
