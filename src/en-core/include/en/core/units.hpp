#pragma once
// Knowledge, global and personal (proposal 0006, decided O171 to O180; MEM §5 as it replaces it): the lore library
// (`knowledge/lore/<category>/<subcategory>.toml`: entries, parts and versions) and one file per NPC
// (`knowledge/npcs/<id>.toml`: segments, parts and versions), read strictly from the pack's other files, and the units
// they compile to. Pure (ARCH §2.3): the shell read the files; this parses and checks them, and Knowledge
// (knowledge.hpp) compiles their criteria and says which units are open at a flag state.
//
// - **The library** (0006 §3). An entry's id is its reference, `lore.<category>.<subcategory>.<slug>`, and agrees with
//   its file; a part is `<id>#<part>`. The eight categories are closed (O174), and a place's subcategory is a region
//   key. An entry's own `text` is its first part, `base`. A part holds one text, or up to four versions, of which the
//   last in file order whose criteria hold is the one given (O172); with none holding the part is silent.
// - **A personal file** (0006 §4). Segments of three kinds: `known` (block 7: its own text and parts, and links to
//   library entries or parts), `self` (block 3: later truths of its own) and `news` (block 5b, through known(P): its
//   own line for a world stage, or a tie to a track). A segment may stand in for a library unit (`over`, O180).
// - **Criteria** (0006 §4.4). Every level's `when` is a list, any one of which opens it; a part's only narrow its
//   parent's, a version's its part's, and a linked unit needs the library's and the segment's both. Knowledge compiles
//   them; this file keeps their source and where the compiled programs are.
// - **Never rendered:** ids, criteria, `see`, `src`, `ids`, `about`, `note` and the provenance (MEM §7.6).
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

#include "en/core/content.hpp"

namespace en::core {

inline constexpr std::string_view kLoreDir = "knowledge/lore/";
inline constexpr std::string_view kNpcKnowledgeDir = "knowledge/npcs/";
inline constexpr std::string_view kAudienceFile = "knowledge/audience.toml";  // proposal 0009: kinds and neighbours
inline constexpr std::size_t kNpcKnowledgeMaxBytes = 16 * 1024;  // 0006 §4.1
inline constexpr std::size_t kSegmentsMax = 48;
inline constexpr std::size_t kPartsMax = 8;      // 0006 §3.2: to an entry or a segment, its own text among them
inline constexpr std::size_t kVersionsMax = 4;
inline constexpr std::size_t kCriteriaMax = 4;
inline constexpr std::size_t kLinkedUnitsMax = 128;  // 0006 §5, O192: what one NPC's file links by hand
inline constexpr std::size_t kDerivedUnitsMax = 512;  // proposal 0009: what the deriver gives one character
inline constexpr std::size_t kAlsoMax = 8;   // a [belongs]'s later memberships
inline constexpr std::size_t kTieMax = 16;   // and its involvements
// The deriver groups what it gives by certainty and by the membership that opens it, one segment a group: so a file
// gains at most this many, beside the kSegmentsMax of its own that the reader allows.
inline constexpr std::size_t kDerivedSegmentsMax = 3 * (1 + kAlsoMax + kTieMax);
inline constexpr std::size_t kAlwaysOpenMax = 4;    // MEM §5.4's lint, over units
inline constexpr std::size_t kSelfWordsMax = 80;    // 0006 §5: the open `self` units together

// O174: closed; a category is added by decision only.
inline constexpr std::string_view kLoreCategories[] = {"places", "peoples", "figures", "history",
                                                       "powers", "beasts",  "things",  "customs"};

enum class Certainty : std::uint8_t;  // knowledge.hpp

enum class UnitBlock : std::uint8_t { Known, Self, News };  // a segment's `block`: block 7, block 3, block 5b
enum class UnitMode : std::uint8_t { Topic, Always };       // a `known` segment's `mode`
[[nodiscard]] const char* to_string(UnitBlock v) noexcept;  // "known", "self", "news"
[[nodiscard]] const char* to_string(UnitMode v) noexcept;   // "topic", "always"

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

// One level's `when`: a list of predicates (MEM §6.5), any one of which opens the level in Unlock mode.
struct Criteria {
  std::vector<std::string> source;     // as written; never rendered
  std::vector<std::size_t> programs;   // Knowledge's compiled programs, one per criterion, once it has built
  // Per criterion: the highest spoiler of the flags it reads positively (never under `!`) and of the world stages it
  // names (MEM §5.1's rule for a spoiler).
  std::vector<std::uint8_t> reads;
  bool given = false;                  // the file set it: a part without one takes ["true"]
  std::size_t line = 0;
};

struct KnVersion {
  Criteria when;
  std::uint8_t spoiler = 0;  // at least its part's
  std::string text;
  std::string inside;        // a library text only: the same told to one who is in it (proposal 0009 §2.3), in the
                             // second person; given in the text's place where an involvement from inside opens it
  std::vector<std::string> lexicon;
  std::size_t line = 0;
  std::string at;  // its key in its file ("entry[0].part[1].version[2]"), for errors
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
  std::size_t line = 0;
  std::string at;  // its key in its file; its parent's for `base`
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
  bool ephemeral = false;
  std::vector<KnPart> parts;       // its own text as `base`, then its parts; may be empty (a link, a tie to a track)
  std::vector<std::string> link;   // known only: library references, each taking this segment's criteria
  std::optional<NewsRef> news;     // news only
  std::string over;                // known only: the library unit it stands in for while it is open (O180)
  bool derived = false;            // made by the deriver (proposal 0009), not read from the file
  bool inside = false;             // derived by an involvement from inside: its lines give their `inside` texts
  std::vector<std::pair<std::size_t, std::size_t>> hides;  // `over`, resolved by Knowledge: (entry, part) pairs
  std::size_t line = 0;
  std::string at;                  // "segment[i]", its key in its file
};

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

// What a character is, beyond its persona's tags and home (proposal 0009 §2.1): the deriver's input.
struct Belonging {
  std::string race, faction, kind;  // `also`: one membership
  std::string to, as;               // `tie`: an involvement with a subject (an entry), and the role taken in it
  std::string part;                 // `tie`: the one part of the entry it is an involvement in; empty: the entry
  bool inside = false;              // `tie`: it is in the thing itself, so the outside account never reaches it
  Criteria when;                    // ["true"] where the file gives none
  std::string at;                   // "belongs.also[i]" or "belongs.tie[i]"
};
struct Belongs {
  bool given = false;               // the file has the table: its knowledge is derived, and it links nothing by hand
  std::vector<std::string> ground;  // the regions it knows as its own; where not given, its persona's home
  bool ground_given = false;        // (home is whose news it hears, which is not always the ground it knows)
  std::vector<std::string> been;    // regions known at first hand, beyond its ground
  std::vector<std::string> kinds;   // callings and standing, of knowledge/audience.toml's list
  std::vector<Belonging> also, ties;
  std::size_t line = 0;
};

// Why the deriver gave a unit (proposal 0009 §2.3; `eldennet-engine explain` prints it). A unit has one path that is
// always open, or none, and one more for each membership that opens a surer copy of it.
struct DerivedPath {
  std::size_t entry = 0;      // in KnowledgeFiles::entries
  std::size_t lore_part = 0;  // in that entry's parts
  Certainty certainty{};
  std::string by;             // the selector met ("kind:warrior"), or "ground", "been", "near", "far"
  std::string gate;           // the membership whose criteria open it ("belongs.tie[0]"); empty: always

  friend bool operator==(const DerivedPath&, const DerivedPath&) = default;
};

struct NpcKnowledge {
  std::string npc;   // a persona's id, or a character's
  std::string file;
  std::string drafted, review;  // provenance (PL12), for the whole file: every segment is the NPC's own
  std::vector<Segment> segments;
  std::vector<LinkedUnit> linked;  // by segment, in the links' order; built by Knowledge
  Belongs belongs;
  std::vector<DerivedPath> paths;  // why each derived unit is held, in the library's order; built by Knowledge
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

  [[nodiscard]] const LoreEntry* entry(std::string_view id) const noexcept;
  [[nodiscard]] const NpcKnowledge* npc(std::string_view id) const noexcept;
};

}  // namespace en::core
