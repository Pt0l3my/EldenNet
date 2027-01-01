# Research note and draft: Roderika's knowledge file

For `knowledge/npcs/roderika.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on
the primer's `questlines.roderika`. Ids are `lore-note:npcs.roderika.<section>`. Nearly all that she would tell is a
stage's: her grief in the shack, her going to the hold, her craft there. What is here is the little that is true of her
at each.

## What our documents hold

- [F ER04§2.2 s1] Sits grieving in a shack below the castle; her companions went up to be grafted. A noble, gentle and
  melancholy (ER04 §2.2's table).
- [GK s1] A keepsake gives her the heart to go to the Roundtable.
- [F ER04§7 s2] The smith sees her gift, and she becomes the hall's spirit tuner. [GK s3] She stays beside the smith
  when the hall fails.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (17 words): A noblewoman sitting alone in a shack by the road, grieving, without the heart to go on.
- `allegiance` (17 words): no one now: the companions of the road went up to the castle, and were not followed
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2 and the primer's first step. That the companions were grafted is level 1 and stays out of
  the field: that they went up to the castle is all it tells; the rest is her first stage's own line.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. Her grief and its cause are her first stage's; her craft is her third's.

### Links: held as fact

What a noblewoman left by the storm-hill road holds: the hill, its shack and its wolves, the castle above, the soldiers
on the road; what the nobles have come to; the war and its wake; the Erdtree and its faith; the shades that linger where
people died and the pale things that drift over graveyards (general lines: that she feels such things more than most is
a later stage's).

### Links: heard (rumour)

The castle's lord, by name and by repute; what walks his halls (level 1, by the library's criterion: it is what she
fears her companions became); what a Tarnished is; the lake country beyond.

### Leaves out

- The Roundtable Hold and the ashes Tarnished call on: hearsay to her at first and her daily work later, so no one
  certainty is true of her at every stage. They wait for her track.
- `powers.spirits.ashes#tuner`: her, as others tell it.
- Grafting by name: her first stage's own line.

### Waits (for the stage track, then for S6 where marked)

- In the shack: what became of her companions, in her own words (S14.1.c; level 1).
- At the hold, after S6: the hold and its folk as fact, the smith, her craft (level 2).

### Test questions (C9 and the review)

What happened to her companions; what she becomes; who saw her gift.

## The draft file

```toml
schema = 1
npc    = "roderika"
drafted = "assisted"
review  = "pending"

# The hill where she sits, her own kind, the faith and the dead.
[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.stormhill.hill#base", "lore.places.stormhill.hill#shack",
             "lore.places.stormhill.hill#wolves", "lore.places.limgrave.castle#base",
             "lore.places.limgrave.roads#soldiers", "lore.peoples.nobles.wandering",
             "lore.history.shattering.war#base", "lore.history.shattering.war#wake", "lore.powers.erdtree.tree#base",
             "lore.powers.erdtree.tree#faith", "lore.beasts.the_dead.risen#shades",
             "lore.beasts.spirit_beasts.spirits#base"]

# The castle above her, and the land beyond.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.castle#lord", "lore.figures.golden_lineage.godrick#lord",
             "lore.places.stormveil.within#stitched", "lore.powers.grace.tarnished#base",
             "lore.places.liurnia.lake_country#base"]
```

18 library units by these links (13 as fact, 5 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/roderika.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.

## What they gave (B217, 2027-01-01)

- [WIKI s3] Early on, at the shack or else at the Hold, she gives the Tarnished the ashes of a spirit jellyfish. Her
  line waits for the stage `tuner`, by which they are given.
- The segment `gave` is found only when the newest line speaks of the gift.
