# Proposal 0008: Criteria that read what an NPC remembers

**Status: proposed 2026-12-04 by the knowledge session; decided the same day: O188 (a), O189 (a) and O190 (a), as
recommended (§7).**
It answers the owner's note of 2026-11-30 on proposal 0006 (§2 there: "there will be memories and event that happen,
which are something the NPC lives through or player causes them"), which left it to this session to propose, "if it
finds the need, criteria that read what an NPC remembers". A bare §n is a section of this proposal; 0006, MEM and NPC
are the earlier proposal and the design documents. Where this text and the designs differ, the designs hold.

## 1. The need

Since 0006's step 2 an NPC's prompt holds what it knows at the player's state: its own knowledge file and the lore it
links, each unit opened by criteria. Every criterion reads the **playthrough** (flags, bosses, stages, the news the NPC
has, the region, Great Runes, the journey). None reads what has passed **between this NPC and this Tarnished**.

So today everything an NPC may say is as open at a first meeting as at a tenth. Block 8 tells the model how often the
two have met and what happened between them, and the model may warm or cool its manner, but it can confide only what
the prompt holds, and the prompt holds the same knowledge either way. Three things an author cannot write:

- something an NPC tells only to a face it knows ("a trader's short cut", a private opinion of the castle's men);
- something an NPC stops offering to someone who struck it;
- something an NPC says only to one it has fought beside, or has watched fall and come back.

These are not memories themselves. The memory system already keeps and shows those (MEM §2 to §4, block 8), and this
proposal changes none of it. They are **knowledge whose opening depends on a remembered fact**.

## 2. What is proposed

Four new atoms for the criteria of an NPC's own knowledge file, each reading one of the facts the engine itself folds
from what the NPC perceived (MEM §2.2's catalogue, `npc_facts`):

| Atom | Reads | Means |
|---|---|---|
| `met >= n` | `met_count` | they have spoken on n earlier occasions this journey (talks within ten minutes are one) |
| `attacked >= n` | `times_attacked` | the Tarnished has struck this NPC n times |
| `beside >= n` | `fought_beside` | they have fought on the same side n times |
| `saw_fall >= n` | `seen_player_die` | the NPC has watched the Tarnished fall n times |

An example, in Kalé's file (our own words; an illustration, not content):

```toml
[[segment]]
id        = "short_cut"
when      = ["met >= 2 && !(attacked >= 1)"]
certainty = "fact"
topics    = ["short cut", "safe way"]
text      = "A goat track climbs behind the ruined church and comes out above the gate, clear of the soldiers' camp."
```

At a first and a second talk the unit is not in his prompt; from the third it can be found by its topics, unless the
Tarnished has struck him.

## 3. The rules that keep it safe

1. **Only what the engine recorded by rule, never what a model wrote.** The four facts are a pure fold over stored
   events. Keepsakes, summaries, the feeling an NPC holds and a told name are written or judged by a model from the
   Tarnished's own words, so a criterion over them would let a line typed by the player open knowledge. They are
   never read by a criterion. (What the Tarnished tells an NPC of the world already has its own, checked path: a
   claim proved by the flags becomes news the NPC has, which `knows()` reads; MEM §2.5, §12.7.)
2. **A memory atom only narrows; it never opens a spoiler.** A fact of this kind says nothing of how far the player
   has come: three talks can happen at the first grace. So every spoiler rule is judged with each memory atom read as
   holding: KN5 (a unit of spoiler 1 or more is never open at every state), O173 (at spoiler 2 or more each criterion
   opens only on verified flags) and the unlock goldens' ceiling. A unit that `met >= 3` gates is therefore safe
   wherever the same unit without that atom would be, and the probes' truth tables (C11, C14) stay an upper bound.
3. **In the NPC's own file only, in `known` and `self` segments.** Never in the library, which knows no NPC, and never
   in a `news` segment: what an NPC has heard of the world stays a function of the playthrough alone (MEM §12), so
   T2's tables and the cue tables do not move.
4. **Read once, when the conversation opens.** The facts are taken as they stand at the first line and held to the
   last, so a prompt's cached blocks stay still through a talk (block 3 holds the `self` units) and a talk is
   reproducible from its opening state. `met_count` rises only when a conversation ends in any case.
5. **No memory reads as nothing remembered.** With memory off, while the save's choice is unanswered, after Forget,
   and at the start of a new journey, every count is 0: the NPC meets a stranger, as block 8 already shows it. (The
   other reading, "unknown, so never open", would also close `!(attacked >= 1)` and with it everything an NPC offers
   a peaceable stranger.)
6. **A closed set.** The four atoms above and no general form: a new one is added by a decision, with its fact
   already in MEM §2.2. Stage criteria (NPC §3.1) take none of them: where an NPC stands stays the playthrough's.

## 4. What it costs

- **Engine:** `open_units` takes the NPC's four counts beside the flag state, as it takes what the NPC has been told;
  the parser gains four comparisons, refused outside the places rule 3 names. One slice (K7), after M3.
- **Lints:** KN5 and the verified-only check read memory atoms as holding (rule 2); a new finding for a memory atom
  in the library or a `news` segment.
- **Goldens:** the unlock golden prints a unit that a memory atom gates under both readings (nothing remembered;
  every atom holding), so a reviewer sees what familiarity adds at each state.
- **Review:** the sheet marks such a unit with its condition in words ("from the third talk, unless struck").
- **Prompt size:** none by itself; such units compete for block 7's places like any other.

## 5. What it leaves alone

The memory system, block 8, the feeling an NPC holds, `known(P)` and the news, stage tracks, the library, and every
prompt of an NPC whose file uses no memory atom, byte for byte.

## 6. Questions for the owner

### O188: Adopt memory criteria, as §2 and §3 have them?

- *Yes (recommended):* authors can write what an NPC confides, withholds or offers by what has passed between the two,
  and no spoiler rule is loosened.
- *No:* knowledge stays a function of the playthrough alone; familiarity shows only in manner (block 8).
- *Wider (not recommended):* criteria over keepsakes or the summary. A model's reading of the player's words would
  then open knowledge, which rule 1 exists to prevent.

### O189: With no memory to read (rule 5): nothing remembered, or never open?

- *Nothing remembered, every count 0 (recommended):* consistent with what the rest of the prompt shows.
- *Never open:* stricter, but a player with memory off loses every unit written for a peaceable stranger.

### O190: The first set (rule 6): these four?

- *The four (recommended):* each has its fact in the store today.
- *Only `met` and `attacked`:* the two an author reaches for first; the others when a persona needs them.

## 7. Decided (2026-12-04)

The owner answered the same day, each as recommended: adopt memory criteria as §2 and §3 have them (O188, "Yes, as
proposed (Recommended)"); with no memory to read, every count is 0 (O189, "Every count is 0 (Recommended)"); the first
set is the four atoms (O190, "All four (Recommended)"). Roadmap S14.1.h builds it as slice K7, after M3.
