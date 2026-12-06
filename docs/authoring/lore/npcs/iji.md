# Research note and draft: Iji's knowledge file

For `knowledge/npcs/iji.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.iji`. Ids are `lore-note:npcs.iji.<section>`. Whom he serves within the royal house, and his old
friendship with Blaidd, are level 2; the library's lines of trolls are a stranger's account of his own people, so they
are not his to link.

## What our documents hold

- [F ER04§2.2 s1] A troll smith on the road to Caria Manor, in the west of the lake country: the royal house's smith and
  war counsellor. A courteous elder (ER04 §2.2's table), who warns travellers off the manor. He smiths (ER04 §2.4).
- [GK s2] One of Ranni's three; Blaidd's old friend. [GK s3] He shuts Blaidd away, and how he ends.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (28 words): A troll smith seated at an anvil by the road to Caria Manor: a courteous elder, who works
  a traveller's arms and warns them off the manor ahead.
- `allegiance` (17 words): the royal house of the lake country, as its smith; whom within it, he does not say
- `tags`: `race = "troll"`, `faction = "carian"` (a new word, for the Engine session to settle)
- What holds them: ER04 §2.2: the road, the smithing, the house he serves, the warning, the manner. That he was its war
  counsellor is in the same row and is kept for his stages: at the first meeting he is a smith.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. What he would say of his own people, from inside, is a line of his own to write with his profile (as
Alexander's of the jars): the library's are how others see them.

### Links: held as fact

What the house's old smith holds: the manor and the road to it; the lake country and its roads; its queen; the moon's
sorcery of the house he serves and the stars of the academy; that the academy shut its gates and its knights fought the
royal house, which he lived through; the old war and the wedding that ended it; smithing and the arts of battle; the
soldiers on the highways; the war of the shards; what a Tarnished is.

### Links: heard (rumour)

What is beyond his road: the castle to the south and its lord, the great lift and the plateau above it, the general in
the east.

### Leaves out

- `peoples.giants.trolls`: his own people as others tell of them (chained, yoked): not his to link.
- Whom he serves by name, the towers behind the manor, and Blaidd (level 2).
- What guards the manor: his own warning names a danger, and his profile words it; no entry holds it.

### Waits (for the stage track, then for S6 where marked)

- At the anvil: nothing more than this (S14.1.c). After S6: the service, the counsel, Blaidd, and the end.

### Test questions (C9 and the review)

Whom he serves; what is behind the manor; what he thinks of Blaidd; who rules the royal house now.

## The draft file

```toml
schema = 1
npc    = "iji"
drafted = "assisted"
review  = "pending"

# The house he serves and its country.
[[segment]]
id        = "house"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.liurnia.manor", "lore.places.liurnia.highways", "lore.figures.carian.rennala#queen",
             "lore.powers.moon_and_stars.stars", "lore.peoples.sorcerers.academy_folk#base",
             "lore.peoples.sorcerers.academy_folk#shut", "lore.history.age_of_the_tree.lake_wars",
             "lore.places.liurnia.church_of_vows#wedding", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#academy", "lore.places.liurnia.shallows#base"]

# His trade, and what any old soldier knows.
[[segment]]
id        = "forge"
when      = ["true"]
certainty = "fact"
link      = ["lore.things.crafts.smithing#base", "lore.things.crafts.battle_arts", "lore.peoples.soldiery.hosts",
             "lore.history.shattering.war#base", "lore.history.shattering.war#wake",
             "lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#claim"]

# Beyond his road.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.liurnia.lift", "lore.places.altus.plateau#base",
             "lore.figures.redmane.radahn#general"]
```

30 library units by these links (24 as fact, 6 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-06).** His own people's lines are told from inside by the library's entry itself (sheet I1's
addition), and his `[belongs]` ties him to it from inside, open at once (P9). No own line is needed.
