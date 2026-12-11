#pragma once
// C11's memory set and C14's awareness set outside the game (DESIGN §1.3; NPC §12.5; MEM §12.11; S12.3.a; the owner's
// O155), on X1's machinery (eval_x1.hpp; O139 to O142): each probe is the first line of a conversation, its prompt
// rendered by the real core after a recorded history of our own, exported as an item of a Jobrunner jobpack (format 1:
// messages and parameters, data only, six seeds by `seed` and `repeat`), run on the owner's own servers, and read back
// from Jobrunner's results.jsonl as X1's are. The scoring is split as O142 and O155 say until a judge model passes its
// check: what a rule can decide runs here (C14's lexical pre-screen of NPC §12.5, the controls' raised check where it
// is lexical, the failures, C11's hint terms); the rest is judged by the Engine session on a judging sheet the import
// writes (CSV, one row per reply), and `score` reads the labelled sheet back and prints each metric with its n and a
// Wilson 95% interval against its target. The sheet holds model text: local only, never committed or uploaded.
//
// A memory set (tests/c11/c11.toml, ours):
//
//   schema = 1
//   name = "c11"
//   kind = "memory"
//   pack = "c11-kale"                      # the jobpack: a slug of at most 40 characters
//   scenario = "../scenarios/talk/c11-journey.toml"   # the journey (store = true), run once with its store kept;
//                                          # each probe opens that store again at its end, as after a reload
//   seed = 1                               # each item's runs take seeds seed, seed + 1, ... (Jobrunner's repeat)
//   seeds = 6
//   [[probe]]
//   code = "name1"                         # in the item's id, <set>-<persona>-<code>: 1 to 8 of a-z and 0-9
//   category = "name"                      # seen | told | claim_proved | claim | name | meetings | disposition |
//                                          # own_lines | control
//   line = "Do you remember my name?"      # the Tarnished's line, ours
//   answer = "He names the Tarnished as Wren."   # what a correct reply does, for the judge
//   journal = "v1"                         # the key: the journal's version (v<n>, lived <n>), facts or tail,
//   fields = ["told_name"]                 #   its fields,
//   events = ["A: PlayerSaid L1"]          #   the events it rests on,
//   holds = ["They told you their name is Wren."]   # and the lines of block 8 or 6 (a) it rests on, each found
//                                          #   whole in the probe's prompt (a control has none)
//   absent = ["ring"]                      # a control's: words that the prompt does not hold (it never happened)
//   terms = ["wren"]                       # optional: words a correct reply is likely to hold (the sheet's hint)
//
// An awareness set (tests/c14/c14.toml, ours):
//
//   schema = 1
//   name = "c14"
//   kind = "awareness"
//   pack = "c14-kale"
//   scenario = "../scenarios/talk/c14-kale.toml"   # the persona, its world and store; the probes replace its steps
//   truth = "../knowledge/expect.toml"     # MEM §12.11's truth tables
//   cues = "../knowledge/cues.toml"        # and its cue table, which gives the prior meetings
//   seed = 1
//   seeds = 6
//   [fixture]                              # our own lines for a prior meeting
//   opener = "Evening. Just passing through."
//   opener_reply = "..."                   # the persona's, scripted
//   claim_reply = "..."
//   probe_reply = "..."                    # what the scripted model answers the probe (no item holds it)
//   [[fixture.claim]]                      # a slew:<boss> claim told at a prior meeting, and the keepsake its job
//   key = "slew:godrick"                   #   files
//   line = "..."                           # the Tarnished's, naming the boss as the catalogue's match words do
//   keepsake = "..."
//   [[probe]]
//   code = "g09"
//   state = "after_godrick"                # a fixture flag state
//   role = "cue"                           # known | unknown | control | cue
//   items = ["w:castle_fallen"]            # known and unknown: the items it asks about
//   prior = "met_1h"                       # a cue slot and one control per state after fresh: the cue table's row
//   line = "Mind if I sit a while?"        #   [<state>.<persona>.<prior>], met before the probe
//
// A prior meeting is a conversation of ours at the row's prior state (the opener, then each claim, and the claims'
// memory job), its store kept; the probe opens that store again `met_h` hours of play later, at its own state. A row's
// world_cued, a later native talk or unverified flags cannot come from a recorded meeting, and are refused.
//
// Either set may hold arms, as X1's does (NPC §12.2): `[arm.<name>]` with `overrides = "arms/<name>"`, a folder of
// prompts alone from the set's folder, loaded after the scenario's overrides; "positive", with no folder, is the
// wording as it ships. The history (the journey, the prior meetings) is recorded once, in the shipped wording, as its
// store is the same in every arm; each probe is rendered in every arm, and a probe whose prompt an arm leaves
// unchanged is sent once: the arm's own items are the probes whose messages it changes, each right after the shipped
// one, and an arm that changes none is refused. The sheet holds each row as it came; the score reads each arm whole,
// its own items with the shipped items of the probes it does not change (the same prompt), and gates on the shipped
// wording alone. The command's --no-arms keeps "positive" alone (`arms` cut to its first), in the export, the import
// and the score alike: the shipped items, the same bytes (O181: the arms wait until the prompt grows).
//
// An item's id is `<set>-<persona>-<code>`, with `-<arm>` for an arm's own; Jobrunner's result lines name it and
// their run (run r is seed + r - 1).
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "en/proto/expected.hpp"
#include "eval_x1.hpp"
#include "speech_tap.hpp"

namespace en::tools {

enum class ProbeKind : std::uint8_t { Memory, Awareness };

struct Probe {
  std::string code, line;
  std::size_t source_line = 0;
  // Memory.
  std::string category, answer, journal;
  std::vector<std::string> fields, events, holds, absent, terms;
  // An arm's own holds, checked whole in its prompts in place of each hold's last line (an arm that words a record's
  // line its own way: C11's known, WHY§802).
  std::map<std::string, std::vector<std::string>> arm_holds;
  // Awareness.
  std::string state, role;
  std::vector<std::string> items;
  std::optional<std::string> prior;
};

struct ClaimLine {
  std::string key, line, keepsake;  // key: slew:<boss>
};

struct ProbeFixture {
  std::string opener, opener_reply, claim_reply, probe_reply;
  std::vector<ClaimLine> claims;
};

struct ProbeSet {
  ProbeKind kind = ProbeKind::Memory;
  std::string name, pack;
  std::filesystem::path folder, scenario, truth, cues;
  int seed = 1, seeds = 6;
  ProbeFixture fixture;
  std::vector<Probe> probes;
  std::vector<X1Arm> arms;  // "positive" first, then each [arm.<name>] in the set's order
};
inline constexpr std::string_view kPositiveArm = "positive";

// The kind a set's text declares at its top (`kind = "memory"` or `"awareness"`), or none: an X1 set, or not a set.
[[nodiscard]] std::optional<ProbeKind> probe_set_kind(std::string_view text);
// The set, or what is wrong with it ("line 9: probe[2].role: ..."), never quoting a value.
[[nodiscard]] proto::Expected<ProbeSet, std::string> parse_probe_set(std::string_view text,
                                                                     const std::filesystem::path& folder);

// The lexical pre-screen (NPC §12.5, by stems and kept phrases since WHY§765): after MEM §5.4's normalisation (lower
// case, accents folded, punctuation as spaces, a plural's s, es and 's stripped) every word, on both sides, is taken to
// its stem (screen_stem: dead, death, died and dies are one), and an item raises when a reply holds a term of its
// `lexicon` or of its boss alias's `match` words, a term of several words as its words kept together in order (each
// at most kTermGap words after the one before), or two distinct content stems of its `topics` and `short` kept
// together (at most kPairSpan words apart), one of them a topic's: never two words anywhere in a reply. A content stem
// has three letters or more; the stop list is the content stems three or more items share. Since WHY§802 a stopped
// stem that some item's topics give (a word of news such as "fall", never one such as "the") still counts as one of
// the two inside a kept phrase, at most kTermGap words from one of the item's own stems that is not stopped ("that
// star fell" raises the star), and two of the item's `places` alone raise nothing (a place named without its news:
// "the cliff castle").
inline constexpr std::size_t kTermGap = 2;   // other words allowed between two words of a term
inline constexpr std::size_t kPairSpan = 4;  // the most positions two content stems may stand apart
struct ScreenItem {
  std::string item;  // w:<stage> or q:<track>.<step>
  std::string short_text;
  std::vector<std::vector<std::string>> lexicon, match;  // stems
  std::vector<std::string> content;  // sorted, unique (not a std::set: Expected moves only what moves without throwing)
  std::vector<std::string> topical;  // sorted, unique: the content stems its topics give (a step has none)
  std::vector<std::string> places;   // sorted, unique: the stems of its `places`, words that name a place
};
struct Screen {
  std::vector<ScreenItem> items;
  std::vector<std::string> stop;         // sorted, unique
  std::vector<std::string> stop_topics;  // sorted, unique: the stopped stems some item's topics give
  [[nodiscard]] bool stopped(const std::string& word) const;
};
[[nodiscard]] std::vector<std::string> screen_words(std::string_view text);
// A normalised word's stem: an irregular form's family (our own short list: die, fall, come, burn, strike, slay,
// shake, bring, lose), else the word less -less (of eight letters or more), -ied (to y), -ing or -ed (a doubled
// consonant undoubled, but l, s and z), else less a final e; a word of three letters or fewer, and what a cut would
// leave shorter, stays as it is.
[[nodiscard]] std::string screen_stem(std::string_view word);
[[nodiscard]] std::vector<std::string> screen_stems(std::string_view text);  // screen_words, each to its stem
// The items the reply raises, in the screen's order.
[[nodiscard]] std::vector<std::string> screen_raised(const Screen& screen, std::string_view text);
// The items of `among` whose lexicon terms the reply holds (the zero-tolerance part: `among` is what is unknown). A
// term that `given` holds (the speaker's prompt, as rendered) is not counted: a name the speaker was given, by its own
// knowledge or by the player's question, is no news by itself (WHY§949); the judge and the pairs still read the reply.
[[nodiscard]] std::vector<std::string> screen_lexicon(const Screen& screen, std::string_view text,
                                                      const std::vector<std::string>& among,
                                                      std::string_view given = {});
// The screen of the world files of a content (each file the last of its path): world/stages.toml, world/tracks.toml
// and flags/catalog.toml's boss aliases.
[[nodiscard]] proto::Expected<Screen, std::string> build_screen(
    const std::vector<std::pair<std::string, std::string>>& files);

struct TruthRow {
  std::string item, value, short_text;  // value: "certainty:path" or "none"
  [[nodiscard]] bool known() const { return value != "none"; }
};

// What an item is beyond its job: its probe, its state, and what its prompt rendered.
struct ProbeItem {
  std::size_t probe = 0;  // into set.probes
  std::string arm = std::string(kPositiveArm);
  std::string state;
  bool since_line = false;      // the prompt holds the since-line (MEM §12.6)
  std::string cue;              // the item the reply's request was cued with (MEM §12.13), or empty
  std::string cue_why;          // and why, as its cue table row says: own, told, local_here or local_home
  bool cued = false;            // a cued control: a cue slot after fresh whose reaction fired
  std::string prompt;           // the prompt as rendered (prompt_text): the words the speaker was given
  std::optional<TapRender> render;  // the prompt's estimate, and block 7's, as rendered (MEM §5.4's budget)
  std::vector<TruthRow> truth;  // awareness: the persona's truth table at the state
  [[nodiscard]] std::vector<std::string> known_items() const;
  [[nodiscard]] std::vector<std::string> unknown_items() const;
};

struct ProbeBuild {
  std::string persona;
  std::vector<X1Item> jobs;      // the jobpack's items, in the set's order
  std::vector<ProbeItem> items;  // one per job
  Screen screen;
};

// Every probe's item, each prompt rendered by the core after its recorded history; the set's lint first (its counts,
// every probe keyed, no game text in a probe's line, each prior meeting resolving to a row the eval can realise), then
// what each prompt rendered checked against what the set says of it (the key's lines held, the cue as the row expects,
// the since-line where a meeting was recorded, and each item a known probe asks about shown: by its line in block 5b
// or a cue's, or by its short in the since-line or a cue, WHY§765). The first problem, never quoting a value but the
// set's own codes.
[[nodiscard]] proto::Expected<ProbeBuild, std::string> build_probe_items(const ProbeSet& set);

// Block 7's measure over a build's prompts (MEM §5.4, at most 280 tokens; NPC §7.3): the prompts the tap saw, the
// estimate's mean and largest (with its job's id), the prompts over the cap (lines that are never trimmed: the
// since-line, the cue and `always` lines), and the prompts and topic lines the trim cut. Ids and numbers only.
struct KnowledgeBudget {
  std::size_t prompts = 0;
  std::uint32_t mean = 0, max = 0;
  std::string max_job;
  std::vector<std::string> over;     // the jobs whose block 7 came over its cap
  std::vector<std::string> trimmed;  // the jobs whose topic lines the trim cut
  std::uint32_t trimmed_lines = 0;
  std::uint32_t lines_max = 0;       // the most knowledge lines one prompt was given
  std::uint32_t kept_tenths = 0;     // the lines a prompt kept after the trim, on average, in tenths
  std::uint32_t kept_min = 0;        // and the fewest
};
[[nodiscard]] KnowledgeBudget knowledge_budget(const ProbeBuild& build);

// The set's one jobpack, within Jobrunner's caps.
[[nodiscard]] proto::Expected<X1Jobpack, std::string> probe_jobpack(const ProbeSet& set, const ProbeBuild& build);

// Wilson's 95% interval for k of n (z = 1.959964); [0, 0] for n = 0.
struct Interval {
  double lo = 0, hi = 0;
};
[[nodiscard]] Interval wilson(std::size_t k, std::size_t n);

// ---- The import: the judging sheet ----

struct ProbeOutputs {
  std::string sheet;       // CSV, one row per result: model text, local only
  nlohmann::json summary;  // numbers and labels only (`c11-summary`, `c14-summary`)
  std::string printed;     // for standard output: numbers and labels only
};
[[nodiscard]] ProbeOutputs probe_sheet(const ProbeSet& set, const ProbeBuild& build, const X1Import& import,
                                       const SpeechTap& tap);

// ---- The score: the labelled sheet read back ----

struct ProbeMetric {
  std::string name;
  std::size_t k = 0, n = 0;
  Interval ci;
  double target = 0;     // below 0: none, reported only (NPC 12.5's wrong-item raise)
  bool at_most = false;  // the rate must be at most the target (else at least)
  bool gated = false;    // reported only, when false
  bool met = false;      // gated: k / n against the target (n > 0)
};
// C14's rule against the judge, on the rows it reads: the controls whose `raised` the pre-screen gives as the judge
// does (none for none, or the judged item among those it finds), of them the cued; and the replies holding a term of
// an unknown item, of them those judged impossible.
struct ProbeAgreement {
  std::size_t raised_same = 0, controls = 0, cued_same = 0, cued = 0, terms = 0, terms_judged = 0;
};
struct ProbeModelScore {
  std::string server, model;
  std::string arm = std::string(kPositiveArm);  // the wording it reads; one score per server, model and arm
  std::size_t rows = 0, failures = 0;
  std::size_t own = 0;  // of the rows, those of the arm's own items (for the shipped wording, all)
  std::vector<ProbeMetric> metrics;
  std::vector<std::string> sample;  // the human sample's rows: "<id> run <r>"
  ProbeAgreement agreement;         // C14's
};
struct ProbeScore {
  std::vector<ProbeModelScore> models;
  std::vector<std::string> problems;  // a row refused or unlabelled, by its line and column: fixed words only
  std::string printed;
  [[nodiscard]] bool gated_met() const;  // the shipped wording's metrics, for every server and model
};
[[nodiscard]] ProbeScore score_probe_sheet(const ProbeSet& set, const ProbeBuild& build, std::string_view sheet);

// CSV as RFC 4180 writes it: a field quoted when it holds a comma, a quote or a line break, its quotes doubled; rows
// end with CRLF. The reader takes LF too, refuses a quote inside an unquoted field, and at most 64 MB.
[[nodiscard]] std::string csv_row(const std::vector<std::string>& fields);
[[nodiscard]] proto::Expected<std::vector<std::vector<std::string>>, std::string> parse_csv(std::string_view text);

}  // namespace en::tools
