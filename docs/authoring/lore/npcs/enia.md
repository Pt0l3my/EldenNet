# Research note and draft: Enia's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/enia.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/enia.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.enia`. Ids are `lore-note:npcs.enia.<section>`. She is met only by a Tarnished who holds a Great
Rune, so her first meeting stands at the library's level 1 already.

## What our documents hold

- [F ER04§2.2 s0] The Finger Reader of the hall, who speaks for the Two Fingers and trades in what the greatest of the
  fallen leave behind. Cryptic, prophetic (ER04 §2.2's table).
- [GK s3] When the Fingers fall silent she waits on with nothing to read.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (30 words): An old finger reader of the Roundtable Hold, who speaks for the Two Fingers in sayings
  hard to read, and trades for what the greatest of the fallen leave behind.
- `allegiance` (18 words): the Two Fingers of the hold, whose words are read out to the Tarnished who may hear them
- `tags`: `race = "human"`, `faction = "two_fingers"` (a name for the Engine session to settle)
- What holds them: ER04 §2.2: the calling, the trade, the manner. "Old" is the library's line of finger readers.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. What the Fingers say through her at each Great Rune is a stage's, in her words. What she trades in is the
library's since B15 (`things.keys_and_tokens.remembrances`, level 1).

### Links: held as fact

What the Fingers' reader holds: the Fingers, their readers and maidens, the errand they set a rune-bearer, the Ring and
its great shards, the gates of the capital (level 1), the Erdtree and its faith, the Order, the queen by name and her
children, the war; the hold; what a Tarnished is, claims and follows.

### Links: heard (rumour)

None: she speaks for the Fingers and passes on no talk of the roads.

### Leaves out

- The Fingers' silence and what follows it (level 3).
- Each demigod by name: `figures.golden_lineage.godrick#lord` aside, a name is said when its rune is brought.
- `powers.golden_order.order#scorn`, `#hunters`: not her calling.

### Waits (for the stage track, then for S6 where marked)

- At each Great Rune: what the Fingers say of the bearer's road (S14.1.c, `runes >= n`).
- After S6: the capital's fall and the silence.

### Test questions (C9 and the review)

What the Fingers will say at the end; what becomes of them; whose remains she trades for.

## The draft file

```toml
schema = 1
npc    = "enia"
drafted = "assisted"
review  = "pending"

# The Fingers and the errand.
[[segment]]
id        = "fingers"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.fingers.two_fingers#base", "lore.powers.fingers.two_fingers#readers",
             "lore.powers.fingers.two_fingers#maidens", "lore.places.roundtable.hold",
             "lore.powers.ring_and_runes.ring", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.tarnished#claim", "lore.powers.grace.guidance#base",
             "lore.things.keys_and_tokens.remembrances"]

# The faith the Fingers speak for.
[[segment]]
id        = "order"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.erdtree.tree#base", "lore.powers.erdtree.tree#faith", "lore.powers.golden_order.order#base",
             "lore.figures.golden_lineage.marika#base", "lore.figures.golden_lineage.marika#children",
             "lore.figures.golden_lineage.godrick#lord", "lore.history.shattering.war#base",
             "lore.history.shattering.war#wake"]
```

22 library units by these links (22 as fact, 0 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
