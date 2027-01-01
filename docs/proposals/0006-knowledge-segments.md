# Proposal 0006: Knowledge, global and personal, unlocked by the playthrough

**Status: decided 2026-11-30, O171 to O180 all as recommended, with the owner's note on memories and events (§2);
proposed 2026-11-29, drafted for the Engine session after C14's second run (WHY§799), and widened the same
day by the owner: a global library beside each NPC's own knowledge, versions of a part, and a session of its own to
build it (O170, decided). Its questions are O171 to O180 (§12).** Where this text and the designs differ, the designs
hold. A bare §n is a section of this proposal; DESIGN, MEM and NPC are EldenNet's design documents. Evidence: the
knowledge base (MEM §5), quest and world awareness (DESIGN §10.6, MEM §12), the prompt's blocks (NPC §7.3), the bio's
five layers (proposal 0004; O46), the shipped pilot persona and world files, and C14's second run.

## 1. What the owner asked

In chat on 2026-11-29, after C14's second run:

- "there should be two kinds of knowledge, what the NPC knows overall, and what the NPC knows at certain world/quest
  state. Then we have spoiler/filter system to ensure they don't say anything from their knowledge they shouldn't yet."
- "I think we should create a full knowledge for each NPC, split it up into segments which are linked 1. criteria (can
  be more than once) 2. spoiler filter (placed within segments, so parts of segments can be filtered not to say yet to
  player. This way EldenNet can automatically filter/disable knowledge segments of each NPC."
- "each segment will unlock as world/quest state changes (EldenNet will know and automatically unlock knowledge)."
- Asked whether to add a light check on what NPCs say (an output filter), the owner pointed to the above: the filter is
  on the knowledge given to the NPC, by segment, and automatic.
- "that's right, we will create global knowledge, what is elden ring and every lore and history and descriptions. then
  those will be split up into their own categories, each with references. This way we can link any part to any NPC as
  knowledge (NPCs know different things). What I talked about earlier is now global knowledge, that's personal
  knowledge." The segments above are personal knowledge; the library of lore is new.
- "knowledge gets selected and injected into NPC's profile, then parts of that can be filtered or rewritten (these
  parts could have more than one version pre-written, then spoiler system swaps them out as the player progresses
  story/quest) to prevent spoiler".
- The owner also decided who builds it (O170; §11).

## 2. Two layers, and what each file holds

| | At every state (overall) | By state |
|---|---|---|
| Who the NPC is | the bio's first meeting (0004 §3.1) | its stage track: where it stands |
| What only it knows | segments open at every state | segments, parts and versions, by their criteria |
| What it shares with others | links to library entries open at every state | links to entries, parts and versions |

**The principle.** The bio says who the NPC is; its stages say where it stands now, one value per stage (`road`,
`gist`, `where`, `mood`); its knowledge file says what it knows, any number of pieces, each opened by its own criteria.
The library holds the world's lore once, for every NPC that links it. Nothing is filtered after the model writes: the
filter is on what is given (§8).

**Memories and events** (the owner, 2026-11-30, with the decision: "there will be memories and event that happen,
which are something the NPC lives through or player causes them, I also like that there is news and rumors"). Beside
the library and the personal file, what an NPC lives through and what the player causes reach it as memories and
events, and what happens elsewhere as news and rumour: the memory system (MEM §1 to §13) and `known(P)` (MEM §12), as
designed. This proposal changes neither; the knowledge session makes its files meet them, and proposes, if it finds
the need, criteria that read what an NPC remembers.

## 3. The global library

### 3.1 Categories and references

- **One file per subcategory:** `knowledge/lore/<category>/<subcategory>.toml`, each entry's id
  `lore.<category>.<subcategory>.<slug>`, which is its reference; a part is `<id>#<part>`. Slugs are ours, lowercase,
  at most 32 characters; ids never reach a prompt.
- **Categories** (O174): places (by region key, `regions.toml`), peoples (peoples, houses, orders), figures (by house
  or allegiance), history (by age), powers (gods, runes, grace and the like), beasts (by kind), things (arms, relics,
  crafts: what folk know of a thing, never what its in-game description says), customs (trades, faiths, sayings).
- **References between entries:** `see` lists related entries, for authors, the review and the devkit's viewer; `src`
  lists the research notes an entry is written from; `ids` holds numbers from the census or the devkit (a region's,
  a place's) for coverage checks only (§9.1). None of the three is ever rendered.
- **`about`** (figures only): the profile id an entry tells of. That NPC never links it (its bio is its own account),
  so its name stays out of its own prompts until the game shows it (DESIGN §10.4, layer 3).
- **`content`:** `base` or `dlc`, as the roster index has it (O46; O176).

### 3.2 Entries, parts and versions

- **An entry:** `id`, `when` (a list of criteria, any one opens it, §4.4), `spoiler` 0 to 3, `topics` (at least 2,
  MEM §5.4's matching), `lexicon` (the proper nouns its texts introduce, MEM §7.2), `see`, `src`, `ids`, `about`,
  `content`, `note` (never rendered), the provenance fields `drafted` and `review` (PL12), and either `text` or parts.
- **A part** (`[[entry.part]]`): `id`, `when` (narrows its entry's), `spoiler` (at least its entry's), `topics` (added
  to the entry's), `lexicon`, and either `text` or versions. An entry's own `text` is its first part, `base`.
- **A version** (`[[entry.part.version]]`): `when` (narrows its part's), `spoiler` (at least its part's), `text`,
  `lexicon`. **At most one version of a part holds at a time: the last in file order whose criteria hold** (O172), the
  rule stages and track steps already follow (NPC §3.2, MEM §12.3). With none holding, the part is silent. A version
  never holds before its part, nor a part before its entry. A link names an entry or a part, never a version: which
  version an NPC is given is the spoiler system's choice, at the player's state.
- **Text** is at most 300 characters, impersonal (no "you"), in our own words, written to stand alone, and says what is
  held to be so, plainly: how surely an NPC holds it is its link's certainty (§4.3). Lore the land itself disputes is
  two entries, each linked by those who hold it.
- **Caps:** at most 8 parts to an entry, 4 versions to a part and 4 criteria to a list, each criterion at most 400
  characters (MEM §6.5).

*Later (2026-12-28; MEM §5.4):* keys that came after this proposal: an entry's `named`, `near`, `looks`, `by_name` and
`subjects`, and a character's own segment's `wares`. What each does stands in MEM §5.4 and in Lore's sheets named there.

### 3.3 Example: one part, three versions

```toml
# knowledge/lore/places/leyndell.toml (excerpt; illustrative, our own words); src and note are never rendered
schema = 1

[[entry]]
id      = "lore.places.leyndell.great_tree"
when    = ["true"]
spoiler = 0
topics  = ["tree", "great tree", "crown", "golden"]
lexicon = []
src     = ["lore-note:places.leyndell"]       # our research note, as roster notes are (DESIGN §7.8 step 2)

  [[entry.part]]
  id = "crown"
    [[entry.part.version]]                    # every state; it says nothing of what may come
    when = ["true"]
    text = "A tree of vast size rises over the land, and its golden crown can be seen from far off."
    [[entry.part.version]]                    # read as knows('erdtree_burned') for each NPC that links it
    when    = ["world('erdtree_burned')"]
    spoiler = 2
    text    = "Where the great tree's golden crown stood over the land, there is fire and smoke."
    [[entry.part.version]]
    when    = ["world('capital_ashen')"]
    spoiler = 3
    text    = "The great tree is a blackened shape against the sky, and grey ash lies over the city below it."
```

Before the burning every NPC that links the entry is given the first version; after it, an NPC with the news is given
the second; once the capital lies in ash, an NPC with that news is given the third, and one without it keeps the
second (§4.5). While a later version's flags are unverified, the earlier one stays: stale, never a leak (MEM §12.8), so
an early version never says that a later event has not happened (W7).

## 4. Personal knowledge: one file per NPC

### 4.1 Segments

`knowledge/npcs/<id>.toml`, one per persona or character profile (O177), at most 16 KB, at most 48 segments of
`[[segment]]`:

- `id` (slug, unique in the file); `when` (criteria, any one opens it; required, `["true"]` for every state);
- `block`: `known` (block 7, the default), `self` (block 3: the revealed layer, later truths about its own past, aims
  and ties) or `news` (block 5b, through `known(P)`);
- `mode`: `topic` (the default) or `always`, for `known` only; `certainty`: `fact`, `rumour` or `belief`;
- `spoiler`, `topics`, `lexicon`, `priority` (0 to 100, default 50), `ephemeral` (MEM §5.3), as KB entries have them;
- `text`: at most 300 characters for `known` (MEM §5.1's rules), 80 words for `self` (today's `unlock.text`), and 25
  words and 160 characters for `news` (a tie line, MEM §12.2);
- `link` (`known` only): library references; each linked unit takes the segment's criteria, certainty, mode and
  priority;
- `news` (`news` only): one `w:<id>` or `q:<track>`, with `from` for a track's earliest step, `basis` and `evidence`
  (W8), and `by`: `tie`, the default (today's Tie path, which needs the NPC to hear), or `own` (today's stage `knows`,
  the Own path: world stages only, held as fact whatever it hears);
- `over`: a library reference this segment stands in for (§4.3, O180); a list, and for `self` segments too, since
  2026-12-24 (WHY§1716);
- parts (`[[segment.part]]`) and versions (`[[segment.part.version]]`), as in §3.2; a segment's own `text` is its
  first part.

### 4.2 Parts and versions

A part's criteria only narrow its segment's: a part opens when its segment is open and one of its own criteria holds,
and a version when its part is open and one of its own holds. Its spoiler is at least its segment's. So a segment can
open in steps, and the spoiler system swaps a part's versions as the story moves, all without a runtime filter.

**Sub-tables, not inline markup in prose.** A part could have been a marked span inside a segment's text. It is a
table of its own because:
- each part keeps its own criteria, spoiler, lexicon and topics as data the lints and the review read, where markup
  would put template logic in content (NPC §3: no template logic in persona files);
- a part written to stand alone always reads whole, where a span cut out of a sentence leaves fragments;
- W6's lexicon rule must know which names each text introduces;
- an id lets the goldens, `shown_context`, the memory job's C lines and the F11 view name it;
- a diff shows a changed part as itself.

### 4.3 Links: naming a library entry, and both criteria

- **Naming:** `lore.places.leyndell.great_tree` links the entry with every part, each as it opens;
  `lore.places.leyndell.great_tree#crown` links that part alone. A link never names a version.
- **Both must hold.** A linked unit opens for an NPC only when every level of its chain holds: the entry's criteria,
  its part's and its version's, and the linking segment's (and its part's, if the link sits in one). So a link never
  opens lore earlier than the library allows, and the library never gives an NPC lore it does not link. Its spoiler is
  the highest along the chain.
- **`world()` in the library reads as `knows()` for the NPC.** A library criterion `world('x')` holds for an NPC only
  when x holds and that NPC has the news by some path of `known(P)` (MEM §12.5), and the unit is held no more surely
  than the NPC holds x. So a description of the land after an event reaches only those who have heard of it.
- **A stand-in.** A segment with `over = "<ref>"` hides that library unit for its NPC while the segment is open, and
  its own text shows instead: the NPC's own view, true or mistaken, held as its certainty says (O180). It never opens
  the unit it stands in for.

### 4.4 Criteria

- **Lists, any one.** Each level's `when` is a list of predicates in MEM §6.5's language; one that holds in Unlock mode
  (MEM §6.4) opens the level. At a unit's effective spoiler of 2 or more, each criterion is checked by MEM §7.4 on its
  own: one with an unverified flag never opens, and another in the list still may (O173).
- **In the library:** `flag()`, `boss()`, `stage()`, `world()`, `runes`, `journey`. No `knows()` (the library knows
  no NPC), no `region()`, and never `world()` under `!`, since it reads as `knows()` (W11).
  *Later (O198, 2026-12-05):* an entry filed under `places/<key>` may name `region('<key>')`, its own region and no
  other, as one more criterion, at an effective spoiler of 1 at most: a place's level-1 ground opens while the
  Tarnished stands in it.
- **In a personal file:** `flag()`, `boss()`, `stage()`, `knows()`, `region()` (never in a `self` segment, which is in
  the cached prefix), `runes`, `journey`, and two new atoms for a persona's own track: `during('s')`, while s is the
  stage whose content the prompt shows (the active stage, or the one a stage that only restricts inherits from), and
  `since('s')`, while that stage is s or one after it in file order. Both read what NPC §3.2's strict rule has
  settled, so an unverified stage is never during or since. No `world()` and no `knows()` under `!`, as W11 has it.
- **Over the chain**, a unit with an effective spoiler of 1 or more is never open at every state: some level of its
  chain has no `true` criterion (MEM §5.1's rule, over the chain).

### 4.5 Example: Kalé

```toml
# knowledge/npcs/kale.toml (excerpt; illustrative, our own words, invented where the shipped persona has nothing)
npc = "kale"

[[segment]]                       # his trade, at every state (the shipped persona names keys no file holds yet)
id = "trade"
when = ["true"]
mode = "always"
certainty = "fact"
text = "A lone trader lives by knowing which roads are watched, which are washed out, and who pays."
  [[segment.part]]                # narrows "trade"; any one of the three opens it
  id = "busier"
  when = ["knows('castle_fallen')", "knows('queen_fallen')", "knows('general_fallen')"]
  spoiler = 1
  text = "Since word of a great fall reached the road, more travellers stock up before they set out."

[[segment]]                       # the tree he sees over the grassland: a link to the library (§3.3)
id = "tree"
when = ["true"]
certainty = "fact"
link = ["lore.places.leyndell.great_tree"]
```

| State | Block 7, always | Block 7, by topic ("tree") |
|---|---|---|
| `fresh` | `trade` | `#crown`, first version |
| `after_godrick` | `trade`, `trade#busier` (the castle's fall reaches him by his ground) | `#crown`, first version |
| `erdtree_burned` | `trade`, `trade#busier` | `#crown`, second version, as fact: the sky over him |
| `ashen` | `trade`, `trade#busier` | `#crown`, second: the capital's ash (spoiler 3) reaches him by no path |

His two tie lines become two `news` segments (§6); his test question's topic, why the caravans scattered, stays an
eval-only `forbid` on his stage, and no segment holds it in v1 (NPC §3.4).

## 5. Assembling the prompt at each state

At each flag generation, for each NPC, memoised as `known(P)` is (MEM §12.3):

1. **Open.** A unit (a segment's text, a part, a linked entry or part) is open when every level of its chain holds by
   §4.3 and §4.4.
2. **Choose a version.** For each open part with versions, the last in file order whose criteria hold; none, silence.
3. **Stand-ins.** A unit an open segment is `over` is dropped for that NPC.
4. **Route**, within the caps that stand today (DESIGN §10.4; NPC §7.3):

| Segment | Prompt block | Per turn | Cap |
|---|---|---|---|
| `self` | 3, after the first-meeting self, in file order | every open one | 80 words at once; block 3's 350 |
| `news` | 5b through `known(P)`; the since-line and the cue | MEM §12.6's selection | 4 lines, 200 tokens |
| `known`, `always` | 7, under its certainty labels (MEM §5.5) | at most 4, by priority and file order | block 7's 280 |
| `known`, `topic` | 7, beside the world topic offers | at most 3, by MEM §5.4's score | block 7's 280 |

5. **Record.** Each shown unit goes to `shown_context` by id, as KB keys do (MEM §5.5); the memory job renders it as a
   C line. `ConversationEnded.known` is unchanged.

- **Short prompts.** Library links are by topic unless a segment says otherwise, so lore enters a prompt only when the
  talk touches it; a lint holds at most 4 `always` units open at every fixture state (MEM §5.4's lint, over units),
  and an NPC's file expands to at most 128 linked units (64 until O192, 2026-12-04). At an equal score the NPC's own text goes before a library
  unit, then priority, then id. A topic match chooses only among open units (MEM §5.4's aliases rule), so a word in the
  Tarnished's line never opens anything.
- **The cache.** Blocks 1 to 5 change only with the stage or the set of open `self` units, at one cache-B miss each,
  as a stage change costs today (MEM §12.6; T5 restated). Block 7 is uncached, as before. The caps, the 3,500-token
  hard cap and the trim order are unchanged.
- **Background jobs.** The memory job reads what it reads today; the lived layer's update reads the open `self` units
  where it read the revealed layer (MEM §13.3). Nothing reads a locked unit (O86). Units are private: no other NPC's
  prompt and no page receives one.
- **Absence is silence.** A locked unit, or a part with no version holding, renders nothing, and no prompt says that
  something has "not yet" happened.

## 6. What stays shared

The world stages stay one file for every NPC (`world/stages.toml`, nine in v1), with the tracks (`world/tracks.toml`),
the flag catalogue, `regions.toml`, `lexicon/public.toml` and `knowledge/aliases.toml`. A segment refers to a world
stage by id and never copies its line. The NPC's own view of a world event is a segment of its own:

```toml
[[segment]]                       # Kalé's own line for the castle's fall: today's [[awareness.tie]], field for field
id = "castle_news"
block = "news"
news = "w:castle_fallen"
when = ["true"]
spoiler = 1
text = "Travellers off the castle road say the castle on the cliffs is masterless: the one who ruled it is dead."
```

**Why shared.** The roster plans for about 140 profiles (DESIGN §7.8), each of which may know a dozen events; copied
into each file, one fix to a world fact would be a hundred edits and a hundred reviews, and the copies would drift.
Derived once from the frame, a world stage keeps the save as its latch, and `known(P)` spreads its news by sky, ground
and road, which no copy per NPC could do. The library is shared for the same reason. **World stages stay beside the
library** rather than becoming its events category (O175): they are derived state with rules lore never needs
(outcome flags only, W1; NG+, W3; 32 at most; reach and the Sky, Near and Word paths; the since-line, the cue and the
`slew:` claims), and news is known by where an NPC stands and what it hears, while lore is known by who it is (its
links). Folding them in would give every category two rules, or one category rules of its own, and rewrite MEM §12's
tests and C14's sets for no gain. Library criteria name them with `world()`, and segments with `knows()` and `news`.

## 7. What it replaces, merges, and leaves untouched

**Replaced or merged:**
- **KB entries** (`knowledge/*.toml`, MEM §5): one NPC's become segments in its file (`key` → `id`; `requires` →
  `when`; a key's variants → a part's versions; `region` → a `region()` criterion; `mode`, `topics`, `certainty`,
  `priority`, `spoiler`, `lexicon` and `ephemeral` keep their meaning). Those of several NPCs or `all` become library
  entries, and links replace `who`. The KB is not built yet (roadmap S14.1.a), so nothing is written twice.
- **`knowledge.always` and `knowledge.topics`** (NPC §3.1): gone; the file is the list.
- **`stages.unlock.text`** → `self` segments with `during('<stage>')`; **`stages.unlock.kb`** → `known` segments or
  links with the same criterion.
- **`stages.knows`** → `news` segments with `by = "own"` and `since('<stage>')`; where a later stage replaced the list,
  `during()` criteria instead.
- **`[[awareness.tie]]`** → `news` segments (`item` → `news`, `line` → `text`; the rest as it is).
- **A roster bio's `knows` and `[[knows_when]]`** (NPC §4.5) → segments, with `["true"]` and with their criteria. A
  gap closes: a `knows_when` may read `world()` today (NPC §4.5's example; PL3 refuses `knows()`), so a character can
  hold an event's detail that `known(C)` has not brought it; as a segment it reads `knows()`.
- **Proposal 0004's revealed layer** (§3.2, §8) is these segments. Its "entry with a condition, shown always or only
  when relevant, a shared key so that a later stage replaces an earlier one, and a span" are criteria, `mode`,
  versions and `ephemeral`; and its condition, which "requires both the Tarnished's verified progress and that the NPC
  would know it", is §4.3's rule that a library entry's and a segment's criteria both hold.

**Untouched:** the bio's first-meeting, companion and lived layers and the Tarnished's own (0004); the stage machine
and every stage field not listed above (`id`, `when`, `identity`, `where`, `mood`, `gist`, `road`, `at`, `hears`,
`awaits`, `heard`, `short`, `chat`, `state`, `approach`, `beckon`, `talked`, and the eval-only `forbid`); the
`[awareness]` settings `home`, `news`, `skip` and `sleep_leads`; world stages, tracks, the catalogue, the predicate
language (with two atoms added), Unlock and Restrict, MEM §7.4, strict mode, `known(P)` and its paths, block 5b, the
since-line, the cue, `world_seen` and the claims; the prompt's blocks, caps and trim order; cards and barks, which know
nothing of this in v1 (a card may link spoiler-0 entries in a later version); the player's own profiles, which may
link library units open now (the editor's picker, as for `knows_when`, NPC §4.7), never shipped; and the pages, which
show no unit.

## 8. Spoilers

- **Still by grounding alone** (O86). What reaches a prompt is what is open at the player's state, chosen when the
  prompt is assembled; the model's reply is matched against nothing (MEM §7.3). Segments, parts and versions are O86's
  first layer, structure (DESIGN §10.4), in one place; positive grounding, runtime names (with §3.1's `about`) and
  the developer-label firewall (ids, criteria, `src`, `see`, `note` never reach a prompt) are unchanged.
- **Verified only:** a unit at spoiler 2 or more opens only on a criterion whose every flag is verified, as today, each
  criterion on its own (§4.4; O173).
- **What it does not solve:** the model's own knowledge of Elden Ring from its training. C14's second run's worst leak
  was at `fresh`, where nothing holds: replies spoke of the tree's burning as rumour and of stars seen falling
  (WHY§799). No file held either; the model did. Nothing given to a prompt removes what the model brings, so O86's
  remedies stay: C9's test questions per character, a model that leaks replaced in the presets, or a light check if
  the owner turns one on by a later decision. This proposal adds no output check.
- **What it adds:** lore in a prompt can prime the model's own memory: §3.3's first version is just the kind of text
  that may draw out what the model knows of the tree's fate. The anti-priming review (MEM §7.5) reads each early
  version for what it invites, links stay by topic, and the topics of parts locked at a fixture state are ready topics
  for that state's test questions, named as topics, never stated (MEM §7.8).

## 9. Authoring and checks

### 9.1 Building the library

- **Our own words, written once.** One research note per subcategory or entry under `docs/authoring/lore/`, as the
  roster's are (DESIGN §7.8 step 2), from our research documents and the author's play; never game text, never a
  quoted or close-paraphrased line or description. Drafts go through the roster's method (one offline call per note,
  reading the note, the schema and the caps only), and a person edits and accepts every entry, part and version;
  `kb-draft --check` finds no run of 6 or more words shared with the author's own export, on the author's machine.
- **The game scan supplies ids and counts only.** The census (`roster-scan`) and the devkit (O74, O75), or DataPiler
  (DP35), report which regions, places, characters and bosses exist, as ids and counts, so coverage can be checked
  (entries' `ids`; KN9). Never a name, a text or a description: names stay in the git-ignored census.
- **Order:** the library grows with the roster's batches (by region or hub, DESIGN §7.8): each batch writes the
  subcategories its NPCs link, then their files beside their bios.

### 9.2 Review

As today, when written (MEM §7.5): the first meeting under the Stranger Test; every unit read at each fixture state
where it opens, with the one question, could this person, at this state and in this place, know and say it. A library
entry is reviewed once, each part and version at the states where it holds, and each NPC's file is read with its
links' texts as the unlock golden lists them (§9.4), so the reviewer sees what the NPC holds. A second reader reads
every unit of spoiler 2 or more.

### 9.3 Lints (CI, `eldennet-engine lint`)

| Lint | Rule |
|---|---|
| KN1 Ids | Ids unique; an entry's category and subcategory match its file; refs resolve; `link` only in `known` |
| KN2 Criteria | Each parses (MEM §6.5), catalogue aliases only, the atoms of §4.4 per file; W11's rules carry over |
| KN3 Narrowing (warn) | A part or version whose own criterion holds at a fixture state where its parent is closed |
| KN4 Versions | Per part and fixture state, the version that holds goes to the golden; dead versions and gaps warned |
| KN5 Spoiler | Each level at least its parent's and its criteria's flags and world stages (W2); §4.4's chain rule |
| KN6 Verified (release) | A route at spoiler 2 or more on an unverified flag is reported inert, as W8 reports ties |
| KN7 Caps | The caps of §3.2, §4.1 and §5; at most 4 `always` open per fixture state; block 5b within W5 |
| KN8 Wording | W6 and W7 on every text (W6 knowing the enabled personas' names since O196); library texts impersonal; no "quest"; `about` never linked by its NPC |
| KN9 Coverage (report) | Census ids with no entry; profiles with no knowledge file |

KN4 in full: at each fixture state (and with each world stage its versions name turned off, as W10 does), the version
that holds is recorded; a version that holds at no fixture state is dead (a warning); where the part is open and no
version holds, it is a gap (a warning, unless the part declares `silent = true`); where two hold, the later in file
order wins by rule, and a later winner with a lower spoiler than an earlier one that also holds is a warning (a likely
slip in their order).

### 9.4 Goldens and C14

- **Unlock goldens:** per NPC and fixture state, the open units with their block, certainty and version, made by
  `eldennet-engine golden update`, read by the reviewer and committed (MEM §7.8); a later change shows as a diff.
  As built (WHY§981, 2026-12-05): one file per character under `tests/knowledge/golden/unlock/`, listed by the index
  `tests/knowledge/golden/unlock.txt`, which is still the file the check names; a character's file lands or
  changes alone, and no one file grows with the roster.
- **T2 stays** as the hand-written oracle of `known(P)`'s rule on Kalé, the Lantern-Keeper and the CI fixtures, apart
  from the code it tests (MEM §12.11).
- **C14's truth tables are derived, not written twice.** The judge's table for each NPC and state comes from the same
  compile that builds the prompt (world items with certainty and path, and the open units by id), so the judge checks
  against what the prompt could hold, and the roster needs no tables by hand. What it costs: a derived table cannot
  catch a unit that opens too early; the review of the unlock golden and C9's questions do. The pre-screen also reads
  the lexicon of units locked at spoiler 2 or more, as it reads unknown items' (names only; topics stay the world
  items'), a widening measured on the first library batch.

## 10. Migration and the engine

1. **The format, the compiler and the lints**, on invented CI fixtures: a test library, `test_stake`, the
   toll-warden (NPC §4.5).
2. **Kalé and the Lantern-Keeper:** their KB keys (six and one, which no file holds yet) and Kalé's two tie lines.
   T2's tables and the block-5b goldens must be byte-identical before and after the move, which shows it faithful.
3. **The five other personas** at v0.5, with their tracks and S6's verifications (roadmap S14.1).
4. **The roster**, batch by batch (DESIGN §7.8; roadmap S14.2).

**In the engine (a sketch).** In en-core's knowledge part, a compiler beside `Knowledge::build` reads
`knowledge/lore/` and `knowledge/npcs/`, resolves references, expands links into units (each with its chain of
criteria lists, effective spoiler, certainty and versions), and fills what the core reads now: the Own and Tie inputs
of `known()` (today from `stages.knows` and `[[awareness.tie]]`), block 3's revealed lines, and block 7's entries for
MEM §5.4's selection, which is not built yet. New in evaluation: criteria lists, `during()` and `since()`, and the
reading of library `world()` as `knows()`, memoised per flag generation as now. Beside them: unit ids in
`shown_context`, the F11 World tab's units (each with its version and the first criterion that fails), the lints and
the goldens. No new thread, table, event kind or prompt block. It is not sized here: the session that builds it sizes
it when it plans the work (§11).

## 11. Who builds it

Decided by the owner on 2026-11-29 (O170): once this proposal is decided, a new session of its own owns the knowledge
and lore system (the library, its references, categories and subcategories, and the personal files), the quest and
progression system, the playthrough (world stages, tracks, stages and who knows what, MEM §12), and the criteria and
spoiler system (selecting knowledge into each NPC's prompt, filtering parts and swapping versions). It builds the
format, the library, the personal files and the selection and unlocking in the core (en-core's knowledge and
playthrough parts), on branches of its own. The Engine session merges its work and keeps the roadmap, the reasoning
log and the decisions; each slice of the Engine session's in flight that touches these parts hands them over, with
their tests and goldens.

## 12. Questions for the owner

### O170 (decided): a session of its own for knowledge, the playthrough and spoilers

Decided by the owner on 2026-11-29, as §11 sets out; recorded with the owner's words in DECISIONS.md (O170).

### O171: The knowledge structure

(a) **Recommended.** §2 to §5: a library written once and linked, one file per NPC of segments, parts and versions,
each level with its own criteria; a link never opens lore before the library allows; stages keep where an NPC stands,
the file what it knows. (b) Personal files only in v1, the library after v1.0, shared lore copied into each file until
then. (c) Today's design: KB entries, ties, stage fields and `knows_when`, spread as they are.

### O172: Which version of a part holds?

(a) **Recommended.** The last in file order whose criteria hold: the rule of stages and track steps, so one rule for
authors and the core; it needs no stage track (library entries and roster NPCs have none) and follows a world stage, a
flag or a stage alike; an unverified later version leaves an earlier one, stale, never a leak. (b) Ordered by the
NPC's stage, each version naming a stage of its own track: personas only. (c) Versions with exclusive criteria, any
overlap refused: an early version would need `!knows()`, which strict mode cannot carry (W11), or `!world()`, which an
unverified flag leaves Unknown, so both versions would go silent.

### O173: Several criteria, and verified-only unlock

(a) **Recommended.** Each criterion on its own: at spoiler 2 or more, a criterion with an unverified flag never opens,
and another in the list still may; each is a route the author wrote and the reviewer read. (b) The list read as one
`||`, every branch verified (MEM §7.4 as written): an unverified route then keeps a verified one shut.

### O174: The library's categories

(a) **Recommended.** Eight, each with subcategories (§3.1): places (by region), peoples, figures, history, powers,
beasts, things, customs; ids `lore.<category>.<subcategory>.<slug>`; a category is added by decision only. (b) Four
broad ones (places, peoples, history, powers), subcategories free. (c) No fixed categories: free tags on each entry.

### O175: World stages: beside the library, or its events category?

(a) **Recommended.** Beside it, in `world/stages.toml` as today, named from the library with `world()` and from
segments with `knows()` and `news` (§6). (b) The library's events category, carrying reach, regions, line, short and
the rest. (c) Ordinary library entries, with `known(P)`'s spread of news by sky, ground and road dropped.

### O176: One library per game?

(a) **Recommended.** One library for Elden Ring, entries marked `base` or `dlc` (as the roster index, O46), the
expansion's read only where the player has it; content plugins (O65, from 1.1) add entries under their own id prefix,
checked by the same lints, and never change EldenNet's. (b) One library per content pack (the base game, the
expansion, each plugin), merged at load. (c) One library for every game EldenNet may serve later, entries tagged by
game.

### O177: One knowledge file per NPC, or per NPC and region?

(a) **Recommended.** One per NPC: one place to read, review and diff; what changes with place is a `region()`
criterion or a stage's `during()`. (b) One per NPC and region, for NPCs whose stages take them across regions. (c) One
per NPC, split by region only past the 16 KB cap.

### O178: Quest knowledge: in the NPC's file, or the quest's?

(a) **Recommended.** The NPC's own part in its questline in its own file (its stage track in its persona file); what
others know of a questline from the track's `heard` lines (MEM §12.2) and from library entries they link. (b) One file
per questline holding every NPC's segments about it. (c) Everything in the NPCs' files, the tracks' `heard` lines
copied to each listener.

### O179: A segment several NPCs share

(a) **Recommended.** A library entry, linked by each NPC with its own criteria and certainty: one place to fix it.
(b) Group files (`knowledge/groups/<id>.toml`, such as the grassland's merchants), included by their members. (c) A
copy in each file, with a lint for drift.

### O180: An NPC's mistaken belief

(a) **Recommended.** A personal segment `over` the library entry or part, held as `belief`, with its own text (§4.3);
a mistake many share is a library entry of its own, linked as belief. (b) A belief mark on the link, with a short note
added to the library's text. (c) The library holds each common error beside the truth, and links choose between them.
