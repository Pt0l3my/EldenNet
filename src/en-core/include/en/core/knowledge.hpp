#pragma once
// Quest and world awareness (DESIGN §10.6; MEM §6, §7, §12; S11.3.c): what holds in the land, and what each persona
// knows of it. Pure (ARCH §2.3): the content pack's files were read by the shell; this parses, checks and evaluates.
//
// - **The content.** `flags/catalog.toml` (MEM §6.1: our aliases for the game's flags, each a lead until S6 verifies
//   it), `regions.toml` (NPC §9.5's keys and their Sky column), `world/stages.toml` (the nine states of the land, MEM
//   §12.4) and `world/tracks.toml` (tracks owned by no persona). A pack without them knows nothing of the world.
// - **Predicates** (MEM §6.5, §6.6): `flag('alias')`, `passed('alias')` (a flag of the kind state, set now or seen
//   set earlier this journey: the game takes a step's flag back at the next one), `boss('x')` (the alias `boss.x`), `stage('t', 's')` (t has reached
//   s: that stage's `when`), `world('x')`, `region('key')`, `runes >= n` (the great runes, through `runes.ge<n>`),
//   `journey >= n`, `true`, `false`, with `!`, `&&` and `||`, in three values (Kleene's). An alias the catalogue lacks,
//   a raw number, `knows()` (the KB's, v0.3), a cycle of `stage()` or `world()`, or a world stage's `when` with `!`,
//   `stage()`, `region()` or `journey` (W1) is a load error, named by file, line and key, never quoting the text.
// - **The flag state** (`FlagState`): each catalogue alias's bit, whether its group exists and whether it is read.
//   An alias reads Unknown until the playthrough's first frame, when unread (no id; O209), or when its id does not
//   exist; so Unknown always hides (MEM §6.4). Built from the snapshot's FlagFrame against the core's watch list, or
//   from a fixture state (tests/fixtures/flagstates/, MEM §7.8: alias values, every one read).
// - **What holds** (`derive`, MEM §12.3): each world stage T, U or F (at spoiler ≥ 2 a T needs every flag atom, through
//   `world()`, read and valid, else it is U: MEM §7.4), each track's active step, each persona's active stage
//   (NPC §3.2: the last whose `when` holds; an Unknown one is active only if it only restricts).
// - **Who knows** (`known`, MEM §12.5): for one persona at its active stage, every item that holds and that it knows
//   by a path (Own, Kept, Tie, Sky, Near, Word), at the best certainty. Absence is silence: an item that does not hold,
//   or that the persona knows by no path, is not in the set, and nothing says "not yet".
// - **Positive grounding** (`ground`, MEM §12.6; O36, O86): block 5b's lines, chosen and ordered (own affairs, then tied,
//   then rank), at most four, split into the affairs tied to the persona's road and the land, each grouped by
//   certainty. A line is the persona's tie line, else the world stage's line, else the step's `heard`. What does not fit
//   is kept by id for block 7's topic offers, which wait for the KB (v0.3). The prompt names nothing the persona must
//   not say: there is no runtime filter (MEM §7.3).
//
// Not yet: `knows()` and the KB (v0.3), the since-line and the reaction cue (v0.3, WHY§364 (12)), `world_seen` from
// the store (the Kept path takes it as an argument, empty in v0.2), the lints W2 to W15 beyond these checks (MEM
// §12.10), the alias table's renames and grace flags.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/core/address.hpp"
#include "en/core/content.hpp"
#include "en/core/name_asked.hpp"
#include "en/core/spelling.hpp"
#include "en/core/identity.hpp"  // Realm
#include "en/core/prompt.hpp"    // Standing
#include "en/core/step_watch.hpp"
#include "en/core/units.hpp"
#include "en/core/word_slips.hpp"
#include "en/proto/book.hpp"
#include "en/proto/expected.hpp"
#include "en/proto/snapshot.hpp"
#include "en/proto/world_news.hpp"

namespace en::core {

enum class Tri : std::uint8_t { F, U, T };
[[nodiscard]] const char* to_string(Tri v) noexcept;  // "F", "U", "T"

inline constexpr std::string_view kBodiesPath = "flags/bodies.toml";  // the steps' bodies (step_watch.hpp)
inline constexpr std::string_view kRegionsPath = "regions.toml";
inline constexpr std::string_view kWorldStagesPath = "world/stages.toml";
inline constexpr std::string_view kTracksPath = "world/tracks.toml";

// ---- flags/catalog.toml (MEM §6.1) ----

enum class Ng : std::uint8_t { Reset, Keep, Unknown };

struct CatalogueBlock {
  std::string alias;
  std::uint32_t base = 0;  // 0: unknown
  bool verified = false;
};

struct CatalogueFlag {
  std::string alias;
  std::uint32_t id = 0;     // its own id, or its block's base + offset; 0: unresolved (never watched, always Unknown)
  std::string block;        // a block flag's block, else empty
  std::uint8_t offset = 0;  // in the block, 0 to 19
  bool outcome = true;      // kind: outcome | state
  Ng ng = Ng::Unknown;
  bool verified = false;    // as the file says
  bool ci = false;          // its evidence is a `ci:` record: test content, verified in the eval's realm alone
  std::uint8_t spoiler = 0;
  bool dlc = false;
  bool core = false;
  std::vector<std::string> match;  // boss aliases: the words that offer slew:<boss> (MEM §2.5)
  std::vector<std::size_t> proved_by;  // the later steps, by their place in `flags`, that this one came before
  // A step the game marks by no flag of its own, made of others by their places in `flags`: it has come when all of
  // `when_set` are set and none of `when_clear` is. It has no id; passed() remembers it as it does any step.
  std::vector<std::size_t> when_set;
  std::vector<std::size_t> when_clear;
  [[nodiscard]] bool made() const noexcept { return !when_set.empty(); }
};

// The latch's key of a step, kept once it was seen set in a journey (FlagState::passed; StorePath::reached): it stands
// beside the regions stood in, whose keys never look like it. A step made of others has no number, and goes by its alias
// (a key is 32 characters at most: kMadeAliasMax).
[[nodiscard]] std::string passed_key(const CatalogueFlag& f);

struct Catalogue {
  std::vector<CatalogueBlock> blocks;
  std::vector<CatalogueFlag> flags;

  [[nodiscard]] std::optional<std::size_t> find(std::string_view alias) const noexcept;
  [[nodiscard]] const CatalogueBlock* block(std::string_view alias) const noexcept;
  // The alias's verification in a realm: the file's `verified`, and a `ci:` evidence counts only in the eval's. Since
  // O209 a record of a check in game, which gates nothing.
  [[nodiscard]] bool verified(std::size_t flag, Realm realm) const noexcept;
  // Whether the realm reads the alias (O209): any alias with an id from research, verified in game or not; one with no
  // id never, but one made of others when each of those is read; a test alias (`ci:` evidence) in the eval's realm
  // alone.
  [[nodiscard]] bool read(std::size_t flag, Realm realm) const noexcept;
};

// ---- regions.toml and the world files (MEM §12.2) ----

struct Region {
  std::string key;
  std::string name;  // what the encyclopedia's page calls it (proposal 0015 §5); empty when no record names it
  bool sky = false;
  std::vector<std::string> beside;  // the regions it borders, each naming it in turn
  // O207's gate (knowledge/floors.toml): the program of the event that opens this part of the game, which reached()
  // asks beside the latch. None when the gate is `open` (the part is open from the start) or not set; `gated` tells
  // the two apart, for the lint.
  std::optional<std::size_t> gate;
  bool gated = false;
};

// One of a region's `maps` in regions.toml: a whole area of the game's maps ("m13"), or one block of it ("m11_10"),
// which goes before its area's.
struct RegionMap {
  std::uint8_t area = 0;
  std::optional<std::uint8_t> block;
  std::size_t region = 0;  // its place in regions()
};

// One of a region's `areas`: a number the game gives a stretch of the land, which each of its sites of grace carries.
// For where no map tells: the open world, whose maps hold parts of several regions, and the caves beneath it.
struct RegionArea {
  std::uint32_t area = 0;
  std::size_t region = 0;
};

enum class Reach : std::uint8_t { Everywhere, Region, Linked };
enum class Certainty : std::uint8_t { Fact, Rumour, Belief };  // the strongest first
enum class Path : std::uint8_t { Own, Kept, Tie, Sky, Near, Word };  // a tie between certainties is broken in this order
[[nodiscard]] const char* to_string(Certainty v) noexcept;  // "fact", "rumour", "belief"
[[nodiscard]] const char* to_string(Path v) noexcept;       // "own", "kept", "tie", "sky", "near", "word"

struct WorldStage {
  std::string id;  // the item is "w:<id>"
  std::string when;
  std::string boss;  // links slew:<boss> claims (MEM §12.7); empty: none
  Reach reach = Reach::Linked;
  std::vector<std::string> regions;
  Certainty near_certainty = Certainty::Rumour;  // the file's `near` (windows.h defines `near` as nothing)
  std::uint8_t rank = 0;
  std::uint8_t spoiler = 0;
  std::vector<std::string> supersedes;  // item ids whose line this one makes redundant
  std::string short_text;
  std::string line;
  std::vector<std::string> topics;
  // A stage with a boss: the one who fell, a noun phrase in our own words by place and deed ("the one who ruled
  // ..."), for block 8's template to tell a proved slew:<boss> claim as known (MEM §2.5, §12.7; WHY§802). Empty: none.
  std::string fallen;
  // The profile this news is of: it never comes to them as news, near, by word or by the sky. A tie or a segment of
  // their own still tells them, and their own `knows_when`, in their own words. Empty: nobody's.
  std::string about;
  std::size_t source_line = 0;
};

struct TrackStep {
  std::string id;  // the item is "q:<track>.<id>"
  std::string when;
  std::uint8_t spoiler = 0;
  std::string short_text;
  std::string heard;
};

struct Track {
  std::string id;
  std::string block;
  std::vector<TrackStep> steps;
};

// ---- A persona's awareness (MEM §12.2; NPC §3.1): a tie, as a `news` segment of its knowledge file gives it ----

struct Tie {
  std::string item;                     // "w:<id>" or "q:<track>"
  std::optional<Certainty> certainty;   // a certainty adds the Tie path; none: prominence and its own line only
  std::string from;                     // a track tie's earliest step
  std::string line;                     // a world-stage tie's own line
  std::uint8_t spoiler = 0;
  bool played = false;                  // basis = played
  bool evidence = false;                // it cites an S6 record: a played tie without one is inert (W8)
};

// ---- The flag state (MEM §6.6) ----

struct FlagState {
  bool have_frame = false;               // false until the playthrough's first frame: every alias is Unknown
  std::vector<std::uint8_t> bits;        // per catalogue flag, 0 or 1
  std::vector<std::uint8_t> valid;       // its id exists (the descriptor map, MEM §6.2)
  std::vector<std::uint8_t> verified;    // read in this realm (Catalogue::read; O209: an id from research is enough)
  std::uint8_t journey = 1;              // the journey (NG+ cycle), 1 to 8
  std::optional<std::string> region;     // the Tarnished's region key: the snapshot's place (O198); none until the
                                         // place group maps blocks to regions.toml's keys (S2)
  std::vector<std::string> beside;       // that region's neighbours, where the nearest site of grace alone gives it:
                                         // one of them may be meant (O219's guard); empty where the map gives it
  std::vector<std::uint8_t> reached;     // per region of regions.toml: 1 once the Tarnished has stood in it this
                                         // journey (O207's latch, kept with the playthrough); reached() reads
                                         // Unknown while none is set, as nothing has been read of where they went
  std::vector<std::uint8_t> passed;      // per catalogue flag of the kind state: 1 once it has been read as set this
                                         // journey, now or earlier (kept as `reached` is). The game takes a step's flag
                                         // back at the next one, so flag() says "now" and passed() "by now". A
                                         // step its `proved_by` proves has passed too, though never read itself

  [[nodiscard]] Tri flag(std::size_t i) const noexcept;
  // What passed() reads: True once the step has shown or a later one proves it, whatever its flag says now; else as
  // flag().
  [[nodiscard]] Tri past(std::size_t i) const noexcept;
  friend bool operator==(const FlagState&, const FlagState&) = default;
};

// The ids the core asks the game task to read (MEM §6.2): every alias the realm reads (Catalogue::read; O209), sorted
// by id, at most kMaxWatchFlags. Bit i of a FlagFrame answers ids[i] and every alias of that id (flags[i]: the first).
struct WatchList {
  std::uint32_t version = 0;
  std::vector<std::uint32_t> ids;
  std::vector<std::size_t> flags;
};

// ---- What holds, and who knows it ----

struct WorldView {
  bool have_frame = false;
  std::vector<Tri> stages;                         // per world stage, in file order
  std::vector<std::optional<std::size_t>> tracks;  // per track: the active step, if any holds
  std::vector<std::size_t> personas;               // per persona: the active stage

  friend bool operator==(const WorldView&, const WorldView&) = default;
};

struct Known {
  std::string item;  // "w:<id>" or "q:<track>.<step>"
  Certainty certainty = Certainty::Rumour;
  Path path = Path::Word;
  bool own_affairs = false;  // in its stage's `knows`, or under an active tie with a certainty (MEM §12.5)

  friend bool operator==(const Known&, const Known&) = default;
};

// What the persona held at an earlier meeting (the fact `world_seen`, MEM §12.7): the Kept path. From the store (v0.3).
struct Seen {
  std::string item;
  Certainty certainty = Certainty::Rumour;
};

// What an NPC remembers of the Tarnished, as a memory criterion reads it (proposal 0008; O188 to O190): four of the
// facts the engine folds from what the NPC perceived (facts.hpp), taken once when a conversation opens and held to
// its end. With no memory to read every count is 0 (O189): the NPC meets a stranger. `favour` is the reading of the
// lints and the goldens: each memory term reads in the unit's favour whatever the counts, since such a term only
// narrows and never opens a spoiler (0008 §3 rule 2).
struct Recall {
  std::uint32_t met = 0;       // met_count: earlier occasions they have spoken
  std::uint32_t attacked = 0;  // times_attacked: the Tarnished has struck this NPC
  std::uint32_t beside = 0;    // fought_beside: they have fought on the same side
  std::uint32_t saw_fall = 0;  // seen_player_die: the NPC has watched the Tarnished fall
  bool favour = false;

  friend bool operator==(const Recall&, const Recall&) = default;
};
// The reading in the unit's favour: an upper bound on what any memory opens.
inline constexpr Recall kRecallFavour{0, 0, 0, 0, true};

// One persona's grounding at its active stage: its known set, and block 5b's lines (MEM §12.6).
struct Grounding {
  std::size_t stage = 0;
  // The stages after `stage` whose condition can't be read yet, since a flag of it has no number or no proof (O209), in
  // order: the persona may stand at one of them already. O219's guard reads them.
  std::vector<std::size_t> unread;
  std::vector<Known> known;
  Standing tied;                  // the affairs tied to its own road
  Standing land;                  // the land's
  std::vector<std::string> shown;    // block 5b's items, in its order
  std::vector<std::string> offered;  // known items left out of block 5b, for block 7's topic offers (v0.3)

  friend bool operator==(const Grounding&, const Grounding&) = default;
};

// The whole view for one flag state: what the core hands the conversation.
struct KnowledgeView {
  WorldView world;
  std::vector<Grounding> personas;  // per persona of the pack, in its order

  friend bool operator==(const KnowledgeView&, const KnowledgeView&) = default;
};

// What Knowledge compiles (knowledge.cpp): a predicate as a program in postfix order, and each persona's stages and ties.
struct KnowledgeOp {
  enum class Code : std::uint8_t {
    Const, Flag, Runes, Journey, Region, Stage, World, Not, And, Or, Knows, During, Since, Recall, Reached, Passed
  };
  Code code = Code::Const;
  std::uint32_t a = 0;  // Const: 0 or 1; Flag, Passed: the alias; Runes, Journey: n; Region, Reached: the region; Stage: its
                        // program; World, Knows: the world stage; During, Since: a stage of the file's own persona;
                        // Recall: n in its low 24 bits, which count in the next two (kRecallWhich), and bit 26 set
                        // when the term stands under an odd number of `!`
};
inline constexpr std::uint32_t kRecallCountMask = 0xFFFFFF;
inline constexpr std::uint32_t kRecallWhichShift = 24;
inline constexpr std::uint32_t kRecallNegated = 1u << 26;

struct KnowledgePersona {
  std::string id;
  struct StageInfo {
    std::string id;
    std::size_t when = 0;  // its program
    bool shows = false;    // NPC §3.2: it unlocks or shows something of its own
    std::string at;        // inherited: a region key, "here" (NPC §3.1) or none
    std::string named;     // the last region key this stage or an earlier one gives: "here"'s fallback
    std::string hears;     // inherited: all | sky | none
    std::string road;      // inherited
    std::string where;     // inherited: the sentence that says where it stands ("You are ...")
    std::vector<std::pair<std::string, std::string>> where_in;  // the same in one region: its key and the sentence
    std::string heard;     // its line for other personas' ties (never inherits)
    [[nodiscard]] const std::string& where_at(std::string_view region) const {
      for (const auto& [key, text] : where_in) {
        if (key == region) return text;
      }
      return where;
    }
    bool dead = false;  // inherited: `state = "senseless"`, so nobody meets it any more (Lore's B167)
  };
  CalledBy called;  // its names (Persona::names), for what is said to it
  std::vector<StageInfo> stages;
  std::vector<std::string> home;
  struct TieInfo {
    Tie tie;
    // The `news` segment that gives it (proposal 0006 §4.1, by = "tie"), and its criteria: any one makes it active,
    // each with the highest spoiler it reads.
    std::string segment;
    std::vector<std::size_t> any;
    std::vector<std::uint8_t> reads;
  };
  std::vector<TieInfo> ties;
  // A `news` segment with by = "own": the Own path for a world stage while its criteria hold, as a stage's `knows`
  // gives it, with the segment's own line when it has one.
  struct OwnInfo {
    std::string item;
    std::string segment;
    std::vector<std::size_t> any;
    std::vector<std::uint8_t> reads;
    std::uint8_t spoiler = 0;
    std::string line;
  };
  std::vector<OwnInfo> owns;
  std::vector<std::string> others;  // private.ties: who else is in its life, which block 3 tells it at every stage
};

// A known item with what block 5b needs of it: whether an active tie covers it (with or without a certainty), its rank,
// its line (the tie's own, else the world stage's, else the step's `heard`) and what it supersedes.
struct KnownLine {
  Known known;
  bool tied = false;
  int rank = 0;
  std::string line;
  std::vector<std::string> supersedes;
  std::vector<std::string> segments;  // the `news` segments of its own file that give it (0006 §4.1), in file order
};

// News since the last meeting (MEM §12.6, §12.13; v0.3): what the store recorded of the persona, which the since-line
// and the reaction cue read. Every input is a record, so a replay gives the same line and the same cue (C12).
struct NewsRecord {
  std::vector<Seen> seen;                   // world_seen
  std::optional<std::int64_t> seen_pt;      // world_seen_pt: a meeting of this journey recorded `known`
  std::vector<std::pair<std::string, std::int64_t>> cued;  // world_cued: [item, pt of its last cue]
  std::vector<std::string> told_bosses;     // each b of a proved slew:b keepsake rendered in this prompt's block 8
  std::int64_t pt_now = 0;
  bool on = true;                           // reactions.news.on, the player's: off, there is no cue
  std::int64_t cooldown_ms = 60000;         // reactions.news.cooldown_s (O30), the player's: the conversation sets it
  std::string temperament = "plain";        // awareness.news: close | plain | eager
};

enum class CueWhy : std::uint8_t { Own, Told, LocalHere, LocalHome };
[[nodiscard]] const char* to_string(CueWhy v) noexcept;  // "own", "told", "local_here", "local_home"
struct Cue {
  std::string item;
  CueWhy why = CueWhy::Own;
  friend bool operator==(const Cue&, const Cue&) = default;
};

inline constexpr std::size_t kKnownMax = 24;         // MEM §12.5
inline constexpr std::size_t kStandingLinesMax = 4;  // MEM §12.6
inline constexpr std::size_t kStandingTokensMax = 200;

// How one level's criteria stand for an NPC at a state (proposal 0006 §4.4): each criterion in three values, which of
// them open the level (True, and by MEM §7.4 on its own where the spoiler asks: O173), and how surely the level is
// held at most: the surest among the criteria that hold, each no surer than the NPC holds the news it reads.
struct CriteriaView {
  std::vector<Tri> each;
  std::vector<bool> holds;
  bool open = false;             // any one holds (Unlock mode: only True opens)
  std::optional<Certainty> cap;  // none: the criteria that hold read no news, and cap nothing

  friend bool operator==(const CriteriaView&, const CriteriaView&) = default;
};

// A unit of knowledge open for an NPC at a state (proposal 0006 §5): a segment's own text or part, or a library entry's
// part it links, with the version that holds. Its id is `<segment>` or `<segment>#<part>` for its own, and the library
// reference (`lore.<...>` or `lore.<...>#<part>`) for a linked one; ids never reach a prompt.
struct OpenUnit {
  std::string id;
  std::string via;                     // the segment that gives it
  UnitBlock block = UnitBlock::Known;  // known: block 7; self: block 3; news: block 5b, through known(P)
  UnitMode mode = UnitMode::Topic;
  std::optional<Certainty> certainty;  // known: the segment's, no surer than the news the library's criteria read
  std::uint8_t priority = 50;
  std::uint8_t spoiler = 0;            // effective: the highest along its chain
  int version = -1;                    // which of its part's versions is given; -1: the part has one text
  std::string text;
  std::vector<std::string> topics;
  std::vector<std::string> lexicon;
  bool library = false;                // a linked unit
  bool bio = false;                    // a character's `knows` or `knows_when` (NPC §4.5): shown every turn
  bool inside = false;                 // a library unit given by its `inside` text: the speaker is in the thing
  std::vector<std::string> subjects;   // a library unit: what it is about (proposal 0010 §2.1): its entry's id, a
                                       // place's region, a figure's profile, and its entry's and its part's keys
  std::vector<std::string> related;    // a library unit: the entries its entry's `see` names
  std::vector<Call> names;             // a library unit, or what stands in for some: whom it names, and how
  std::string named{};                 // a library unit that describes somebody: the name to add once it was said
  std::vector<std::string> at_hand;    // a place's unit: its `near`, search words in its own land alone (B140); a
                                       // person's: while the person is there too (B167)
  bool left = false;                   // beside `named`: they have gone from where the text has them (KnVersion::left)
  std::vector<std::string> wares{};    // a speaker's own list: what it sells or teaches ("telescope"). Such a word
                                       // finds it as a search word does, where the newest line names it (B212)

  friend bool operator==(const OpenUnit&, const OpenUnit&) = default;
};

// One line of block 7's knowledge for a turn (MEM §5.4, §5.5; proposal 0006 §5): an open `known` unit that is always
// shown or that the talk touches, or a known news item block 5b has no room for whose topics the talk touches (a world
// topic offer, MEM §12.6). Its id never reaches a prompt: it goes to `shown_context`.
struct KnowledgeLine {
  std::string id;        // a unit's id; a news item's ("w:<id>", "q:<track>.<step>") for an offer
  Certainty certainty = Certainty::Fact;
  std::string text;
  bool topic = false;    // chosen by topic: the trim takes these, the last first; an `always` line is never trimmed
  bool offer = false;    // a world topic offer
  int version = -1;      // a unit's version, as OpenUnit's
  int score = 0;         // twice MEM §5.4's score (so a half is whole); 0 for an `always` line

  friend bool operator==(const KnowledgeLine&, const KnowledgeLine&) = default;
};

// A line of the Tarnished's as the pick reads it, for one typed in a hurry: its short forms written out, a name nearly
// right as the name (spelling.hpp), and a word with a slip in it as the search word it is one of (word_slips.hpp). The
// pick asks the words as they were typed as well.
struct LineRead {
  std::vector<std::string> words;
  std::vector<NameReading> names;
  std::vector<NameReading> slips;
};

// What the newest line asks for by a name of the encyclopedia's (proposal 0015 §6, §6.1), for the turn's prompt: the
// titles of the records it names, a leading "The" in lower case, at most kAskedMax of each. Facts about what the speaker
// holds, and nothing of what it doesn't: a title is the Tarnished's own word.
struct TurnAsked {
  std::vector<std::string> unknown;  // the speaker holds no line on it; last a name that nothing holds (name_asked.hpp)
  std::vector<NameReading> read{};   // the names read for what was typed (spelling.hpp): for the pages alone
  std::vector<std::string> told{};   // the records' ids, when it is a question and the speaker holds a line on them
  std::vector<NameReading> slips{};  // the other words read for what was typed (word_slips.hpp): for the pages alone

  friend bool operator==(const TurnAsked&, const TurnAsked&) = default;
};

inline constexpr std::size_t kAskedMax = 2;
inline constexpr std::size_t kToldMax = 4;  // of `told`
inline constexpr std::size_t kAlwaysLinesMax = 4;  // MEM §5.4
inline constexpr std::size_t kBioLinesMax = 6;    // KN21: `knows` and `knows_when` of a character together (B149)
inline constexpr std::size_t kKnowsWhenMax = 4;    // NPC §4.5: of a character's later truths, the last that hold
inline constexpr std::size_t kAskedLinesMax = 4;   // of what a character says of themselves when asked (Lore's B106)
inline constexpr std::size_t kTopicLinesMax = 3;   // shared by the units and the world topic offers
inline constexpr std::size_t kKnowledgeLinesDefault = 10;  // the setting `knowledge.lines` (behaviour.hpp)

// The pick's weights (proposal 0010 §2.2), in KnowledgeLine::score's points. A line is chosen when the talk touches
// it, or when the situation and its entry's relations give it kPickFloor. What the newest line names, or the moment is
// about, goes first (Lore's B208); beyond that the choice is ordered by the sum.
inline constexpr int kPickNewest = 4;   // a topic term in the Tarnished's newest line
inline constexpr int kPickOlder = 2;    // in the two lines before it, or in the NPC's last where the newest hangs on it
inline constexpr int kPickPrompt = 4;   // about someone in the event that prompted the line
inline constexpr int kPickLearned = 3;  // about an affair newly learned: the since-line's items, the cue's item
inline constexpr int kPickRecent = 2;   // about someone in an event the speaker perceived lately
inline constexpr int kPickNear = 2;     // about a named one near
inline constexpr int kPickRelated = 2;  // beside a line the moment is about (kPickStrong by the talk, the prompting
                                        // event and what was newly learned): of its entry, of an entry its `see`
                                        // names, or of an entry whose `see` names it
inline constexpr int kPickPlace = 1;    // about the region the two stand in; not for what merely stands beside a line
inline constexpr int kPickHere = 2;     // a word its stage's `where` has for it, once the newest line asks of the place
inline constexpr int kPickHereMost = 3;  // and two or more: below one word the line names itself
inline constexpr int kPickShown = 1;    // shown last turn: it orders the chosen, and chooses nothing
inline constexpr int kPickStrong = 4;
// What merely stands around, or beside another line, fills a turn up to this many lines and no further: the rest of
// `knowledge.lines` is for what the talk or the moment found (the owner's prompt reading, 2026-12-25).
inline constexpr std::size_t kPickFill = 6;
// A thing described and not named (Lore's B57): what a question's own words must come to in a library line, and how many.
inline constexpr std::size_t kDescribedWords = 2;
// Each word gives one by the square root of the units that hold it. It was 0.6 until Lore's B143: over 5,574 turns on
// people and creatures described, 0.8 loses 58 right lines and spares 225 turns that had only somebody else's.
inline constexpr double kDescribedSum = 0.8;
// More for a line that needs its looks (Lore's B142) to be found: they are everyday words, and somebody else's line in
// the place of the one asked about is worse than none. Over 4,107 turns, at 0.6 they brought the right line to 432 and
// only somebody else's to 309; at 1.0 to 310 and to 46. That was with 278 entries in the library. A word gives less with
// every line that holds it, so the same bar asks for more as the library grows: at 462 entries 1.0 lost five of V70's
// fifty that it had found (test_described.cpp), and 0.85 finds them again, and changes 11 of 4,179 other lines.
inline constexpr double kLooksSum = 0.85;
// So many words of a line's looks make it what was asked about: in a turn full of what the talk named, the
// best such line takes the last place.
inline constexpr std::size_t kLooksSure = 3;
// "Who is the man with the donkey?" asks for a person (Lore's B251): a word gives one by the square root of the people
// whose lines or looks hold it, whatever else in the library does, and a person's words must come to this.
inline constexpr double kWhoSum = 1.0;
// Another who comes this near the best of all the library's people is told of as well, and nobody who doesn't.
inline constexpr double kWhoNear = 0.8;
inline constexpr int kPickFloor = 2;

// The turn's situation (proposal 0010 §2.2 points 1 and 4, §2.3), in the game's own ids: the knowledge model maps them
// to subject keys with tables of its own. The engine builds it (situation.hpp); no text of the game's or of the talk's
// is in it. Like the talk, it only chooses among what is open already.
struct SituationEvent {
  std::string kind;         // augur's kind name ("PersonaDied")
  std::string subject;      // "player", "persona:<id>" or "card:<index>/<variant>", as the store's rows; empty: none
  std::string object;       // as `subject`
  std::uint32_t place = 0;  // the event's PlaceName row; 0 when none was read
  // A boss fight begun or ended (BossFightStarted, BossFightEnded): the name id each boss bar shows (augur's BossRef),
  // up to three in the bars' order, a bar whose name was not read left out; empty for every other kind.
  std::vector<std::int32_t> bosses;
  std::string outcome;      // a fight ended: augur's word, "Victory", "Death" or "Left"; empty otherwise

  friend bool operator==(const SituationEvent&, const SituationEvent&) = default;
};
struct TurnSituation {
  std::uint32_t place = 0;               // where the two stand: the PlaceName row; 0 when none was read
  std::string region;                    // its region key; empty when none was read
  std::vector<std::string> nearby;       // the persona ids of the named ones near, nearest first, the speaker left out
  std::optional<SituationEvent> prompt;  // the event that prompted the line: none for a spoken turn and v1's own lines
  std::vector<SituationEvent> recent;    // what the speaker perceived lately, newest first

  friend bool operator==(const TurnSituation&, const TurnSituation&) = default;
};

// The talk a turn's selection reads (MEM §5.4). Nothing here opens a unit: a word of the Tarnished's only chooses
// among what is open already.
struct TurnTalk {
  std::span<const std::string> player;      // the Tarnished's lines, oldest first, the last the one just sent; the
                                            // newest three are read
  std::string_view npc_last;                // the NPC's own last line
  std::span<const std::string> shown_last;  // the ids of the last turn's lines
  std::span<const std::string> offered;     // known items block 5b does not show (Grounding::offered)
  std::string_view cued;                    // the item whose own line the cue shows: never offered beside it
  std::size_t topic_slots = kTopicLinesMax; // one fewer when the cue's own line takes the first (MEM §12.13): what
                                            // it lacks of kTopicLinesMax comes off the turn's room
  std::span<const std::string> since;       // the affairs newly learned (since_items): the pick scores what is about
                                            // them
  const TurnSituation* situation = nullptr;  // proposal 0010: where the two stand, who is near, what happened
  std::size_t lines = kKnowledgeLinesDefault;  // the setting `knowledge.lines`: all of the turn's lines, standing within
  std::span<const std::string> leave;  // the Tarnished's own name and those in hearing: never read as another name
  bool of_ground = false;  // the line is about the land they stand in, though nobody asked: a remark on a new one (B100)
};

// knowledge/aliases.toml (MEM §5.4): words of the Tarnished's that stand for a topic word. For matching only, never
// rendered.
struct TopicAlias {
  std::vector<std::string> says;  // the words or phrases that stand for it; "any gossip.": where a sentence ends in it
  std::string topic;
  std::size_t line = 0;           // its table's line in the file, for the lint (KN11)
  // Both split by topic_words once, when the file is loaded, since every turn matches them: `says_words` holds one
  // entry per `says`. An alias built by hand leaves them empty and is split at each match.
  std::vector<std::string> topic_words{};
  std::vector<std::vector<std::string>> says_words{};
};

// The same file's `[[land]]` (B246): what tells of a land by its look, "in the snow". `here` names the other lands in
// which the phrase means the land at hand.
struct ToldLand {
  std::vector<std::vector<std::string>> says;  // split by topic_words when the file is loaded
  std::vector<std::string> regions;
  std::vector<std::string> here;
};

// The `[[both]]` of knowledge/words.toml (Lore's B254): a topic that two words tell of together, in any order. One of
// `says` and one of `with` stand near each other, and none of `unless` stands in the line. Split by topic_words when
// it is loaded.
struct BothWords {
  std::vector<std::vector<std::string>> says;
  std::vector<std::vector<std::string>> with;
  std::vector<std::vector<std::string>> unless;
  std::vector<std::string> topic;
};
inline constexpr std::string_view kAliasesPath = "knowledge/aliases.toml";
inline constexpr std::string_view kWordsPath = "knowledge/words.toml";  // everyday words, read as they stand (B200)
inline constexpr std::string_view kPublicLexiconPath = "lexicon/public.toml";

// A profile with no stage track (a character, NPC §4.5): what Knowledge needs of it until the pack reads the index.
struct KnowledgeSubject {
  std::string id;
  std::string at;                 // its region, when it has one
  std::vector<std::string> home;  // as a persona's awareness.home
};

class Knowledge {
 public:
  Knowledge() = default;  // knows nothing: no catalogue, no world, no persona

  // Reads the pack's world files (absent ones are empty) and compiles every predicate: the world stages', the tracks',
  // each persona's stages' and ties'. Checks the catalogue's and the world's schemas, ids unique across world stages,
  // tracks and personas, the region keys, the personas' `at`, `home`, `knows` and tie items, and each row's
  // `flag_block` against the catalogue's block. Any error refuses (at most 64, then a count).
  // With them, the knowledge files (units.hpp): the lore library and each NPC's own file, read strictly. An NPC's file
  // is a persona's of the pack or one of `characters` (a profile with no stage track: the pack has no index of them
  // yet, so the caller names them).
  [[nodiscard]] static proto::Expected<Knowledge, std::vector<ContentError>> build(
      const ContentPack& pack, std::span<const KnowledgeSubject> characters = {});

  [[nodiscard]] const Catalogue& catalogue() const noexcept { return catalogue_; }
  [[nodiscard]] std::span<const Region> regions() const noexcept { return regions_; }
  // The region a map block belongs to (regions.toml's `maps`); empty for a map none names, which is every map of the
  // open world: one of those holds parts of several regions.
  [[nodiscard]] std::string_view region_at(proto::BlockId block) const noexcept;
  // The region of an area number, the nearest site of grace's (regions.toml's `areas`); empty for one none names.
  [[nodiscard]] std::string_view region_of_area(std::uint32_t area) const noexcept;
  [[nodiscard]] std::span<const WorldStage> stages() const noexcept { return stages_; }
  [[nodiscard]] std::span<const Track> tracks() const noexcept { return tracks_; }
  [[nodiscard]] std::size_t personas() const noexcept { return personas_.size(); }
  [[nodiscard]] const KnowledgeFiles& knowledge_files() const noexcept { return files_; }
  // What the build accepted and says so, in fixed words (file, line, key). What an author can fix is an error
  // instead; what the player can change never refuses a load:
  // - a tie to the track of a persona the player has turned off is inert while it is off (`unheld` false): the core
  //   adds it to its content warnings, and `lint --knowledge` reports it (KN1);
  // - a knowledge file for an NPC the content's index does not hold is left unread, as its persona file is, and an
  //   entry's `about` naming none excludes no one (`unheld` true): an index laid over the shipped one does this, and
  //   so does a slip in an id, so `lint --knowledge` warns (KN1) and the core says nothing.
  struct Note {
    ContentError at;
    bool unheld = false;
  };
  [[nodiscard]] const std::vector<Note>& notes() const noexcept { return notes_; }
  // An NPC's own lines for news items, whichever file gives them (a persona file's tie, a `news` segment by tie or by
  // own): (item, line) pairs, the ties' first. For what shows an item in a prompt (the eval's probes).
  [[nodiscard]] std::vector<std::pair<std::string, std::string>> news_lines(std::size_t subject) const;
  // The NPCs knowledge is read for: the personas, by the pack's index, then the characters. known(), known_lines() and
  // criteria() take a subject; a character has no stage track, hears everything and stands where it was named.
  [[nodiscard]] std::size_t subjects() const noexcept { return personas_.size() + characters_.size(); }
  [[nodiscard]] std::optional<std::size_t> subject(std::string_view id) const noexcept;
  [[nodiscard]] std::string_view subject_id(std::size_t subject) const noexcept;  // empty past the last
  // The land's own view, for criteria() alone: a reader that has every piece of news that holds, as fact. The lints
  // read the library through it, since the library knows no NPC.
  static constexpr std::size_t kLand = static_cast<std::size_t>(-1);
  // What one criterion reads, through stage(), world() and knows(): its flags (indices of the catalogue's), and the
  // world stages it names itself.
  [[nodiscard]] std::vector<std::size_t> flags_read(const Criteria& c, std::size_t i) const;
  [[nodiscard]] std::vector<std::size_t> stages_read(const Criteria& c, std::size_t i) const;
  // The flags one criterion names itself in flag(), under `!` or not, and none that a world stage, a region's gate or
  // another stage reads for it (KN7's walk by stage, WHY§1242).
  [[nodiscard]] std::vector<std::size_t> flags_named(const Criteria& c, std::size_t i) const;
  // Of those, the ones under an odd number of `!`: holding such a flag can close what its absence leaves open.
  [[nodiscard]] std::vector<std::size_t> flags_negated(const Criteria& c, std::size_t i) const;
  // A persona's stages in file order, each with the flags its own `when` names as flags_named() takes them; empty for a
  // character, which has no stage track.
  struct StageFlags {
    std::string id;
    std::vector<std::size_t> flags;  // catalogue flags, sorted
    std::size_t when = 0;            // its `when`, as a Criteria's program
  };
  [[nodiscard]] std::vector<StageFlags> stage_flags(std::size_t subject) const;
  // Whether one criterion reads region() itself (O198: the library's place entries may, for their own region).
  [[nodiscard]] bool reads_region(const Criteria& c, std::size_t i) const;
  // What one criterion asks for certain, whatever else holds (O207's floors): the most Great Runes, the flags that
  // must be set, whether a place reached (reached(), which asks its region's gate) and whether an event seen (a
  // flag but the runes', a boss, a stage, a world stage's news). An `||` keeps what both sides ask; a `!` asks nothing.
  struct Asks {
    std::uint32_t runes = 0;
    std::vector<std::size_t> flags;  // catalogue flags, sorted
    bool place = false;
    bool event = false;
  };
  [[nodiscard]] Asks asks(const Criteria& c, std::size_t i) const;
  // The steps with no number that keep these criteria shut for good, where they could hold if those steps read "not
  // yet" (KN16): nothing reads such a flag, so it is Unknown and never False. `not_yet`: a `!` asks it of them, as
  // `!passed('step')`, though a fixture state may say it holds. `named`: from a spoiler of 2 on every flag of a
  // criterion must be read (MEM §7.4), also on a branch it does not need, and so must those of the stage its during()
  // or since() stands on. Both empty where a criterion can hold as things stand, and where none could even then: such
  // a line waits for its own step (KN6), or for its stage, which is a finding of its own. `spoiler`: the highest on the
  // unit's chain. Each term is taken by itself: what two of them can never be together is not seen.
  struct Shut {
    std::vector<std::size_t> not_yet, named;  // catalogue flags, sorted
    [[nodiscard]] bool empty() const noexcept { return not_yet.empty() && named.empty(); }
  };
  [[nodiscard]] Shut shut_for_good(const Criteria& c, std::uint8_t spoiler, std::size_t subject = kLand) const;
  // The regions one criterion names in reached() whose gate knowledge/floors.toml does not set yet (O207).
  [[nodiscard]] std::vector<std::string> ungated(const Criteria& c, std::size_t i) const;

  // A flag state with no frame: every alias Unknown.
  [[nodiscard]] FlagState unread() const;
  // A fixture state (MEM §7.8; tests/fixtures/flagstates/): `[flags]` aliases set true, `[blocks]` offsets set and
  // cleared in a catalogue block (a block the catalogue lacks is a persona of a later version, and is left), `[tracks]`
  // steps whose `when`'s aliases are set; every alias verified and valid, an alias not listed false, or Unknown where the
  // catalogue has no number for it, as in the game: a state says true or false of such a step by naming it. An alias the
  // catalogue lacks is an error. `reached` lists the regions stood in this journey (O207), `region` among them;
  // `passed` the steps seen earlier in it whose flags are taken back (a flag set now has passed too);
  // `unproved` the further aliases that read Unknown, whatever the state says of them.
  [[nodiscard]] proto::Expected<FlagState, std::string> fixture(std::string_view toml) const;
  // The watch list for a realm (WatchList), and the flag state a FlagFrame gives against it: an alias not watched is
  // Unknown; a frame of another version leaves nothing read. `region` is where the Tarnished stands, the snapshot's
  // region key (O198): kept only when it names a region of regions.toml, else region() reads Unknown. `reached` are
  // the regions the Tarnished has stood in this journey (O207's latch), `region` among them; a key regions.toml lacks
  // is left out, and passed_key()'s of a step seen set earlier. `near_grace`: that region is the nearest site of
  // grace's, so its neighbours come with it.
  // The steps a state shows as set now, each as the key the playthrough's latch keeps it by: its number, not its alias,
  // so that a number mended later starts afresh.
  [[nodiscard]] std::vector<std::string> steps_set(const FlagState& fs) const;
  // For the watch over the steps' numbers (step_watch.hpp): flags/bodies.toml's rows; whether a number is set, nothing
  // where no row of the catalogue has it or its flag can't be read; and the other steps of the same character that are
  // set, by their numbers.
  [[nodiscard]] const std::vector<StepBodies>& step_bodies() const noexcept { return step_bodies_; }
  [[nodiscard]] std::optional<bool> number_set(std::uint32_t number, const FlagState& fs) const;
  [[nodiscard]] std::vector<std::uint32_t> steps_beside(std::uint32_t number, const FlagState& fs) const;
  [[nodiscard]] WatchList watch(Realm realm, std::uint32_t version) const;
  [[nodiscard]] FlagState from_frame(const WatchList& watch, const proto::FlagFrame& frame, Realm realm,
                                     std::uint8_t journey, std::string_view region = {},
                                     std::span<const std::string> reached = {}, bool near_grace = false) const;

  [[nodiscard]] WorldView derive(const FlagState& fs) const;
  // The turns of the land somebody without a story of their own may hear of (WorldStage; not one told through a tie
  // alone), in the file's order, each with its short words and whether it holds: a page offers those that do, and no
  // other is to be named to the player (SP1).
  struct LandTurn {
    std::string id;
    std::string words;  // WorldStage::short_text: "the fall of the red general"
    bool holds = false;
    friend bool operator==(const LandTurn&, const LandTurn&) = default;
  };
  [[nodiscard]] std::vector<LandTurn> land_turns(const FlagState& fs) const;
  [[nodiscard]] std::size_t active_stage(std::size_t persona, const FlagState& fs) const;
  [[nodiscard]] std::vector<Known> known(std::size_t persona, const FlagState& fs, const WorldView& view,
                                         std::span<const Seen> seen = {}) const;
  [[nodiscard]] std::vector<KnownLine> known_lines(std::size_t persona, const FlagState& fs, const WorldView& view,
                                                   std::span<const Seen> seen = {}) const;
  [[nodiscard]] Grounding ground(std::size_t persona, const FlagState& fs, const WorldView& view,
                                 std::span<const Seen> seen = {}) const;
  [[nodiscard]] KnowledgeView view(const FlagState& fs) const;

  // History › World's facts (world_news.hpp): the world stages that hold, the highest rank first, without those that
  // another one holding supersedes; and what each of `people` knows of any that hold, `seen` giving what they were
  // told before, without what another item they know supersedes. A person the content has no profile for is left out.
  [[nodiscard]] proto::WorldNews world_news(const FlagState& fs, const WorldView& view,
                                            std::span<const std::string> people,
                                            const std::function<std::vector<Seen>(std::string_view)>& seen) const;

  // The encyclopedia (proposal 0015 §3, §4; O234). A text of the book is one the page may show: a library part's text or
  // each of its versions, a profile's public summary, or a record's own note. It is locked at spoiler level 2 or more, or when its chain names an
  // event of the story (a flag, a boss, a world stage); every other text is open from the start, whatever else it asks.
  struct BookText {
    std::string id;           // "<entry>", "<entry>#<part>", "<record>@<who>" or "<record>#<note>"; "~<n>", a version
    std::size_t record = 0;   // in KnowledgeFiles::records
    std::size_t unit = 0;     // the texts of one part, one profile or one note: of them one is true at a time
    std::size_t entry = kNoPart, part = 0, version = 0;  // the library's; kNoPart: the record's profile or note `version`
    bool profile = false;
    bool locked = false;
    bool told = false;        // its whole audience is rumour or belief
    bool by_event = false;    // locked, and an event is among what opens it; else a place alone does
    bool opener = true;       // locked, and something can open it: false is KN15's
  };
  [[nodiscard]] std::span<const BookText> book_texts() const noexcept { return book_texts_; }
  // The locked texts that hold on the journey `fs` reads, by id, in the book's order. A sign counts as everywhere
  // (O209), and a place counts once the Tarnished has stood in it: the Great Runes and the gate that a character's
  // knowledge of it also asks for are left out, since the reader has seen the place. The runes neither open a text nor
  // hold it back, wherever they stand: a line that waits for an event or for two runes waits for the event. Kept with
  // the playthrough (PutBook), so that a journey reads as it stood.
  [[nodiscard]] std::vector<std::string> book_open(const FlagState& fs, const WorldView& view) const;
  // The book with those open: of a part's texts, the last that is open. With `whole`, the player's switch, every
  // record, and the lines still to come in `later`.
  [[nodiscard]] proto::Book book(std::span<const std::string> open, bool whole) const;

  // One level's criteria (a `when` of the knowledge files, compiled by build) for a subject at a state, at the
  // unit's effective spoiler: the highest along its chain.
  [[nodiscard]] CriteriaView criteria(const Criteria& c, std::size_t subject, const FlagState& fs, const WorldView& view,
                                      std::uint8_t spoiler, std::span<const Seen> seen = {},
                                      const Recall& recall = {}) const;
  // Criterion `i` of `c` holds whatever the playthrough: it is `true`, or reads memory terms alone (0008 §3 rule 2:
  // read in the unit's favour). KN5's chain rule counts such a criterion as no criterion.
  [[nodiscard]] bool unconditional(const Criteria& c, std::size_t i) const;

  // The units open for a subject at a state, in its file's order: each segment's own text and parts, then what it
  // links. A unit is open when every level of its chain holds (the segment's criteria, its part's, the entry's, the
  // entry's part's and the version's), each at the unit's effective spoiler; of a part's versions the last in file
  // order that holds is given (O172), and with none the part is silent; a stand-in (`over`) hides the library unit it
  // stands for while its own text is open (O180). Nothing here filters a reply: what is not open is not in the prompt.
  // `recall` is what the NPC remembers of the Tarnished, for the memory terms of its own segments (proposal 0008).
  // `which` SelfAndAlways links only for the `self` segments and the `always` known ones, for KN7's walk by stage
  // (WHY§1242), which counts no other: the other segments' own texts are given still, their links not.
  enum class Units : std::uint8_t { All, SelfAndAlways };
  [[nodiscard]] std::vector<OpenUnit> open_units(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                 std::span<const Seen> seen = {}, const Recall& recall = {},
                                                 Units which = Units::All) const;
  // Whom the subject knows by name at a state, and that name: what its open library units call those they are about
  // (KnPart::called), the last in its file's order where two name one. What the Tarnished told it counts for nothing.
  [[nodiscard]] std::vector<Call> names_known(std::size_t subject, const FlagState& fs, const WorldView& view) const;

  // Block 7's knowledge lines for a turn (MEM §5.4, §5.5; proposal 0010 §2.2): at most four `always` units, by
  // priority and then the file's order; then the pick, among the open `topic` units and the offered items that have
  // topics and a line, until the turn holds `talk.lines`. A unit is chosen when the talk touches its topics
  // (kPickNewest for a term in the Tarnished's newest line, kPickOlder in the two before it or in the NPC's last), or
  // when what it is about (its subjects) meets the situation for kPickFloor: the event that prompted the line, an
  // affair newly learned, an event lately perceived, a named one near, the region; a unit beside one the moment is
  // about (kPickStrong by the talk, the prompting event and what was newly learned) takes kPickRelated. The speaker
  // itself and the Tarnished are no one's subject here. Ordered by the sum (a line shown last turn a point more), then the NPC's own text before the library's and
  // the land's, then priority (an item's rank), then id. An offer is chosen by the talk alone. Deterministic: the
  // same inputs give the same lines.
  [[nodiscard]] std::vector<KnowledgeLine> knowledge_lines(std::size_t subject, const FlagState& fs,
                                                           const WorldView& view, const TurnTalk& talk,
                                                           std::span<const Seen> seen = {},
                                                           const Recall& recall = {}) const;
  // What the newest line asks for by name and the speaker holds nothing of, or not yet all of (TurnAsked). A record
  // about the speaker itself is left out, and one is held when any open unit is of its entries, stands in for one, or
  // has a topic that is the title or part of it. `picked`: the turn's lines, where a place told by where it stands
  // ("the castle in the marsh") counts as well: it is unknown when nothing that the newest line brought may tell of it.
  // A record's title as a sentence takes it, a leading "The" in lower case; empty for an id that is no record's.
  [[nodiscard]] std::string record_title(std::string_view id) const;
  [[nodiscard]] TurnAsked turn_asked(std::size_t subject, const FlagState& fs, const WorldView& view,
                                     std::string_view newest, std::span<const Seen> seen = {},
                                     const Recall& recall = {}, std::span<const std::string> leave = {},
                                     std::span<const SaidBefore> before = {},
                                     const std::vector<KnowledgeLine>* picked = nullptr) const;
  // A turn's subject keys (proposal 0010 §2.3; O202's memory half, MEM §2.3 `keys`), from the talk and the situation
  // the pick reads: the situation's keys in the pick's order (the event that prompted the line, what was lately
  // perceived, those near, the region, the affairs newly learned), then what each open line the talk touches is about
  // (its subjects, its entry's id first), then the affair of each offered item the talk touches. Each key once; the
  // speaker and the Tarnished are no key. Nothing of the talk's text is in them, and no id of the game's. `spoken`
  // takes those among them that the talk itself is about: the event that prompted the line and what the line raises by
  // itself, the lines the talk touches and the items. Who stands by, the place and what happened lately are no subject.
  [[nodiscard]] std::vector<std::string> turn_keys(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                   const TurnTalk& talk, std::span<const Seen> seen = {},
                                                   const Recall& recall = {},
                                                   std::vector<std::string>* spoken = nullptr) const;
  // A stored event's keys, by the same tables: the profiles in it (`subject` and `object` as the store's rows,
  // "persona:<id>"; `self`, whose memory it is, left out), its region, and the boss each bar's name id names.
  [[nodiscard]] std::vector<std::string> event_keys(std::string_view self, std::string_view subject,
                                                    std::string_view object, std::string_view region,
                                                    std::span<const std::int32_t> bars) const;
  // The keys of a line a prompt showed, by its ref as `shown_context` holds it: "u:<unit>", what the unit is about (a
  // library unit's subjects; an own text that stands in for library units, theirs); "i:<item>", the item's affair
  // ("w:<id>" as it stands, a track's step as its track). Empty for anything else.
  [[nodiscard]] std::vector<std::string> context_keys(std::string_view npc, std::string_view ref) const;
  // knowledge/bosses.toml: the boss of the catalogue a boss bar's name id names, without `boss.`; empty when no row
  // holds the id.
  [[nodiscard]] std::string_view boss_of(std::int32_t name_id) const noexcept;
  // knowledge/foes.toml (O216; S14.3.f): the great foe of a fight, by its bars' name ids, each matched by the entry's
  // own ids or by the boss bosses.toml gives it. Where entries share an id, the one whose region is the fight's, else
  // the first that names no region. Null when none matches: the fight's foe goes on the second chain.
  [[nodiscard]] const KnowledgeFiles::Foe* foe_of(std::span<const std::int32_t> bars,
                                                  std::string_view region) const noexcept;
  // Block 3's later truths (0006 §5): the texts of the open `self` units, in the file's order, while they stay within
  // kSelfWordsMax words together.
  [[nodiscard]] std::vector<std::string> self_lines(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                    std::span<const Seen> seen = {}, const Recall& recall = {}) const;
  // A unit's text by its id and version, as `shown_context` records them, for the memory job's C line; empty when the
  // content no longer holds it.
  [[nodiscard]] std::string unit_text(std::string_view npc, std::string_view id, int version) const;
  [[nodiscard]] std::span<const TopicAlias> aliases() const noexcept { return aliases_; }
  // aliases.toml's `here`: the phrases that ask of the place itself, each split by topic_words.
  [[nodiscard]] std::span<const std::vector<std::string>> here() const noexcept { return here_; }
  // Its `kin`, the same way: the phrases that ask after the speaker's own people.
  [[nodiscard]] std::span<const std::vector<std::string>> kin() const noexcept { return kin_; }
  // Its `described`: the most library lines a turn takes by a question's own words where no topic word finds them (a
  // thing described and not named); 0, or no such key, takes none.
  [[nodiscard]] std::size_t described() const noexcept { return described_; }
  // The names of knowledge/aliases.toml and the words that are none (spelling.hpp), for a line typed in a hurry.
  [[nodiscard]] const NameSpelling& spelling() const noexcept { return spelling_; }
  [[nodiscard]] const WordsHeld& words_held() const noexcept { return held_; }
  // A line said to `subject`, without what is only said to them (address.hpp): "Kalé, what do you sell, friend?".
  [[nodiscard]] std::string said_to(std::size_t subject, std::string_view line) const;
  // `leave`: the words that are never read as another, those of the names of everybody near and of the player.
  [[nodiscard]] LineRead line_read(std::string_view line, std::span<const std::string> leave = {}) const;
  // lexicon/public.toml's words (MEM §7.2): the proper nouns any authored text may use.
  [[nodiscard]] std::span<const std::string> public_lexicon() const noexcept { return public_lexicon_; }
  // The pack's personas' names (each display_name_fallback, in the pack's order; O196): KN8 knows their words as it
  // knows the public lexicon's, so a line may name a persona without the name entering lexicon/public.toml.
  [[nodiscard]] std::span<const std::string> persona_names() const noexcept { return persona_names_; }
  // An item's topics: a world stage's; a track step has none.
  [[nodiscard]] std::span<const std::string> topics_of(std::string_view item) const;

  // An item's `short`, its boss (`slew:<boss>` links) and regions; empty when it names nothing.
  [[nodiscard]] std::string short_of(std::string_view item) const;
  // MEM §12.6: the items known now and absent from world_seen, in block 5b's selection order (own affairs, then tied,
  // then rank, then id); none unless a meeting of this journey recorded `known`.
  [[nodiscard]] std::vector<std::string> since_items(std::size_t persona, const FlagState& fs, const WorldView& view,
                                                     const NewsRecord& news) const;
  // The since-line, at most 55 tokens: at most two shorts, "and other news besides" when there are more; empty for
  // none.
  [[nodiscard]] std::string since_line(std::size_t persona, const FlagState& fs, const WorldView& view,
                                       const NewsRecord& news) const;
  // MEM §12.13's cue: own stake, the Tarnished's part (not for a close persona), local talk (eager alone, within 6 h of
  // play of the meeting that recorded `known`, Near only); an item cued within the cooldown is skipped. None at a first
  // meeting or without a frame.
  [[nodiscard]] std::optional<Cue> cue(std::size_t persona, const FlagState& fs, const WorldView& view,
                                       const NewsRecord& news) const;

  // A predicate's value over a flag state and the view (for tests and the debug view); an expression that does not
  // compile against this content is Unknown.
  [[nodiscard]] Tri eval(std::string_view expr, const FlagState& fs, const WorldView& view) const;

 private:
  // Marks as passed the steps a later one proves (CatalogueFlag::proved_by).
  void prove_steps(FlagState& fs) const;
  // Reads the steps made of other flags (CatalogueFlag::when_set) from those, before prove_steps. Where one of
  // `when_clear` is set as well, the step came first or never: never when another made step, which this one's flags
  // rule out, has been seen; else Unknown, as nobody saw the order.
  void make_steps(FlagState& fs) const;
  friend struct KnowledgeBuilder;
  friend struct KnowledgeUnits;
  void list_book();  // build's last step: book_texts_
  [[nodiscard]] const KnowledgePersona* subject_at(std::size_t subject) const noexcept;
  [[nodiscard]] std::optional<std::size_t> step_of(std::string_view track, std::string_view step) const;
  // The pick (knowledge_lines), and with `keys` and `spoken` the turn's keys beside it (turn_keys).
  [[nodiscard]] std::vector<KnowledgeLine> pick_turn(std::size_t subject, const FlagState& fs, const WorldView& view,
                                                     const TurnTalk& talk, std::span<const Seen> seen,
                                                     const Recall& recall, std::vector<std::string>* keys,
                                                     std::vector<std::string>* spoken) const;

  Catalogue catalogue_;
  std::vector<StepBodies> step_bodies_;
  std::vector<Region> regions_;
  std::vector<RegionMap> region_maps_;
  std::vector<RegionArea> region_areas_;
  std::vector<WorldStage> stages_;
  std::vector<Track> tracks_;
  std::vector<std::vector<KnowledgeOp>> programs_;           // compiled predicates, by id
  std::vector<std::size_t> stage_when_;             // per world stage: its program
  std::vector<std::vector<std::size_t>> step_when_;  // per track, per step
  std::vector<KnowledgePersona> personas_;
  std::vector<KnowledgePersona> characters_;  // profiles with no stage track: one stage of the caller's naming
  KnowledgeFiles files_;
  std::vector<Note> notes_;
  std::vector<TopicAlias> aliases_;
  std::vector<std::vector<std::string>> here_;
  std::vector<std::vector<std::string>> here_words_;  // bare words that ask of the place too (B100), and what says
  std::vector<std::vector<std::string>> here_not_;    // that they don't
  std::vector<std::vector<std::string>> self_words_;  // what asks after the speaker's own person (B106), and what is
  std::vector<std::vector<std::string>> self_not_;    // set aside first, since it means something else
  std::vector<std::vector<std::string>> kin_;
  std::vector<std::vector<std::string>> back_;
  std::vector<std::vector<std::string>> whole_;       // kinds of place whose names are read whole (B155)
  std::vector<std::vector<std::string>> every_land_;  // what stands in every land ("gate"), which
  std::vector<std::string> every_land_but_;           // finds no place of another alone; not so in these (B220)
  std::vector<std::vector<std::string>> idioms_;      // manners of speaking, whose words find nothing (B222)
  std::vector<std::vector<std::string>> own_life_;    // a sentence of the Tarnished's own life: only names count (B225)
  std::vector<std::vector<std::string>> own_thing_;   // after these the next two words are of their own life (B225)
  std::vector<std::vector<std::string>> whole_names_;  // names read whole, whoever is asked (B228)
  std::vector<ToldLand> told_lands_;                   // lands told by their look: "the village in the snow" (B246)
  std::size_t described_ = 0;
  // For `described`, built at load: the library's texts by word, each word by its stems, and each text's unit. A text is
  // one version of a part, its `inside` apart; they stand by entry, part and version.
  struct LibraryText {
    std::size_t unit = 0;
    int version = -1;
    bool inside = false;
  };
  std::vector<LibraryText> texts_;
  // Sorted lists and no maps: Windows' library moves a map with an allocation, and an Expected's value may not throw.
  std::vector<std::pair<std::string, std::vector<std::size_t>>> texts_with_;  // by stem: into texts_, ascending
  std::vector<std::pair<std::string, std::size_t>> text_of_;                   // by unit id: its first text
  // The looks (Lore's B142) by stem: the units, as LibraryText counts them, ascending. Apart from the texts' own words, so
  // that no word of theirs weighs less for being somebody's look as well.
  std::vector<std::pair<std::string, std::vector<std::size_t>>> looks_with_;
  // The people the library tells of, for a question that asks for one by what was seen of them (Lore's B251).
  struct Person {
    std::string id;    // its entries' `about`, or the one entry's id
    bool he = false;   // what their lines call them; both or neither where that leaves it open
    bool she = false;
  };
  struct TellsOf {
    std::size_t person = 0;
    bool look = false;  // one of their looks, and not merely a word of their lines or of what these are searched by
  };
  std::vector<Person> people_;
  std::vector<std::size_t> person_of_;                                      // by unit; kNoPart where it is no person's
  std::vector<std::pair<std::string, std::vector<TellsOf>>> people_with_;  // by stem: each person once, ascending
  std::vector<BothWords> both_;  // topics that two words tell of together (B254)
  void index_texts();
  NameSpelling spelling_;
  void index_names();  // the words that are no misspelled name: what the library writes small, and every search word
  WordsHeld held_;
  WordSlips slips_;  // the library's search words, for one typed with a slip (B200)
  void index_words(const ContentPack& pack);  // every word any text of the content holds (name_asked.hpp)
  std::vector<std::string> public_lexicon_;
  std::vector<std::string> persona_names_;
  std::vector<BookText> book_texts_;  // by record, by its entries' order, then its notes
  std::vector<std::vector<std::string>> book_names_;  // by record: its title's words, as the look-up asks for them
  std::vector<std::size_t> book_of_;                  // by library entry: its record; kNoPart when it stands in none
};

// MEM §5.4's matching, for the selection and its tests: a text's words (accents folded, lower case, punctuation as
// spaces, a possessive's ending dropped), and whether `term` (a topic word, or several as one phrase) stands in them,
// a plural `s` or `es` on either side aside, directly or through an alias.
[[nodiscard]] std::vector<std::string> topic_words(std::string_view text);
[[nodiscard]] bool topic_in(std::string_view term, std::span<const std::string> words,
                            std::span<const TopicAlias> aliases = {});
// The same, for a term already split by topic_words.
[[nodiscard]] bool topic_words_in(std::span<const std::string> term, std::span<const std::string> words,
                                  std::span<const TopicAlias> aliases = {});
// Whether two words or phrases are one to that matching (`mage` and `mages` are): KN11 reads the aliases by it.
[[nodiscard]] bool same_topic(std::string_view a, std::string_view b);

// The "you, now" line of block 9 (NPC §7.3; O35): the words after "You, now:", or empty when the persona is unhurt,
// not fighting and not afflicted, so a calm prompt pays nothing. The wounds from its HP by DESIGN §5.5's bands (at 75,
// 50 and 25 per cent: "unhurt", "bloodied", "badly hurt", "barely standing"), "in the thick of a fight" when it fights
// or was struck in the last 8 s, and its statuses' words, which wait for S8. With `self_awareness` off, nothing.
[[nodiscard]] std::string you_now(const proto::Meter& hp, bool fighting, bool self_awareness);

}  // namespace en::core
