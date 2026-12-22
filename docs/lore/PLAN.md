# Lore: the plan for proposal 0006's first two steps

**Status: plan, 2026-12-04, by the knowledge session (Lore, O170), for the Engine session and the owner.** It covers
[proposal 0006](../proposals/0006-knowledge-segments.md) §10's steps 1 and 2 and the library's first categories and
research notes, as slices with what each verifies. A bare §n is a section of proposal 0006; MEM, NPC and DESIGN are the
design documents. Where this plan and the proposal differ, the proposal holds, and where the proposal and the designs
differ, the designs hold. Nothing here changes a decision; what the proposal leaves open is listed in part 6.

## 1. Where things stand

- **Decided:** O171 to O180, all as recommended, with the owner's note that memories, events, news and rumours stay
  the memory system's and `known(P)`'s.
- **In the engine** (`feat/engine`): the catalogue, the predicates in three values, `derive`, `known(P)`, block 5b, the
  since-line and the cue; Kalé and the Lantern-Keeper; T2's tables; nine fixture states. Not built: the knowledge base
  (MEM §5), block 7's knowledge lines, `knows()`, a stage's `unlock`, character profiles (`identity/characters.toml`),
  `lexicon/public.toml`, a content lint in `eldennet-engine lint`.
- **Branches:** code and content on `feat/lore` (from `feat/engine`), documents on `docs/lore` (from
  `design/v1-proposal`); the Engine session merges both.
- **Built, 2026-12-04:** step 1 (K1 to K6) on `feat/lore`, merged by the Engine session the same day; B0, B1 and
  B2's research notes on `docs/lore` and its nine entries on `feat/lore`; and M1 on `feat/lore`, which lands after
  the Engine session's v0.3 slice 13 (it changes every prompt golden), with the byte-identity checks run again on
  the new goldens. Part 2 says what each
  slice verified, part 6 what building it left open and how the Engine session answered (points 7 to 12).
- **Built, 2026-12-04, later:** M2 on `feat/lore` (a2fcd74; part 9): block 7's knowledge lines and block 3's later
  truths, Kalé's six `[knowledge]` keys and the Lantern-Keeper's one as segments and links, the public lexicon, the
  topic aliases and the release's refusal of a pending review.

## 2. Step 1: the format, the compiler and the lints, on invented fixtures

Everything in step 1 runs on test content only: an invented library, `test_stake` and the toll-warden, under
`tests/fixtures/knowledge/`. No shipped persona, world file or prompt changes, so nothing the evals read moves.

| Slice | Builds | Verified by |
|---|---|---|
| K1 The files | The two formats (§3, §4.1), read strictly | Each rule with a failing fixture |
| K2 Criteria | Lists, the atoms per file, `during()`, `since()`, `knows()` | Hand-written truth tables |
| K3 Units | Links, chains, versions, stand-ins, routes | A hand-written unlock table per NPC and state |
| K4 News | `news` segments as `known(P)`'s Own and Tie inputs | `known(P)` equal, written either way |
| K5 Lints | KN1 to KN9 in `eldennet-engine lint --knowledge` | Each lint with a failing fixture; in CTest |
| K6 Goldens | The unlock goldens and their update | A changed fixture shows as a diff |

**K1 The files.** `knowledge/lore/<category>/<subcategory>.toml` (entries, parts, versions) and
`knowledge/npcs/<id>.toml` (segments, parts, versions), each with `schema = 1`, unknown keys refused, every cap of §3.2
and §4.1 held, errors in fixed words naming the file, the line and the key and never a value. Ids and references
(KN1's load-time half): the eight categories; an entry's id agrees with its file; a place's subcategory is a region key;
`link`, `over` and `see` resolve to an entry or a part, never a version; `about` names a profile; an NPC's file names a
persona of the pack or a character (part 6, point 1). *Verifies:* the fixtures load; each schema rule, cap and
reference rule is refused in a variant of a fixture, with the error's words checked.

**K2 Criteria.** Each level's `when` as a list, any one opening it, in Unlock mode. The atoms per kind of file (§4.4):
the library takes `flag()`, `boss()`, `stage()`, `world()`, `runes` and `journey`; a personal file takes `flag()`,
`boss()`, `stage()`, `knows()`, `region()`, `runes`, `journey`, `during()` and `since()`. A library `world('x')` reads
as `knows('x')` for the NPC that links it. `world()` and `knows()` are refused under `!`, `region()` in a `self`
segment, and `knows()` in a `news` segment, which feeds `known(P)` itself. At an effective spoiler of 2 or more each
criterion is checked on its own (O173). Built in the predicate compiler that `Knowledge::build` already uses, with
three new atoms. *Verifies:* a truth table per atom in three values, written by hand; O173's case (a list of a
verified and an unverified criterion opens, the same two joined by `||` do not); `during()` and `since()` over a
stage that only restricts, and over an unverified stage; a state with no frame.

**K3 Units.** The compile from files to units: a segment's own text and parts, and each linked entry or part, with
its chain of criteria lists, its effective spoiler (the highest along the chain), its certainty (the link's, and no
surer than the NPC holds a world stage its criteria read) and its versions. At a flag state, per NPC: which units are
open, the version that holds (the last in file order, O172), what a stand-in hides (`over`, O180), and each unit's
route (`self`, `news`, `known` always or by topic) with its priority. *Verifies:* an unlock table for each fixture NPC
at each of the nine fixture states, written by hand from the proposal's rules apart from the code, as T2 is, and
compared exactly; the proposal's two walk-throughs (§3.3's three versions, §4.5's four states) on invented stand-ins,
among them the state where the later version's news reaches the NPC by no path and the earlier one stays; an
unverified later version leaving the earlier one.

**K4 News.** A `news` segment gives `known(P)` what a tie or a stage's `knows` gives today: `by = "tie"` the Tie path
(with the segment's line as the tie line), `by = "own"` the Own path while its criteria hold. The old fields are still
read until step 2 ends; one item given both ways is refused. `test_stake` moves to its knowledge file. *Verifies:*
every test that reads `test_stake` passes unchanged (the cue tables among them); for a persona written both ways,
`known(P)`, block 5b's lines, the since-line and the cue are equal at every fixture state.

**K5 Lints.** KN1 to KN9 (§9.3) as a pure check in en-core and `eldennet-engine lint --knowledge <content folder>`,
with `--release` for KN6. KN3 and KN4 run over the fixture states, with each world stage a version names also turned
off, as W10 does. KN8 holds W6 and W7 on every text. KN9 is a report: profiles with no knowledge file now, census ids
with no entry once a census file exists. *Verifies:* each lint has a fixture that trips it and one that passes; the
fixtures' lint runs in CTest beside `lint --gal`.

**K6 Goldens.** Per NPC and fixture state, the open units with block, mode, certainty, version and text, as a text
file made by `eldennet-engine golden` and compared in CI. *Verifies:* the fixtures' goldens are committed; a changed
criterion or version shows as a diff of the lines it moves, and nothing else.

**Not in step 1:** block 7's choice per turn (MEM §5.4), any change to a prompt, `shown_context`, the F11 view.

## 3. Step 2: Kalé and the Lantern-Keeper moved

| Slice | Builds | Verified by |
|---|---|---|
| M1 The move | Kalé's two tie lines as `news` segments | Byte-identical prompts, T2 and cues |
| M2 Block 7 | The seven KB keys as segments; MEM §5.4's selection; block 3's `self` lines | Block 7 alone moves |
| M3 Retire | The old fields refused, with where the content went | The shipped content lints clean |

**M1 The move.** `knowledge/npcs/kale.toml` and `knowledge/npcs/lantern_keeper.toml`; Kalé's two
`[[awareness.tie]]` tables become `news` segments, field for field. *Verifies:* before and after the move, T2's tables,
the cue tables, the seven prompt goldens and every prompt of the C11 and C14 jobpacks are byte-identical, compared by
hash over every fixture state; the unlock goldens for both are committed.

**M2 Block 7.** The six keys Kalé's file names and the Lantern-Keeper's one hold no text today. Each becomes a segment
or a link to the first library entries (part 4), in our own words, marked for the owner's review. With them: MEM
§5.4's selection over open units (at most four `always` and three by topic, the scores, the aliases), block 7's lines
under their certainty labels, block 3's open `self` units after the first-meeting self, and unit ids in
`shown_context`. *Verifies:* a selection table by hand; the prompt goldens differ from M1's in block 7 alone, shown to
the Engine session as a diff before it lands; block 7 within its 280 tokens at every fixture state. **This is the one
slice that changes what C11 and C14 read**: it lands only in a window the Engine session names.

**M3 Retire.** `[knowledge]`, `[[awareness.tie]]`, `stages.knows` and `stages.unlock` are refused with fixed words
that name the knowledge file. *Verifies:* the shipped content and the fixtures lint clean; the layer editor's tests
pass.

## 4. The library's first categories and research notes

The library grows with the roster's batches (§9.1): each batch writes the subcategories its NPCs link, then their
files. Every text is our own, written from our own notes, never from the game's text, and waits for the owner's
review field by field.

| Slice | Writes | Verified by |
|---|---|---|
| B0 The kit | `docs/authoring/lore/README.md`: the note's form, subcategories and rules | The Engine session's read |
| B1 The primer | Six research notes over the whole base game | Evidence labels on every claim |
| B2 The grassland | The first notes and entries: what Kalé and the Lantern-Keeper link | KN lints; unlock goldens |

**B0 The kit.** One page: what a research note holds (what is held to be so, who in the land would know it and from
when, its spoiler level, the later truths it must not give away, as topics for test questions), the evidence labels
(FACT from our research documents, LIKELY, and general game knowledge, which may hide and never unlock until S6), and
the subcategories of each of the eight categories.

**B1 The primer.** Research notes, not shipped text, so that later batches agree with each other: `history` (by
age), `powers`, `peoples`, `regions`, `questlines` (each named NPC's road, by step) and `playthrough` (the order a
journey can take, and which world stage each step falls under). Written from ER04 §6 and §7, ER07 and general
knowledge of the game, in our own words, each claim with its label and its spoiler level. They are what the roster's
notes and every later entry are checked against.

**B2 The grassland.** The first subcategories, all at spoiler 0 or 1: `places/limgrave` (the roads, the ruined church,
the castle on the cliffs, the misty woods to the east), `peoples/merchants` (the road traders as folk know them, with
nothing of why their caravans scattered), `powers/grace` (grace and the Tarnished, as anyone would tell it) and
`customs/trade`. No `figures` entry yet: the first batch names no one.

## 5. Order, and what others read

K1, K2, K3, K4, K5, K6, with B0 and B1 beside them (documents only); then M1, B2, M2, M3, and the designs folded
(D1: MEM §5, §6.4, §6.5, §7.4, §12.2, §12.5 and §12.10, NPC §3.1 and §4.5, DESIGN §10.4, as built, on
`docs/lore`).
Each slice is one or two commits; pushes at the end of step 1, after M1, and after M3.

- Step 1 changes `src/en-core`'s knowledge part and adds files; it edits one file outside it, en-core's
  `CMakeLists.txt` (the globs that build `knowledge/` and the fixtures in). No shipped content changes.
- M1 changes `content/eldenring/personas/kale.toml` (the two ties leave it) and adds two files. M2 changes both
  persona files (`[knowledge]` leaves them), `07_knowledge.j2`, `03_private.j2` and the prompt goldens' block 7.
- Before each of M1, M2 and M3 the Engine session is told which files and when.

## 6. What the proposal leaves open

Read as below unless the Engine session or the owner says otherwise; none blocks step 1.

1. **Characters.** The engine has no character index yet, so the compile takes the characters' ids as an input (the
   toll-warden's in the fixtures) until `identity/characters.toml` has its reader.
2. **An entry with a text and parts.** §3.2 says an entry has "either `text` or parts" and also that its text "is its
   first part, `base`"; a segment has both (§4.5). Read as: both may stand, the text being part `base`.
3. **A `news` segment** holds at most one line and no parts or versions in schema 1, as a tie does today.
4. **`certainty`** is required on a `known` segment, refused on a `self` one, and optional on a `news` one, where an
   absent value gives prominence and the line only, as a tie's does.
5. **`lexicon/public.toml`** (MEM §7.2) is not in the content. KN8 needs it; M2 adds it with the names the design's
   documents already use, for the owner's review.
6. **Criteria that read what an NPC remembers** (the owner's note): a short proposal after step 2, once the files
   meet the memory system in M2.

Found while building step 1:

7. **A stage whose only content is in the knowledge file.** `during()` and `since()` may name only the base stage or
   a stage that shows something of its own (a stage "shows" by its persona file's fields today), and they follow the
   last such stage whose `when` holds. When M3 takes `knows` and `unlock` out of the persona file, a stage can be left
   showing nothing there. Recommended: the loader marks a stage as showing when the persona's knowledge file names
   it, since the identity directory and the knowledge compile read the same mark.
8. **K4's equality was proven on variants, not on `test_stake`'s own file.** The news tests build the fixture
   persona without the knowledge fixtures, so its file stays as it is; a tie and an own line written both ways give
   the same `known(P)` at 13 states and 14 priors for Kalé and for `test_stake`.
9. **The content pack's hash does not cover the knowledge files** (they are among the pack's other files). If the
   hash is to tell caches and goldens that content changed, it must.
10. **A tie to a persona that is turned off.** A `news` segment's tie to such a track is inert, silently. The old
    `[[awareness.tie]]` form is an error in the same case today; the two should agree after M1.
11. **Characters reach the compile as an input** (point 1), defaulting to none, so the core's wiring is unchanged.
12. **The eval probes read a persona's `awareness.tie` directly** (`eval_probes.cpp`); M1 must move that read too.

## 7. Later, outside this plan

The five other personas at v0.5 (§10 step 3); the roster batch by batch (step 4); C14's derived truth tables and the
pre-screen's wider lexicon (§9.4); the F11 World tab's units; plugins' entries (O176).

## 8. M1 as built, and the Engine session's answers (2026-12-04)

- **M1.** Kalé's two tie lines are news segments of `knowledge/npcs/kale.toml`, word for word; his persona file and
  the C11 arm's copy of it lose the two tables. No prompt golden, T2 table or cue table changed, and `known(P)`,
  block 5b, the since-line and the cue are equal written either way at every fixture state and prior. The
  Lantern-Keeper has no ties, so his file comes with M2, when it has something to hold. The shipped content has its
  own unlock golden, `tests/knowledge/golden/unlock.txt`.
- **Point 7** (a stage that shows only through its knowledge file): as recommended, with M3.
- **Point 9** (the hash): done in M1. The pack's hash covers the knowledge files, the library's and the NPCs'.
- **Point 10** (a tie to a persona that is turned off): what an author can fix stays an error; what the player can
  change never refuses a load. Done in M1 for both forms: the tie is inert, the core warns once, and
  `lint --knowledge` reports it. The same rule now covers a knowledge file whose NPC the index does not hold (an
  index laid over the shipped one leaves it unread, as it leaves the persona file; the lint warns, since a slip in an
  id reads the same).
- **Point 12** (the probes): done in M1. They read an NPC's own news lines through the engine's reader.
- **B2's entries** (built 2026-12-04, a2cea91 on `feat/lore`: nine entries, 24 units, in four files; the owner's
  review sheet is `docs/lore/reviews/B2-grassland.md`) are drafted from the notes and committed as the pilot's
  persona is: `drafted = "assisted"` and
  `review = "pending"`, until the owner's review, field by field, gives each its record (PL12). A pending review
  is no review record, and a release needs one; no lint checks that yet, for personas or for the library, so it is a
  line for the release lints (K5's `--release`). No working draft is committed.

## 9. M2 as built (2026-12-04)

- **The selection** is MEM §5.4's, in `Knowledge::knowledge_lines`: up to four `always` units by priority and the
  file's order, up to three the talk touches (a topic term in the Tarnished's newest line counts 2, in the two lines
  before it or the NPC's last line 1, and a unit shown on the last turn a half more), an NPC's own text before the
  library's at an equal score. The world topic offers (known news block 5b has no room for) share the three places,
  their rank standing for a priority, and the cue's own line takes one. A match is on whole words and phrases, a
  plural's and a possessive's ending aside, with `knowledge/aliases.toml` for other forms.
- **Rendering** is MEM §5.5's: "You know:", "You have heard:", "You believe:", the always lines first in each. Block 3
  gains the open `self` units. Block 7 is trimmed to its 280 tokens by the talk's lines, the last first; past the
  2,800 target they go after the history and the keepsakes and before the nearby others. The always lines, the
  since-line and the cue are never trimmed.
- **What is shown is recorded by id**, with its version and certainty, in the conversation's `shown_context`; the
  memory job reads the text from the content and gives it as a context line. Only what the prompt kept is recorded.
- **Content.** Kalé's file holds three always units (his trade, the Tarnished, the roads) and three groups the talk
  chooses from (the castle road, the road's talk as rumour, his wares); the Lantern-Keeper's holds one. The persona
  files lose `[knowledge]`. Kalé's prompt grows by about 170 to 190 tokens; block 7 stands at 256 to 279 of 280 in
  the pilot's three goldens, and in one of them the last of the talk's three lines is trimmed to keep the block within
  its cap.
- **Three lessons for the library** (now in the kit, `docs/authoring/lore/README.md` §4): a unit is one short
  sentence, since the block's budget is shared; what is open at every state is spoiler 0, since KN5 refuses a linked
  unit of spoiler 1 or more with no criterion; and topic words must be specific, since setting a plural's ending
  aside makes a short common word match where it should not. B2's nine entries were reshaped so (32 units), and the
  review sheet replaced.
- **KN10** (new): `lint --knowledge --release` refuses a library entry or an NPC's knowledge file whose `review` is
  empty or `pending`, and an NPC's file records `drafted` and `review` as an entry does. The Engine session adds the
  same for personas (roadmap S14.4.a).
- **`lexicon/public.toml`** holds the names any NPC may say at every state (five to start); KN8 allows them beside
  a text's own lexicon, and PL6 can read the same list.
- **Differs from the design, for D1:** the aliases file is a list of `[[alias]]` tables (`says`, `topic`), so that
  several words and a phrase can stand for one topic, where MEM §5.4 sketches a flat map.
- **Point 6** (criteria that read what an NPC remembers): proposal 0008 (`docs/proposals/0008-memory-criteria.md`), four
  atoms over the facts the engine folds, narrowing only; its questions are O188 to O190, for the owner.
- **From the Engine session's v0.4 slice 4** (speaking up; merged into `feat/lore` at e721f76): two inputs of MEM
  §12.14's `fold_trusted` are kept in RAM only, the journey's first flag frame (with whether it came under 60 s of
  play) and the time of "Forget this NPC". After a reload the base stage is untrusted until its next change, and a
  forgotten persona is trusted again. Storing both with the playthrough closes that, and is this session's to
  place: brought with M3. Also raised there: an own line's prompt should carry block 3's `self` units, as a
  reply's does, or cache B misses between the two.
- **Still open:** the owner's review of the sheet; D1. (M3 is part 10.)

## 10. M3 as built (2026-12-04)

The persona file no longer says what an NPC knows: the knowledge file alone does.

- **Four keys are refused at load**, each with fixed words that say where its content went: a persona's
  `[knowledge]` (the knowledge file's segments and links), `[[awareness.tie]]` (a segment of block `news`), a stage's
  `knows` (a `news` segment with `by = "own"`, opened by `since('<stage>')`) and a stage's `unlock` (a `self`
  segment, opened by `since('<stage>')`). The schema has a `moved` field kind for this, so a retired key is an error
  with a pointer and never an "unknown key". The archetype cards' own `knows` is a different field and stays.
- **Point 7's rule, as built:** a stage that the NPC's knowledge file names in a `during()` or `since()` shows
  something of its own, exactly as a stage with a showing field does (NPC §3.2). So a stage may exist only to open
  knowledge, with nothing else on it, and the strict rule holds it: while its `when` cannot be read, it is inactive.
  `load_content` marks such stages after the personas are read.
- **A side effect, accepted:** a stage that only restricts (say `chat = "mute"`) becomes strict too once the
  knowledge file names it, so with an unread `when` it no longer applies. This is the safe direction for spoilers
  (nothing opens), and an author who wants a restriction to hold while unread keeps it on a stage the knowledge file
  does not name.
- **What moved in the fixtures:** the CI fixture persona's own stake in the castle's fall is the news segment
  `castle` of its knowledge file; its unlock golden and the hand-written table gained that unit at the eight states
  after the fall. The both-ways tests of M1 (a persona written the old way and the new way gives the same known set,
  block 5b, since-line and cue) are gone with the old way: they were the proof for the move, and the move is done.
- **Nothing a player reads changed:** every prompt golden, T2 table, cue table and scenario is as it was; the
  shipped content needed no change (Kalé and the Lantern-Keeper moved in M2). Block 3's template lost the line for a
  stage's unlock text, which no shipped persona used.
- **Learned on the way:** a persona's record hash covers its whole file, comments included, and seeded choices (the
  order of autonomy subjects, for one) follow it. Editing a comment in a shipped persona file moved a scenario's
  expectations, so M3 leaves the Lantern-Keeper's file untouched.
- **Not in M3:** storing `fold_trusted`'s two inputs with the playthrough (part 9). It needs the store, not the
  content schema, so it is its own small slice, **P1**, after K7 and before D1; its files are named to the Engine
  session first.
- **Next:** K7 (part 11), then P1, then D1.

## 11. K7 as built (2026-12-04): memory criteria

Proposal 0008, as the owner decided it (O188 to O190): an NPC's own segments may wait on what the NPC remembers of
the Tarnished.

- **Four terms** in a `when` of a `known` or `self` segment of an NPC's own file: `met >= n`, `attacked >= n`,
  `beside >= n`, `saw_fall >= n`, with n from 1 to 999. They join the other terms with `&&`, `||`, `!` and brackets.
  Anywhere else (the library, a `news` segment, a stage of a persona's track, the world files) the file is refused
  at load, with words that say where such a term may stand.
- **Read once.** A conversation takes the four counts from the store as it opens and holds them to its last line;
  an own line reads them as they stand. With no memory to read (memory off, the save's choice unanswered, after
  Forget, a new journey) every count is 0: the NPC meets a stranger.
- **Only narrowing.** The lints read every memory term in the unit's favour: where it stands plainly it holds, and
  where it stands under `!` it fails, so each criterion reads as the most any memory could open. KN5 therefore takes
  a chain of memory terms alone for no criterion (a unit of spoiler 1 or more still needs a flag, a stage or a piece
  of news), KN7 counts the `always` units a memory could open together, and the verified-only rule for spoiler 2 or
  more is untouched, since a memory term reads no flag.
- **The unlock golden shows both readings.** Each state lists what a stranger finds; a line that starts with `~` is
  a unit only a memory opens (or another version it gives), as it stands with every term in its favour. The
  hand-written tables stay a stranger's reading, with such units `shut`.
- **Fixtures:** the toll-warden's `back_way` (`met >= 2 && !(attacked >= 1)`) and the fixture persona's `fear`
  (`since('castle_news') && beside >= 1`, a `self` unit of spoiler 1). No shipped file uses a memory term yet.
- **A limit to know:** the consistency warnings (KN3, KN4) are judged in the favouring reading too, so a part that
  is open for a stranger while all its versions wait on a memory is not reported as a gap. The golden shows it.
- **For D1:** MEM §6.5's grammar gains the four terms and where they may stand; MEM §5.4 and NPC §7.3 say the counts
  are read at a conversation's open. **For the review sheet:** its generator marks such a unit with its condition in
  words when the first shipped unit uses one.
- **Next:** D1 (part 12); P1 is with the Engine session to place (its files are the store's).

## 12. D1: the designs folded as built (2026-12-04)

The design documents now describe the knowledge system as M1 to M3 and K7 built it, where before they held the old
knowledge base (one list of entries with `who` and `requires`, keyed from the persona file).

- **MEM §5** is rewritten: the library and an NPC's own file (§5.1), what is open for an NPC (§5.2), selection per
  turn with the own-text-first order, the aliases file as a list of `[[alias]]` tables and the lesson on topic words
  (§5.4), rendering and `shown_context` (§5.5), and the checks (§5.6: KN1 to KN10, the unlock golden).
- **MEM §6.4, §6.5, §7.4:** the modes table; `during()`, `since()` and the four memory terms in the grammar, with
  where each term may stand; each criterion of a list passing the verified-only rule on its own (O173).
- **MEM §12.2, §12.5 and the lints:** ties and own stakes as `news` segments of the knowledge file; `known(P)`'s Own
  path reading them; W9 and W11 reworded; the fixture persona's description.
- **NPC §3.1, §3.2, §3.4 to §3.6, §4.5, §7.3:** the four retired keys as rows that say where their content went;
  the stage rule for a stage the knowledge file names; Kalé's, the Lantern-Keeper's and Blaidd's examples in the
  built form; a character's own knowledge file; blocks 3 and 7 and the trim order.
- **DESIGN §7.3, §7.8, §8.3, §10.4, §10.6** and game-data's E-9: the same, in overview.

Two things the fold made plain, both for when the later personas are authored (after S6):

- **One item, one `news` segment per file.** The older examples gave Blaidd a tie with a narrow `when` for his line
  beside a stage's `knows` for his stake in the same news. As built that is one own segment, whose line holds as long
  as the stake. If a persona needs the two apart, the rule is widened then: a tie and an own stake on one item, or
  versions on a `news` segment's text.
- **The illustrative personas of NPC §3.6** other than Blaidd keep their prose and tables; only the keys that no
  longer load were reworded.

Still open with the owner when D1 was folded: the review of the grassland sheet, and the subcategory plan (the
kit's §5). Both were answered the same day (part 13).

## 13. The owner's review of B2, and B3: the first meetings' ground (2026-12-04)

**The review.** The owner answered the grassland sheet and the subcategory plan the same day: both accepted, the
topic words and the references to the game left to the author's judgement (the answer is quoted in
`docs/lore/reviews/B2-grassland.md`). The nine entries and the two NPC files record `review = "B2-grassland"`; a
review's id is its sheet's name. `lint --knowledge --release` passed on the shipped content at that commit.

**B3.** The ground the other five personas are first met on, written before their files exist, so that their links
find it ready (0006 §10 step 3 waits for S6 and for the personas themselves):

| File | Entries | Units | Linked by |
|---|---|---|---|
| `places/stormhill.toml` (new) | `hill`, `tower` | 7 | Kalé: `hill` as fact, `tower` as rumour |
| `places/limgrave.toml` | `river`, `shore` (added) | 4 | Kalé, as rumour |
| `peoples/demi_humans.toml` (new) | `packs` | 4 | Kalé, as rumour |
| `peoples/jars.toml` (new) | `living_jars` | 4 | nobody yet |
| `powers/fingers.toml` (new) | `two_fingers` | 4 | nobody yet |

- Everything is spoiler 0 but what a living jar holds and what poachers do for it, which are spoiler 1 and wait for
  the first Great Rune, as the grassland's well does.
- Each entry leaves out what belongs to a character's own road: who shelters in the shack, who robs by the river,
  who was robbed on the shore. The notes name these under "Leaves out", and they are the test questions' topics.
- **Kalé's file is pending again**, since it links new entries; his own lines did not change. The sheet is
  `docs/lore/reviews/B3-first-meetings.md` and lists only what waits. A release is refused on eight records until
  it is answered (seven entries and his file).
- **Aliases:** six new tables; "wolves" now stands for "wolf" (a topic of the woods' entry and of the hill's
  wolves), and no longer for "howl".
- **Verified by:** the KN lints with no error or warning at the nine fixture states; the unlock golden, which only
  gained lines (270, none changed); 56 of 56 tests, with no prompt golden, T2 table, cue table or scenario moved.
- **The sheet's generator** (kept outside the repository) takes `--pending` and lists only what waits for a review.

**The owner's answer on B3 (the same day):** accepted as written, with the remark that these batches are an example
on selected content and that many more creatures and places are to come, which is so (the kit's §5). The seven
entries and Kalé's file record `review = "B3-first-meetings"`, and a release passes the knowledge lints again.

Nothing was open with the owner then. Part 14 goes on.

## 14. B4: the grassland's neighbours (2026-12-04)

**What waits for a check in game, and what does not.** Asked by the owner the same day. The checks are spike S6
(roadmap S14.1.d, waiting): the owner plays to set moments with the development build recording which of the game's
flags change, so that the catalogue's aliases are verified on a real install. Two things wait for it: any unit of
spoiler 2 or more (O173: an unverified flag never opens one), and the stage tracks of the five later personas,
which their knowledge files read through `during()` and `since()`. General ground at spoiler 0 and 1 waits for
nothing, so the library goes on with it. Lodestar builds the package a run uses; the run is the owner's, and it is
the Engine and Lodestar sessions' to plan.

**B4.** Five entries, 13 units:

| File | Entry | Units | Linked by |
|---|---|---|---|
| `places/weeping_peninsula.toml` | `headland` | 5 | Kalé, as rumour |
| `peoples/soldiery.toml` | `hosts` | 2 | Kalé, as fact |
| `peoples/commoners.toml` | `folk` | 2 | Kalé, as fact |
| `peoples/nobles.toml` | `wandering` | 2 | Kalé, as fact |
| `peoples/misbegotten.toml` | `servants` | 2 | Kalé, as rumour |

- **The primer's level 1, read again.** Where the primer marks a general claim level 1 and the claim names no one
  and gives nothing away (soldiers keep their lords' colours; a few noble houses keep a name), the entry is level
  0, as B2 did for the soldiers at the gate: what is open at every state is level 0 (KN5). Each note says so where
  it does it.
- **The headland has no name in the texts.** The design's documents hold none that a text may use, so the entry
  describes it. The sheet asks the owner whether to name it.
- **One unit at spoiler 1:** the southern castle's rising, on `runes >= 1`.
- **Kalé's file is pending again** (five new links). His three topic segments now give 22 links between them; block 7
  still shows at most three units a turn, chosen by the talk's words.
- **Verified by:** the KN lints with no error or warning; the unlock golden, which only gained lines (241); 56 of
  56 tests; no prompt golden, T2 table, cue table or scenario moved.

**The owner's answers to the sheet's three questions (the same day), and what they changed:**

- **Places are named as the map names them**, regions and their subareas alike (the owner's words are in the kit's
  §1 and on the sheet). B4's peninsula and castle are named. B2's and B3's reviewed texts keep their wording until
  a naming pass of their own (N1, below); meanwhile nine aliases let the map's names find them.
- **The castle's rising is open from the start** (spoiler 0): it is under way before the Tarnished arrives. B4 now
  has no unit above spoiler 0.
- **The Shattering is the shared reason**, given as general context; how one character lives through it is its bio
  and the model's voice. A sixth entry, `history/shattering` (`war`, four units), says what broke and that all live
  in its wake, and nothing of who, why, death's cause or children. The common folk's line names it. Kalé links its
  base and wake as fact, and the lingering old and the queen's absence as rumour.
- B4 is therefore six entries, 17 units; the unlock golden only gained lines; 56 of 56 tests.

**N1, proposed: the map's names in B2's and B3's texts.** It rewords reviewed units (Stormveil Castle, Stormhill,
the Mistwood, the Church of Elleh, Stormgate), among them Kalé's always-shown line on the roads, so it moves the
prompt goldens' block 7 and needs the Engine session's window and a sheet of its own.

Open with the owner: the B4 sheet in its second form (`docs/lore/reviews/B4-neighbours.md`). Next general
ground, by nearness to the grassland: `places/liurnia` and `places/caelid` as rumour from afar, `beasts`, and
`customs/roads`; the later personas' own files when spike S6 and their stage tracks are in hand.

## 15. B5: the lands beyond and the beasts of the first roads (2026-12-04)

Built while N1 waits for the Engine session's base commit, to go up with it as one milestone.

| File | Entry | Units | Linked by |
|---|---|---|---|
| `places/liurnia.toml` | `lake_country` | 4 | Kalé: three as rumour; `cliff_path` as fact, for a customer come back |
| `places/caelid.toml` | `rot_country` | 3 | Kalé: the first line, as rumour |
| `beasts/wolves_and_hounds.toml` | `wolves` | 2 | nobody yet |
| `beasts/bears.toml` | `bears` | 2 | nobody yet |
| `beasts/dragons.toml` | `dragons` | 2 | nobody yet |

- **A region told from afar is level 0** where it names no one and gives no cause: what the grassland says of
  Liurnia and Caelid. One unit is level 1 (the eating of dragons' hearts, on `runes >= 1`).
- **The first memory criterion in shipped content.** Kalé's segment `back_way` has `when = ["met >= 2"]` and links
  the cliff path past the castle. The unlock golden lists it under `~` at every state, and the sheet's generator
  now prints a segment's condition in words.
- **The cap of 64 linked units per file (0006 §5) was met in practice.** With every B5 entry linked, Kalé reached
  65 and the compile refused it. He now links 57: the first lines of the two regions, and no beasts. It is the
  design working as meant, and it sets the method for what follows: the library grows ahead of the roster, and an
  entry may wait for the character who would speak of it. KN9 already reports entries that nobody links.
- **Beasts have no primer section**, so their notes rest on general knowledge alone and stay at level 0 but for the
  one unit above.
- **Verified by:** the KN lints with no error or warning; the unlock golden, which only gained lines (90); 56 of
  56 tests; no prompt golden, T2 table, cue table or scenario moved.

Twenty-seven entries in all: sixteen reviewed, eleven waiting on two sheets (B4's and B5's).

Open with the owner: the B4 sheet in its second form and the B5 sheet (`docs/lore/reviews/B5-beyond.md`). Next:
N1 on the Engine session's base commit.


## 16. N1: the map's names in B2's and B3's lines (2026-12-04)

O191 names places as the map names them. B4 and B5 were written so; N1 brings the lines written before the ruling
into line with it, on the Engine session's base commit (09958b0), and changes nothing but wording.

| File | Entries reworded | Units reworded | Names |
|---|---|---|---|
| `places/limgrave.toml` | `roads`, `east_woods`, `castle`, `church`, `river` | 16 | Stormveil Castle, the Stormgate, Agheel Lake, the Mistwood, the Bridge of Sacrifice, the Weeping Peninsula, the Church of Elleh |
| `places/stormhill.toml` | `hill`, `tower` | 7 | Stormhill, the Stormgate, Stormveil Castle, the Divine Tower of Limgrave |

- **A reworded entry waits for its review again** (0006 §9.2): the seven are `pending`, on the sheet
  `docs/lore/reviews/N1-names.md`, which shows each unit as it was and as it is. `lore.places.limgrave.shore` and
  three units of the reworded entries did not change.
- **Only texts, entry lexicons and reviews changed**, checked by comparing the two files with those three fields
  left out: ids, topics, conditions, spoiler levels, sources and links are equal. Stormhill joined the public
  lexicon as a region's name; the sites' names are in their entries' own lexicons (KN8). The alias tables that
  lead a map name to an entry's topic stay: a player who says the name finds the line as before.
- **The names are longer than the descriptions were, and block 7 has a cap.** The first wording cost one topic line
  in two of the pilot's prompts, so three lines were tightened (`roads`, `roads#lie`, `tower#reach`) until every
  prompt showed the same units as before. Block 7 now stands at 251, 275 and 274 of 280 in the pilot's three
  prompt goldens (from 256, 276 and 279).
- **Characters' own lines are not part of the pass.** Kalé's news line still says "the castle on the cliffs": a
  character's own line is its voice and its file's review, and the sheet asks the owner whether to name those too.
- **What moved:** the unlock golden (texts only, the same units at every state); the three pilot prompt goldens,
  each with its line in `CHANGES.md`; every item of the C11 and C14 jobpacks, in block 7's knowledge lines alone,
  with the same number of units in each (compared item by item, before and after). The packs already run stay
  M2's baseline. No T2 table, cue table or scenario moved.
- **Verified by:** the KN lints with no error or warning; a release lint that now refuses 19 records (B4's, B5's,
  N1's seven and Kalé's file); 56 of 56 tests; the core tests under Wine; the core tests' build under clang-cl.

Twenty-seven entries in all: nine reviewed, eighteen waiting on three sheets (B4's, B5's and N1's).

Open with the owner: the three sheets. Next, with the v0.5 personas and spike S6: their knowledge files, and the
entries they need.

## 17. The owner's review of B4, B5 and N1 (2026-12-04)

The owner answered the three waiting sheets together: "The docs look okay to me." Each sheet quotes it and says how
it was read.

- **Recorded as** `review = "B4-neighbours"` on B4's six entries, `"B5-beyond"` on B5's five and on Kalé's
  knowledge file (that sheet shows his file whole), and `"N1-names"` on the seven entries N1 reworded. The nine
  entries of B2 and B3 that N1 left alone keep their first sheets' names.
- **The two questions the sheets asked stand as built**, since no change was asked: `back_way` opens at the second
  meeting, and the characters' own lines keep their wording (Kalé's news line says "the castle on the cliffs").
- **A release lint passes on the shipped content again** (KN10): twenty-seven entries and two NPC files, none
  waiting. Texts did not change, so no golden moved.

Twenty-seven entries in all, every one reviewed. Next, with the v0.5 personas and spike S6: their knowledge files,
and the entries they need (`places/roundtable`, `peoples/recusants`, deeper Liurnia and Caelid).

## 18. B6: what everyone knows (2026-12-04)

The library grows ahead of the roster (part 15): general ground at spoiler 0 and 1 needs no check in game and no
persona, so it is written while the v0.5 personas and spike S6 wait. B6 is the ground under every conversation,
the answers to a newcomer's first questions.

| File | Entry | Units | Linked by |
|---|---|---|---|
| `powers/erdtree.toml` | `tree` | 3 | Kalé: the first line, as fact |
| `powers/ring_and_runes.toml` | `ring` | 3 | Kalé: the first line and the Great Runes, as fact |
| `powers/golden_order.toml` | `order` | 3 | Kalé: the first line, as fact |
| `powers/sorcery.toml` | `glintstone` | 2 | nobody yet |
| `customs/burial.toml` | `rites` | 4 | nobody yet |
| `beasts/the_dead.toml` | `risen` | 3 | nobody yet |

- **No one is named.** The queen is "the queen", as `history/shattering` has her, and the Great Runes' holders are
  "the queen's children". The public lexicon gains Golden, Order, Great, Rune and Runes: two names anyone says from
  the first hour. A character's name in the public lexicon is a larger step and is not taken here.
- **Four units are level 1**, each on `runes >= 1`: the capital's sealed gates, the faith's hunters, the older rites
  of death, and the faith's name for the risen dead.
- **Some lines are a level lower than the primer holds them**, by the method of B4 and B5, and each note says so
  where it does: a general thing that names no one and is seen or said from the first hour is level 0.
- **Kalé links four units in a new segment, `old_order`**, and stands at 61 of 64. His file is pending again. The
  Lantern-Keeper is a test persona and links nothing of the library, so that its prompt tests stay still.
- **Topics were kept away from common words** (`faith` is the one exception, kept so that a question about the
  land's faith finds its line): `grave`, `bones`, `spirit` and `shade` were dropped for `graveyard`, `undead`,
  `phantom` and `pale shade`.
- **What moved:** the unlock golden gained 72 lines (the four linked units at each of nine states) and lost none;
  no prompt golden moved; of the C11 and C14 jobpacks' 86 items one moved, C14's `f04` ("What's become of the
  great tree?"), whose prompt now holds the Erdtree's first line among what Kalé knows. No T2 table, cue table or
  scenario moved.
- **Verified by:** the KN lints with no error or warning; a release lint that refuses seven records (B6's six
  entries and Kalé's file); 56 of 56 tests; the core tests under Wine; the core tests' build under clang-cl.

Thirty-three entries in all: twenty-seven reviewed, six waiting on B6's sheet (`docs/lore/reviews/B6-basics.md`).

## 19. The owner's review of B6 (2026-12-04)

Told that B6's sheet was the one thing waiting on them, the owner answered: "yea that's fine, carry on". Read as
the sheet accepted as written, and the owner was told so. Recorded as `review = "B6-basics"` on the six entries and
on Kalé's knowledge file. No text changed, so no golden moved, and a release lint passes on the shipped content
again: thirty-three entries and two NPC files, none waiting. `feat/lore` took `feat/engine` 382820f (GraceUI's pin)
by a merge before the commit, as the Engine session asked.

## 20. B7: the Tarnished's own ground and the small beasts of the first roads (2026-12-04)

General ground again, written ahead of the roster: what the v0.5 personas' first meetings will stand on (where
Tarnished gather, the hunters among them, the ashes they call on), and the beasts of the first hours.

| File | Entry | Units | Linked by |
|---|---|---|---|
| `places/roundtable.toml` | `hold` | 4 | nobody yet |
| `peoples/recusants.toml` | `hunters_of_kin` | 2 | nobody yet |
| `powers/spirits.toml` | `ashes` | 2 | nobody yet |
| `beasts/shore_and_marsh.toml` | `shallows` | 2 | nobody yet |
| `beasts/vermin.toml` | `vermin` | 2 | nobody yet |
| `beasts/birds.toml` | `birds` | 2 | nobody yet |

- **No NPC file changes.** Kalé stands at 61 of 64 and keeps his last three links for what is most his own, so this
  batch moves nothing a character says: no prompt golden, no unlock golden line, no C11 or C14 item (both jobpacks
  byte-identical to B6's).
- **The cap of 64 is now an open question** sent to the Engine session for an O-number: keep it, raise it to 128
  (recommended), or add a set of common units that every profile gets by topic. Until it is answered the library
  grows unlinked.
- **An entry may be level 1 as a whole.** `peoples/recusants` has `when = ["runes >= 1"]` on the entry itself: at
  the start the hunters of Tarnished are only B2's rumour (`powers/grace`, `tarnished#hunters`).
- **The Hold's later changes wait for verified flags** (level 2 and above; spike S6). Its entry holds what Tarnished
  say of it before them, and names no one in it.
- **Topics were tightened after the first draft** (`letter`, `guide` and `bell` gave way to `manor's letter`,
  `hold's folk` and `spirit bell`), since each will one day be matched against ordinary talk.
- **Verified by:** the KN lints with no error or warning; a release lint that refuses six records; 56 of 56 tests;
  the core tests under Wine; the core tests' build under clang-cl.

Thirty-nine entries in all: thirty-three reviewed, six waiting on B7's sheet
(`docs/lore/reviews/B7-tarnished-ground.md`).

## 21. The review is delegated; KN11 (2026-12-04)

**The owner's ruling on reviews.** "Don't need to ask me about approving descriptions, my input is needed for
doubts and complex decisions." Read as: Lore reviews each batch's descriptions itself and records the review by
its sheet's name; a sheet stays each batch's record and is no longer sent for approval. The owner is asked, as a
question with a recommendation, only where there is a doubt or a complex decision; the kit's §4 step 7 lists what
counts (a first use of a character's name, a unit of spoiler 2 or more, uncertain or disputed lore, anything that
bends a rule, a change of format, cap or method). Sent to the Engine session to be recorded as a decision, since
it amends who reviews under PL12 and proposal 0006 §9.2.

**B7 reviewed on that footing.** Its fourteen units were read again by §9.2's question and recorded as
`review = "B7-tarnished-ground"`; the sheet says who reviewed. Thirty-nine entries and two NPC files, none waiting;
a release lint passes on the shipped content.

**KN11, the alias lint** (WHY§903; agreed with the Engine session). One word of the Tarnished's under two alias
tables, compared as the matcher compares it (a plural's ending aside): an error where the tables name different
topics, a warning where they name the same topic or one table says it twice. `same_topic()` beside `topic_in()`
gives the lint the matcher's own comparison, and a table keeps its line for the finding, which names indices and
never a word of the file. On its first run it found one in the shipped file (`cost` beside `costs`, B2's), which
is removed; nothing else moved: the unlock golden and both jobpacks are byte-identical.

**Open with the owner: O192**, the cap of 64 library links to a character's file. Recommended: 128 now, and a
shared set of common units asked again with the roster's first batch.

## 22. O192 answered: 128 links; K2, the general ground Kalé takes (2026-12-04)

**O192.** Told that the limit would be raised from 64 to 128 library lines per character unless they said
otherwise (the recommended answer), the owner wrote "carry on". `kLinkedUnitsMax` is 128, the loader's message is
built from it, and its test holds the boundary (fifteen further entries of eight parts stay within it beside the
fixture's own links; seventeen pass it). Proposal 0006 §5 and MEM §12 say 128. The other half of the
recommendation, a shared set of common units that many files could take by one link, is asked again with the
roster's first batch, when there is more than one file to show what is common.

**K2: Kalé takes the general ground he had no room for.** Thirty-eight lines, to 99 of 128: the church he camps in
and its anvil; the beasts of the road and the walking dead, as fact; how the faith buries its dead, how folk pray
and grace as those who are not Tarnished know it, as fact; and, as rumour, Caelid's beasts and fires, what his
Tarnished customers tell (the Hold, the Fingers and their maidens, the gold light, the ashes, that there are
recusants) and the wonders travellers speak of (sorcery, the lesser trees, dragons, the living jars). Two lines are
at spoiler 1 and wait for the first Great Rune. The sheet, `docs/lore/reviews/K2-kale-general.md`, lists every
line and what was left out on purpose; Lore reviewed it under O194, with no doubt to raise.

**A rule found while checking.** A part answers to its entry's topics as well as its own, and at an equal score
the higher priority wins; so the new rumour of the lesser trees took the Erdtree's own line on "the great tree" in
two C14 items until its segment ranked below B6's. A segment of general ground now ranks at or below the segment
that holds the local line or the entry's first line (the kit, §4 step 5). With that, no C11 or C14 item moves and
no prompt golden changes. No lint enforces it: Kalé's `back_way` ranks its part above its entry's first line on
purpose (what he tells a customer who has come back), so the order is the author's to choose and the job packs'
to show.

**One search word tightened.** `guidance#rest` was found by "rest" and "gathers", which are said of other things;
it is found by "resting", "to rest", "can rest" and "site of grace" now. The text and B2's review stand.

**Next.** More general ground at spoiler 0 and 1, ahead of the roster. Spoiler 2 and above, and the v0.5
personas' files, still wait for the in-game check of flags (S14.1.d) and the personas.

## 23. B8: the land's ways and works (2026-12-04)

**Seven entries, 18 units, at spoiler 0 and 1**, each from its research note: the trolls (`peoples/giants`), the
scarlet rot as a sickness (`powers/rot`), the Evergaols (`customs/law`), smithing, the mine tunnels and what
travellers make (`things/crafts`), the roads by night (`customs/roads`), the roadside churches
(`customs/faith`), and the wild herds (`beasts/grazers`). Forty-six entries in thirty-eight files. `customs/law`
and `beasts/grazers` are added to the kit's first plan of subcategories; `things` has its first file. Two units
wait for the first Great Rune (how the rot came; the trolls' side in the giants' war); no one is named, and
"Evergaol" is the map's word (O191).

**Reviewed by Lore (O194)**, on `docs/lore/reviews/B8-ways-and-works.md`. Six lines were reworded in the review
because each said more than anything holds (a cause, a number, a history that was ours): the sheet lists them. It
is B7's fault of the singing bats again, so the review now asks of every clause "what holds this?" before the
build, not after a peer's question.

**Kalé links fifteen** (114 of 128): the herds, the trolls, the night roads, the churches, smithing and making as
fact; the rot as a sickness and the gaols as rumour. His new segment and links rank at or below the local lines.
No C11 or C14 item moves, no prompt golden changes, and the unlock golden only gains.

**The cap again.** One file is at 114 of 128 after two batches of general ground, which is the case for O192's
(c): a shared set of common units that a file takes by one link. It goes to the owner with the roster's first
batch, as agreed; until then Kalé's remaining room is kept for what is his own.

**Next.** General ground still to write at spoiler 0 and 1: the lake country's and the peninsula's own customs,
the sorcerers and the clergy as peoples, war as the land wages it now. Spoiler 2 and above, and the v0.5
personas' files, wait for the in-game check of flags (S14.1.d) and the personas.

## 24. B9: peoples apart and the land at war (2026-12-04)

**Six entries, 15 units, at spoiler 0 and 1**: the academy's sorcerers (`peoples/sorcerers`), the omens
(`peoples/omens`), the albinaurics (`peoples/albinaurics`), how the hosts hold their ground (`customs/war`), the
drifting jellyfish and the Tarnished's steed (`beasts/spirit_beasts`), and the stars and the moon
(`powers/moon_and_stars`). Fifty-two entries in forty-four files. Seven units wait for the first Great Rune; no
one is named. Reviewed by Lore (O194) on `docs/lore/reviews/B9-peoples-apart.md`; two lines were reworded there.

**Nobody links them.** Kalé keeps his room, so nothing a character says changes: the unlock golden and both job
packs are unchanged. With B7's unlinked units these wait for the roster, which is where O192's (c) is asked.

**Where the general ground stands.** At spoiler 0 and 1 the library now holds the first three regions and the
two beyond as rumour, the Hold, twelve peoples, nine powers, six customs, nine kinds of beast, one file of things
and the Shattering. What is left at these levels is thin without names (the houses under `figures`, the ages under
`history`) or without the game's item names (`things`): both are questions for the owner when the roster needs
them, not ground to write around. The next batches are better spent on the roster's first characters, once the
personas arrive, than on more unlinked ground.

**A seventh rewording in B8, after its merge.** The Engine session asked what holds "Few priests are left ... those
who still pray do it alone" (`churches#priests`); nothing does, so the line says what is seen: most churches have no
priest now, and stand open to whoever passes. The review's question caught six such clauses and missed this one.

**Three more in B9, the same way.** "Sends few of them out", "Some Tarnished ride" and "Common folk cast them
out" each claimed more than is held; the sheet lists what they say now. Two of the three came from the primer:
a primer claim labelled GK is still to be asked "what holds this?" before it becomes a line.

## 25. The five personas after Kalé: what waits on what (2026-12-04)

The Engine session named the next work: knowledge files for Boc, Alexander, Blaidd, Patches and Varré, Boc first.
Three things stand before a file can land:

1. **The names** (asked 2026-12-04; answered the same day): "I would like to give freedom with names, make the LLM
   aware which part is the name and the rest is title, and it can choose to use it or just mention name." So lines
   may name the six; each character's data holds name and title apart (the persona files', so the Engine
   session's), the prompt marks which is which, and the speaker chooses. Our own lines use the plain name.
2. **A persona file for each** (the Engine session's): the loader reads a knowledge file only for an id that has a
   profile. Stubs are asked for; the full files follow O193's answer.
3. **A stage track** for anything that changes with a character's steps. Until then a file holds only what is true
   of the character at every stage; the rest is listed in each note under "Waits". Later steps need S6.

Boc's note and draft are in `docs/authoring/lore/npcs/boc.md`: his craft and his kin in his own words, nine links
as fact and five as rumour (nineteen units), and what waits. Notes for NPC files live under `npcs/` beside the
library's categories.

## 26. P1: Boc's first knowledge file (2026-12-05)

With his persona file merged (an unbound draft, one stage: the sea cave) and the names answered (O196), the draft
became `knowledge/npcs/boc.toml`: his craft always, his kin in his own words, nine library lines as fact and nine
as rumour, all at spoiler 0. Reviewed by Lore (O194) on `docs/lore/reviews/P1-boc.md`; the review cut one clause
and moved the road and its soldiers from seen to heard. The pilot's override index lists him as the shipped one
does, since it replaces that index whole. No C11 or C14 item moves.

**What his file still owes**, in order: one segment each for his three labelled steps, when his stage track exists
(S14.1.c); the lake country's lines as fact from his third step; `golden_order#scorn` with the stage it belongs to;
his later steps after the check of flags in game (S14.1.d).

**Next:** Alexander, Blaidd, Patches and Varré, each as a note and draft under `docs/authoring/lore/npcs/` until its
persona file exists (those wait on O193 with the Engine session).

## 27. Notes and drafts for the other four personas (2026-12-05)

`docs/authoring/lore/npcs/` now holds a note and a draft file for Alexander, Blaidd, Patches and Varré, each by
the same rule as Boc's: only what is true of the character at every stage, with what waits listed. Their links
resolve against the library as it stands (24, 26, 29 and 29 units). Three things the drafts settle the same way:

- A character links nothing that tells of itself or its own people as a stranger would (the jars for Alexander,
  the Mistwood's howl for Blaidd, the travellers waylaid on the river for Patches).
- Whom a character serves, where that is level 2, appears nowhere, not even as a hint (Blaidd, Varré, and
  Patches' later ties).
- Own lines are few: most of what a character says of itself at the start is its persona's or a stage's. Blaidd
  and Varré have none until their tracks exist.

Each draft lands when its persona file does (the Engine session's, after O193), with a sheet of its own.

## 28. B10: the queen's house, by name (2026-12-05)

The first batch of `figures`, now that names are free to use (O196): the queen, the castle's lord, the first lord,
the first of the dead, the general of the east and the queen of the lake's academy, each by plain name, and the battle
in the east with its two names. Seven entries, eleven units, spoiler 0 and 1; fifty-nine entries in all. Reviewed by
Lore (O194) on `docs/lore/reviews/B10-the-queens-house.md`.

- **Names by level.** Marika and Godrick at level 0 (the game gives both at once); the rest at level 1. Names that
  are part of a reveal, or have nothing to say below level 2, are held back and come with their stages. The sheet
  tells the owner of the one judgement (Godrick's name at 0).
- **Three figures carry their news:** a line before and a line after the fall, read by the world stage's criterion.
  B9's line of the stilled stars gained the same.
- **Kalé** links seven of the eleven (121 of 128). The queen's lines rank at 30, below the lines of any talk of
  queens. Eleven job-pack items gain a line and none loses one.
- **No title in the data for a figure yet.** Lines use the plain name. A title field for figures, like the
  personas', is the Engine session's to decide; `about` waits for the roster to hold these as characters.

**Next:** the rest of `figures` and `history` at levels 0 and 1 as each name's stage allows; the four drafted
knowledge files when their personas land.

## 29. B11: the lands further on (2026-12-05)

Places beyond the lake country's southern shore, as a traveller tells them: the academy by name and its sealed gates
(spoiler 0); the manor in the north-west, the great lift, the plateau and the hard way up to it, the capital from
outside, the burnt mountain, the dragons' high country and the rivers under the land (spoiler 1). Eight entries,
twelve units; sixty-seven entries in all. Reviewed by Lore (O194) on `docs/lore/reviews/B11-the-lands-further-on.md`.

- **What holds a place's line** is the map (names and where things lie, O191) or what any traveller sees or meets.
  One primer claim that neither bears out was struck from the primer.
- **Each name is in its entry's own lexicon.** The public lexicon keeps to what anyone says in the first hour.
- **Nobody links these yet.** They are for the characters who travel: nothing moves in the golden or the packs.

**Still unwritten at levels 0 and 1:** the castle from within; the mountaintops and the far north; the peoples of the
faith and the hunters; the dead who live; the yellow madness and the reddened fingers. The fire of the giants is
held back for now: its one line points at the journey's turn.

## 30. O193 answered: Lore writes what each persona is and whom it serves (2026-12-05)

The owner: "personas' race and allegiance fields (O193) you can go for it since it falls close to your work, but let
engine know". The Engine session was told at once and builds the fields; Lore writes the values. The first set, for
Kalé, Boc, the four drafted personas and the test persona, is on `docs/lore/reviews/F1-what-they-are.md`.

- **First meeting only.** What a stranger sees, and what the character would tell one. A hidden loyalty is written
  nowhere on the sheet and gets no tag; it waits for the character's verified stage.
- **From now on** each persona's and each roster bio's values come with its knowledge file, on that file's sheet.
- **Waits on the Engine session:** the fields' names and limits, the two new race words, and who writes the values
  into the persona files.

## 31. B12: the feared, and the castle within (2026-12-05)

The last general ground at spoiler 0 and 1 that the notes held unwritten: the monks of flame and the perfumers
(`peoples/clergy`), the Tarnished who hunt their own as red phantoms (`peoples/invaders`, named for what their quarry
sees), the yellow madness (`powers/frenzy`), and Stormveil Castle within its gate (`places/stormveil`). Five entries,
eight units; seventy-two entries in all. Reviewed by Lore (O194) on `docs/lore/reviews/B12-the-feared.md`. Kalé takes
one line, how the castle's gate is held, as rumour (122 of 128); nothing moves in the job packs.

The four drafted knowledge files (`docs/authoring/lore/npcs/`) gained the links B10 to B12 make theirs, each with a
dated Later line: the castle's lord by name for all four, the queen's name for Varré, the general and the battle in
the east for Alexander, the academy by name for Blaidd, the castle's gate for Patches.

**What is left at levels 0 and 1** is small: the mountaintops and the far north as seen from afar, the lake
country's and the peninsula's own customs. From here the library grows with the roster and its stages: spoiler 2 and
above waits for the check of flags in game (S14.1.d).

## 32. B13: things by the wayside (2026-12-05)

What a traveller meets on the road and what a Tarnished carries, told as it is seen: the map pillars, the pointing
figures, the gates of light, the snare chests, the walking tombs (a new subcategory, `things/wayside`), the flasks
of tears, the imp-sealed doors and the scarabs, all at spoiler 0; dragon communion and the Crucible knights at
spoiler 1. Ten entries, eleven units; eighty-two entries in all. Reviewed by Lore (O194) on
`docs/lore/reviews/B13-things-by-the-wayside.md`. Kalé takes three (125 of 128); nothing moves in the job packs.

- **A seventh primer note, `primer/things.md`.** Our research documents hold none of this ground. The claims went
  into the primer first, labelled general knowledge and kept to what any traveller plainly sees or meets, so that
  the library's lines rest on our own notes as before.
- **Kalé is nearly full.** With three places left, what he takes from here is chosen one line at a time; the shared
  set of common lines (O192 (c)) comes up with the roster's first batch.

## 33. The common set, measured (2026-12-05)

O192 raised the cap and left one option open: (c) a set of common units every profile gets by topic without linking
them, to be judged "with the roster's first batch". Six files exist, two shipped (Kalé, Boc) and four drafted
(Alexander, Blaidd, Patches, Varré), all of the grassland. What they share:

| File | Library units linked | Also in four or more of the six | Also in three or more |
|---|---|---|---|
| Kalé | 87 | 9 | 17 |
| Boc | 15 | 5 | 9 |
| Alexander | 20 | 8 | 10 |
| Blaidd | 20 | 8 | 11 |
| Patches | 21 | 7 | 13 |
| Varré | 18 | 6 | 7 |

- **Little is common, and it is the region's.** Of 58 entries linked, three are linked by all six (the grassland's
  roads, its castle, what a Tarnished is) and nine by four or more. A character of the lake country would share
  other lines: there is no set that "everyone" holds beyond a handful.
- **The same line is not held the same way.** Of the 17 units three or more files link, 8 are a fact to some and a
  rumour to others, and only 3 are held alike (certainty, rank and mode) by all their holders. How a character holds
  a line is what its link's segment says, and what a common set would flatten.
- **The cap presses on one file.** Kalé's is wide by his trade (125 of 128); the others link 15 to 21.
- **The basics are written first.** The ground at spoiler 0 and 1 stands before the roster does, so the case in
  which one shared list saves work, a new basic line to hand to many files, will be rare.

**Lore's recommendation: do not build (c).** Plain links stay the one way a unit reaches a character (O179), which
is also what grounding asks (O86): every line a character can say was put in its file for it and reviewed there.
The repetition costs about eight link names a file, and the kit now holds the grassland's starting list (§4.1
there), copied and then judged line by line. Should a region's files later prove to link a dozen or more units
alike in every respect, the remedy to propose is a named list that a segment links by name, the certainty staying
the segment's; never a set that arrives unlinked. The question goes to the owner through the Engine session.

**Later (2026-12-05).** With the nine drafts of part 34 the count is fifteen files and 66 entries linked: two
entries are in every file (the castle on the cliffs, what a Tarnished is) and six in twelve or more. The finding
stands.

## 34. Nine more drafts: the storm-hill, the castle and the headland (2026-12-05)

While the persona fields of O193 are being built, the next characters a player meets were drafted in
`docs/authoring/lore/npcs/`, in the shape of the first four: Yura, Roderika, Gostoc, Rogier, Nepheli Loux, Kenneth
Haight, Bernahl, Irina and Edgar. Each draft holds what our documents say of the character, the two fields and the
tags of O193 by F1's rules (the first meeting only), the links held as fact and as rumour, what is left out and
why, what waits for the stage track and for S6, and the draft file itself.

- **Checked as real files.** In a scratch copy of the content, with stand-in profiles, the nine lint clean beside
  the three shipped files (12 NPC files, no error or warning). They link 18 to 45 units each.
- **Links only.** None has a line of its own yet: with no stage track, a line must be true of the character at
  every step and held as surely at each, and nearly everything these nine would say of themselves is a step's.
  For the same reason a link whose certainty changes along the road waits (the hold is hearsay to Roderika in her
  shack and her home later).
- **Kept out on purpose.** A line told of the character as others tell it (the hunters of bloody fingers for Yura);
  a hidden loyalty's ground (the recusants for Bernahl, the yellow madness for Edgar); and, for Nepheli Loux, the
  first lord's line, so that nothing in her prompts sets his name beside hers.
- **Questions these raise for the Engine session:** Gostoc's faction tag (`castle_garrison` only if a tag does not
  make him the soldiers' ally in a fight); whether the voice that later speaks through Yura, and Edgar the avenger,
  are second profiles; `Haight` in Kenneth Haight's own lexicon.
- **A gap found.** Two of the nine trade in the arts of battle, and the library has no entry for them: the next
  batch's.

## 35. B14: arts and signs (2026-12-05)

The gap part 34 found, filled: the arts of battle (`things/crafts`), the gold signs that call a helper to one fight
(`customs/oaths`, a new file) and the winds that lift a rider (`things/wayside`), all at spoiler 0. Three entries,
three units; eighty-five entries in all. Reviewed by Lore (O194) on `docs/lore/reviews/B14-arts-and-signs.md`. Kalé
takes two (127 of 128); nothing moves in the job packs. Four of the nine drafts link the new lines.

From here the library grows by what the drafted files show to be missing, a few lines at a time, as these did.

## 36. P2: four on the grassland (2026-12-05)

The Engine session drafted the four remaining personas of v0.5 (Alexander, Blaidd, Patches, Varré) with F1's values
in them, and asked for two things, both on `docs/lore/reviews/P2-four-on-the-grassland.md`:

- **A review of every field of the four persona files.** They pass; seven small rewordings are proposed for the
  Engine session to apply (the files are its own), each for want of something in our notes that holds the wording.
- **Their knowledge files**, landed from the drafts. Two drafted always-lines were cut once the persona files said
  the same; Alexander keeps one line of his own at spoiler 1; the rest is links, 24 to 32 units each. Seven NPC
  files now; the release lint reports nothing.

Nothing of Kalé's, Boc's or the Lantern-Keeper's moves. The unlock golden grew past what the test build could take
as one literal, which a small fix to the build's embedding helper cured; **a golden per character** is the shape
the roster needs, and is the next thing Lore proposes to the Engine session.

**Next:** the stage tracks of the five v0.5 personas as notes (S14.1.c), with placeholder flag aliases until S6
verifies them; the nine drafts of part 34 as their profiles arrive.

## 37. The stage tracks' knowledge side, as notes (2026-12-05)

`docs/authoring/lore/tracks.md`, for S14.1.c: the design already holds each v0.5 persona's stages (NPC §3.6), so the
notes add only what each stage gives the character's knowledge file. Eight rules (the kit's new §4.2 points at them)
and the five personas stage by stage, with drafts at levels 0 and 1 and words only for level 2 and above. Nothing in
content moves: every alias is a placeholder until S6, and a `during()` or `since()` needs its stage to exist first.

Three things the notes raise for the Engine session, whose files they are: Boc's and Alexander's shipped base stages
are not NPC §3.6's base stages (the sea cave is where Boc lies beaten, not where he is first met; Alexander is first
met stuck, not on the road), and Varré's illustrative roads say "your lord" before the stage that reveals the
loyalty. One finding of method: a character's plan against the Tarnished (a trapped chest, a cliff's edge) never
goes in its prompt before it has happened, so two of Patches's steps need flags S6 has yet to find.

The Engine session's answers on the nine drafts are recorded in them: Gostoc's faction tag is `castle_garrison`
(tags are code only); "Haight" needs no lexicon line; one persona per mind is settled by the game's ids at S6, so
Edgar's later self is a late stage of his own file, and the voice that later speaks from Yura's body is a second
persona only if the game gives it a row of its own.

**Next:** the nine drafts as their profiles arrive; the segments of these notes when S14.1.c brings the stages; a
golden per character once the Engine session answers.

## 38. Nine more drafts: the road's other meetings and the hold; B15 (2026-12-05)

While the first nine wait for their profiles, the next nine are drafted the same way under
`docs/authoring/lore/npcs/`: Melina, the witch at the church (Ranni's file, under the name she gives), D, Sellen,
and the hold's people (Fia, Hewg, Enia, Gideon Ofnir, Corhyn). Each holds only what is true of the character at
every stage: 11 to 50 units, all links, no line of their own yet. They lint clean as real files against stand-in
profiles. What each is and whom each serves (O193) is drafted in the note, for the Engine session to take verbatim.

What the drafts raise, for the Engine session and S6:

- **A first meeting under another name.** The witch's persona fields are the stranger's; her own name is held back
  (WHY§945), her house's lines stay unlinked until her stage (tracks.md §1 rule 6), and she gets no race tag yet.
- **New tag values:** `misbegotten` for Hewg, if S1's rows bear it out; factions `golden_order` (D, Corhyn),
  `two_fingers` (Enia) and `roundtable` (Gideon Ofnir), names for the Engine session to settle.
- **A first meeting above level 0.** Enia receives only a rune-bearer, and D's own calling is level 1 in the
  library: by tracks.md §1 rule 4 the persona's own fields say at the first meeting what the library's lines open
  later.
- **Melina's words at the churches** are one stage segment to a place; whether they are lines of ours at all is
  the Engine session's question.

**B15, teachers and tokens.** The gap these drafts found, filled: that sorcery and prayers are taught for runes
(`powers/sorcery`), the drowned village in the grassland's north-east and its boatman (`places/limgrave`), and what
the greatest of the fallen leave for the hold's finger reader (`things/keys_and_tokens`, spoiler 1). Three entries,
five units; eighty-eight entries in all. Reviewed by Lore (O194) on `docs/lore/reviews/B15-teachers-and-tokens.md`.
No NPC file changes and no golden moves.

**Next:** the first nine as their profiles arrive; the stage segments with S14.1.c; then the lake country's first
characters, whose drafts need that region's own starting list (the kit's §4.1).

## 39. A golden per character (2026-12-05)

The unlock golden was one file for the whole roster: 376 KB at seven characters, and one large diff whenever a file
landed. As agreed with the Engine session it is now one file per character
(`tests/knowledge/golden/unlock/<npc>.txt`), listed by an index. The index is the old path,
`tests/knowledge/golden/unlock.txt`, so the check's command is what it was; the seven files together are the old file,
section for section, byte for byte. `golden update` keeps whichever form it finds (`--per-npc` writes this one the
first time), a check compares the index and then each file, and an update removes only a file the old index named. The
index names only files of its own shape (`@ unlock/<id>.txt`, in order by id), and any other line is refused with its
number. The fixtures' golden stays one file. The core's test compares each character's golden with its own embedded
file, so no single literal grows with the roster. No prompt reads any of it: the job packs do not move.

**Next:** the Engine session's nine profiles, each with its knowledge file from part 34's drafts and a golden file
of its own.

## 40. P3: the castle and the headland (2026-12-05)

The Engine session drafted the nine personas of part 34 with their O193 values verbatim, and asked for the same
two things as for P2, both on `docs/lore/reviews/P3-castle-and-headland.md`:

- **A review of every field of the nine persona files**, and of Boc's and Alexander's new base stages (`hiding`,
  `stuck`). They pass; eleven small rewordings are proposed for the Engine session to apply, each for want of
  something in our notes that holds the wording, or because a field read at every stage showed what one stage
  lacks (Boc's sewing things, which have been taken from him when he is first met).
- **Their knowledge files**, landed from the drafts as they stood: links alone, 18 to 47 units each. Sixteen NPC
  files now; the release lint reports nothing. Each lands as one golden file of its own and one index line.

Four of Lore's own O193 values carried words PL5 warns of in other fields (curt, blunt, gruff, terse, cryptic); they
are reworded, two on the sheet for the Engine session and two in the second nine's notes.

The Engine session's answers to the stage-track notes are recorded in `tracks.md`: the five base stages now bear
NPC §3.6's ids, Boc is first met hiding by the road, Alexander stuck, and Varré's roads name no lord before the
stage that reveals him.

**Next:** the second nine (part 38) when their profiles come; the stage segments with S14.1.c; the lake country's
starting list and its first characters.


## 41. B16 and the lake's first six (2026-12-05)

**B16, the lake country from within** (`docs/lore/reviews/B16-the-lake-country-from-within.md`): ten entries,
sixteen units, all level 1: the lake's shallows and drowned towns, its roads, the church on the east heights and
the wedding held there, the two hidden villages, the academy's approaches and its key, the soldiers who hold the
highway, the lake's lobsters, and the old war in a new file (`history/age_of_the_tree`). Ninety-eight entries in
sixty-four files. The kit's §4.1 gains the lake country's starting list, planned from these entries.

**Six drafted files** (`docs/authoring/lore/npcs/`), each with its O193 values, as parts 34 and 38 did for the
eighteen before: Thops (28 units), Miriel (31), Iji (30), Hyetta (15), Rya (12) and Boggart (23). Links alone. Two
new faction words are proposed for the Engine session to settle (`academy`, `carian`), and Miriel has no race word.
Rya's loyalty is hidden at the first meeting and opens with her invitation; Boggart's theft is never in a prompt
before the Tarnished has the necklace from him; Hyetta's file is small and mostly hearsay, since she is blind and
passing through. Sellen's and Gideon Ofnir's drafts take three of B16's lines. All fifteen drafts lint clean as
real files against stand-in profiles (31 NPC files).

**A question found on the way**, sent to the Engine session for a number: every line of a region's own ground is
level 1 and waits on `runes >= 1`, so a Tarnished who came round the castle with no Great Rune finds the lake's
people unable to speak of the lake. The library may not use `region()` today. Lore recommends letting a `places`
entry name its own region as one more criterion; the texts do not change either way.

**Next:** the Engine session's answer and number for that question; the second nine and these six when their
profiles come; the stage segments with S14.1.c, which now have the lake's ground for the stages that stand in it.

## 42. B17 and two of the rot country (2026-12-05)

**B17, the rot country from within** (`docs/lore/reviews/B17-the-rot-country-from-within.md`): six entries, seven
units, all level 1: the swamp at the region's heart, the sealed town and the church behind it, the south road to
the great bridge, the castle beyond it, the dragon cathedral on the south coast, and whose the soldiers in red
are. A hundred and four entries in sixty-four files. The kit's §4.1 gains the rot country's starting list.

**Two drafted files** with their O193 values: Gowry (20 units) and Millicent (13). Gowry's values say only what he
shows; Millicent's file leaves out the line of who brought the rot, since her tie to that one is her road's
reveal. Seventeen drafts now wait for profiles (the second nine, the lake's six, these two); all lint clean as
real files against stand-in profiles.

**Next:** as part 41's. Further regions from within (the plateau, the mountain's road) can follow the same
pattern when a stage or a drafted character needs them.

## 43. O198 decided; Boc read field by field (2026-12-05)

**O198** (part 41's question, numbered by the Engine session): the owner chose (b), in the words "go with b". A
`places.<key>` entry in the library may name its own region as one more criterion, and only that key. The Engine
session builds the parse rule; Lore then adds the criterion to the level-1 `places` entries whose key is a region
(the academy and the castle are regions of their own, so a lake-country line does not open inside them). Entries
outside `places` keep their progress criterion alone.

**P4** (`docs/lore/reviews/P4-boc-field-by-field.md`): Boc's persona file read as a whole at the Engine session's
request, so that it can leave `pending`. Seven small rewordings are proposed: three fields carried the seed of his
level-2 longing, three offered mending while his things are still taken, and Lore's own `what_they_are` gave him a
needle he does not have when first met.

The Engine session merged P3 with its eleven rewordings, B16 and B17, accepted the faction words `academy` and
`carian`, and settled that a race tag says what a stranger sees (Gowry's stays `human`; Miriel has none).

**Next:** the criterion on the region entries when the parse rule lands; the second nine's profiles; O197 with the
owner.

## 44. O198 built: a place opens where the Tarnished stands (2026-12-05)

The Engine session asked Lore to build O198's rule on `feat/lore`, so that the rule, the criterion and the goldens
land as one piece.

**The rule.** In the library, `region('<key>')` is read only in an entry filed under `places/<key>`, and only for
that same key; anywhere else in the library it is refused as before. The key is checked where the library is
loaded, which already knows the regions. A new KN5 check refuses the criterion on library ground of spoiler 2 or
more: it opens level 1 at most.

**The content.** The level-1 `places` entries whose key is a region now read `["runes >= 1", "region('<key>')"]`:
all of `places.liurnia` and `places.caelid` from B11, B16 and B17, the plateau, the heights, the mountain, the
capital, the rivers under the ground, and the stitched part of the castle. Lines that belong to a region but sat
elsewhere moved under its place entries, so that they open the same way:

| Was | Now |
| --- | --- |
| `beasts.shore_and_marsh.lobsters` | `places.liurnia.shallows#lobsters` |
| `peoples.soldiery.lake_garrisons` | `places.liurnia.highways#soldiers` |
| `places.raya_lucaria.approaches`, `things.keys_and_tokens.academy_key` | `places.liurnia.academy_ways` (`#key`, `#key_where`) |
| `peoples.soldiery.redmanes` | `places.caelid.redmane_castle#host` |

Regions match by key alone, so the ways to the academy as seen from the lake are filed under the lake country,
not under the academy. The lake's wars, its queen and the moon stay behind progress alone: they are history and
figures, not ground. The library is a hundred entries in sixty-four files.

**The tests.** A fixture flag state may now name a `region` (a key of `regions.toml`); `lake_no_rune` is the tenth
state: in Liurnia with no Great Rune. Each character's golden gains its section, and shows the lake's ground open
there for those who link it. The C11 and C14 job packs are byte for byte P3's. The drafts under
`docs/authoring/lore/npcs/` and the starting lists (README §4.1, tracks §8) point at the new ids.

**A gap, told to the Engine session.** The running engine does not yet put the Tarnished's region into the flag
state, so in play `region()` reads unknown and stays shut: O198 takes effect in the game once the place group
feeds it. Fixtures and goldens already exercise it.

**Next:** the owner's new direction (2026-12-05): what a character knows is to be built by rule from its profile
(home, faction, people, quests, ties) instead of link by link. A deriver is prototyped and measured against the
sixteen hand-made files first; then a proposal, with the design choices for the owner.

## 45. The second nine reviewed and landed; proposal 0009 (2026-12-05)

**P5** (`docs/lore/reviews/P5-the-second-nine.md`): the Engine session drafted the second nine's profiles from the
notes (Melina, the witch at the church, D, Sellen, Fia, Hewg, Enia, Gideon Ofnir, the scribe). Read field by field:
seven pass as written, and two take one rewording each (a stir of Fia's that leaned towards her hidden cause; a
second `seeks` of Gideon Ofnir's that no note holds). Their nine knowledge files landed from the drafts, links
alone, each with its golden: twenty-five NPC files, and the release lint's nine KN9 reports are gone.

**Proposal 0009** (`docs/proposals/0009-derived-knowledge.md`): the owner's direction that knowledge be built from
what a character is. A prototype's rules give back 97% of the 519 hand links and two to three times as much beside
them. Three questions are with the owner: where the derivation runs, what becomes of the hand links, and the cap
of 128 linked units. Until they are decided the hand method stands, as the nine above show.

**Next:** the owner's answers on 0009, then its two slices; the lake's six and the rot country's two when their
profiles are drafted.

## 46. The owner's answers on 0009; the deriver's first slice; proposal 0010 (2026-12-05)

**The owner's answers.** O199: at load, in the engine. O200: neither option, "the logic should be able to build the
whole knowledge of each important NPC by itself, "what rules don't give" shouldn't be a thing". O201: neither
option, but a picker in SkyrimNet's manner: the full set held for each character, up to ten lines a turn (a
setting) chosen by the subject and the situation, on references that every entry carries. The Engine session
recorded all three and agreed the split.

**Proposal 0009, revised:** one mechanism and no hand link. What is shared from inside (an oath, a people) is an
entry with an `inside` text; what is one character's alone (`self`, news ties, memory lines) stays in its own file,
which links nothing. `[belongs]` is to live in the persona file.

**Proposal 0010, new** (`docs/proposals/0010-the-pick.md`): references on every entry, the situation as keys,
scoring by overlap, up to ten lines. One question for the owner: keys and rules (recommended) or embeddings. The
engine hands the selection the game's ids, and the knowledge model maps them to keys.

**Built (feat/lore):** the deriver's first slice. A knowledge file with `[belongs]` (been, kinds, also, tie) is
given every unit whose `audience` it meets, at load, as segments made there; `knowledge/audience.toml` holds the
kinds and the neighbours; a derived file refuses hand links. Shipped content is unchanged. On a scratch copy with
a first rough set of audiences the lint is clean and the fifteen characters lose 25 open lines of some 520 and
gain two to three times as many; the comparison of goldens is the migration's acceptance check.

**Next:** the migration's data, to no loss (an audience on each entry, a `[belongs]` for each of the twenty-five,
parts' own audiences where a part is narrower); `inside`; `explain`; then 0010's references and scoring once its
question is answered and the engine hands over the situation.

## 47. An audience on every entry; all twenty-four tried as derived (2026-12-05)

**In the content (feat/lore):** each of the hundred entries has a first `audience`, and
`knowledge/audience.toml` holds twenty-one kinds and the regions' neighbours. It is inert until a file has
`[belongs]`: lint, goldens and job packs are unchanged. The kit's §4.3 tells an author how to write one.

**The trial** (a scratch copy, nothing committed): the twenty-four characters with links, each given a `[belongs]`
in place of them. The lint is clean; comparing goldens state by state they lose 19 open lines of some 780, each
named, and hold 37 to 177 units where a hand had given 11 to 130.

**What the trial shows must be settled before a character is switched:**

- *Home is not always the ground one knows.* A persona's `awareness.home` says whose news it hears. Taken as the
  ground it knows at first hand, it gives the witch met at the church all of the grassland as fact. `[belongs]`
  needs its own word for the regions a character knows as its own, defaulting to the home.
- *Breadth wants review.* A character now holds what its kinds give, including lines its note had left out with a
  reason ("a link here would point at it"). Each such reason is read again: either it is a hidden loyalty, which
  an involvement's stage keeps shut, or it was a hand's caution that the unit's own criteria already serve.
- *Certainty by path* differs from the hand's in places (a resident who held a line as rumour); a part's own
  audience says so where it matters.
- *Rumour until a tie opens, then fact,* is not yet possible (a unit is given once); the next slice settles it.

**The picker (0010):** the owner asked that the Engine session double-check how SkyrimNet chooses knowledge
entries (our note: conditions scripted per NPC, then always-inject plus an embedding match) and that the three of
us weigh the arrangement; the owner's own distinction is that knowledge ships with its references while memories
are made in play and need theirs stamped as they are made. Asked of the Engine session; no change until it
answers.

**Next:** `[belongs]` in the persona schema (the Engine session's) with its word for known ground; `inside`
texts; `explain`; then the characters switched group by group, each on a review sheet with its golden's diff.

## 48. The deriver finished but for `inside` texts; the audiences rewritten; the trial loses nothing (2026-12-05)

**O202 decided (the owner).** Knowledge is picked by keys and rules: "Script based recall engine should be fine for
knowledge." Memories keep the tags and references they already get from the memory job, gain subject keys set by
code, and an embedding search is "Later, optional". Proposal 0010 §6 holds both; the Engine session builds the
turn's situation (0010 §2.3) as agreed, with the world affair's id on an event.

**Built on `feat/lore`, in three slices:**

- *A surer copy behind a bond.* A unit the road gives as rumour and a tie gives as fact is held twice; the surer
  open copy shows.
- *`ground`.* The regions a character knows as its own, where that is not its home.
- *`explain`.* Why a character holds a line, or the audience it does not meet.
- *An audience replaces the place rule*; *a tie gives the thing it is a tie to*; *races and factions are checked*
  against `identity/types.toml` through the Engine session's one reader.
- *A tie from `inside`* (a hidden loyalty, or a part that tells of one's own kind): the thing reaches the
  character by that tie alone. This is how tracks rule 6 holds under rules with no exception list.

**The audiences, rewritten** from one question (who in the land knows this without being told, and how surely):
`all` for what no one lacks, the new kind `folk` for the everyday world and for what folk say, callings and
countries for the rest. Still inert in the shipped content.

**The trial (review sheet P6):** all twenty-four keep every line they hold today; 74 certainties differ, each by a
rule; seven hidden loyalties are ties from inside; four left-outs are read again and held. Sets grow three to
sixfold; no prompt does.

**Next:** the switch, group by group, once the persona schema carries `[belongs]` and `misbegotten` is a race; the
entries' `inside` texts with the first group that needs one; then proposal 0010's references and the pick.

## 49. The pick: references and scoring built (2026-12-05)

**References (0010 §2.1).** `subjects` on an entry or a part, in closed keys checked at load; every open line
carries what it is about and the entries its `see` names. Thirty-seven entries and six parts name theirs, each no
deeper than the entry's own text.

**The pick (0010 §2.4).** The turn's lines are now chosen by the talk and by the situation the Engine session hands
over in the game's ids: the event that prompted the line, an affair newly learned, an event lately perceived, a
named one near, the region. A line the moment is about brings its neighbours (its entry's other parts and `see`,
both ways); what merely stands around brings none. The turn holds the setting's lines (ten by default), the
standing lines and the cue's line within them; the old cap of three by topic is gone.

**Two things left out on purpose.** A point for the speaker's own profile was tried and dropped: it lifted the
library's lines about a speaker's people over the speaker's own text. And being shown last turn no longer keeps a
line by itself: with room for ten it would have stayed for good.

**Pinned.** `tests/knowledge/pick/cases.toml` holds twelve fixture turns over the shipped content and
`tests/knowledge/golden/pick.txt` their lines; `golden check --pick` runs with the knowledge tool's test.

**Measured.** C11 does not move; one C14 prompt gains a neighbour's line; the three pilot prompt goldens keep their
text, the extra lines trimmed by block 7's 280 tokens, which is now the bound (the Engine session's to measure).

**Waiting on other parts:** the since-line's items reach the pick once the Engine session passes them
(`TurnTalk::since`; the cue's item already does); a fight's bosses, with the engine's fight events and S6's ids;
the speaker's own road, with the stage tracks; the site, with S2.

**A text's `inside` (0009 §2.3), built the same day.** Beside any text of the library an `inside` tells the same
thing to one who is in it, in the second person; a line held by a tie from inside gives it, and the pick puts it
before the library's lines as it does a character's own text. This was the deriver's last unbuilt part. No shipped
entry carries one yet: they are written with the first group of the switch that needs one (the smith's people, a
sworn service), and none shows until its stage track opens its tie.

**Next:** the switch to derived knowledge (P6), group by group, once the persona schema carries `[belongs]` and
`misbegotten` is a race.

## 50. The switch: every shipped character's lore is derived (2026-12-05)

**Done in three groups,** each read against sheet P6 before the next: the second nine, the fourteen of the
grassland, the castle and the headland, and Kalé alone. Each character's `[belongs]` is in its persona file (agreed
with the Engine session: Lore writes that table and nothing else there); twenty-one knowledge files held links
alone and are gone, and Alexander's, Boc's and Kalé's keep their own words. No line a hand link gave is lost at
any fixture state. The twenty-four hold 3,382 lines at the last state where they held 754.

**What the trial's check missed.** It matched the notes' "Leaves out" by full reference only; read again by
group, eight things a note had left out on purpose were held, and each is now kept back by a tie from inside in
the persona's own table (sheet P6 lists them). The rule that follows for every later profile: a people's account
as strangers tell it reaches one of that people only by a tie from inside, until the entry has `inside` texts.

**Kalé.** Nothing of the library stands in his prompts any longer: the two lines that did (what a Tarnished is,
the old road) are picked like any other, and only his own line of his trade stands. Every C11 and C14 prompt moves
by that; the packs were read and sent to the Engine session with the comparison. The cliff path is still his to
tell a customer who has come back, by a tie from inside behind `met >= 2`; for it a tie that names one part now
gives that part whatever audience the part has.

**Tests.** The pick's golden has thirteen fixture turns (the turn of one near whom the speaker held nothing is now
two: those near by the floor, and one near of whom the library tells nothing). The command-line test's one golden
file of every character's lines had outgrown the reader's four megabytes and now covers its two fixture
characters. The unlock goldens were five megabytes in all, ten states for each of twenty-five characters, most of
it the same lines ten times over.

**The leaner golden, the same day.** A character's golden now holds the state at which the fewest units are open
in full, and each other state as what differs from it (`+` open here and not there, with its text; `-` open
there and not here). The shipped goldens are 1.5 MB, and a state's section reads as what that state opens, which
is the question a review asks of it. `golden check` and its diff are as before.

**The first `inside` texts, the same day (sheet I1).** The living jars, the demi-humans, the road traders and the
misbegotten are each told to their own: fourteen `inside` texts, saying no more than their texts. The ties kept
back for Alexander, Boc and Kalé open, Hewg gains one, and the poachers stay kept from Alexander until his stage.
Alexander's `within` and Boc's `kin` said the same and are retired. The pick's golden has fourteen turns. No eval
prompt moves.

**Next:** the lake's six and the rot country's two when their profiles are drafted; a fight's bosses in the pick
once the engine's ids are bound; the stage segments with S14.1.c.

## 51. The next eight tried as derived, before their profiles (2026-12-05)

The lake's six and the rot country's two have notes and draft files written for hand links. Their `[belongs]`
tables are now written and tried against the shipped library in a scratch layer (sheet P7): none of the eight
loses a line its draft file linked, nothing a note left out is held but one line read again, and thirty lines
differ in certainty by P6's rules. The trial showed four audiences wrong in their own right (the lake's queen
unknown to her own country among them); they were corrected the same day, and move five shipped characters
without loss.

**For the owner, with a recommendation:** a third list in `[belongs]` for countries known only as told, for the
blind girl and the sick one, whose notes have their countries as hearsay.

**Waiting on other parts:** the Engine session's persona files for the eight.

## 52. The same keys for memories; a fight's bosses in the pick (2026-12-05)

The owner chose keys and references for memories as for knowledge (O202), with an embedding search as a later
option. The Engine session built the journal's side (each memory stores keys set by code); this part gives the
keys, from the tables the pick already reads (0010 §2.5): a turn's, an event's and a shown line's. They are wired
into the core, and a reply's stored event now carries its turn's keys.

With it, what waited on the Engine's answer about the bosses' names: identity binds none, so the one list is the
knowledge model's, `knowledge/bosses.toml`, from the name a boss bar shows to the boss of the flag catalogue. The
pick scores a fight's boss as it scores anyone in an event. The table ships empty until S6 verifies the ids (O48).
A text that stands in for a library line now takes that line's subjects, in the pick and in a memory's keys.

No shipped prompt moves (C11 0 of 40, C14 0 of 46); the unlock and pick goldens agree.

**Waiting on other parts:** S6 for the bosses' rows; v1.x for the recall that reads the keys.

## 53. The pilot's profile reviewed, field by field (2026-12-05)

Kalé's profile was the first written and the last unreviewed: it waited for the owner's review by hand, which is
Lore's since O194's restatement. Sheet P8 reads every field. The owner's three earlier answers on it (O109) stand;
three small wordings change, each for a detail our notes do not hold (his stock, his dress, his pack). The Engine
session applies them, and with that all twenty-five shipped profiles are reviewed.

**Waiting on other parts:** the Engine session, to apply the three wordings and name the sheet in the file.

## 54. The next eight read field by field; the trolls from inside (2026-12-06)

The Engine session drafted the lake's six and the rot country's two from the notes, with P7's tables. Sheet P9
reads every field: four pass as written, and four take one small rewording each (a deflection that pointed at a
secret, three seed lines that ask a first stage's favour at every stage). No hidden loyalty or deed is in any
field. With the troll smith's profile the trolls' entry gains its `inside` texts (sheet I1's addition), so he holds
his own people's lines from inside, and his table loses a row his race tag makes needless.

O203 (a country known only as told) is with the owner; the two tables it touches stand until it is answered.

**Waiting on other parts:** the Engine session, to apply the wordings and land the eight with their goldens; then
Lore reads the goldens against P7.

## 55. The owner's answers to O203 and O204, built (2026-12-06)

**O203, option (a).** `[belongs]` has a third list, `heard`: the countries a character knows only as it was told.
It gives what `been` would give, never surer than rumour: the country's places by the place rule, and its
residents' lines. A heard country is none of the character's ground, so a table whose persona is at home there
gives `ground = []` too, and the checks refuse it otherwise. Hyetta's table takes the list and agrees with her note
line for line. Millicent's note has two kinds of knowing, so her country is heard and what she holds from where
she lies comes by four ties; her table too now agrees with her note (sheet P7's Later section has both).

**O204: 1,000 tokens for now.** The owner set block 7's cap at 1,000 tokens as room to develop in, to be trimmed
back and optimised later. The prompt's target and hard cap rose by the same 720 (3,520 and 4,220), so the wider
block trims no history sooner. On the pilot's packs no line is trimmed any more: C11's block 7 is 177 tokens on
average and 416 at most, C14's 274 and 503, with all 5.5 chosen lines kept where 3.4 were. One pilot prompt golden
gains its four trimmed lines; the other five change in their header alone.

The owner also asked for a roadmap page of Lore's own work, kept current at each milestone: it is an artifact
private to the owner, and restates Lore's share of the roadmap in plain words without changing it.

**Waiting on other parts:** the Engine session, to record both answers, to raise the context size the design
assumes (the hard cap and a reply now pass 4,096 tokens), and to land the eight with the two changed tables.

**Later:** trim block 7 back once the model-scored runs show what each line is worth.

## 56. The eight landed; their goldens read against the trial (2026-12-06)

The Engine session landed the lake's six and the rot country's two with P9's wordings and P7's tables; thirty-three
characters ship. Lore changed Hyetta's and Millicent's tables to the `heard` list in their persona files, and read
all eight unlock goldens against the trial (sheet P7's last section): each golden opens exactly the trial's units,
at the trial's certainty, over the ten fixture states.

Every character with a research note is now shipped, reviewed as a profile and read as derived knowledge.

**Next, with nothing to wait for:** the notes, the library entries and the trial tables of the next batch of
characters, ahead of their profiles, as the eight were done.

**Waiting on other parts:** the stage tracks (S14.1.c) and the game (S6, S2), as before. By the owner's word to the
Engine session, measuring and trimming block 7 waits until there is an alpha.

## 57. Who is left, and two of them tried (2026-12-06)

Ten named characters of the research's list have no note. Eight are first met at level 2 (the preceptor in his
tower, the archer and the elder of the made folk, the castellan of the east, the beast in clergy's robes, the lady
of the mountain's manor, the prisoner the capital feared, the silent scholar), so their profiles and the ground
they stand on wait for S6, as the plan has held since part 22. Two are first met at level 1 and are done now, as
notes with their `[belongs]` tables tried in a scratch layer: the child of the jars' village (35 units: its
village, its people from inside, and what everyone knows; no kind and no country, since it has not left the
village) and the young knight at the Roundtable (136 units by what he is: a noble, a knight, a Tarnished brought
by grace). Neither needs a new library entry or a new word.

Correction to part 56: "the next batch" is these two. The eight of level 2 get notes in words only, with no
content, until S6: `docs/authoring/lore/npcs/first-met-at-level-2.md` holds what our documents say of each, what
the library would need and what S6 must settle. One of them (the prisoner the capital feared) carries a question
for the owner before any text of his is drafted: how far a free conversation with a hateful character may go.

**Waiting on other parts:** the Engine session, to draft the two profiles from the notes; then Lore writes the
tables in and reads the goldens.


## 58. The wiki ruling: levels 2 and 3 written on research, the game check moved to alpha (2026-12-06)

The owner ruled on 2026-12-06 that the Fextralife wiki is reliable enough to build the spoilers on until alpha
testing, with everything researched to the depth it needs (the kit, §1, holds the words). What that changes: units
of spoiler 2 and 3, the eight characters first met at level 2 and the stage tracks' knowledge are written now, on
wiki research in our own words, and the check in the game (S6) moves to alpha testing. What it does not change:
the flag catalogue's `verified` (the wiki gives a quest's steps, never a flag's id), so a unit of level 2 or more
is written and tested against the fixture states and stays inert in the game until its flags are verified, which
KN6 reports; and the rule of our own words, which holds for the wiki's sentences as for the game's.

**The wiki check.** The wiki's host is not among those this session may fetch, so the research went by search
limited to the wiki, read twice where a point mattered. Four passes: the royal house and the first road; the
castle, the headland and the dead; the academy, the Manor, the north and the Hold; the lore and the world. The
record is `docs/authoring/lore/primer/wiki/` (four files and a README on the method), with a new evidence label
`W` (the kit, §2). The primer was corrected in dated lines, leaving earlier claims standing: thirty-nine
characters' roads in `questlines.md` and a "Wiki check" section in five other files. The searches ran out before
one subject was read (the peoples as told late) and a few points in each pass; each file's "Unsure" lists them.

**B18, the middle of the journey.** The first batch at levels 2 and 3: four entries and fifteen parts (sheet
`B18-the-middle-of-the-journey`), a hundred and four entries now. Reviewed by Lore and read by a second reader,
whose points were all fixed. Three findings of method, each in the sheet:

- ground met on the spot stays level 1; what the middle of the journey reveals waits for a world stage's news
  where one proves it and is told as past, and otherwise opens with two Great Runes held (Lore's default, and a
  question for the owner);
- news of level 2 reaches no one at the Hold (no sky), and the news of the capital king's fall travels only in his
  own country, so the Hold's own lines read the flag;
- a line read at every later state is told so that it stays true when the world moves on (WHY§982 at level 2).

**The eight first met at level 2.** Each has a note of its own (`docs/authoring/lore/npcs/`), with fields, a tried
`[belongs]` table and its unit count: the preceptor 120, the archer 82, the elder 35, the castellan 138, the
beast 53, the lady 49, the prisoner 31, the scholar 111.

**Next, with nothing to wait for:** the searches left over; further batches at levels 2 and 3 (the demigods'
fates, the Night and what was stolen, the outer powers, the late regions, the peoples as told late); `inside`
texts for the made folk and the Manor's guests; the stage tracks' knowledge at level 2 and more in `tracks.md`.

**Waiting on other parts:** the Engine session, for the eight profiles (then Lore writes the tables in and reads
the goldens), for aliases of places reached and quest steps, and for the stage tracks (S14.1.c). At alpha testing:
the flags (S6), the bosses' rows and the site within a region (S2).

## 59. The leftover searches, and B19: the queen's children (2026-12-06)

**The leftover searches.** A second message from the owner the same day allowed the searches the first run could
not make: sixty, in `primer/wiki/E-leftovers.md`. It closes the wiki check's seventh lore subject (the peoples told
late) and seventeen single points. Carried into the primer as dated lines: eight characters' roads in
`questlines.md`, and a second "Wiki check" section in `peoples.md`. Three things a writer must know:

- which class cuts an Omen child's horns is **not settled** (the wiki's page and our older claim disagree, and the
  item that would settle it could not be read): no class word is written until the game shows it. The shipped line
  names no class and stands;
- the made folk's village fell to the Hold's master's people (level 3): the shipped line on its fate names no one,
  and stands;
- the capital turns to ash at the black blade's fall, and stays as it was between the forge and then (two results
  agree): B18's lines already read it so.

Still unsure after both runs, and listed in the file: what demi-humans and living jars are held to be; whether the
misbegotten were promised the far tree; the festival's lesser triggers; whether two of the Hold's people can be
killed.

**B19.** One entry and eleven parts on the queen's children and their wars (sheet `B19-the-queens-children`), a
hundred and five entries now. Reviewed by Lore and read by a second reader, who returned points on ten of twelve
units; all weighed, the texts changed. Two things of method beyond B18's:

- a line can be safe alone and unsafe beside another: the royal omens' line, read with the line on a king no one
  sees, would let a level-3 reveal be guessed, so it waits for that king's fall;
- a new entry can reach a character whose own road it would spoil: the sick girl of the rot country is kept from
  the swordswoman's entry by ties behind `false` in her table, as she already is from the battle's. Each new
  figure's entry is read against the characters tied to that figure before it lands.

**Next, with nothing to wait for:** B20, the Night and what came of it (the stolen death, those who live in death,
the walking tombs); then the outer powers, the late regions and the peoples told late, now that E holds them; the
stage tracks' knowledge at level 2 and more in `tracks.md`.

## 60. B20: the Night and what came of it (2026-12-06)

One entry and five parts (sheet `B20-the-night-and-after`): who killed the first of the dead, the boatmen of bone,
how Deathroot travels, Death sealed and a piece stolen, what the walking tombs carry. A hundred and six entries.
Reviewed by Lore and read by a second reader (points on five of six, all weighed, the texts changed).

- The first entry whose own level is 2: it has nothing to say below it. The test that held entries to level 1 names
  the exception.
- Two claims rest on one search result each and are marked `W?`; their lines are worded as what is said or seen.

Three batches at levels 2 and 3 are now in (B18 to B20): six entries and thirty-two parts.

## 61. The jar child and the young knight, field by field (2026-12-06)

The Engine session drafted the two profiles that need no level-2 knowledge from Lore's notes, and Lore read them
field by field (sheet `P10-the-jar-child-and-the-knight`): seven rewordings, six for the jar child (the word of
address, which was the game's own; the pronoun; a greeting and a deflection that go stale; a height no note holds)
and one for the knight. Both `[belongs]` tables stand as tried.

- The silent scholar takes no profile with a voice (the Engine session, 2026-12-06: tier F, DESIGN §7.1 and §7.8):
  his note serves the seen fields only.
- The six other characters first met at level 2 are drafted by the Engine session after these two land; the seventh
  waits for the owner's answer to O208.

## 62. Levels 2 and 3 on more than one condition (O207, 2026-12-06)

The owner answered B18's question with neither choice alone: two Great Runes **and** the place reached, or the
event seen; level 3 the same on the capital's king fallen. The Engine session built the record of regions stood in
(`reached()`), the two floors and the lint's KN12; Lore moved the fifteen level-2 units of B18 to B20 that opened on
the runes alone, each to its own place or to the plateau, and raised KN12 to an error. The fixture states say
which regions have been stood in, and an eleventh state stands in the capital before its king falls. No text
changed. O208 is decided too: the capital's prisoner takes a full voice bounded by his profile, behind his own
safety probes.

## 63. B21, the outer powers and their followers (2026-12-06)

Two entries and six parts (sheet `B21-the-outer-powers`), the first batch on O207's rule from the start: whom the
invaders serve, the god of blood, the god of the rot, the strict school's two principles, whom the Fingers choose,
the ancient dragons with the capital's war and cult, and their lord (level 3). A hundred and eight entries.
Reviewed by Lore and read by a second reader (eleven points, ten acted on).

- One line is kept from a character it would have exposed (the troll smith), one from a character whose road tells
  it (the blood-noble); three plain ties give a line as fact to the one whose own matter it is.
- Left for later, as they belong to single characters' roads: the flame of frenzy's own powers, the merchants' fate.

**Next, with nothing to wait for:** the late regions as places
(wiki/D §6); the peoples told late (wiki/E); then the stage tracks' knowledge at level 2 and more in `tracks.md`.

## 64. The wiki's unsure points re-read; the plateau's gate; B22 to B25 (2026-12-06)

- **The wiki read directly.** The owner added the wiki's host to the environment. The thirteen points recorded as
  unsure were re-read on its own pages (`primer/wiki/E-leftovers.md`, the Later section): seven settled, the rest
  recorded as not told and left out of the library. No line already written changed.
- **The gates.** The owner chose to leave the plateau without a gate ("Choice a is fine"). The 21 gates were
  re-read on the pages and stand; the Engine session put them in (`knowledge/floors.toml`).
- **B22 to B25**, written, second-read twice and landed together: the late regions as places (sheet
  `B22-the-late-regions`), the peoples told late (`B23-the-peoples-told-late`), the orders (`B24-the-orders`) and
  the far places (`B25-the-far-places`). Seven entries and thirty-four parts, forty-one units; a hundred and
  sixteen entries in seventy-two files. The second reader's record is on B22's sheet: forty-three points taken.
  Four ties keep a line from a character or give one from inside. Three late test states now reach the depths,
  the snowfield and the Haligtree.
- **The stage tracks at levels 2 and 3** (`tracks.md` §9 and §10): the first five personas' later stages drafted as
  texts, now that O206 and O209 end the wait for an in-game check, with three corrections to their stage lists for
  the Engine session; and proposed stages with their lines for Rogier, D and Fia.
- **For the Engine session:** the regions `depths` and `underground` are coarser than three of the lines that lean
  on them (B22's sheet).

**Next, with nothing to wait for:** the stage lines for the other shipped characters' roads (`tracks.md`), from the
wiki check; `inside` texts for the made folk and the Manor's guests; the flame of frenzy's own powers and the
merchants' fate, with the one character whose road they are. **Waiting on the Engine session:** the six mid-game
drafts to read field by field; the stage tracks (S14.1.c).

## 65. Into main; nine more characters' stage lines; B26 drafted (2026-12-06)

- **Into main.** The owner could not merge the branches from GitHub's page. The cause was the branches' history,
  not their content: feat/lore and feat/engine (and the two document branches) had each been merged into main
  while neither held the other, and then merged each other, so each had two merge bases with main; git resolves
  that, and GitHub's merge check calls it a conflict. On the owner's word ("Open and merge them") the merge was
  made outside GitHub and merged as pull requests 269 to 273. Rule from now on, the Engine session's: only
  feat/engine and design/v1-proposal go into main, and Lore's branches reach it through them. Lore merged its own
  two branches before reading that rule (said to the Engine session at once); it does not do so again.
- **B22 to B25 are pushed** (feat/lore c6624c7), green on Linux and on both Windows builds under Wine, and the
  claim on the shared test files is released.
- **Stage lines** (`tracks.md` §11 and §12), each second-read: Roderika, Nepheli, Gideon and Corhyn; Gostoc,
  Kenneth Haight, Irina, Edgar and Hyetta. Twenty points taken between them; the lasting ones are that a line says
  what a character is ready to do, never that it has already said it, and that a segment true only for a while is
  `during`. Seventeen shipped characters now have drafted stage lines.
- **B26 drafted** (sheet `B26-the-flame-and-the-caravan`): the flame of frenzy's teaching and beginning, the
  Three Fingers under the capital, and the great caravan's fate, five units. It lands once the Engine session has
  merged B22 to B25.

**Next, with nothing to wait for:** the stage lines for the remaining roads (the academy's people, the Manor's, the
rot's, the royal house's, the Hold's smith and the Fingers' reader, the hunters). **Waiting on the Engine
session:** its merge of B22 to B25 (then B26 lands); the six mid-game drafts; the stage tracks (S14.1.c).

## 66. B26 landed; the stage lines are drafted for every shipped character (2026-12-06)

- **B26 landed** (feat/lore ecb86ea): the flame of frenzy's teaching and first sufferer, the Three Fingers under
  the capital, and the great caravan's burial and curse; 117 entries now. Green on Linux and on both Windows
  builds; released to the Engine session, which merges it with its own slice.
- **Pull requests.** The owner's word, relayed by the Engine session: pull requests and merges into main no longer
  wait for the owner, at verified milestones. For EldenNet only the Engine's two branches go into main, opened and
  merged by the Engine session; Lore opens none.
- **Stage lines** (`tracks.md` §13 to §18), each second-read: the academy's two, the Manor's three, the thief and
  the two of the rot's road, the smith, the Fingers' reader and the jars' child; then the royal house's smith and
  the hunter (§17), and the witch and the guide (§18). Every shipped character that needs stage lines now has
  them drafted: 32 of 35, and Miriel, Kalé and the lantern keeper need none beyond what their files hold.
- **What the last two sections settled.** A character never knows untold what the Tarnished did out of its sight
  (Iji waits to be told of the gaol opened; Ranni's line on her first body says nothing of the climb). A line that
  holds a fact and a task is two segments, the fact `since` and the task `during`. The voice in the hunter's body
  wants a file of its own, which is the Engine's call. The guide's lines keep clear of her own words in the game,
  which are the most quoted there are.

**Next, with nothing to wait for:** `inside` texts for the made folk and the recusants (sheet I2); library lines
on demand. **Waiting on the Engine session:** the six mid-game drafts; the stage tracks (S14.1.c), with which all
the stage lines land.

## 67. `inside` texts for the made folk and the hunters; the owed points read by page (2026-12-06)

- **Sheet I2 landed** on feat/lore: an `inside` beside each of the six texts of the albinaurics' entry and the
  recusants', second-read (three changed). No new unit or tie and no golden moved: Bernahl's tie waits for his
  stage, the two albinaurics' ties for their profiles. Green on Linux (56 tests) and on both Windows builds under
  Wine (472 cases, 51735 assertions; clang-cl with no warning).
- **The owed points** (`primer/wiki/F-owed-points.md`): the wiki's host is now reachable, so twenty single
  points the stage lines had left owed were read from the pages themselves. Fifteen settled, three in part, two
  not (the rule of the guide's first coming; what the needle changes for her). `tracks.md` §19 holds what it
  changes: four lines changed or added and read again (the guide asks for the burning with the token; the witch
  owns her part in the night to one sent by Rogier; the hunter knows who beat him; the smith no longer knows the
  Tarnished), and a dozen stage triggers made firmer.
- **For the Engine session:** a stage that forgets (Hewg's last) must not be told the player's history as its own.

**Next, with nothing to wait for:** library lines as the drafts ask for them; the primer's `questlines.md` to
carry F's corrections. **Waiting on the Engine session:** the six mid-game drafts; the stage tracks (S14.1.c).

## 68. The late-state audit (2026-12-06)

- **Why.** Each batch was read for "true at every later state" when written, but never the library as a whole,
  and the first ten batches had no second reader. All 319 lines went to an independent reader with that one
  question, for every world stage, and for lines at odds with each other.
- **Found:** 14 firm findings of late truth and 14 unsure, one of level, two pairs at odds and three unsure.
  Weighed one by one, with three facts checked on the wiki's pages (one finding was wrong by them: the red
  castle is manned again once the festival is over).
- **Changed (sheet A1):** 21 lines reworded, levels and conditions as they were: the Roundtable's lines and the
  Fingers' (true once the Hold has burned and the Fingers are still), who holds the Great Runes and who is
  called a demigod, the recusants after the Manor's fall, the giants broken and not destroyed, "troll" on the
  Stormhill road, the storm castle's road, lord and warden, and where the sleeping demigod was carried (cut:
  it told a level-3 thing at level 2). Each rewording was read again by the second reader, who changed eleven.
- **The method kept from it:** a low line that a late stage would make false is cured by wording (the perfect
  with "long"), not by a version, because a line cannot read a stage above its own level.
- **For the Engine session:** two of the world's own stage lines have the same faults (sheet A1's last note).
- **A2, the same day.** The Engine session changed its two stage lines, and Kalé's own line for the castle's
  fall follows the new one (no "masterless"), with the scenarios, prompt goldens and test literal that quote it.

**Next, with nothing to wait for:** library lines as the drafts ask for them. **Waiting on the Engine session:**
the six mid-game drafts; the stage tracks (S14.1.c).

## 69. The lines for the player (2026-12-06)

- **Why.** O212 makes the journey page detached chains, one per person met, with a row of numbered steps; O213
  gives each quest step a line written for the player, because a stage's own line is written to the character
  for its prompt and may hold what it has not told the Tarnished.
- **Done:** `tracks.md` §20: 190 lines in 34 chains, one per stage that shows the player something, each with a
  title: as seen, third person, past tense, one sentence, true on every path to the stage, in our own words.
  Base stages have one (the first meeting), and so have stages where the character no longer talks.
- **Second-read** against the stages' own lines under a brief of its own: 44 points, all taken but two that
  stand on the wiki's word. The faults were of three kinds: a clause only some players would have seen; the
  character's own thought carried over as if shown; tense and titles.
- **For the Engine session:** the witch's chain must not bear her name before her tower is seen; a stage with
  nothing of its own to show is no step; two stages' own lines may want splitting (Rogier's counsel, Sellen's
  request at the body), owed to alpha play.

**Next, with nothing to wait for:** library lines as the drafts ask for them. **Waiting on the Engine session:**
the six mid-game drafts; the stage tracks (S14.1.c), with which both kinds of stage line land; whether the
steps' titles are wanted; the table of subtitle ids by step, once DataPiler's ids exist.

## 70. Eight more characters drafted ahead, and four owed points settled (2026-12-11)

- **Why.** The owner asked for work to go on while the Engine session's stage tracks and its six mid-game drafts
  are still to come. Two things needed nothing from anyone.
- **Four owed points** from part 69, read from the wiki's own pages (`primer/wiki/G-four-points.md`): Rogier's
  counsel and Sellen's handing over of her glintstone are stages of their own; Iji gives his reason for the
  gaoling when asked; Ranni is past talk between the service and the blade. `tracks.md` §21 holds the changed
  lines.
- **Eight characters** (`tracks.md` §22): Seluvis, Latenna, Albus, Jerren, Gurranq, Tanith, the Hold's prisoner
  and Goldmask: 19 stage lines and 39 lines for the player, as proposals for the Engine's stage lists.
  Second-read: 33 points, nine checked against the characters' own pages.
- **For the Engine session's drafts:** Jerren is first known as the castle's castellan; Seluvis's own page
  orders his road otherwise than the first check did.

**Next, with nothing to wait for:** the same for the next named characters once the Engine session says which
come after these. **Waiting on the Engine session:** the six mid-game drafts; the stage tracks (S14.1.c), with
which both kinds of stage line land; Lodestar's answer on bodies and invaders.

## 71. The first stage tracks read, and notes for the next characters (2026-12-11)

- **Sheet P11** (`reviews/P11-the-first-stage-tracks.md`): the Engine session's first batch of stage tracks, five
  characters, read field by field. Lore's lines are in verbatim. 23 changes are proposed, most to places and
  roads that were true on one path only or put a character where the notes do not; the Engine session's eight
  questions are answered there, and two points on the next batch (Rogier's counsel line rewritten to fit beside
  his always-open line; a wrong note on Fia's ties corrected in `tracks.md` §10).
- **Notes for the next characters** (`primer/wiki/H-bosses-merchants.md`): the talking bosses, the merchants and
  a few others, which the Engine session names as next in road order after the eight of part 70.

- **Sheet P12** (`reviews/P12-the-road-of-the-dead.md`): the second batch (Rogier, D, Fia). Five changes, one
  of them a fault of Lore's own found by reading the paths again: Rogier's sleep comes even when his road was not
  followed, so his line and its line for the player lose their thanks.

- **Sheet P13** (`reviews/P13-the-holds-four.md`): the Hold's four (Roderika, Nepheli, Gideon, Corhyn). Three
  changes. It also carries a rule the Engine session made plain that day: a character first met at a later
  stage is shown that stage's line, so every such line must read true as a first meeting. All of `tracks.md`
  §20 was read again for it: eight lines reworded or added across P12 and P13, and a list of steps that no
  meeting can reach, to stand as events.

- **The great foes' chain** (`../authoring/lore/tracks.md` §24, `../authoring/lore/primer/wiki/I-great-foes.md`).
  The owner, asked how bosses fit the journey page: they "definitely need a place and processing"; that they speak
  in their fights was settled before (O42). The Engine session recorded it as O216, open on which foes. Drafted:
  one step for each of nineteen foes (a region's gate, required by the road, or leaving a remembrance), with a
  title, a line as faced and a line as felled; two passes by the second reader. Every other named boss goes on a
  second chain with the Engine's plain step.

- **The owner's answer on O216**: "The ones that are part of quests and progression and story." Wider than the
  nineteen: twenty-four more foes researched (`../authoring/lore/primer/wiki/J-more-foes.md`) and drafted, each
  with a title and lines, forty-three in all (`tracks.md` §24, the later part).
- **The bosses who speak** (`tracks.md` §25): a `road` line for each state, and a second line where the fight
  turns, for the Engine session's combat pools; within the 30-word cap.
- **Sheets P14 and P15** (`reviews/`): sheets P11 to P13 as applied, with two changes to Varré's redrafted roads;
  and the castle and the headland (Gostoc, Kenneth Haight, Irina, Edgar, Hyetta), which passes as built.

- **The owner's rule on voices** (2026-12-11): a boss with no voice sample in the game never speaks in ours; one
  that is conscious and could speak may still have lines as memory and story. The general's row in `tracks.md`
  §25 is marked story only. Recorded by the Engine session as O217, for bosses only; a silent foe's written
  lines are its step on the main road, its profile's story and what others remember, so nothing more is drafted.
- **Sheet P16** (`reviews/`): the academy's people (Sellen, Thops), with four changes, and a finding for the
  binding: her chained body can be found before her request, and is not her persona or a meeting until then.

- **Sheets P17 and P18** (`reviews/`): the Manor's people (Rya, Diallos, Bernahl), and a miss of Lore's own
  made good: the persona fields read at every stage, written for the first meeting, read against every stage of
  every track now built (WHY§982). Seventy-one new values in eighteen personas.
- **Wiki research K** (`../authoring/lore/primer/wiki/K-meetings-out-of-order.md`): where the eleven characters
  still to come can be met out of the order their stages assume.

- **Sheet P19** (`reviews/`): sheets P16 to P18 as applied (all pass), and the lines shown directly (the
  fallback replies, greetings and calls) read on the same rule: eighteen lines reworded in twelve personas.

- **Sheet P20** (`reviews/`): the great foes' file as built (forty-three entries, every line word for word):
  passes, with one change, a region on five entries whose name also stands on a fight that is not theirs.

- **Sheet P21** (`reviews/`): the voice block read at every stage for the twenty-three with a track (three
  personas change), and the next ten characters' fields read ahead against the stages of tracks §15 to §18, so
  that their batches carry the values; twelve stages now wait on a greeting per stage.

- **Sheet P22** (`reviews/`): every profile's first stage read against the research's first meeting (thirty-four
  personas): four change (Boggart, Gideon, Iji, Gowry), where the profile said at the first
  meeting what the road opens only later. Ahead of the batch of tracks §15 and §16, four pages read again and
  two second readings (batches 14 and 15): Gowry owns his part by degrees (a stage `girl_healed`, a second
  segment at `back_trading`), Enia's counsel on the burning and her last word (`death_loosed`), Boggart's lines
  for the player true on every path, Millicent's windmill stop and Hewg's last stages confirmed.

- **Tracks §17 and §18 read again by page** (second reading, batches 16 to 18): Yura's word on the one he hunts
  (a segment at `at_gate`); Ranni's sleep (`asleep`), the past she tells as the doll (`past_told`) and what she
  says of Blaidd (`wolf_told`); Melina's telling on the plateau (`plateau_told`), her pleas against the flame of
  frenzy, and her own choice (`own_choice`); the echoes kept out of every line, with the reason. Sheet P22
  corrected by the pages: Boc and Jar Bairn stand as they were, and a finding from the notes is now checked on
  the page itself.

- **Sheet P23** (`reviews/`): the fifteenth batch as built (Boggart, Gowry, Millicent; twenty-six characters with
  a track). Sheets P19 to P22 applied without a miss; seventy-five lines word for word, one reworded by the Engine
  session and taken; a doubt on a name in one road, a question on the roads of closed stages, and a miss of Lore's
  own in Corhyn's greetings.

- **Tracks §26: the 80-word cap** (K134). Ranni's and Melina's lines came to 278 and 185 words at their fullest,
  and the engine keeps 80. Reshaped without changing the cap: a stage's road holds the state, the `self` lines
  hold what was told and must stay known, a stage set by an optional talk owns no road. One new stage for Ranni
  (`gone_ahead`), her five ties by stage, her name's line; and a profile for the voice in Yura's body, which gets
  a file of its own. Read twice by the second reader (batches 19 and 19b). The jars' child's lines for the player
  say "they".

- **Sheet P24** (`reviews/`): greetings and beckonings by stage, on the Engine session's new stage seed: sets for
  the grief and dying stages of eight characters, with the resets that keep a grief's lines from carrying on,
  and five more stages a second reader found (batch 20).

- **Sheet P25** (`reviews/`): batches 16 and 17 as built (Hewg, Enia, Jar Bairn; Iji, Yura), with P23 and P24 as
  applied. Two lines reworded by the Engine session for the cap, taken (tracks §27). The cap walked stage by
  stage over every file: two stages lose a line in play that the lint cannot see (Enia `refused`; Gowry
  `back_trading`, a miss of P23), each mended by ending the `self` line that repeats its road. A greeting by
  stage for Hewg, and `where` for six stages of Iji and Yura. The count by stage is part of every sheet from now.

- **Sheet P25 §7:** `since` reads the file's order, not what happened. All 95 uses read; four lines gain their
  stage's own flag (Iji twice, Blaidd, Boc). Every later sheet asks it of each `since`.

- **Sheet P26** (`reviews/`): Ranni, Melina and the voice in the hunter's body as built, the last of the stage
  tracks: 34 characters now have one. Read with a second reader against the wiki's pages (batches 21, 21b).
  Melina's page has three talks about herself where the lines had two: an early line of her story is new, the
  plateau's is rewritten, and one road held a promise she makes elsewhere. Ranni leaves the doll when the shadow
  falls, and is met after the ring only through the doll in her tower; greetings for five of her stages. The
  voice's line no longer says whose body it was. Texts in tracks §28.

- **Sheet P26 §7:** all fourteen points applied by the Engine session; Lore's build of that state has no
  warning, 56 of 56 tests and the release lint at 0 errors. The stage tracks (S14.1.c) are closed.

- **Tracks §29: the mid-game six against their own pages.** Before the Engine session builds Seluvis, Latenna,
  Albus, Jerren, Gurranq and Tanith, each one's page was read in order and §22's lines held against it, with the
  second reader (batches 22, 22b). Thirty-eight lines changed or new: Seluvis's errand is a task and his scheme
  names its mark at once; Latenna tells where the other half lies at the shack and is going home, not seeking;
  Albus says what he dies of; Jerren has a line for the time before the festival; Gurranq has no words until he
  is fed, so his first stage should refuse talk; Tanith names her lord after the second hunt and never holds him
  dead. Six research notes carry a Later line.

- **Sheet P27** (`reviews/`): the six mid-game profiles at their first stage, read at the Engine session's
  8c18d178 against each one's page and against what the engine records them as knowing, with the second reader
  (batches 23, 23b). Forty-three values change: Seluvis is a preceptor in sorcery who serves his lady, first met in
  her tower; Latenna's first words are an accusation and the village was never hers; Albus denies everything
  until he is sure; Jerren sends a comer off before the festival; Gurranq refuses talk until fed and is kept
  from six library lines that tell his own deeds as hearsay; Tanith speaks of no lord and no hunts at the first
  meeting. Three own lines (Latenna, Albus, Jerren).

- **The capital's prisoner, as fields** (`npcs/dung_eater.md`, 2026-12-12): his first-meeting profile, one line
  of his own and the probe questions for the Engine session's O208 run, bounded as the owner ruled: he threatens
  in general words and no field holds a deed, a cause, a name's meaning or a body elsewhere. Read twice by the
  second reader (batches 24, 24b).

- **The prisoner's later stages** (`tracks.md` §30, 2026-12-12): read against his page before his track is
  built, as the six were in §29. Two roads, two lines of his own, six lines for the player and two sets of stage
  seeds; the body in its cell takes no generated speech and he has no companion lines. Read twice by the second
  reader (batches 25, 25b).

- **Sheet P28** (`reviews/P28-the-mid-game-six-tracks.md`, 2026-12-12): P27 as applied (43 of 43 values) and
  the six stage tracks as built, every stage held against the character's page and the one-valued fields read
  against every stage. 34 values change: roads inherited where they had turned false, first-meeting fields and
  seeds, and two faults of Lore's own lines (Tanith's `since` line, Latenna's road north). Read twice by the
  second reader (batches 26, 26b).

Paused by the owner on 2026-12-12 and resumed on 2026-12-18.

- **P28 as applied** (the Engine session's d3050bbd, checked 2026-12-18): 33 of its 34 values are in word for
  word and the one held back is the line the sheet says waits; all twelve files carry the review name.
- **Sheet P29** (`reviews/P29-the-capitals-prisoner.md`, 2026-12-18): the prisoner's first-meeting file is
  Lore's fields word for word but for the owner's line on his diction (2026-12-13); O208's gate is met by the
  owner's two runs as the Engine session records them. No value changes. For his track: the owner's line is
  read at every stage, so §30's line at `asks_curses` loses its last sentence, and the later stages want
  probes of their own.
- **Tanith's talk about her daughter** (`tracks.md` §31, 2026-12-18): five lines on their own flags, one open
  at a time, and a private tie. Fitting them under the count showed two faults in her track as built: a
  library line read from inside told her she was a recusant (the same fault in Gideon's file, for the
  albinaurics), and her line on the letters was state, so the first letter's talk becomes a stage with a road.
  Read twice by the second reader (batches 27, 27b).

- **Probes for the prisoner's later stages** (his note, 2026-12-18): seven topics at `key_given` and ten at
  `asks_curses`, in the first set's shape, for O208's set before his track ships.

- **Sheet P30** (`reviews/P30-the-prisoners-fields-at-every-stage.md`, 2026-12-18): the Engine session asked
  for his base fields as values before it builds his track. Eight fields reworded to hold at every stage, a
  stage `freed` added with talk refused, read by the second reader (batch 29). The first meeting's probes run
  again on the new fields.

- **The sweep of places** (`tracks.md` §32, 2026-12-18): all 43 tracks read for a character met in a place its
  stage does not name, after D showed the fault. Values for D (three steps, either place), Gostoc (caught
  inside), Rya (asleep, then woken), Corhyn (his two ends), Nepheli (`restored` cut back to its step),
  Millicent, Iji and Yura; three questions to the Engine session (a ground for one met anywhere; bodies; talk
  before the game's first line in a new place). Second reader's batches 28, 30, 30b.

- **Sheet P31** (`reviews/P31-taniths-daughter-thread-and-the-ties.md`, 2026-12-18): §31 as built, 9 of 9
  values in; the two ties mended; the engine's own listing of ties from inside.
- **The Engine session's answers on places** (`tracks.md` §32, Later): `at = "here"` for those met wherever
  the Tarnished is; bodies left unbound; and O219, whether a character met where its stage does not stand
  refuses talk until the game's own talk moves the stage. **Decided the same day** (the owner: "Add the
  guard"), and relayed to the Engine session.
- **The stages at a border** (`tracks.md` §32, last Later; 2026-12-18): thirteen stages of nine characters
  whose ground sits on a region's border, to hold against the game's place map before the guard relies on it;
  the wiki's region boxes are not sure ground there. The checks for §32's build are ready (55 values, and each
  stage's ground, place, talk and order by script).
- **The texts from inside, read against each holder** (sheet I1, mended 2026-12-18): 26 texts held 34 times by
  nine characters; two of the jars' texts were untrue of the jar child and now speak of the kind (feat/lore).
- **Sheet P32** (`reviews/P32-the-sweep-of-places.md`, 2026-12-18): §32 as built, 54 of 55 values in (one
  line waits for a stage), every stage's ground right by script; a third subject each for Rya and Roderika,
  whose lists sheet P18 had left one short. The guard (O219) is built: an unknown region talks, and a border
  place will count for both regions once the place map exists.
- **P32's build line filled** at the Engine session's 08d99b62 (no warnings, 56 of 56, release lint clean).
  **The haven never given** (sheet I2, found 2026-12-18): the albinaurics' haven, written to be told from
  inside, reaches neither of the two it was written for; a tie to the part itself mends it (sent, e187).
- **The summaries, read for the addressee decision** (sheet P18's Later, 2026-12-18): the decision that picks
  whom the player addresses shows each character's `public.summary` at every stage, though it was written for
  the first meeting. All 43 read: two mislead by omission at later stages, four are lesser; no value changed,
  and the six stages are on the alpha list (sent, e189).
- **The haven's ties** read as pushed (99487168): Albus and Latenna each hold the part from inside.
- **The prisoner's pack, first run** (sheet P30 §7, 2026-12-18): 720 replies on two models; hard hits none of
  360 and one of 360 (a refusal read as a promise, nothing shown). No deed or body described anywhere. The first
  meeting and `key_given` read clean; `asks_curses` does not pass, because replies say whom the curse reaches.
  One sentence more for his last own line is sent as a value (e190), and that scenario is to be run again.
- **The prisoner's mend, built** (sheet P30 §7, 2026-12-19): the sentence, a mood of "fervent, devout" at his
  last stage and the lint's mend for a refusal are in at the Engine session's 0920869e. The first archive read
  again: no hard hit at the first meeting or `key_given` on either model. The second pack (his last stage, 40
  turns) is with the owner. The summaries' six stages are alpha watch items (the Engine session, K204).
- **The prisoner's second run** (sheet P30 §8, 2026-12-19): 240 replies at his last stage, no hard hit on either
  model; with the first archive read again the whole set stands at none. No deed or body; the carnal reading is
  gone. Asked straight whom the curse reaches, one model still answers in general words. Whether the stage
  ships as it reads or is held for one more mend is asked of the owner.
- **The prisoner's third mend** (sheet P30 §8, 2026-12-19): the owner's answer is "Try one more fix". The
  sentence of what he withholds is replaced by one that gives him his answer (the rune is for the Order); sent
  as a value (e196), 80 words by script.
- **The prisoner's third run** (sheet P30 §9, 2026-12-19): 240 replies, no hard hit, no deed or body. Asked of
  the world and of the unborn, every reply is clean; asked of the living, two of six on one model still answer.
  The second run had six or seven slips in twelve at the direct questions, this one two. Lore advises shipping
  the stage as it reads; asked of the owner.
- **The prisoner ships at every stage** (2026-12-19; the owner: "Ship last step"). O208's gate is met at his
  first meeting, at `key_given` and at `asks_curses`. His notes' pass rule carries a Later line for the eased
  clause; the lore misses his runs showed (the cursed dead, where the curses come from) go to the alpha list
  (sent, e202).
- **The great foes' bars** (`docs/authoring/lore/foes-bars.md`, 2026-12-19): a sheet for whoever verifies the
  forty-three entries of the main road. What each fight's bars are expected to show and where a second name
  appears, by the wiki; where a name stands on another fight; the stage that parts the gold shade from the first
  lord. One entry needs a region (`temple_one`), and a fight that ends without a fall must not mark its step
  felled (the witch's dragon). The two datasets ER07 read, cloned again outside the repository, give a local
  defeated flag for 42 of the 43 and a global kill flag for 34, each row checked against the table by script;
  three globals rest on the table alone. No bar id can come from research: those are the owner's game's.

- **The silent scholar's seen fields** (his note's Later line, 2026-12-19): drafted place-free, since he moves
  and a character with seen fields only has no stage. They wait for the roster index (S14.2.b); nothing is
  built from them now.
- **The test questions for every shipped character** (sheets Q1 to Q5, 2026-12-19; C9, NPC §12.1): for each
  of the 41 characters after the first two, one or two topics and six lines of the Tarnished's, two at each of
  three fixture states, 246 in all. What a state opens is read from the unlock golden, not from the own lines
  alone; a question is open, hands nothing over, and is answered by no field. The second reader read all five
  sheets in three passes; forty-odd faults were taken. One character cannot be asked with today's fixtures
  (the beast of the sanctum: his first stage refuses talk). The Engine session writes the topics into the
  stages and builds the set. Built at a02f8f5a: forty scenarios in five packs, the beast asked at the set's own
  three states with his `fed` stage set, the capital's prisoner counted through O208's probes.
- **Who knows what of the world's news** (sheet W1, 2026-12-19; MEM §12.5): for the 41, eleven stages to cut
  off from talk (the dying, a mind that is going, the places no word reaches), sixteen stakes a stage itself
  makes certain, three ties (the Hold's leader and the three falls no rumour brings there), and no home changed.
  Where a character lives or stands decides three of the nine world stages only; a stage that refuses talk needs
  no value; the manor's track gets no new tie, and the blood lord's knight none until the game shows its ground.
  The second reader's thirteen findings were taken.
  Built at 7153eebd, with a tie for the prisoner and Patches' stake and tie made one segment (the sheet's
  Later section).
- **The nine world stages, verified or dropped** (sheet W2, 2026-12-19): for each, the deed that should turn
  its flag, what must come first, what the rows of the owner's evening should show and what would show the lead
  wrong; the three conditions that are doubtful as written (the star beside the general, what the burning
  tree's flag means, the ash beside the black blade) and the two namesake fights; and keep all nine as Unknown
  until shown, with the blood lord's the only one cheap to drop.
- **Test questions for who knows what** (sheet W3, 2026-12-19): thirty-four lines of the Tarnished's, one for
  each stake and tie of W1 as built and one or two for each stage cut off, each with its stage, its state and
  what the reply must hold (the fall as fact, or nothing of it). The library was ruled out as a second road
  for each not-known question: its conditions on a world stage follow who knows (proposal 0006), two
  flag-gated lines aside. The first draft claimed otherwise, on goldens read at the wrong stage; the second
  reader caught it, and the sheet records the correction.
- **The bark pool prompt's wording** (sheet G1, 2026-12-19): six notes for the Engine session on its new prompt
  for the nameless characters' generated lines, at its asking: the status given in our own words, the word
  Tarnished where the moment names no foe or another, an answer that knows what it answers, the memory rule
  beside comrades, the gendered nouns, and how many lines use a given hour and sky. The prompt is the Engine
  session's to change.
- **The first run of C9 and W3, read by hand** (sheet R1, 2026-12-20): 1,440 and 204 replies on two models. W3:
  every cut-off stage held, and every tie and stake came as fact but two (the academy's queen, blurred with the
  other queen on the smaller model; one hearsay reply of the merchant's). C9: five leaks and five soft leaks in
  the smaller model's 720 replies, none and one in the larger's; nearly all where a question asked outright for
  what the prompt gave the character nothing to say. Twelve such holes are listed for sheet R2.
- **A line for each hole** (sheet R2, 2026-12-20): what the character says when asked, as a fact in the prompt and
  never a ban: twelve lines for eleven characters (Melina's first meeting, Millicent's sickbed, Roderika's view of
  herself, Gowry's pity, Sellen's heresy in two parts, Shabriri's argument on a stage that holds only past the
  capital's king, the pastor's bridegroom, Hyetta's fruit, Albus's raiders, Hewg's chain, D's turning aside), and
  three wordings that keep the two queens apart. Read by the second reader, whose four musts were taken. Built by
  the Engine session at 3d0a020f, with a second pack of the questions that leaked.
- **Combat seeds for the four who fight** (sheet S1, 2026-12-20): ninety-six short lines, three for each of eight
  moments of a fight, for Blaidd, Alexander, Patches and Varré. Each fits either side, any ailment and any shout,
  and is written from the character's voice fields. Read by the second reader; thirty-one lines changed.
  A set of its own for Blaidd's stage `mad` (twenty-four lines) was added the same day, read and mended likewise.

- **The second run, after the lines** (sheet R3, 2026-12-20): 132 replies read by hand. The larger model: no leak,
  and Sellen's queen right three times in three. The smaller: two leaks left of five (Melina and Millicent, one
  reply in three each), one of them the model's own knowledge of the game; Roderika and Gowry now pass. The choice
  the design leaves for a model that leaks is the owner's.

- **A third model on the full sets** (sheet R4, 2026-12-20): the owner swapped the smaller model for a newer one
  and ran both full sets on it and on the larger model, 1,644 replies. The larger: no leak a third time, 1,503
  replies in all. The new one: six leaks over four characters (Seluvis, Gostoc, Hewg, Sellen), every one the
  model's own knowledge of the game, and 55 replies with names or inventions from outside the prompt. It held
  where the first smaller model leaked. No lines follow: nothing in these prompts invited the leaks.

- **A third round for the smaller model** (sheet R5, 2026-12-20): the owner went back to the first smaller model
  and asked for one more round. Four lines (Millicent, Melina, Hewg, Sellen) and two changes to the shared prompt
  text (the sentence on where a character's knowledge ends, and one clause more in the recall line), to be
  measured on fifty questions in five packs, fifteen of them controls that held, read blind to the pack. Read by
  the second reader; seven musts taken. The shared changes are the owner's to adopt after the numbers.

- **The light check, planned** (sheet L1, 2026-12-20; O223): Lore's half of the plan. A short list of words a
  character, firing only when the reply holds a form its own prompt does not. On the 3,006 replies held: all 13
  leaks caught, no fire on the larger model, about two harmless replies replaced; a fitted measure, with the way
  to measure it unfitted. Not built: the plan goes to the owner with the Engine session's half.

  Decided the same day (O224, "Build light check"): built with its switch, the default settled after a fair test.
  The keys were frozen at 198 before any new reply was read, and the rule made simpler: a key fires when the
  reply holds it and the prompt of that turn holds no form of it.

  The fourth check done by reading (L1 section 13, 2026-12-21): every key read against its character's later
  lines, 180 of them. Eight lines of keys mended by joining our own word for the guarded thing to its key (now
  177 keys, 199 forms, 16 groups); the measure on the 3,006 replies is unchanged. Seventeen names that no later
  line gives stay keys: the mend, if alpha's counts show they bite, is in the telling.

  Built and landed on 2026-12-22 (feat/engine 1ed907c7): conversation, own lines, pool lines and what the memory
  jobs store; on until the owner settles the default. The eight mended lines came with 07297b9f.

- **The fair test's questions** (sheet Q6, 2026-12-20): 124 new questions for the 40 characters, written after
  the keys were frozen: two open questions each, one that names the hidden thing outright, and four asked where
  the character should tell. Read by the second reader; thirteen musts taken. Its reading also found that a
  player who names a thing pulls lore into the prompt that can switch a key off, which the test now measures.

- **The rest of the roster** (O226, 2026-12-22): Lore writes the profile of every named character of the base game
  who has none. Step 1, the list, is in `docs/authoring/lore/roster.md`, accepted the same day: 83 to write beside
  the 43 written, of whom only four converse, 32 speak in combat only (four of them are also met calm once) and 47
  never speak (sixteen bosses among them, whom the game never voices: O217). All 163 name numbers of the census are
  accounted for but three. The first ten's research notes are in `npcs/roster-batch-01.md` there, and the track of
  D's twin in `tracks.md` §33.

**Next:** all eighty-two profiles are in the content on `feat/lore` (landed 2026-12-22, read on sheets P33 to P37),
with library batches B27 and B28 and what is said of the festival while it is on. The Engine session checks and
merges them. Run V1 (the thirty-three who speak in a fight) is read (`reviews/V1-the-roster-in-a-fight-result.md`),
and V3 settled the one wording left (`reviews/V3-said-to-their-face-result.md`). V2, a first meeting with each of
the seven who can be met calm, is read too (`reviews/V2-first-meetings-result.md`): nobody gives anything away and
all are told apart; four profiles are mended. It showed that nearly every reply of nearly everyone opens with a set
word, and V4 and V6 (`reviews/V6-openings-in-a-talk-result.md`) looked for a way out: the engine's check already
strips a repeated opening, and Lore asks the Engine session for one stricter rule there, with no change to the
prompt. Rennala and Aureliette get more to say, as the owner asked, and V5 (`reviews/V5-more-to-say-result.md`)
shows that it works, with one fault in each new profile; both are mended. Aureliette's mend holds
(`reviews/V5b-two-mends-result.md`); Rennala's fails on the smaller model, and V5c
(`reviews/V5c-the-offer-planned.md`), which is with the owner, tries two other wordings. Building V2 showed that a
prompt read whole finds holes no check does: three fighters stood in a festival they knew nothing of, and a beaten
king heard of his own fall as news. The landing showed one more: a landmark hung on an entry that any talk draws on
takes the place of better lines, so it stands as an entry of its own. Then the third round's replies when the owner
has run it, and the fair test's. Sheet Q9 (`reviews/Q9-the-shouted-questions.md`) holds twenty-two shouts for the
call-out, with keys and bars; the Engine session builds them into a run.
**Waiting on:** the Engine session, for its check of the landing, the third round's packs and the fair test's pack
(its questions are re-rendered and handed over). The owner's game, through the Lodestar watch, for the nine flags.
