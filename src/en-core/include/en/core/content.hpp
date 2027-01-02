#pragma once
// The content pack as the conversation reads it (first conversation, part B; WHY§364): the persona index
// (`identity/personas.toml`, NPC §2.1) and each persona's record (`personas/<id>.toml`, NPC §3.1), from the shipped
// content and the player's overrides folder (DESIGN §11.4: the same paths, each file there replacing the shipped one
// whole). Pure (ARCH §2.3): the shell reads the files and hands their texts over; this parses and checks them.
//
// Every file is checked before toml++ reads it (en-proto's unsafe_for_toml), held to its cap (64 KB, a persona's
// 24 KB), read strictly (an unknown key is an error) and held to NPC §3.1's types and caps. An error names the file,
// the line and the key, in fixed words: never a value of the file. A record is kept as JSON, as the content pack holds
// it, for part A's renderer (prompt.hpp's DialogueContext::record), and the few fields the conversation and the lint
// act on are typed beside it.
//
// The overrides folder's `disable.toml` (ARCH §11.6, DESIGN §11.4; S11.3.g) turns shipped personas off by id: their rows
// read as not enabled, so the index, the directory and the knowledge are built without them; an id that names nothing
// is a warning (`ContentPack::warnings`), never an error.
//
// The character profiles (NPC §4.5; S13.2.e) are read beside them, from `identity/characters.toml` (which a pack may
// lack) and `characters/<id>.toml`, into the same rows and records.
//
// What v0.2 leaves for later (src/en-core/README.md): disable.toml's other lists (kb, triggers, rules; its cards and
// characters are read since v0.4), the seed's combat keys (NPC §9.11), the alias table's use (§2.4) and the lints of NPC
// §4.8 and MEM §12.10 beyond these schemas.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/core/belongs.hpp"
#include "en/proto/expected.hpp"

namespace en::core {

// Where a file came from: the content pack shipped with EldenNet, or the player's overrides folder.
enum class ContentOrigin : std::uint8_t { Shipped, Override };

struct ContentFile {
  // Relative to its root, '/'-separated, as both roots hold it: "identity/personas.toml", "personas/kale.toml".
  std::string path;
  std::string text;
  ContentOrigin origin = ContentOrigin::Shipped;
};

struct ContentError {
  std::string file;      // the file's path, as above; empty for the pack as a whole
  std::size_t line = 0;  // 1-based; 0 for the whole file
  std::string problem;   // fixed words and the key's path, never a value of the file

  friend bool operator==(const ContentError&, const ContentError&) = default;
};
[[nodiscard]] std::string describe(const ContentError& e);  // "personas/x.toml:12: voice.openers: ..."

inline constexpr std::size_t kContentFileMaxBytes = 64 * 1024;  // DESIGN §11.4
// A persona of a long quest has a dozen stages, each with its grounds beside it in comments.
inline constexpr std::size_t kPersonaFileMaxBytes = 24 * 1024;
// The flag catalogue is one table for the whole game and grows with every road written down (MEM §6.1), so it has a cap
// of its own. Whoever reads a content file reads up to its cap, by its path in the pack.
inline constexpr std::string_view kCataloguePath = "flags/catalog.toml";
inline constexpr std::size_t kCatalogueMaxBytes = 256 * 1024;
[[nodiscard]] constexpr std::size_t content_file_cap(std::string_view path) noexcept {
  return path == kCataloguePath ? kCatalogueMaxBytes : kContentFileMaxBytes;
}
// What is read of a player's own folder in all (ARCH §10.2): whoever reads it asks before each file, counts what it
// kept, and leaves out the rest by name.
inline constexpr std::size_t kFolderMaxFiles = 256;
inline constexpr std::size_t kFolderMaxBytes = std::size_t{8} << 20;
class FolderBudget {
 public:
  enum class Room : std::uint8_t { Yes, Files, Bytes };
  [[nodiscard]] Room room(std::size_t bytes) const noexcept {
    if (files_ >= kFolderMaxFiles) return Room::Files;
    return bytes > kFolderMaxBytes - bytes_ ? Room::Bytes : Room::Yes;
  }
  void kept(std::size_t bytes) noexcept {
    ++files_;
    bytes_ += bytes < kFolderMaxBytes - bytes_ ? bytes : kFolderMaxBytes - bytes_;
  }

 private:
  std::size_t files_ = 0;
  std::size_t bytes_ = 0;
};
inline constexpr std::string_view kPersonaIndexPath = "identity/personas.toml";
// The character profiles (NPC §4.5): one bio a file, bound by an index of their own.
inline constexpr std::string_view kCharacterIndexPath = "identity/characters.toml";
inline constexpr std::string_view kCharacterFolder = "characters/";
inline constexpr std::size_t kCharacterFileMaxBytes = 16 * 1024;
inline constexpr std::string_view kCharacterStage = "base";  // the one stage a character has, but for a fight's turn
// The second stage of a character whose fight turns (NPC §4.5's `[turn]`): active while its boss bar shows the name of
// the fight's second part, and never by a flag.
inline constexpr std::string_view kTurnStage = "turned";
inline constexpr std::string_view kDisablePath = "disable.toml";  // the overrides folder's (ARCH §11.6)

// ---- identity/personas.toml (NPC §2.1) ----

// How somebody is where this body of theirs is found, where it is not standing: on the ground, on a seat, on their knees,
// lying down. Their words then stand lower (Floating Text, O257), until the head's own place can be read.
// Free: known to stand on their feet with nothing at their back or under their hands, so they may be turned to the
// Tarnished (O261); Stands is everybody of whom nothing is told, those who lean among them.
enum class Pose : std::uint8_t { Stands, Ground, Seat, Kneels, Lies, Free };
// "ground", "seat", "kneels", "lies", "free"
[[nodiscard]] std::optional<Pose> read_pose(std::string_view word) noexcept;

struct NpcParamRow {
  std::uint32_t param = 0;           // the NpcParam row
  std::string form;                  // default, summon, boss, hostile, later, ...
  std::uint32_t expect_name_id = 0;  // 0: not filled yet
  bool verified = false;
  std::string reveal_stage;          // empty: none
  // The stages at which this body is the persona's, in the file's order: from the first, up to the second and without
  // it (empty: from the start, to the end). Outside them the row is no one's and silent (identity.hpp).
  std::string from_stage;
  std::string until_stage;
  Pose pose = Pose::Stands;

  friend bool operator==(const NpcParamRow&, const NpcParamRow&) = default;
};

struct EntityRow {
  std::uint32_t id = 0;  // never 0
  bool verified = false;

  friend bool operator==(const EntityRow&, const EntityRow&) = default;
};

// A boss bar a character is bound by (NPC §4.5): its holder, while the bar shows, when the holder's row agrees.
struct BarRow {
  std::uint32_t name_id = 0;       // the bar's name id
  std::uint32_t expect_param = 0;  // the holder's NpcParam row; 0: any
  bool verified = false;

  friend bool operator==(const BarRow&, const BarRow&) = default;
};

// A persona's flag block in the catalogue (NPC §2.1; MEM §6.1): its alias prefix and base, which must agree with the
// catalogue's `[[block]]` (knowledge.hpp checks it).
struct FlagBlockRef {
  std::string alias;
  std::uint32_t base = 0;  // 0: unknown
  bool verified = false;

  friend bool operator==(const FlagBlockRef&, const FlagBlockRef&) = default;
};

// A live NPC a character of the player's own is of (NPC §4.5, §4.7's `[[seen]]`), as they were met in the player's own
// game: it binds one that agrees with every number here that is not 0.
struct SeenRecord {
  std::uint32_t param = 0, name_id = 0, entity = 0, bar = 0;

  friend bool operator==(const SeenRecord&, const SeenRecord&) = default;
};

// A profile's row: a persona's of identity/personas.toml, a character's of identity/characters.toml, or a character's
// of the player's own, whose file is its own row.
struct PersonaRow {
  std::string id;    // slug, at most 32 bytes: the memory key, unique across both indexes
  std::string file;  // "personas/<name>.toml", "characters/<name>.toml"
  bool character = false;  // a character's (NPC §4.5): it binds by its verified bindings alone, and may bind a bar
  bool own = false;        // a character of the player's own (profile.hpp): it binds by `seen` alone
  std::optional<std::uint16_t> talk_code;  // metadata only, never used to resolve
  std::optional<FlagBlockRef> flag_block;
  std::vector<NpcParamRow> npc_params;
  std::vector<EntityRow> entity_ids;
  std::vector<BarRow> bars;  // a character's only
  // A character's only: the bodies that say their lines in the game, for their recordings alone (O270). Nobody is
  // recognised by them: they are of those whose name the game keeps with the bar and not with the body.
  std::vector<std::uint32_t> voice_rows;
  std::vector<SeenRecord> seen;  // of the player's own only
  bool enabled = true;
  bool test_only = false;  // never put in the game's index (NPC §2.1): the self-test, the eval and tests only
  bool boss = false;       // the game never shows them calm before their fight: Named NPCs tags them "Boss" (D67)
  std::size_t line = 0;

  friend bool operator==(const PersonaRow&, const PersonaRow&) = default;
};

// ---- The player's own layer over a shipped profile (NPC §4.5, §4.7; profile.hpp reads, checks and writes it) ----

// What a layer stands over: a persona, a character's bio or an archetype card; or nothing, a character of the player's
// own (S15.1.c), whose file is read, checked and written as a layer is, and is then a profile by itself; or the
// Tarnished, whose file is their own bio (NPC §4.7; O46).
enum class LayerOf : std::uint8_t { Persona, Character, Card, Own, Tarnished };

struct PersonaLayer {
  std::string file;     // its path, "layers/persona-<id>.toml", "layers/character-<id>.toml" or "layers/card-<id>.toml";
                        // "characters/<id>.toml" for the player's own character, "tarnished.toml" for their bio
  std::string persona;  // the profile's id
  LayerOf of = LayerOf::Persona;
  std::uint32_t rev = 0;  // +1 on every save
  std::string base_hash;  // the shipped record's hash when it was saved; empty: not known
  bool assisted = false;  // drafted = "assisted": a draft of the helper's was taken (PL12)
  std::vector<SeenRecord> seen = {};  // whom the player's own character is of; empty for the others
  // What it sets, by layer_fields' ids: "instructions" a string, "subjects" an array of strings, "register" one of
  // register_names(), "reply_words_max" or a card's "bark_words_max" a whole number. A field it does not set is absent.
  nlohmann::json fields = nlohmann::json::object();

  bool operator==(const PersonaLayer&) const = default;
};

// What a check found, in the editor's form (GraceUI's {field, item, level, words}, D217).
enum class LayerProblem : std::uint8_t {
  NotRead,       // the file is past its cap, refused before it is parsed, or no valid TOML
  NewerSchema,   // written by a newer EldenNet: read-only here
  BadSchema,     // no schema, or one this EldenNet does not read
  Target,        // its target is not the path's persona, or names no persona of the pack
  UnknownKey,    // a key a layer may not set
  WrongType,     // a value of the wrong kind
  TooManyWords,  // past `limit` words
  TooManyChars,  // past `limit` characters
  TooManyItems,  // past `limit` items
  OutOfRange,    // reply_words_max outside 10 to 80, or a card's bark_words_max outside 6 to 12
  NotAChoice,    // a register that is not one of the five
  Empty,         // an empty text or item
  Template,      // {{, {% or {#: an error (PL5)
  Safety,        // a word of the safety list: an error (PL5; O107)
  Banned,        // a banned word (PL5): a warning
  Quote,         // a quoted sample line (PL5; NPC §3.3): a warning
  Effect,        // an effect adjective (PL5; NPC §3.3): a warning
  NounPhrase,    // a subject that is no noun phrase (PL4): a warning
  Block4,        // block 4 with the layer's instructions past its cap (WHY§472): a warning; `value` the estimate
  Block2,        // who the player's own character is and how it looks, past block 2's cap: a warning; `value` as above
  Seen,          // the player's own character with no usable `seen`: it is of no one
  ContentDown,   // the content itself does not load, so nothing can be checked now
};

struct LayerFinding {
  std::string file;  // the layer's path
  std::string field;  // one of layer_fields', or empty for the whole file
  int item = -1;      // a list's item, from 0; -1 for the field as a whole
  bool error = false;
  LayerProblem problem = LayerProblem::NotRead;
  std::uint32_t limit = 0;  // the cap the words name: words, characters, items or tokens
  std::uint32_t value = 0;  // Block4: the estimate

  bool operator==(const LayerFinding&) const = default;
};

// ---- A persona's record (NPC §3.1) ----

enum class Register : std::uint8_t { ArchaicRegal, Formal, Colloquial, Broken, Chant };
enum class ChatMode : std::uint8_t { Allowed, Refuse, Mute };              // stages.chat (§3.2)
enum class Conscious : std::uint8_t { Awake, Asleep, Senseless, Unknown };  // stages.state (§3.2)
enum class Approach : std::uint8_t { None, Native, Unknown };              // stages.approach (§5.8)

[[nodiscard]] const char* to_string(Register v) noexcept;   // "archaic-regal", "formal", ...
[[nodiscard]] const char* to_string(ChatMode v) noexcept;   // "allowed", "refuse", "mute"
[[nodiscard]] const char* to_string(Conscious v) noexcept;  // "awake", "asleep", "senseless", "unknown"

struct Tic {
  std::string text;
  std::uint8_t max_per_conversation = 1;  // 1 or 2

  friend bool operator==(const Tic&, const Tic&) = default;
};

// What `[stages.self]` changes of the persona from its stage on (Lore's B97 §8): one who has become something else looks
// and speaks as that, not as at the first meeting. Unset: as before it; an empty list: none. Its texts (what it is, its
// role, looks, personality and claims, how it speaks) are read by resolved() alone; these by the `_at` readers too.
struct StageSelf {
  std::optional<Register> reg;
  std::optional<std::vector<std::string>> deflections;
  std::optional<std::vector<std::string>> openers;
  std::optional<std::vector<Tic>> tics;
  std::optional<std::vector<std::string>> subjects;

  friend bool operator==(const StageSelf&, const StageSelf&) = default;
};

struct PersonaStage {
  std::string id;
  std::string when;  // the predicate's source (§3.2); compiled by the directory (identity.hpp)
  // The stage's own values of the inheriting gate fields (§3.2): unset takes the previous stage's.
  std::optional<Conscious> state;
  std::optional<Approach> approach;
  ChatMode chat = ChatMode::Allowed;  // never inherits; `allowed` unless the stage says otherwise
  // `at`, inherited (§3.2): a region key, "here" (wherever the Tarnished is) or empty. The talk guard reads it (O219).
  std::string at;
  // What the speaker is called from this stage on (`name`, inherited; empty: display_name_fallback): one who gives
  // another name at the first meeting than the one they are later known by. Read through Persona::name_at alone.
  std::string name;
  bool own_chat = false;              // the stage sets `chat` itself
  // The stage shows something of its own (§3.2: `identity`, `beckon`, `gist`, `where`, `mood`, `road`, `at`, `name`, `hears`,
  // `heard`, `short`, `journey`, `journey_fell`, `seed`, `summary`, `self` or `chat = allowed`; or the NPC's knowledge file names it in
  // a during() or since(),
  // proposal 0006 §4.4): with an Unknown `when` it is inactive. Otherwise it only restricts, and an Unknown `when` leaves it
  // active.
  bool shows = false;
  // The Journey's quest step (S14.3.d; O213): Lore's line for the player, as seen, and its title; both or neither.
  // Shown only once the Tarnished met the NPC while this stage was its own; never in a prompt.
  std::string journey, journey_title;
  // When the step stands (`journey_on`): at a meeting (the default), at the first sighting (`seen`, a PersonaSeen) or
  // when the stage itself became current in play (`event`, a StageChanged), each while the stage was the NPC's own. The
  // base stage's stands at the first meeting, or, where it refuses talk, may be `seen`; never anything else.
  enum class JourneyOn : std::uint8_t { Meeting, Seen, Event };
  JourneyOn journey_on = JourneyOn::Meeting;
  // The line on the chain's fell step when the NPC died at this stage and the Tarnished perceived it (`journey_fell`,
  // SP7); no step of its own. Never in a prompt.
  std::string journey_fell;
  // False where the stage bars a persona's combat keys (`fights = false`, K278): no bark line there, and no pool
  // line prepared for it.
  bool fights = true;
  // True where the persona says only its written lines in a fight (`fights = "written"`, at the stage or for the whole
  // persona): no line is made ready for it there and no model asked, for one whose own words no model has kept to.
  bool written = false;
  std::optional<StageSelf> self;  // `[stages.self]`, as this stage sets it; read through Persona's `_at` readers
  std::size_t line = 0;

  friend bool operator==(const PersonaStage&, const PersonaStage&) = default;
};

// ---- What a character's bio has and a persona's has not (NPC §4.5) ----

enum class CharacterSpeech : std::uint8_t { Barks, SoundsOnly, Silent };  // the last two never produce text

// A later truth of a character: what it knows once the story has reached a point.
struct KnowsWhen {
  std::string when;  // a predicate of verified flags, as a persona's stage's
  std::string text;
  std::uint8_t spoiler = 0;
  std::vector<std::string> lexicon;
  std::size_t line = 0;

  friend bool operator==(const KnowsWhen&, const KnowsWhen&) = default;
};

struct CharacterFields {
  bool own = false;   // the player's own (S15.1.c), not a file of EldenNet's
  std::string brief;  // how others' prompts name it, in our own words
  std::string base;   // the card whose fields stand where it sets none; empty: none
  CharacterSpeech speech = CharacterSpeech::Barks;
  bool own_register = false;    // it sets `register` itself
  std::uint8_t words_max = 0;   // its combat lines' most words; 0: not set
  bool replies = true;
  bool ambient = true;
  std::vector<std::string> lexicon;  // with the public terms, the only proper nouns its lines may use
  std::vector<std::string> knows;    // true at every state
  std::vector<KnowsWhen> knows_when;

  friend bool operator==(const CharacterFields&, const CharacterFields&) = default;
};

// One other a character knows, and what it calls them (Lore's e458, e460). Most names come from the library, whose
// entries say what they call the one they are about (`called`; Knowledge::names_known); a profile's `calls` holds only
// what the library can't tell, another name for the same person or a near tie with no entry. Whoever it doesn't know
// it names by what it sees of them (`seen_as`), so that a prompt never gives it a name it could not have.
struct Call {
  std::string who;   // the other's row
  std::string name;
  friend bool operator==(const Call&, const Call&) = default;
};

// `[portrait]` (O243; S14.1.v): the character has a portrait beside the chat box, for talks held without its body near,
// and EldenNet takes it from the player's own screen, once a journey, while the character is at one of `stages` and in
// sight. `low_m` and `high_m` are the band above its feet the portrait shows: head and shoulders.
inline constexpr std::size_t kPortraitIdMax = 28;  // so that its note (proto's kPortraitNote) is a slug of 32 at most
struct Portrait {
  std::vector<std::string> stages;
  float low_m = 0.9f;
  float high_m = 2.1f;

  friend bool operator==(const Portrait&, const Portrait&) = default;
};

// A profile's record: a persona's (NPC §3.1), or a character's bio, which is the same record with one stage and
// `character` set (O45, O46), so that whatever serves a persona by its id serves a character too.
// A persona who is there with no body, by a rule (O242; companions.hpp): beside a lit site of grace, or with the
// Tarnished wherever they go; at the stages it names alone (each `shows`, so it waits for its flags; never the base
// stage), and in no region of `not_in`.
struct Persona;
// Before that, one who travels with the Tarnished may come to them now and then of its own accord (`[presence.visits]`;
// O245; visits.hpp). What brings it, in the file's order: `world`, a stage of the world just reached (`is`, its id);
// `land`, a region the Tarnished first stands in on this journey, or only the one `is` names; `foe`, a great foe brought
// down; `quiet`, a long while with none of these. `words` is what its line is asked for, told to it as "you", with "{}"
// where the land's name goes.
struct VisitMoment {
  enum class On : std::uint8_t { World, Land, Foe, Quiet };
  On on = On::Quiet;
  std::string is;
  std::string words;
  std::size_t line = 0;

  friend bool operator==(const VisitMoment&, const VisitMoment&) = default;
};
// The moment's words with the land's name in the place of the braces.
[[nodiscard]] std::string visit_words(const VisitMoment& m, std::string_view land);
struct Visits {
  std::vector<std::string> stages;  // as Presence's, and none of its own
  std::vector<std::string> not_in;
  std::string where;                // a whole sentence, said in place of the stage's `where` while it visits
  std::vector<VisitMoment> moments;
  std::size_t line = 0;

  [[nodiscard]] bool at(const Persona& p, std::size_t stage) const noexcept;
};

struct Presence {
  enum class By : std::uint8_t { Grace, Tarnished };
  // The player's switch for it (`features.<id>`; behaviour.hpp). The file names none: `at_graces` for one at a grace,
  // `in_doll` for one who travels along.
  enum class Switch : std::uint8_t { AtGraces, InDoll, InAshes, InStone };
  By by = By::Grace;
  Switch off_by = Switch::AtGraces;
  // False (O252): it takes in nothing but what the Tarnished says to it: no deed, no land, not where the two are, the
  // hour, who is near or how the Tarnished looks. It may still speak first, of a thought of its own and nothing else.
  bool witnesses = true;
  // A whole sentence said in place of the stage's `where` while it is there with no body, for one who has a body at the
  // same stages too (a spirit called up, whose stage says so). Empty: the stage's holds for both.
  std::string where;
  std::vector<std::string> stages;
  std::vector<std::string> not_in;
  std::optional<Visits> visits;
  std::size_t line = 0;

  [[nodiscard]] bool at(const Persona& p, std::size_t stage) const noexcept;  // whether `stage` is one of its stages
};

struct Persona {
  std::string id;
  std::string file;
  ContentOrigin origin = ContentOrigin::Shipped;  // its file's: the shipped pack's, or the player's overrides'
  std::string display_name_fallback;  // the runtime NpcName wins once text is read (§2.7)
  std::string title;  // O196: a title kept apart from the name ("the Seamster"); empty: none (block 2)
  // O193: `race` and `faction`, each a word of identity/types.toml's [tags] (checked when the identity is built); code
  // only, never in `resolved()`, so no prompt reads them. Either may be absent.
  std::map<std::string, std::string, std::less<>> tags;
  // Proposal 0009 §2.1: what the character is beyond its tags and home, for the deriver (`[belongs]`; given false when
  // the file has none). Checked in itself here, against the library and the lists when the knowledge is built; code
  // only, never in `resolved()`, so no prompt reads it.
  Belongs belongs;
  Register reg = Register::Formal;
  // The most words of a reply of theirs, where the player gave them a limit of their own (a layer's, or that of a
  // character the player wrote); none: everybody's (behaviour.hpp's ReplyLimits). A profile's own number is not read.
  std::optional<std::uint8_t> reply_words_max;
  std::vector<std::string> address_forms;
  std::vector<std::string> deflections;  // shown after a double lint failure (§8.4), never prompted
  std::vector<std::string> openers;      // voice.openers
  std::vector<Tic> tics;                 // voice.tics
  std::vector<PersonaStage> stages;      // in file order; the first is the base stage, `when = "true"`
  nlohmann::json record;                 // the file as it is, tables as objects
  std::string hash;                      // its file's hash (profile.hpp's record_hash): a layer's base_hash
  // The player's layer merged into it (profile.hpp's apply_layers): the typed register and reply length above already
  // take its values, and resolved() renders its instructions and register. `record` stays as the file holds it.
  std::optional<PersonaLayer> layer;
  std::optional<CharacterFields> character;  // set for a character profile (NPC §4.5)
  std::optional<Portrait> portrait;  // code only, never in resolved(): no prompt reads it
  std::uint32_t turn_bar = 0;  // the name id its bar shows once its fight has turned (kTurnStage, its last stage); 0: none
  std::vector<Call> calls;  // code only, as seen_as is: Core::namer names one character to another by them
  std::string seen_as;      // what someone who doesn't know its name sees, from its first stage; empty: its name is said
  std::optional<Presence> presence;  // `[presence]`: where it is there with no body (companions.hpp); none for the most
  // Whether it is shut in at `stage`: there with no body, and witness to nothing (Presence::witnesses).
  [[nodiscard]] bool shut_in(std::size_t stage) const noexcept;

  // The record for a dialogue prompt at stage `active` (prompt.hpp's DialogueContext::record), exactly what the
  // renderer reads (prompt.hpp's kRecordFields) as the file holds it: `stage` is the active stage with §3.2's
  // inheritance applied (`road`, `at`, `hears`, `knows` from the last stage that set them), and nothing else is kept,
  // so what is never rendered never reaches the renderer: the stages' `forbid` (eval-only, O36, O86), `when`, gate
  // fields, `beckon` and the rest; the record's id, `seed` and `deflections` (shown directly, never prompted); its
  // knowledge and awareness. An index past the last stage is the last stage.
  // With `with_layer` (the default) the player's layer's instructions, register and reply length are its own; without, the
  // record is the shipped one alone (the shipped content's lints). Over both stands what the stage, or the latest one
  // before it, sets of the persona itself (`[stages.self]`). `region`, where the Tarnished stands, gives the
  // stage's `where` as its `where_in` has it there.
  [[nodiscard]] nlohmann::json resolved(std::size_t active, bool with_layer = true, std::string_view region = {}) const;
  // `[awareness] sight`: false for one who cannot see. What happens near them reaches them by ear alone (witnessed.hpp's
  // lines), and they are never told how the Tarnished looks.
  [[nodiscard]] bool sees() const noexcept;
  // `[awareness] tells_dead`: true for one who knows the living from those who live in death at a glance. Of one who
  // fell near them they are told which it was, where its type says (witnessed.hpp's lines).
  [[nodiscard]] bool tells_dead() const noexcept;
  // The gate fields at stage `active`, inheritance applied: the state (the base stage sets it), the approach (unset
  // reads unknown) and the chat mode.
  [[nodiscard]] Conscious state_at(std::size_t active) const noexcept;
  [[nodiscard]] Approach approach_at(std::size_t active) const noexcept;
  [[nodiscard]] ChatMode chat_at(std::size_t active) const noexcept;
  // What the speaker is called at stage `active`, in their own prompts and wherever the game gives no name of its own:
  // the last `name` a stage up to it sets, or display_name_fallback. What others call them is not this.
  [[nodiscard]] const std::string& name_at(std::size_t active) const noexcept;
  // O219's guard: the stage at `active` stands in a region of its own (its `at`, inherited; not "here") and `region`,
  // the Tarnished's region key, is known and another. Such a persona does not talk until the game's own talk there
  // moves its stage. An empty `region` (unknown) is never away, nor is one whose stage stands in a region of `beside`:
  // the neighbours of a region that only the nearest site of grace gives, which may lie over a border.
  [[nodiscard]] bool away_at(std::size_t active, std::string_view region,
                             std::span<const std::string> beside = {}) const noexcept;
  // Whether one of the stages `unread` (Grounding's: after the active one, their condition not readable yet) would have
  // the persona in `region` and talking: it stands there or "here", awake and not refusing. The persona may be at it.
  [[nodiscard]] bool may_stand_in(std::string_view region, std::span<const std::size_t> unread,
                                  std::span<const std::string> beside = {}) const noexcept;
  // Both: the stage at `active` stands elsewhere and one not readable yet stands here. A prompt then tells of that
  // stage's road as of the past and names no place of it.
  [[nodiscard]] bool may_have_left(std::size_t active, std::string_view region, std::span<const std::size_t> unread,
                                   std::span<const std::string> beside = {}) const noexcept {
    return away_at(active, region, beside) && may_stand_in(region, unread, beside);
  }
  // The fallback lines of `key` (`greet` or `beckon`) at stage `active` (NPC §5.9; P21 §3): the latest stage up to it
  // that sets its own `seed.<key>`, else the persona's [seed]; empty when neither does. Never rendered in a prompt.
  [[nodiscard]] std::vector<std::string> seed_at(std::size_t active, std::string_view key) const;
  // Who it is for the two decisions of NPC §9.2 (whom a line is for, who speaks next) at stage `active`: the latest
  // stage up to it that sets a `summary`, else `public.summary`. No dialogue prompt and no page reads a stage's.
  [[nodiscard]] std::string summary_at(std::size_t active) const;
  // What someone who doesn't know its name sees at stage `active`: the latest stage up to it that sets a `seen_as`, else
  // the persona's own; empty when neither does. It lives as long as the persona, as name_at's does: the prompts' inputs
  // hold views of both.
  [[nodiscard]] const std::string& seen_as_at(std::size_t active) const;
  // How it speaks at stage `active`: the latest stage up to it that sets the value in its `[stages.self]`, else the
  // persona's own (the register with the player's layer in it). They live as long as the persona.
  [[nodiscard]] Register reg_at(std::size_t active) const noexcept;
  // The most words of a reply of theirs: their own limit, else `everybodys`.
  [[nodiscard]] std::uint32_t reply_words(std::uint32_t everybodys) const noexcept {
    return reply_words_max ? std::uint32_t{*reply_words_max} : everybodys;
  }
  [[nodiscard]] const std::vector<std::string>& deflections_at(std::size_t active) const noexcept;
  [[nodiscard]] const std::vector<std::string>& openers_at(std::size_t active) const noexcept;
  [[nodiscard]] const std::vector<Tic>& tics_at(std::size_t active) const noexcept;
  // What it likes to talk of at stage `active` (NPC §4.6's rotation): the player's own list where they wrote one,
  // which holds at every stage, else the latest stage's that sets one, else the persona's.
  [[nodiscard]] std::vector<std::string> subjects_at(std::size_t active) const;
  // Every name it goes by on its road: `display_name_fallback` first, then each stage's own.
  [[nodiscard]] std::vector<std::string> names() const;
  // The stage's index whose `forbid` topics the eval asks about (NPC §12.1): its own list, never rendered.
  [[nodiscard]] std::vector<std::string> forbid_at(std::size_t active) const;
};

struct ContentPack {
  // identity/personas.toml's [[persona]], in file order, then identity/characters.toml's [[character]], if there is one.
  std::vector<PersonaRow> rows;
  std::vector<Persona> personas;   // one per enabled row, in the rows' order
  std::uint64_t hash = 0;          // FNV-1a over the files read, in order: a change of content changes it
  // The pack's other files, the overrides applied, by path (prompts/, lexicon/ and the rest: part A's renderer and lint
  // read them; since v0.4 identity/'s files but personas.toml, archetypes/ and checks/, which who.hpp reads), unread
  // here and not in the hash, but for the knowledge files (`knowledge/`: the lore library and the NPCs' files,
  // units.hpp), which are in it, by path: a changed knowledge file changes what a prompt holds.
  std::vector<ContentFile> others;
  // disable.toml's personas that named a row of the index, in the file's order, once each: turned off (S11.3.g).
  std::vector<std::string> disabled_personas;
  // disable.toml's cards that name a card file of the pack (`archetypes/<id>.toml`), in the file's order, once each:
  // the card loader (cards.hpp) leaves them out (v0.4).
  std::vector<std::string> disabled_cards;
  // disable.toml's characters that named a row of their index, in the file's order, once each: turned off.
  std::vector<std::string> disabled_characters;
  // What the load accepted with a warning (disable.toml's ids that name nothing), at most 64.
  std::vector<ContentError> warnings;
  // The overrides' layer files (`layers/persona-<id>.toml`) that passed their schema (PL1), not yet merged: the core
  // merges them once the speech parts are loaded (profile.hpp's apply_layers). In the hash.
  std::vector<PersonaLayer> layers;
  // The player's own characters that read are layers of theirs here too (LayerOf::Own), each with its row and record
  // above; so is the Tarnished's own bio. What reading them found (PL1's errors refuse a layer, never the pack).
  std::vector<LayerFinding> layer_findings;
  // How anyone sees the Tarnished, by the player's own bio of them (NPC §4.7, §7.3): block 8's words, whole sentences.
  // Empty with none, or before apply_layers.
  std::string tarnished_seen;

  [[nodiscard]] const Persona* persona(std::string_view id) const noexcept;
  [[nodiscard]] const PersonaRow* row(std::string_view id) const noexcept;
};

// Reads the pack: the overrides replace the shipped files of the same path whole, and a file only in the overrides is
// added. The index must be there; disable.toml, if there is one, turns rows off; each enabled row's file must be there
// and hold a persona with the row's id. Every other file but disable.toml (identity/'s own among them, since v0.4) is
// kept as it is (`others`); the persona files no row names are left unread. Any error refuses the pack, every error
// listed (at most 64, then a count).
[[nodiscard]] proto::Expected<ContentPack, std::vector<ContentError>> load_content(std::span<const ContentFile> files);

// The shipped indexes' rows alone, the personas' and then the characters' (the Shipped files among `files`, read and
// checked as load_content reads them, whatever the overrides hold): the cast the Content packs page counts
// (content_view.hpp). Empty if there is none or one is refused.
[[nodiscard]] std::vector<PersonaRow> shipped_index(std::span<const ContentFile> files);

}  // namespace en::core
