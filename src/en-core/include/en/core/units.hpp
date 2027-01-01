#pragma once
// Knowledge, global and personal (proposal 0006, decided O171 to O180; MEM §5 as it replaces it): the lore library
// (`knowledge/lore/<category>/<subcategory>.toml`: entries, parts and versions) and one file per NPC
// (`knowledge/npcs/<id>.toml`: segments, parts and versions), read strictly from the pack's other files, and the units
// they compile to. Pure (ARCH §2.3): the shell read the files; this parses and checks them, and Knowledge
// (knowledge.hpp) compiles their criteria and says which units are open at a flag state.
//
// - **The library** (0006 §3). An entry's id is its reference, `lore.<category>.<subcategory>.<slug>`, and agrees with
//   its file; a part is `<id>#<part>`. The eight categories are closed (O174), and a place's subcategory is a region
//   key. An entry's own `text` is its first part, `base`. A part holds one text, or up to five versions, of which the
//   last in file order whose criteria hold is the one given (O172); with none holding the part is silent.
// - **A personal file** (0006 §4). Segments of three kinds: `known` (block 7: its own text and parts, and links to
//   library entries or parts), `self` (block 3: later truths of its own) and `news` (block 5b, through known(P): its
//   own line for a world stage, or a tie to a track). A segment may stand in for a library unit (`over`, O180).
// - **Criteria** (0006 §4.4). Every level's `when` is a list, any one of which opens it; a part's only narrow its
//   parent's, a version's its part's, and a linked unit needs the library's and the segment's both. Knowledge compiles
//   them; this file keeps their source and where the compiled programs are.
// - **Never rendered:** ids, criteria, `see`, `src`, `ids`, `about`, `called`, `note` and the provenance (MEM §7.6).
//
// A file error names the file, the line and the key in fixed words, never a value of the file (content.hpp).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/belongs.hpp"  // Criteria, and what a character is (proposal 0009 §2.1)
#include "en/core/content.hpp"

namespace en::core {

inline constexpr std::string_view kLoreDir = "knowledge/lore/";
inline constexpr std::string_view kNpcKnowledgeDir = "knowledge/npcs/";
inline constexpr std::string_view kAudienceFile = "knowledge/audience.toml";  // proposal 0009: kinds and neighbours
inline constexpr std::string_view kBossBarsFile = "knowledge/bosses.toml";  // proposal 0010 §2.3: a bar to its boss
inline constexpr std::string_view kFloorsFile = "knowledge/floors.toml";  // O207: what spoiler 2 and 3 each ask
inline constexpr std::string_view kFoesFile = "knowledge/foes.toml";  // O216: the great foes on the journey's road
// Proposal 0015: the encyclopedia's records, `encyclopedia/<kind>.toml`, and the themes they may name.
inline constexpr std::string_view kBookDir = "encyclopedia/";
inline constexpr std::string_view kBookThemesFile = "encyclopedia/themes.toml";
inline constexpr std::size_t kNpcKnowledgeMaxBytes = 16 * 1024;  // 0006 §4.1
inline constexpr std::size_t kSegmentsMax = 48;
inline constexpr std::size_t kPartsMax = 8;      // 0006 §3.2: to an entry or a segment, its own text among them
inline constexpr std::size_t kVersionsMax = 5;
inline constexpr std::size_t kLinkedUnitsMax = 128;  // 0006 §5, O192: what one NPC's file links by hand
// Proposal 0009: what the deriver gives one character. A guard against a slip in an audience, not a budget: by O201 the
// count is not the question, since the pick alone decides what a turn shows. 512 until B85, 768 until B180.
inline constexpr std::size_t kDerivedUnitsMax = 1024;
// The deriver groups what it gives by certainty and by the membership that opens it, one segment a group: so a file
// gains at most this many, beside the kSegmentsMax of its own that the reader allows.
inline constexpr std::size_t kDerivedSegmentsMax = 3 * (1 + kAlsoMax + kTieMax);
inline constexpr std::size_t kAlwaysOpenMax = 4;    // MEM §5.4's lint, over units
inline constexpr std::size_t kSelfWordsMax = 80;    // 0006 §5: the open `self` units together

// O174: closed; a category is added by decision only.
inline constexpr std::string_view kLoreCategories[] = {"places", "peoples", "figures", "history",
                                                       "powers", "beasts",  "things",  "customs"};
// Proposal 0015 §3: closed, in the order the page lists them.
inline constexpr std::string_view kBookKinds[] = {"place",  "person", "people",   "beast", "power",
                                                  "custom", "thing",  "material", "event"};
inline constexpr std::size_t kBookIdChars = 38;     // GraceUI's topic of a record: its family, the journey and this
inline constexpr std::size_t kBookTitleChars = 40;
inline constexpr std::size_t kBookNoteChars = 700;  // a record's own account: about 120 words, read on the page alone

// The segments a character's bio gives its own file (NPC §4.5): `knows`, one part a line, and "knows_when_<n>" each.
inline constexpr std::string_view kBioKnows = "bio_knows";
inline constexpr std::string_view kBioKnowsWhen = "bio_knows_when_";

enum class Certainty : std::uint8_t;  // knowledge.hpp

enum class UnitBlock : std::uint8_t { Known, Self, News };  // a segment's `block`: block 7, block 3, block 5b
// A `known` segment's `mode`: by its topics, on every turn, or when the Tarnished asks the speaker about themselves.
enum class UnitMode : std::uint8_t { Topic, Always, Asked };
[[nodiscard]] const char* to_string(UnitBlock v) noexcept;  // "known", "self", "news"
[[nodiscard]] const char* to_string(UnitMode v) noexcept;   // "topic", "always", "asked"

// One selector of an entry's audience (proposal 0009 §2.2): who takes the entry, and how surely. Written as `all`,
// `heard` (all, as rumour), `kind:<word>`, `race:<word>`, `faction:<word>`, `home:<region>` or `tie:<subject>` with an
// optional `/<as>`, each with an optional `~rumour` or `~belief` after it.
struct Audience {
  enum class Who : std::uint8_t { All, Kind, Race, Faction, Home, Tie };
  Who who = Who::All;
  std::string word;                 // the kind, race, faction or region, or a tie's subject
  std::string as;                   // a tie's part; empty: any
  Certainty certainty{};            // fact, unless the selector says otherwise

  friend bool operator==(const Audience&, const Audience&) = default;
};
[[nodiscard]] std::optional<Audience> parse_audience(std::string_view selector);
// A subject key's head, or empty: "npc", "region", "boss", "w" or "q", before a slug.
[[nodiscard]] std::string_view subject_head(std::string_view key);
[[nodiscard]] std::string to_string(const Audience& a);  // the selector as written, without its certainty

struct KnVersion {
  Criteria when;
  std::uint8_t spoiler = 0;  // at least its part's
  std::string text;
  std::string inside;        // a library text only: the same told to one who is in it (proposal 0009 §2.3), in the
                             // second person; given in the text's place where an involvement from inside opens it
  // A library text only (O246): what some say of it, for a thing no one knows. Each who holds the text holds one of
  // them, always the same one, so that two who are asked may differ (told_to).
  std::vector<std::string> tales;
  // A library text only (B123): the same said in other words. Each who holds the text tells it in its own words or in
  // one of these, always the same (told_to), so that two who are asked don't answer in one sentence. The page and
  // whoever has no teller of theirs have the text.
  std::vector<std::string> said;
  std::vector<std::string> lexicon;
  std::size_t line = 0;
  std::string at;  // its key in its file ("entry[0].part[1].version[2]"), for errors
  // Of a part with a `named`: this version tells that whom it is about has gone from where they were (V95). The name is
  // then added as "That was Yura, who is there no longer." and not as "That is Yura."
  bool left = false;
};

// A part of an entry or of a segment. `versions` is never empty once read: a part with one `text` holds it as its one
// version, with `versioned` false.
struct KnPart {
  std::string id;            // "base" for the entry's or the segment's own text
  Criteria when;
  std::uint8_t spoiler = 0;  // at least its parent's
  std::vector<std::string> topics;   // added to its parent's
  std::vector<std::string> lexicon;
  std::vector<KnVersion> versions;
  bool versioned = false;    // the file wrote `[[...version]]` tables
  bool silent = false;       // `silent = true`: a state with no version holding is meant (KN4)
  std::vector<std::string> link;  // a segment's part only: library references
  std::vector<Audience> known_to;  // an entry's part only: its `audience`, narrower than its entry's
  std::vector<std::string> subjects;  // an entry's part only: what it is about beyond its entry's subjects
  // An entry's part only: the name its text gives the one the entry is about. Whoever holds the text knows it
  // (Knowledge::names_known); empty where the text describes and doesn't name.
  std::string called;
  // An entry's part only, where its text describes the one it is about and gives no name: the name as the Tarnished
  // would say it. Once they have, the line ends with it (Knowledge::pick_turn; WHY 2073), and never before. A version
  // with `left` ends otherwise.
  std::string named;
  std::size_t line = 0;
  std::string at;  // its key in its file; its parent's for `base`
  // An entry's part only, in `places`: its `near` (windows.h defines `near` as nothing), the words that find it only
  // while the two stand in its land ("castle"; Lore's B140). Added to its parent's.
  std::vector<std::string> at_hand;
  // A library text only: single words for what one sees or hears of the one it tells of ("mask", "robes"; Lore's B142).
  // No search words and never in a prompt: they answer only a question that describes and doesn't name.
  std::vector<std::string> looks;
};

struct LoreEntry {
  std::string id;           // lore.<category>.<subcategory>.<slug>
  std::string file;
  std::string category, subcategory, slug;
  Criteria when;
  std::uint8_t spoiler = 0;
  std::vector<std::string> topics;
  std::vector<std::string> lexicon;
  std::vector<std::string> see;   // related entries or parts; for authors and the review
  std::vector<std::string> src;   // the research notes it is written from
  std::vector<std::int64_t> ids;  // numbers from the census or the devkit, for coverage (KN9)
  std::string about;              // figures only: the profile it tells of, which never links it
  std::vector<Audience> known_to;  // its `audience` (proposal 0009): who takes it by rule ("audience" in code is Augur's word)
  // What it is about (proposal 0010 §2.1), for the pick: "npc:<profile>", "region:<key>", "boss:<alias>",
  // "w:<world stage>", "q:<track>". Its own id, a place's region and a figure's profile need no word; other entries
  // it bears on are its `see`.
  std::vector<std::string> subjects;
  bool dlc = false;               // content = "dlc"
  std::string drafted, review;    // provenance (PL12)
  std::vector<KnPart> parts;      // never empty
  std::size_t line = 0;
  std::string at;                 // "entry[i]", its key in its file
  bool shipped = true;            // from the shipped content, not from the player's own overrides
  std::vector<std::string> at_hand;  // `places` only: its `near`, for its text and its parts (KnPart::at_hand)
  bool by_name = false;           // found by its search words alone (B213): many lines of one mould ("the prayer called
                                  // ..."), whose everyday words neither find them nor count as said elsewhere

  [[nodiscard]] const KnPart* part(std::string_view id) const noexcept;
};

// A `news` segment's item and how it reaches known(P) (0006 §4.1; MEM §12.2's tie, field for field).
struct NewsRef {
  std::string item;       // "w:<world stage>" or "q:<track>"
  std::string from;       // a track's earliest step
  bool played = false;    // basis = "played"
  bool evidence = false;  // it cites an S6 record
  bool own = false;       // by = "own": the Own path, world stages only; else the Tie path
};

struct Segment {
  std::string id;
  Criteria when;
  UnitBlock block = UnitBlock::Known;
  UnitMode mode = UnitMode::Topic;
  std::optional<Certainty> certainty;  // known: required; self: none; news: optional (none: prominence and its line)
  std::uint8_t spoiler = 0;
  std::vector<std::string> topics;
  std::vector<std::string> lexicon;
  std::uint8_t priority = 50;
  bool ephemeral = false;  // it holds only while a state of the game lasts, so its criteria may ask one (MEM §5.3)
  std::vector<KnPart> parts;       // its own text as `base`, then its parts; may be empty (a link, a tie to a track)
  std::vector<std::string> link;   // known only: library references, each taking this segment's criteria
  std::optional<NewsRef> news;     // news only
  std::vector<std::string> over;   // known and self: the library units it stands in for while it is open (O180)
  bool derived = false;            // made by the deriver (proposal 0009), not read from the file
  bool bio = false;                // a character's `knows` or `knows_when` (NPC §4.5), read from its profile
  bool inside = false;             // derived by an involvement from inside: its lines give their `inside` texts
  std::vector<std::pair<std::size_t, std::size_t>> hides;  // `over`, resolved by Knowledge: (entry, part) pairs
  std::size_t line = 0;
  std::string at;                  // "segment[i]", its key in its file
  std::vector<std::string> wares;  // known only: what its list sells or teaches, each by its name (OpenUnit::wares)
};

// A library text as `npc` tells it: in the one of its wordings, or with the one of its tales, that is theirs, by the
// character's id and the unit's.
[[nodiscard]] std::string told_to(const KnVersion& v, std::string_view npc, std::string_view unit);

inline constexpr std::size_t kNoPart = static_cast<std::size_t>(-1);

// A library unit an NPC's file links, as Knowledge resolved it: the segment that links it (and its part, when the link
// sits in one), and the entry's part it gives. A link to an entry is one of these per part of the entry.
struct LinkedUnit {
  std::size_t segment = 0;
  std::size_t part = kNoPart;  // the segment's part the link sits in
  std::size_t entry = 0;       // in KnowledgeFiles::entries
  std::size_t lore_part = 0;   // in that entry's parts

  friend bool operator==(const LinkedUnit&, const LinkedUnit&) = default;
};

// Why the deriver gave a unit (proposal 0009 §2.3; `eldennet-engine explain` prints it). A unit has one path that is
// always open, or none, and one more for each membership that opens a surer copy of it.
struct DerivedPath {
  std::size_t entry = 0;      // in KnowledgeFiles::entries
  std::size_t lore_part = 0;  // in that entry's parts
  Certainty certainty{};
  // The selector met ("kind:warrior"; "heard, home:x" where only told of, O203), or "ground", "been", "heard",
  // "near", "far".
  std::string by;
  std::string gate;           // the membership whose criteria open it ("belongs.tie[0]"); empty: always

  friend bool operator==(const DerivedPath&, const DerivedPath&) = default;
};

struct NpcKnowledge {
  std::string npc;   // a persona's id, or a character's
  std::string file;
  std::string drafted, review;  // provenance (PL12), for the whole file: every segment is the NPC's own
  std::vector<Segment> segments;
  std::vector<LinkedUnit> linked;  // by segment, in the links' order; built by Knowledge
  Belongs belongs;  // the profile's: the persona file's, or a character's own here (belongs.hpp)
  std::vector<DerivedPath> paths;  // why each derived unit is held, in the library's order; built by Knowledge
  std::string bio_file;            // a character's profile, when a segment of it is here (Segment::bio)

  // The file a segment was written in: this one, the one that gives the [belongs], or the character's profile.
  [[nodiscard]] const std::string& file_of(const Segment& s) const noexcept {
    return s.derived ? belongs.file : s.bio ? bio_file : file;
  }
};

// A library reference, split: `lore.<category>.<subcategory>.<slug>` and, after `#`, a part.
struct LoreRef {
  std::string entry;
  std::string part;  // empty: the entry with every part
};
[[nodiscard]] std::optional<LoreRef> parse_lore_ref(std::string_view ref);

struct KnowledgeFiles {
  std::vector<LoreEntry> entries;  // in the files' order, the files by path
  std::vector<NpcKnowledge> npcs;  // by path
  std::vector<std::string> kinds;  // knowledge/audience.toml: the closed list of kinds
  std::vector<std::pair<std::string, std::vector<std::string>>> neighbours;  // [[near]]: each region's neighbours
  std::vector<std::pair<std::int32_t, std::string>> bars;  // knowledge/bosses.toml: a boss bar's name id, its boss
  // knowledge/floors.toml (O207): what every unit of a spoiler asks besides its own place reached or its event seen
  // (or its event seen alone, where the floor says so), a level at most once.
  struct Floor {
    std::uint8_t spoiler = 2;
    std::uint32_t runes = 0;          // Great Runes held, at least
    std::vector<std::string> flags;   // catalogue aliases set
    bool event_opens = false;         // its event seen opens a unit alone: what the Tarnished saw spoils nothing
    std::size_t line = 0;
  };
  std::vector<Floor> floors;
  // [[gate]] (O207, the owner's addition of 2026-12-06): the event that opens a part of the game, which reached() of
  // its region asks beside the latch; `open` for a part open from the start. A region at most once.
  struct Gate {
    std::string region;
    std::string when;   // a world stage's kind of criterion (W1): outcome flags, runes and world() only
    bool open = false;
    std::size_t line = 0;
  };
  std::vector<Gate> gates;
  // knowledge/foes.toml (O216; S14.3.f): the great foes on the journey's main road, with Lore's title and lines for the
  // player. An entry is a fight's foe when one of its bars' name ids is the entry's own or, with `boss`, one
  // bosses.toml gives that boss; `region` tells apart two entries that share one. An entry with no id matches no fight.
  struct Foe {
    std::string key;
    std::vector<std::int32_t> bars;    // verified ids only, as bosses.toml's
    std::string boss;                  // the catalogue's boss alias, without `boss.`; empty for none
    std::string region;                // only where two entries share a bar's id: where the fight is
    std::vector<std::string> ground;   // why it is on the road: progression, quests, story (O216)
    std::string persona, stage;        // a persona's foe: that stage's Journey title and line stand as faced
    std::string title, faced, felled;  // Lore's, for the player; `felled` may be empty
    std::vector<std::string> lexicon;  // its capitalised words beyond the public lexicon (W6)
    std::size_t line = 0;
  };
  std::vector<Foe> foes;
  std::string foes_drafted, foes_review;  // provenance (PL12), for the whole file
  // encyclopedia/<kind>.toml (proposal 0015; O234): one record a subject, laid over the library, whose texts it shows
  // and never copies. `opens` is what the file says of itself, held by KN15; a record's own notes are for the reader
  // alone, and no character is given one.
  struct BookNote {
    std::string id, text;
    std::uint8_t spoiler = 0;
    Criteria when;
    std::string item_list;   // the thing it tells of, by its list and its number in the player's own game, proved: its
    std::uint32_t item = 0;  // name there is shown once a reader of names is built. 0: none
    std::size_t line = 0;
    std::string at;
  };
  // Somebody's profile, whose public summary stands first in the record: a persona's or a character's file.
  struct BookProfile {
    std::string id;
    std::string text;  // that summary; empty where the pack has no such profile (one a player has turned off)
    std::uint8_t spoiler = 0;
    Criteria when;
    std::size_t line = 0;
    std::string at;
  };
  struct BookRecord {
    std::string id;                    // "<kind>.<slug>"
    std::string kind;                  // one of kBookKinds
    std::string title;
    std::vector<std::string> themes;   // of `book_themes`
    std::vector<std::string> regions;  // regions.toml's keys
    std::vector<std::size_t> entries;  // in `entries`
    std::vector<std::size_t> see;      // in `records`
    std::string opens;                 // start | part | shut
    std::vector<BookProfile> profiles;
    std::vector<BookNote> notes;
    std::string file;
    std::size_t line = 0;
    std::string at;
  };
  std::vector<std::string> book_themes;
  std::vector<BookRecord> records;
  bool has_foes = false;                  // the file is in the pack

  [[nodiscard]] const LoreEntry* entry(std::string_view id) const noexcept;
  [[nodiscard]] const NpcKnowledge* npc(std::string_view id) const noexcept;
};

// What a library unit is about (proposal 0010 §2.1): its entry's id, a place's region, a figure's profile, and its
// entry's and its part's keys.
[[nodiscard]] std::vector<std::string> unit_subjects(const LoreEntry& entry, const KnPart& part);

}  // namespace en::core
