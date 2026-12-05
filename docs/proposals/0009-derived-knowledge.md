# Proposal 0009: Knowledge built from what a character is

**Status: proposed 2026-12-05 by the knowledge session; open (§7).**
It answers the owner's direction of 2026-12-05: "We already have a profile for every named NPCs that make them
unique, what knowledge they have is something that should be constructed by script via their faction, history,
quests (their involvements) by a smart system. So Blaidd would be added knowledge to know what the shattering is and
who was involved, who Ranni is and what she done and her story to that point, his oath, etc." A bare §n is a section
of this proposal; 0006 and 0008 are the earlier proposals, MEM and NPC the design documents. Where this text and the
designs differ, the designs hold.

## 1. The need

Since proposal 0006 the lore is one library in our own words, and a character knows a line of it only where its own
knowledge file **links** that line (O179). Sixteen characters have such files, and each link was chosen by hand: 519
links, between 18 and 127 a character.

That does not reach the roster. v1.0 ships a profile for every named NPC and every named boss (O43), and the library
grows with every region. Chosen by hand, each new library line would have to be offered to every character who
might know it, and each new character would have to be walked through the whole library. The hand-made files also
drift: two soldiers of the same castle hold different halves of what any soldier there would know, only because they
were written on different days.

The design already works out **who knows of a world affair** by rule, not by list: MEM §12.5's `known()` gives each
persona the affairs it knows by a path (its own, a tie, the sky, nearness, word of the road). This proposal does the
same for the library.

## 2. What is proposed

A character's linked lore is **derived**: built at load from what the character is and from whom each library entry
says it is known to.

### 2.1 What a character is: `[belongs]`

Each character's knowledge file (`knowledge/npcs/<id>.toml`) gains one table. The persona's own `tags` (race and
faction, as a stranger sees them, O193) and `awareness.home` are read as they stand and are not repeated.

```toml
[belongs]
been  = ["liurnia"]                  # regions known at first hand, beyond the home region
kinds = ["warrior", "hunter", "wild"]  # callings and standing, from a closed list in types.toml

[[belongs.also]]                     # a membership that opens with the playthrough
faction = "carian"
when    = ["stage('sworn')"]

[[belongs.tie]]                      # a bond to a figure, a house or an affair of the library
to   = "figures.carian.ranni"
when = ["stage('sworn')"]
```

A hidden loyalty stays out of the persona's tags for good, as O193 has it; it is an `also` or a `tie` with the
criterion of the stage at which it opens (tracks rule 6), so what it brings arrives with that stage and not before.

### 2.2 Whom a line is known to: `audience`

Each library entry names its audience; a part may name a narrower one.

```toml
[[entry]]
id       = "lore.customs.war.hosts_at_war"
audience = ["kind:warrior", "faction:castle_garrison"]
```

| Selector | Who takes the entry | As |
| --- | --- | --- |
| `all` | everyone | the entry's own certainty |
| `heard` | everyone | rumour |
| (a `places.<key>` entry, with no word needed) | home or `been` is `<key>`; a neighbouring home | the entry's own; rumour |
| `kind:<word>`, `race:<word>`, `faction:<word>` | a character of that kind, people or faction | the entry's own |
| `tie:<entry>` | a character tied to that figure, house or affair | the entry's own |
| `far` (a kind) | one who trades or wanders widely takes every level-0 line it has by no other path | rumour |

An entry may also say whom it is **about** (`about = "race:living_jar"`): it is written from outside, so the people
it describes do not take it. Neighbouring regions join `regions.toml` as one more column.

### 2.3 The deriver

At load, for each character and each library unit, the deriver takes every path by which the character meets the
unit's audience, keeps the best (fact over rumour over belief; then tie, faction, people, home, been, kind, near,
all, heard, far), and links the unit with that certainty. The result is exactly what a hand-made link is today: it
sits under the same lints, the same cap, the same criteria and the same golden per character.

A character's own file keeps what only it can say: its `self` and `news` segments, and its own `known` lines (his
oath, in the owner's example). It may still link a unit by hand, which then wins over the derived link (its
certainty, mode and priority), and it may refuse one (`never = ["lore.…"]`).

`eldennet-engine explain --npc <id> [--unit <ref>]` prints why a character holds a line (its path), or why it does
not.

### 2.4 The owner's example

| The owner's words | Where it comes from |
| --- | --- |
| "what the shattering is and who was involved" | `history.shattering.*`, audience `all`: every character has it |
| "who Ranni is and what she done" | `figures.carian.*`, audience `faction:carian` and `tie:` to her: his at `sworn` |
| "her story to that point" | the entry's versions, each behind the stage of her road it tells (0006 §4) |
| "his oath" | his own file: a `self` line, written by hand, opening at `sworn` |

## 3. The rules that keep it safe

1. **Derivation opens nothing.** It decides only *which* units a character is linked to. Whether a linked unit is in
   a prompt is still decided by that unit's own criteria at the player's state, level by level (0006 §4). A unit of
   spoiler 2 or more still needs verified flags (O173), so the deeper lines (who did what) can be written now and
   stay shut until S6 verifies their flags.
2. **A membership with a criterion is read as a criterion.** A unit taken through an `also` or a `tie` with a
   `when` opens only while that `when` holds, in Unlock mode, as a personal segment's does.
3. **No model.** The deriver is rules over content: the same files give the same links on every PC. Nothing is
   inferred from a profile's prose.
4. **Closed words.** Kinds, races and factions are the lists in `types.toml`; an audience or a `[belongs]` word
   outside them is a load error, as is a `tie` to no entry.
5. **Seen in review.** Each character's golden lists every unit it holds at each fixture state, so a changed rule or
   audience shows as a diff of exactly the characters it moves.
6. **Plugins.** A content plugin's character (O65) gets the shipped library by its `[belongs]`, and a plugin's
   library entries reach shipped characters only by the same audiences; game facts and the spoiler machinery stay
   EldenNet's.

## 4. What the measurement says

A prototype outside the repository, on today's library (100 entries, 219 units) and the fifteen characters whose
files link lore, with one audience line per entry and about eight membership words per character:

| | Hand-made | Derived |
| --- | --- | --- |
| Links, all characters | 519 | 1,270 |
| Hand links the rules reproduce | | 97% (502) |
| Same certainty, of those | | 81% |
| Units a character, typical | 18 to 47 | 54 to 106 |
| The travelling merchant | 127 | 215 |

- The rules give back nearly all that was chosen by hand, and two to three times as much beside it: mostly the
  whole of a character's home ground and calling, where a hand picked a few lines.
- Block 7 takes at most four standing lines and three by topic (MEM §5.4), so breadth costs no prompt; it means
  a character has an answer on more subjects.
- Where the certainty differs, the hand-made file had usually judged one line apart (a rumour a resident holds as
  rumour). A part's own audience, or a hand link, keeps those.
- The merchant passes the cap of 128 linked units (O192) on today's library, and the library is a fraction of the
  map's.

## 5. What it costs, and what it leaves alone

- **Engine (the knowledge session, on `feat/lore`):** the `[belongs]` table, `audience` and `about`, the neighbour
  column, the deriver in `Knowledge::build`, lints, `explain`, and tests; no change to the prompt, the store or the
  wire. Estimated as two slices.
- **Content:** an audience on each of the hundred entries, a `[belongs]` on each of the sixteen files, and the hand
  links that the rules now give removed from them, checked by the golden: no character may lose a line it holds
  today unless the review says why.
- **Left alone:** the library's texts, criteria, spoiler levels and reviews; `self`, `news` and memory criteria
  (0008); MEM §12.5's world affairs, which already derive; cards, which link no lore in v1.

## 6. Questions for the owner

### O199: Where the derivation runs

- *At load, in the engine (recommended):* one source of truth; a plugin's or a player's override character is
  served the same way; the golden per character is the checked-in record of the result.
- *A tool that writes the links into each file, checked in:* the links can be read in the file itself, but they go
  stale with every library change, and a plugin author must run the tool.

### O200: What becomes of the hand-made links

- *Keep only what the rules do not give (recommended):* a character's file holds its own lines, its exceptions and
  its refusals; the sixteen files shrink, and the golden proves that nothing was lost.
- *Keep them all beside the derived ones:* nothing to migrate, but two ways to say the same thing, and the drift §1
  describes stays.

### O201: The cap of 128 linked units a character (O192)

The Engine session confirms that 128 guards nothing in the engine's structure: it is one check at load. The prompt
is guarded elsewhere and unchanged (block 7 shows at most four standing lines and three by topic, and at an equal
score a character's own line wins). O192's reason was review: every link was a line someone had read for that
character. With a deriver, what is reviewed is the rule and the golden.

- *Keep 128 for links written by hand; bound derived links at 512 a character; and add a lint that reports how
  many units are open at once at each fixture state (recommended):* the hand-made part stays small enough to read,
  and the count that the turn's selection really sees is watched.
- *Keep 128 for everything and let the deriver drop the furthest paths first:* smaller sets, but a widely
  travelled character silently loses rumours as the library grows.

## 7. Decided

Open.
