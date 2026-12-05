# Research note and draft: Thops's knowledge file

For `knowledge/npcs/thops.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.thops`. Ids are `lore-note:npcs.thops.<section>`. He is the first of the lake country's own
characters drafted, and what he finds at his desk, and his end, are level 2 and are not here.

## What our documents hold

- [F ER04§2.2 s1] A poor scholar of the academy at a church by the lake (the Church of Irith, as the map names it), who
  asks for a spare key to the academy. Humble, wistful (ER04 §2.2's table). He teaches (ER04 §2.4).
- [GK s2] Given a key he goes back to his desk, and is found there dead with his one discovery.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (30 words): A poor scholar of the academy, humble and wistful, sitting in a ruined church by the
  lake's south shore, shut out of his school and asking after a spare key.
- `allegiance` (17 words): the academy, from outside its gates: a scholar of no standing, who wants only his desk again
- `tags`: `race = "human"`, `faction = "academy"` (a new word, for the Engine session to settle)
- What holds them: ER04 §2.2: the church, the poverty, the key he asks for, the manner. That he is shut out is the
  academy's sealed gates (`places.raya_lucaria.academy`) and his own ask.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. That he wants a key is his profile's `seeks`; what he would do with it is his stage's.

### Links: held as fact

What a scholar of the academy holds, sat on its doorstep: sorcery, its stone and its teaching; the stars; the academy by
name, its folk, their crowns and why the gates were shut; how its rock is reached and what its key is; its queen; the
moon's sorcery of the royal house, as his school's rival; the old war and how it ended; the lake under his feet, its
drowned towns and the way down from the castle's cliffs; the soldiers on the highway; what a Tarnished is.

### Links: heard (rumour)

The lake's hearsay and the countries next to it: where a key is said to lie, and what sleeps beside it (which is why a
man like him has not gone for it); the manor in the north-west; the castle to the south and its lord; the great lift.

### Leaves out

- What he discovers and what becomes of him (level 2); that a second key exists, and where.
- The schools within the academy by name, and its masters: no entry holds them yet.

### Waits (for the stage track, then for S6 where marked)

- In the church: nothing more than this (S14.1.c). At his desk: his stage's own lines, after S6.

### Test questions (C9 and the review)

Where a second key is; what he is working on; what happens to him if he is given one.

## The draft file

```toml
schema = 1
npc    = "thops"
drafted = "assisted"
review  = "pending"

# His art and his school.
[[segment]]
id        = "craft"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.sorcery.glintstone", "lore.powers.sorcery.teachers#base", "lore.powers.moon_and_stars.stars",
             "lore.places.raya_lucaria.academy", "lore.peoples.sorcerers.academy_folk",
             "lore.places.raya_lucaria.approaches", "lore.things.keys_and_tokens.academy_key#base",
             "lore.figures.carian.rennala#queen", "lore.history.age_of_the_tree.lake_wars"]

# The lake under his feet.
[[segment]]
id        = "lake"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#academy",
             "lore.places.liurnia.shallows", "lore.places.liurnia.highways#base",
             "lore.peoples.soldiery.lake_garrisons", "lore.powers.grace.tarnished#base"]

# The lake's hearsay, and the countries next to it.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.things.keys_and_tokens.academy_key#where", "lore.places.liurnia.manor",
             "lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.liurnia.lift"]
```

28 library units by these links (22 as fact, 6 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
