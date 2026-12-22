# The rest of the roster: the plan and the format

**The Engine session's request to the Lore session, 2026-12-22 (O226).** It covers every named character of the base
game who has no persona file yet: 83 by Lore's list of the same day (`docs/authoring/lore/roster.md`), with 43 written,
126 in all, where DESIGN §7.8 had planned on 140. Lore writes them all, each from a research note in our own words. The design is NPC §4.5 to §4.8 and DESIGN §7.8; where this page
and the design differ, the design holds. This page names no character; Lore's lists do.

## 1. The order

1. **The list, before any profile.** One table in `docs/authoring/lore/roster.md`: a slug, the group (§2), the region
   or hub, whether the game can summon them, and one of three states: to write, written, or left out with the reason
   (the mount, a boss whose bar shows a kind's name). The Engine session reads it for gaps and double entries.
   It is also what the coverage lint (PL10) will be checked against.
2. **A first batch of ten, mixed:** four who converse, three who speak only in combat, three who never speak. It
   settles the manner and finds what the format lacks. Nothing else is written until its sheet has come back.
3. **Then by region or hub, in the order a new player meets them,** ten to fifteen a batch, so that the captures in
   game (S14.2.c) share a stretch of play.
4. **Those who never speak go last in each batch.** Their files are short: others' prompts and the pages need only how
   they look and what they are.

## 2. Three depths

| Group | `speech` | What the file holds |
|---|---|---|
| Converses: questline characters, services, merchants with a name | `barks` | The first meeting whole (450 to 550 words of prose), `knows_when`, `subjects`, `stirs`; a companion layer only if the game can summon them |
| Speaks only in combat: named invaders, named bosses who have a voice | `barks`, and `boss = true` in the index for a boss | `identity`, `public`, `private.personality`, `voice`, `deflections`, and the combat keys of `[seed]`; `ambient = false` |
| Never speaks: named bosses of a voiceless kind | `silent` | The seen fields alone: `brief`, `public`, `pronouns`, `title`, `tags`, `belongs` |

A merchant or service without a story of its own takes a short first meeting (about 200 words).

**"Speaks only in combat" means that the game never shows them calm where the player can stand before them.** The gates
let every profiled NPC converse who is not hostile, holds no bar and is in no fight (O45), so anyone shown calm, even
once, takes a short first meeting as well: a fighter waiting in a court before a battle, a boss who lies beaten. A
state that comes later (beaten, freed) is a later truth, in `knows_when`.

**Whoever the game leaves silent, and who gets combat lines of ours, has a manner of ours** (Lore, e277 and e278: 24, no boss among them).
It is drawn from what anyone can see of them, and it states nothing of their past as fact. It stands in the profile's
own fields and never in a knowledge entry, so that no other character can repeat it as known. A combat line stands
without the first meeting's text, since some are fought before they are ever met calm.

**`boss = true` is a tag on the Named NPCs page and nothing else.** It is seen from the first meeting on, so it follows
the first form met: someone met first as an invader and later as a boss has no tag, or the page would tell (SP3).

## 3. The files

- The profile: `content/eldenring/characters/<slug>.toml`. The index row: `content/eldenring/identity/characters.toml`.
- Two worked examples, both invented, under `tests/scenarios/talk/roster-overrides/`: `characters/test_tollwarden.toml`
  (a boss who speaks) and `characters/test_glassblower.toml` (one who converses).
- A slug is never reused and is unique among personas, cards and characters.
- **Bindings stay empty.** `bindings = []` until an id has been read in game (O48). A lead may stand with
  `verified = false`; it binds no one. Lore never writes `verified = true`.
- `drafted = "assisted"` and `review = "pending"` until the sheet has come back.

What differs from a persona's file:

| Field | Rule |
|---|---|
| `brief` | Required, at most 24 characters, lower case, our words, never a name: how others' prompts see them |
| `identity` | At most 40 words, as they know themselves at a first meeting, never their own name |
| `base` | A card's id, or left out. A field the profile leaves out is read from the card (`allegiance`, `home`, `register`, `lexicon`, `knows`, `subjects`, and the lines key by key) |
| `knows` | Up to 6 facts, true at every state |
| `knows_when` | Up to 6 later truths, each with `when`, `text`, `spoiler`. At most four are shown, the last true one first. `when` reads `flag()`, `boss()`, `stage()` and `knows()`, never `world()` |
| `[seed]` | Exactly three lines for each key given, at most 12 words a line; `greet_player` is a character's own key |
| `stages` | None. Someone whose story moves in steps the player can see is a persona, not a character: say so in the list, and we decide each case |

A character may also have a knowledge file, `content/eldenring/knowledge/npcs/<slug>.toml`, as a persona does, without
`during()` and `since()`. Write one only where the note holds more than `knows_when` can carry.

## 4. Where a fact comes from

- From Lore's notes, and the notes from the sources Lore already uses. Never from game text, not even reworded line by
  line; no signature phrase of the game's in any field.
- What a first meeting does not show is never in the first-meeting fields. It goes to `knows_when` behind its flag, or
  into the note's list of later truths, from which the test questions are written (O86).
- Where the sources disagree or are silent, the profile leaves it out and the note says so.
- One who lies has the cover story in `private.claims`, never the truth behind it.

## 5. How a batch is checked

1. `eldennet-engine lint --knowledge content/eldenring --states tests/fixtures/flagstates` with no error, and every
   core test.
2. The Engine session reads every field as the second reader, and sends one sheet of changes for the batch.
3. Lore applies the sheet and sets `review`; the Engine session merges it with its next full check.
4. For those who converse: two or three questions each, drawn from the note's later truths, in one test-question set a
   batch. They run on the owner's PC when the owner next has time for a pack, never one pack a batch.

## 6. What is not Lore's here

Binding ids (Lodestar, the devkit and the captures), the pages, the player's own profiles (v0.6), and the expansion's
characters (v1.1). A field the format lacks is asked for with the case that needs it, not worked around.
