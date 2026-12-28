#pragma once
// The journal and block 8 (MEM §2.3, §2.4, §4; v0.3 commit 11). A journal version is the store's row (en-proto's
// JournalVersion), its keepsakes the core's JSON; `journal_of` reads it, `keepsakes_json` writes it. What a dialogue
// prompt shows of the Tarnished comes from the persona's bundle (the journal, the facts, the previous conversation's
// tail; MEM §4.1), composed here into block 8's parts in MEM §4.3's order and words, within its 450 tokens (§4.4).
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/proto/store.hpp"

namespace en::core {

// MEM §2.3's closed lists for the fields the model picks: the feeling a keepsake left, and at most two tags.
inline constexpr std::array<std::string_view, 10> kKeepsakeEmotions = {
    "calm", "glad", "grateful", "hopeful", "curious", "wary", "afraid", "angry", "hurt", "sad"};
inline constexpr std::array<std::string_view, 10> kKeepsakeTags = {
    "name", "boast", "plan", "kindness", "insult", "threat", "harm", "help", "trade", "loss"};
// What a memory is about in the model's words (Keepsake::subjects): so many, and so long each, in bytes.
inline constexpr std::size_t kSubjectsMax = 5, kSubjectBytes = 40;
inline constexpr std::size_t kKeepsakeTagsMax = 2;
// The kinds code sets from the cited evidence (MEM §2.3 `type`), the strongest last: death over fight over deed.
inline constexpr std::array<std::string_view, 4> kKeepsakeTypes = {"talk", "deed", "fight", "death"};

// What a journal keeps of the other NPCs (MEM §2.3), beside its 8 keepsakes: at most 6, and 2 of any one of them.
inline constexpr std::size_t kOthersMax = 6;
inline constexpr std::size_t kOthersEach = 2;

// A talk between two NPCs (MEM §3.1): its next line comes within this much play of the last. One of two lines or more,
// each of the two heard, makes a memory job for both.
inline constexpr proto::Pt kExchangeGapMs = 30000;
// What an NPC only witnessed makes one too (MEM §3.1): this many of the Tarnished's lines to another, overheard in one
// conversation, or a sight of the kinds `starts_job` names.
inline constexpr int kOverheardLines = 2;
// Jobs of either kind, which no talk of the Tarnished's with the NPC made: at most one an NPC in this much play.
inline constexpr proto::Pt kSideJobEveryMs = 600000;

struct Keepsake {
  // MEM §2.5: the Tarnished's word; what the keeper saw or did; another NPC's word, to the keeper or in its hearing.
  enum class Basis : std::uint8_t { Said, Seen, Heard };
  std::string id;  // "k1", "k2", ... per journey and persona, never reused
  std::string text;
  Basis basis = Basis::Said;
  double weight = 0.5;                   // 0..1 in steps of 0.05
  std::string about = "tarnished";       // tarnished | self | world | npc:<id>
  std::optional<std::string> check_key;  // MEM §2.5; Said only
  // What it cites, by ids that hold across jobs (MEM §2.3): "e:<event id>" for a talk line or a note, "u:<unit>" or
  // "i:<item>" for a knowledge line or a news item shown, "c:<conversation id>" for a line shown just now. A journal
  // written before 2026-12-05 holds the job's own "L1", "N2", "C3", which named lines of that job only.
  std::vector<std::string> refs;
  // The model's, from the closed lists above (MEM §2.3); empty in a journal written before they were asked.
  std::string emotion;
  std::vector<std::string> tags;
  // What it is about, in two to five short phrases of the model's own words (O283): beside its text, what it is found
  // again by. Empty in a memory written before they were asked.
  std::vector<std::string> subjects;
  // Code's, from the evidence its refs cite (MEM §2.3; O202): its kind, who the cited events involve (as the store's
  // rows write them, its keeper and `mute` left out), where the newest of them happened, and the subject keys of the
  // cited lines. Never chosen by the model. A rewritten keepsake keeps what it had and adds what it cites now.
  std::string type = "talk";
  std::vector<std::string> actors;
  std::optional<std::int64_t> place;
  std::vector<std::string> keys;
  proto::Pt since_pt = 0, updated_pt = 0;
  friend bool operator==(const Keepsake&, const Keepsake&) = default;
};
[[nodiscard]] const char* to_string(Keepsake::Basis b) noexcept;  // "said", "seen", "heard"
// The profile id of a stored actor ("persona:<id>"); empty for the Tarnished, a card and a mute.
[[nodiscard]] std::string_view persona_of(std::string_view actor) noexcept;
// The profile id of the NPC a keepsake is about ("npc:<id>"); empty for the Tarnished, the keeper and the world.
[[nodiscard]] std::string_view about_npc(const Keepsake& k) noexcept;

struct Journal {
  std::uint32_t version = 0;
  std::string summary;
  std::vector<Keepsake> keepsakes;
  std::int8_t disposition = 0;  // −2..+2
  std::optional<std::string> told_name;
  bool told_name_verified = false;
  bool told_name_heard = false;  // heard, not told to the persona itself (overheard: DESIGN §8.8)
  // What the last talk left it feeling, and why, in its own words (MEM §2.4); empty when nothing.
  std::string feeling;
  proto::Pt as_of_pt = 0;
  proto::EventId upto_event = 0;
  std::uint32_t next_keepsake = 1;  // a new one's number: never one that was given before, though its memory has gone
  friend bool operator==(const Journal&, const Journal&) = default;
};

// A stored version as the core reads it; a keepsakes text that is not the core's JSON gives none.
[[nodiscard]] std::optional<Journal> journal_of(const proto::JournalVersion& v);
[[nodiscard]] std::string keepsakes_json(const std::vector<Keepsake>& keepsakes);
// MEM §2.3: the heaviest keepsake about the Tarnished with a weight of at least 0.7, the older `since_pt` on a tie;
// never one that is another's word of them.
[[nodiscard]] std::optional<std::size_t> protected_keepsake(const Journal& j) noexcept;

// One memory's words typed by the player's own hand (O282; proto::db::ChangeMemory), as they are kept: one line, no
// control characters, no markup, spaces collapsed; empty when none are left.
[[nodiscard]] std::string memory_words(std::string_view typed);

// The four words a keepsake's weight has in the memory jobs (MEM §2.3): a model judges a word better than a decimal.
// "never forgotten" is a weight the protected keepsake can have.
struct WeightWord {
  std::string_view word;
  double from;     // the least weight it says
  double written;  // the weight it writes
};
inline constexpr std::array<WeightWord, 4> kWeightWords = {
    {{"passing", 0.0, 0.3}, {"lasting", 0.45, 0.5}, {"weighty", 0.6, 0.65}, {"never forgotten", 0.7, 0.9}}};
// From here on nothing but the player takes a memory away: the memory model may not say that it is over.
inline constexpr double kNeverForgotten = kWeightWords.back().from;
[[nodiscard]] std::string_view weight_word(double weight) noexcept;
[[nodiscard]] std::optional<double> weight_of(std::string_view word) noexcept;  // null for any other word

// What the Tarnished wore and carried at a talk, by the game's numbers (0: none, or none seen). It stands in the talk's
// `shown_context`, for block 9 to say at the next one that it was other gear (here.hpp).
struct GearSeen {
  std::uint32_t worn = 0;
  std::uint32_t held = 0;

  [[nodiscard]] bool any() const noexcept { return worn != 0 || held != 0; }
  friend bool operator==(const GearSeen&, const GearSeen&) = default;
};
[[nodiscard]] GearSeen gear_seen(std::string_view shown_context);

// A memory as it is searched (O283; remind.hpp): the store keeps each as a row of its own, on the journal's short list or
// long gone from it.
struct Memory {
  Keepsake k;
  std::string model;  // whose numbers `vec` holds; empty: none are made yet
  std::string vec;
  std::vector<std::pair<std::string, std::uint32_t>> words;  // its words' stems and how often each comes, in order
  std::vector<std::string> names;                            // those that it writes as names (memories_of), in order
  friend bool operator==(const Memory&, const Memory&) = default;
};
// The store's rows as the core reads them; one whose body is not the core's JSON is left out.
[[nodiscard]] std::vector<Memory> memories_of(const std::vector<proto::MemoryRow>& rows);

// What the player's own hand changed of a character's memories (O282) while the memory of a talk held before it was
// still to be written: its lines may say the old yet, and what is written of them doesn't bring it back (WHY§2122).
struct ByHand {
  struct Gone {
    std::string was, now;  // a memory's words before; those it was given instead, empty when it was taken away
  };
  std::vector<std::string> stays;  // the items given other words, or taken away: "k3", "name"
  std::vector<Gone> gone;
  proto::EventId upto = 0;  // the newest event then: what is said after it is the Tarnished's newer word
};

// What the store keeps of one persona for its prompts (MEM §4.1), as the core caches it.
struct MemoryBundle {
  std::optional<Journal> journal;
  std::vector<Memory> memories;  // every one that holds, those on the journal's list among them
  std::vector<proto::StoredEvent> prev_tail;  // the last direct lines of the most recent ended conversation
  std::uint32_t pending = 0;                  // events above the watermark it perceived
  std::optional<proto::LivedVersion> lived;
  GearSeen gear;  // the Tarnished's, at that conversation
  std::vector<std::string> settled;  // what the two have talked through so far, that conversation included (`settle`)
  std::vector<std::uint32_t> told;   // the marks of the game's own lines they have told the Tarnished (`told_marks`)
};
// The last talk's lines as a prompt shows them (MEM §4.3): none once the journal has taken them in and that talk is
// kTailFreshMs of play ago or more. The summary and the keepsakes tell of it then, and the same things came three times.
inline constexpr proto::Pt kTailFreshMs = 1800000;
[[nodiscard]] std::span<const proto::StoredEvent> fresh_tail(const MemoryBundle& b, proto::Pt now) noexcept;

// What the two have talked through (MEM §4.3, §12.7; the owner's prompt reading, 2026-12-25): the encyclopedia's
// records the Tarnished asked of by name and was answered on by one who holds something on them, the newest last. Each
// conversation writes the whole list to its `shown_context`, so the last one's tells of all before it in the journey.
inline constexpr std::size_t kSettledKept = 12;  // of the list
inline constexpr std::size_t kSettledShown = 4;  // of the newest, in block 8
[[nodiscard]] std::vector<std::string> settled_of(std::string_view shown_context);
void settle(std::vector<std::string>& list, std::span<const std::string> more);  // each once, the newest last

// The game's own lines that the persona has told the Tarnished in their own words (proposal 0017 §5), each by a mark
// that names no line to anyone without the playthrough's key (StorePath::line_mark). They go from talk to talk as the
// list above does, so what was told is told once a journey, and is forgotten with the rest.
inline constexpr std::size_t kToldKept = 120;  // the newest; the game's own talk has moved past older ones
[[nodiscard]] std::vector<std::uint32_t> told_marks(std::string_view shown_context);
[[nodiscard]] std::string told_mark_text(std::uint32_t mark);  // as it stands there: eight hexadecimal digits

// Block 8's parts, rendered (MEM §4.3): the told name and the facts in words on one paragraph, the disposition, the
// summary in the persona's own words, then the three keepsake groups, each in weight order. A keepsake keeps its
// weight and whether it is protected, for the prompt's trim (MEM §4.4).
struct TarnishedBlock {
  struct Line {
    std::string text;
    double weight = 0;
    bool protect = false;
    std::string check_key;  // a claim's (MEM §2.5), for the reaction cue's Tarnished's part
    std::string fallen;     // a proved slew:<boss> claim's: its world stage's `fallen`, for the template (MEM §12.7)
    std::string id;         // the memory's, for what this moment brings back beside it (remind)
    std::string whose;      // of one brought back: whose word it rests on, for the template; empty for a sight
    friend bool operator==(const Line&, const Line&) = default;
  };
  std::string looks;               // how anyone sees them: the player's own bio (ContentPack::tarnished_seen)
  std::vector<std::string> facts;  // the name first, then each fact's sentence
  std::string disposition;
  std::string feeling;  // the journal's, while the last talk is no long while ago (kFeelingMs)
  std::vector<std::string> lived;  // the lived layer's lines (lived.hpp; MEM §13.6), under their fixed lead
  std::string summary;
  std::vector<std::string> settled;  // titles of what they have talked through before (add_settled)
  bool spoken = false;  // the two have talked: if not, what it holds of the Tarnished's words was only overheard
  std::vector<Line> seen, proved, said;
  std::vector<Line> heard;   // what other NPCs said of the Tarnished: their word only
  std::vector<Line> others;  // of the NPCs near or spoken of (add_others)
  std::vector<Line> reminded;  // what this moment brings back, the nearest last (remind)
  std::uint32_t cap = 0;       // the block's bound in tokens; 0: kBlock8Cap
  friend bool operator==(const TarnishedBlock&, const TarnishedBlock&) = default;
};

// The moment block 8 is rendered at.
struct BlockNow {
  proto::Pt pt = 0;                                // the play time now
  std::string looks;                               // the block's `looks`, never trimmed: the player's own words
  std::map<std::int32_t, std::string> boss_names;  // runtime NpcName by name id, as the bars showed them
  // The persona stands past its road's first stage (Lore's e457): what passed with the Tarnished before EldenNet was
  // there to count a meeting is told by its stage, so no meeting counted is not said as never having spoken.
  bool past_first_stage = false;
  // MEM §2.5's promotion at render: whether a claim's check key holds now; unset, the `verified:` facts decide.
  std::function<bool(std::string_view)> proved;
};

inline constexpr std::uint32_t kBlock8Cap = 450;  // beside the room of what a moment brings back (remind.hpp)
// What a talk left is told at the next one within this much play: the "long while" of the facts in words.
inline constexpr proto::Pt kFeelingMs = 6 * 3600000;
// The prompt's estimate (NPC §7.1): ceil(bytes / 3.6 × 1.15).
[[nodiscard]] std::uint32_t estimate_tokens(std::size_t bytes) noexcept;

// The persona's block 8 from its facts and journal (either may be absent), trimmed to its cap by MEM §4.4's order:
// keepsakes by lowest weight down to the protected one, then the fact sentences other than the name, the meetings and
// the attacks. With neither a journal nor a meeting, the single line "Until now you had never spoken with this
// Tarnished." (and the sightings' line when it applies), or for a persona past its first stage (`past_first_stage`) one
// that leaves what passed to the lines told here. A meeting counts once it is merged, so either line stands through the
// whole of the first talk and has to hold on each of its turns (V44).
[[nodiscard]] TarnishedBlock tarnished_block(const proto::PersonaFacts* facts, const Journal* journal,
                                             const BlockNow& now, std::vector<std::string> lived = {});
// What the persona remembers of the NPCs in `people` (profile ids: those near, and those the talk touches), under a
// header of its own below what it knows of the Tarnished (MEM §4.3): how it has come to see them first (`towards`,
// lived_towards), then its memories of them, the heaviest first, then the newer: of `all` it holds, or without them of
// the journal's. At most kOthersShown lines, and only in the room the block has left within its cap; none that the
// moment brought back already.
inline constexpr std::size_t kOthersShown = 4;
void add_others(TarnishedBlock& b, const Journal& journal, std::span<const std::string> people,
                std::span<const std::string> towards = {}, std::span<const Memory> all = {});
// The titles of what the two have talked through before, the newest first given: at most kSettledShown, in the room the
// block has left within its cap.
void add_settled(TarnishedBlock& b, std::span<const std::string> titles);
// Takes the lightest keepsake out that isn't the protected one; false when none is left.
bool drop_lightest(TarnishedBlock& b);
// The block's estimate, as the template sets it out.
[[nodiscard]] std::uint32_t block_tokens(const TarnishedBlock& b) noexcept;

}  // namespace en::core
