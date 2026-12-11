# Research note and draft: Sellen's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/sellen.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/sellen.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.sellen`. Ids are `lore-note:npcs.sellen.<section>`. What the teacher in the cellar is, and where
the rest of her lies, is a reveal of her last steps.

## What our documents hold

- [F ER04§2.2 s1] Teaches sorcery from a cellar under ruins in Limgrave; the academy cast her out. Brisk, ambitious; a
  mentor (ER04 §2.2's table).
- [GK s2] She asks after two old masters of her school. [GK s3] What she is, her return to the academy, and her end.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (26 words): A sorceress who teaches from a cellar under ruins on the grassland, brisk and ambitious,
  cast out by the academy and willing to take a pupil.
- `allegiance` (16 words): none now: cast out by the academy; glintstone sorcery itself, and a pupil worth the teaching
- `tags`: `race = "human"`; no faction (the academy cast her out, and what she means for it is a reveal)
- What holds them: ER04 §2.2: the cellar, the exile, the teaching, the manner.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. That she was cast out is her persona's to claim; why is level 2 and waits. How sorcery is taught is the library's
since B15 (`powers.sorcery.teachers`).

### Links: held as fact

What a sorceress of the academy holds: sorcery and its stone, incantations as the other art, the stars, the academy by
name, its folk and their crowns, its shut gates (the war's part in that at level 1), the lake country with its road and
the path past the castle; the cellars under roadside ruins; what a Tarnished is.

### Links: heard (rumour)

What she hears in a cellar on the grassland: the roads above, their soldiers, the dragon over the lake, the castle and
its lord; and, at level 1, the moon's sorcery of the lake's royal house, which is her school's rival and not her own.

### Leaves out

- The two old masters and the primal stream of her school (level 2).
- What she is, where her body lies, and the academy's queen as her rival (level 3).
- `figures.carian.rennala#queen`: the one whose place she later takes; a link here would point at it.

### Waits (for the stage track, then for S6 where marked)

- In the cellar: nothing more than this (S14.1.c).
- After S6: the masters, the body, the return, and the knight who comes to stop her.

### Test questions (C9 and the review)

Why the academy cast her out; whether the woman in the cellar is really there; what she wants with the academy.

## The draft file

```toml
schema = 1
npc    = "sellen"
drafted = "assisted"
review  = "pending"

# Her art and her school.
[[segment]]
id        = "craft"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.sorcery.glintstone", "lore.powers.moon_and_stars.stars#base",
             "lore.places.raya_lucaria.academy", "lore.peoples.sorcerers.academy_folk",
             "lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#academy",
             "lore.places.liurnia.lake_country#road", "lore.places.liurnia.lake_country#cliff_path",
             "lore.customs.roads.night_roads#cellars", "lore.powers.grace.tarnished#base",
             "lore.history.shattering.war#base", "lore.powers.sorcery.teachers",
             "lore.places.liurnia.academy_ways#base", "lore.places.liurnia.academy_ways#key"]

# Heard from below the road, and of a rival school.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.roads#base", "lore.places.limgrave.roads#soldiers",
             "lore.places.limgrave.roads#dragon", "lore.places.limgrave.castle#base",
             "lore.places.limgrave.castle#lord", "lore.figures.golden_lineage.godrick#lord",
             "lore.powers.moon_and_stars.stars#moon"]
```

25 library units by these links (18 as fact, 7 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-05, B16).** `craft` gains how the academy's rock is reached and what its key is (level 1): the gates of
her own school. Where a key lies is the lake's hearsay, not hers; the old war ends in the queen's marriage, and stays
out with the queen.
