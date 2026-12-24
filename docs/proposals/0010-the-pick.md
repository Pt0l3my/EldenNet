# Proposal 0010: The pick: knowledge chosen by the talk and by the situation

**Status: proposed 2026-12-05 by the knowledge session; O202 decided (§6); the references and the pick are built
(§2.4), and the keys for memories (§2.5). Block 7 holds 1,000 tokens for now (O204, 2026-12-06).**
It holds the second half of the owner's answer of 2026-12-05 to proposal 0009's O201: "should we also introduce an
automatic context driven knowledge prompt injector with schema and decorator logic (what SN does)? We could have a
full knowledge set built for every important NPCs, which will be part of their profile and then EldenNet would pick
up to 10 (default) that are most relevant to the ongoing subject and the situation/event. For that, we need very
sophisticated knowledge system with references for each entry in the system so that EldenNet can pick them on the
fly reliably." Proposal 0009 builds the full set; this one chooses from it. A bare §n is a section of this proposal;
MEM is the design document, SN04 the research note on SkyrimNet's memory and knowledge. Where this text and the
designs differ, the designs hold.

## 1. The need

Proposal 0009 gives a character two to three times the lore a hand had picked for it, and the library is a fraction
of the map's. Today MEM §5.4 shows at most four standing lines and three chosen by topic words in the last lines of
the talk. It reads nothing of where the two stand, what has just happened or who is near, and a line an NPC starts
by itself gets the standing lines alone. The wider the set, the more the choice matters.

## 2. What is proposed

### 2.1 References: what each entry is about

So that a line can be chosen reliably, every entry names what it is about, in closed keys checked at load. The
field is `subjects`, on an entry or on one part of it (`about` is already a figures entry's own profile):

```toml
[[entry]]
id       = "lore.figures.golden_lineage.godrick"
subjects = ["boss:godrick", "w:castle_fallen", "region:stormveil", "region:stormhill"]
see      = ["lore.places.limgrave.castle"]
```

A subject key is a character (`npc:`), a region (`region:`), a boss of the flag catalogue (`boss:`), a world stage
(`w:`) or a quest's road (`q:`). Three need no word: an entry is about itself, a `places.<key>` entry about
`region:<key>`, and a figures entry with `about` about that profile. The other entries it bears on are its `see`,
which the library already carries. The words by which a subject is spoken of stay where they are (the entry's
topics, the lexicon and `aliases.toml`).

### 2.2 The pick: up to ten lines, by the talk and by the situation

Today MEM §5.4 shows at most four standing lines and three chosen by topic words in the last lines of the talk.
The owner asks for a picker in the manner of SkyrimNet's: the full set kept for each character, and the most
relevant lines taken on the fly. Most of its parts exist here under other names (SN04 §9):

| SkyrimNet | Here |
| --- | --- |
| a condition evaluated for each NPC | `audience` (0009 §2.2) and the entry's criteria |
| always-inject | mode `always` |
| importance | `priority` |
| a knowledge key, the most specific entry winning | versions, and `inside` over the text from outside |
| relevance to the talk, by embeddings | topic words in the last lines (MEM §5.4) |
| the result count (five) | block 7's caps |

What is added:

1. **The situation as keys.** Each turn's context becomes a set of subject keys: the talk (through the lexicon and
   aliases, as today), the region and site the two stand in, the event that prompted the line (who fell, what was
   fought, what was given), who is near, and the speaker's active stage.
2. **Scoring by overlap.** A unit scores by the keys it shares with the context: most for the newest line of the
   talk and for the prompting event, less for earlier lines, the place, those near and the speaker's own road; a
   little for a unit whose entry shares a reference with a unit that scored well (so that her house comes with her
   name), and for a line shown last turn (a follow-up). `priority` breaks ties; a character's `inside` line goes
   before a line from outside.
3. **Up to ten lines** (`knowledge lines a turn`, a setting from 4 to 16, default 10), standing lines within the
   ten.
4. **Lines an NPC starts itself** are picked the same way, from the place, those near and the events it has lately
   perceived, where today they get the standing lines alone.

§2.4 holds the weights as built.

It stays deterministic: the same content, state and context give the same lines on every PC, with no model to ship,
and a golden pins it.

### 2.3 Who carries what

The turn stays game-shaped: the engine hands the selection the game's own ids (the place's row and region key, the
near characters' persona ids, the prompting event's kind and the ids in it, the speaker's active stage), and the
knowledge model maps them to subject keys with tables of its own, loaded and checked with the library. So every key
lives where the lints can see it.

### 2.4 The pick as built: the weights

A line may be chosen when it is open, is a `topic` line and has a certainty. It takes points for each of these:

| What touches the line | Points |
| --- | --- |
| A topic word of its own in the Tarnished's newest line | 4 for each word |
| *Since 2026-12-23 (0015 §6; WHY§1628):* a subject of the Encyclopedia named by its title in the newest line | 4 for the lines of that record, 2 for those of the records it leads to |
| The same in the two lines before it, or in the NPC's own last line | 2 for each word |
| It is about someone in the event that prompted the line | 4 |
| It is about an affair the speaker has newly learned (the since-line's, the cue's) | 3 |
| It is about someone in an event the speaker perceived in the last two minutes | 2 |
| It is about a named one who stands near | 2 |
| It stands beside a line the moment is about (below) | 2 |
| It is about the region the two stand in | 1; *since 2026-12-24 (WHY§1710)* nothing for a line that merely stands beside another: among such lines it decides after the question's own words |
| It was shown last turn | 1, for the order alone |

- **Chosen** when the talk touches it, or when the rest gives it two points. So the region alone chooses nothing;
  it lifts a line that something else has chosen.
- **Beside.** When the talk, the prompting event and what was newly learned give a line four points, the moment is
  about it, and its neighbours come with it: the other parts of its entry, the entries its `see` names, and the
  entries whose `see` names it. Those near, what happened lately and the place bring no neighbours: they stand
  around the moment, and would otherwise fill every turn in a crowded place.
- **One key counts once,** at the most any source gives it: someone who is near and is in the prompting event is
  four points.
- **The speaker and the Tarnished are no line's subject.** A line is not about the moment because the speaker is in
  it; a card and a character with no profile name nothing.
- **Shown last turn chooses nothing.** MEM §5.4 kept such a line one turn more by that point alone; with room for
  ten, a line once shown would have stayed as long as there was room. The two lines before the newest still count,
  so a follow-up keeps its lines for two turns as before.
- **The order:** by points; then the NPC's own text before the library's and the land's; then `priority` (a news
  item's rank); then id.
- **The room:** the setting's lines, less the standing lines (four at most) and the cue's own line. A news item
  block 5b has no room for is offered by the talk alone, as before.

- **A fight's bosses** score as the others in an event do: four in the event that prompted the line, two in one
  lately perceived. The engine's fight events carry the name each boss bar shows, by the game's own id, and
  `knowledge/bosses.toml` names the boss of the flag catalogue for each id. The table ships empty: a row goes in
  only once S6 has verified its id in game (O48), and a bar no row names is no key.
- **A text that stands in for a library line** (`over`) is about what that line is about, so the situation picks
  it as it would have picked the line.

**Not built yet, each waiting on another part:** the speaker's own road (its stage, with the stage tracks); the
site within a region (S2 maps the map's blocks); the bosses' rows (S6).

**Measured on the pilot's packs:** C11's forty prompts do not move; one of C14's forty-six gains one line (a
neighbour). The three pilot prompt goldens keep their text: the pick chooses one to four lines more, and block 7's
280 tokens trim them, so its budget is the bound to measure next (the Engine session's).

**Later, 2026-12-06 (O204).** Measured after the switch, the cap bound the pick and not the count: C14 kept 3.4 of
the 5.5 lines chosen. The owner's answer: "We can raise token cap to 1k for now. As long as the full dialogue prompt
is around a few thousand tokens in average for a new NPC prompt (without extra memories, etc.) I don't care yet. If
the prompt gets too long we can trim back later and optimise. For now make sure we have enough window to work with
during development." Block 7's cap is 1,000 tokens, and the prompt's target and hard cap rose by the same 720
(3,520 and 4,220) so that the wider block trims no history sooner. On the same packs no line is trimmed: C11's
block 7 is 177 tokens on average and 416 at most, C14's 274 and 503. Of the three pilot goldens one moves: its four
trimmed lines now stand. The cap is room to develop in; trimming it back waits for the model runs to show what a
line is worth.

### 2.5 The same keys for memories, as built

O202's memory half (§6) stamps each memory with subject keys by code. The engine's memory job stores them; the
knowledge model gives them, through three functions that read the same tables as the pick:

| What | Its keys |
| --- | --- |
| A turn (stored with its reply) | The situation's keys in the pick's order (the prompting event, what was lately perceived, those near, the region, what was newly learned); then what each open line the talk touches is about (its entry first); then the affair of each offered news item the talk touches. |
| An event a memory cites | The profiles in it, the region it happened in, and the boss each bar names. |
| A line a prompt showed | A library line: what it is about. An own text that stands in for library lines: what they are about. A news item: its affair (a road's step as its road). |

- Whose memory it is is never one of its keys, and neither is the Tarnished: every memory would carry them.
- The turn's room bounds the lines shown, never the keys: the talk was about a thing whether or not its line
  fitted. A line that came only as a neighbour is no key, since the talk was not about it.
- No text of the talk and no id of the game's is in a key. Nothing reads the keys in v1 (the journal goes whole);
  v1.x's recall gathers by them.

## 3. The rules that keep it safe

1. **The pick opens nothing.** It chooses among units that are open at the player's state (0006 §4; O86, O173). A
   word of the Tarnished's, a place or an event never opens a unit.
2. **No model.** The pick is rules over content and context: the same inputs give the same lines on every PC.
3. **Closed keys.** A subject key that names nothing is a load error (a profile not yet in the content is a note).
4. **A reference is no deeper than its entry.** A key names only what the entry's own text, at its own level,
   already bears on. A hidden tie is never a reference: a line picked because someone stands near would point at
   what the playthrough has not shown.
5. **Pinned.** A golden holds the pick for a set of fixture talks and situations, so a changed weight or reference
   shows as a diff (`tests/knowledge/pick/cases.toml`, `tests/knowledge/golden/pick.txt`; `eldennet-engine golden
   check --pick`).

## 4. What it costs

A library line is 94 characters on average, about 23 tokens.

| | Lines | Tokens, about |
| --- | --- | --- |
| A turn's pick today (four standing, three by topic) | 7 | 165 |
| A turn's pick as proposed | 10 | 235 |
| A typical character's whole set, held by the engine, never in a prompt | 54 to 106 | 1,300 to 2,500 |
| The merchant's whole set, likewise | 215 | 5,000 |

The set's size costs no prompt: only the pick is sent. Block 7 is trimmed to 280 tokens today, so ten lines need
its budget measured again (the Engine session's, with the C11 and C14 packs). *Since O204 it holds 1,000 (§2.4).*

- **The knowledge model (the knowledge session):** `subjects` on the entries and their checks, the mapping from the
  game's ids to subject keys, the scoring, the pick's golden. Built, but for what §2.4 lists as waiting.
- **The engine (the Engine session):** the situation handed to the selection for a spoken turn and for a line an
  NPC starts (its recent events, a small new input); MEM §5.4 and §5.5 amended; the setting and its page; block
  7's budget.
- **In the game today** the region key is empty until S2 maps the map's blocks to regions, and a near character is
  known only once its profile is bound (S1, S6); until then the fixtures and the goldens carry the design.


## 5. Questions for the owner

### O202: by keys and rules, or by embeddings as SkyrimNet does

The owner's words on it (2026-12-05): "SN uses embedding model for memories as far as I am aware, not sure about
knowledge entries, I believe that is scripted by engine. double check with Engine agent. You, Engine agent and me,
can evaluate what would be best arrangement for EldenNet, Knowledge entries come supplied with EldenNet with their
references, and in contrast memories don't exist until something happens that creates them, so those need to be
made on the fly (aka embedded with tags and references so they can be recalled at the right moment into prompt)."

**The double check (both sessions, from SN04 §9.1 and from SkyrimNet's published plugin header; WHY§1009).**
SkyrimNet does both, in two steps:

| Step | How SkyrimNet does it |
| --- | --- |
| Who may know an entry | scripted: a condition per entry on the NPC's faction, group, race or quest stage |
| Which of those a turn shows | entries marked always-inject, plus an embedding match on the talk (five by default) |
| Memories | recalled by embedding search |

So the owner's memory is right on both counts: eligibility is scripted, memories are embedded; and the turn's
choice among eligible knowledge is an embedding match too.

**How EldenNet's memories reach a prompt today (MEM §2.3, §4; the Engine session's).** v1 sends an NPC's journal
whole: a short summary and at most eight keepsakes, kept that small by the memory job, so nothing has to choose.
Each keepsake already carries references set by code from the events it cites (whom it is about, who took part,
where), never by a model. Recall from a larger store is a later seam (v1.x), by text search, with no embeddings.

**The arrangement both sessions propose:**

1. *Knowledge: keys and rules, now* (§2). It ships with its references, as the owner says, so nothing has to be
   guessed at run time: the same lines on every PC, nothing to download, pinned by a golden, and every pick can be
   explained.
2. *Memories: the same keys, stamped by code as each memory is made.* The engine maps the ids of the events a
   memory cites through the tables the knowledge model loads (a character, a place, a boss, a quest's stage), so a
   memory and a library line about the same thing share a key. This is the owner's "made on the fly with tags and
   references"; it fits MEM §2.3's rule that code, not a model, sets those fields.
3. *One situation, two selections.* The turn's keys feed the knowledge pick (block 7: the world, open by the
   playthrough's state) and, when a store larger than the journal comes, the recall of memories (block 8: what
   happened to this NPC), each with its own budget and spoiler rules. A remembered thing may raise a knowledge
   line that shares a key with it; the blocks are not merged.
4. *Embeddings: a later option, for free talk only.* A local scorer, off by default, may one day help where the
   Tarnished's words name nothing the lexicon knows. It never decides what is open, and nothing depends on it.

**The options:**

- *(a) As above (recommended by both sessions).*
- *(b) Embeddings from the start, as SkyrimNet has them,* for the turn's choice of knowledge and for memories.
  It finds a line whose words differ from the question's; it needs an embedding model shipped or downloaded and
  run beside the game, differs between machines and versions, cannot be pinned by a golden, and knows the
  situation only as far as it is turned into text.

## 6. Decided

- **O202, for knowledge: keys and rules** (the owner, 2026-12-05): "Script based recall engine should be fine for
  knowledge." §2 stands as proposed.
- **O202, for memories: embedding later, as an option** (the owner, 2026-12-05). The owner first asked: "how will
  EldenNet embed the memories that are generated? is it necessary, can't we just ask the memory model itself to
  generate with tags/references and then also embed?" The answer from both sessions: the memory job already does
  the first half in a checked form (MEM §2.3: the model writes the text, picks tags from a closed list and cites the
  lines a memory rests on; code sets the references from what is cited), subject keys are stamped by code the same
  way, and v1 recalls nothing, since the journal is sent whole. Asked then whether an embedding search should be
  added at all, the owner chose "Later, optional (Recommended)": v1 has tags, references and subject keys and no
  embedding model; in v1.x recall uses keys and text search, and an optional embeddings slot in the player's preset,
  off by default, is added only if measurement shows misses it would fix. The memory design is the Engine
  session's; the knowledge session's part is the closed list of subject keys and the tables.
