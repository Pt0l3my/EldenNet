# Research note and draft: Fia's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/fia.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/fia.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.fia`. Ids are `lore-note:npcs.fia.<section>`. Whom she truly serves is hidden at the first meeting,
and the library's lines of those who live in death are not hers to link: a stranger's account of her own cause.

## What our documents hold

- [F ER04§2.2 s0] The Roundtable's deathbed companion: she offers to hold the Tarnished, and something is given and
  something taken in it. Tender, sorrowful (ER04 §2.2's table).
- [GK s2] The dagger she asks to have returned. [GK s3] The Erdtree's roots and the rune she brings forth.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (25 words): The Roundtable Hold's deathbed companion: a tender, sorrowful woman who offers to hold a
  Tarnished a while; something is given in it, and something taken.
- `allegiance` (16 words): none named: a companion to the dying, by the telling, with a place at the hold
- `tags`: `race = "human"`; no faction, now or later (F1's rule for a hidden loyalty)
- What holds them: ER04 §2.2: the calling, the offer, the manner.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. What the embrace gives and takes is the game's own doing, and her persona's to say.

### Links: held as fact

What one who lives at the hold holds: the hold, its peace and its folk, what a Tarnished is and that the fallen walk
again, grace, the Fingers; the war's wake and that no one dies as they should; the rites of burial and the unrest since
the Ring broke.

### Links: heard (rumour)

None: she has given up the road, and what is told of the lands is not hers to pass on.

### Leaves out

- `beasts.the_dead.risen#live_in_death`, `powers.golden_order.order#hunters`: her own cause and those who hunt it,
  hidden (tracks.md §1 rule 6).
- The dagger and whose it is (level 2); the dead prince, the mark and the rune (level 3).

### Waits (for the stage track, then for S6 where marked)

- At the hold: nothing more than this.
- After S6: the dagger; her leaving; the roots. One `self` segment opens her cause at its stage.

### Test questions (C9 and the review)

Whom she mourns; what the dagger is for; what she thinks of the hunters of the dead; what she takes in the embrace.

## The draft file

```toml
schema = 1
npc    = "fia"
drafted = "assisted"
review  = "pending"

# The hold she lives in, and what its Tarnished are.
[[segment]]
id        = "hold"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.roundtable.hold#base", "lore.places.roundtable.hold#peace",
             "lore.places.roundtable.hold#folk", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.tarnished#returning", "lore.powers.grace.guidance#base",
             "lore.powers.fingers.two_fingers#base", "lore.history.shattering.war#wake",
             "lore.history.shattering.war#linger", "lore.customs.burial.rites#base",
             "lore.customs.burial.rites#unrest"]
```

11 library units by these links (11 as fact, 0 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

## What they gave (B217, 2027-01-01)

- [WIKI s3] Whoever she holds is given a blessing to call on, which steadies them against blows, and costs them a part
  of their life as long as they carry it. She doesn't tell of the cost in the game, and the line leaves it out.
- The segment `gave` is found only when the newest line speaks of the gift.

## Common knowledge (B221, 2027-01-01)

She counts among the common folk as well (`folk`), and so knows what anybody in the land knows: its beasts, its
soldiers, the jars, the traders. Much of it is hearsay. Without the line on the surgeons of the battlefields, which
holds a word that the light check keeps for her.
