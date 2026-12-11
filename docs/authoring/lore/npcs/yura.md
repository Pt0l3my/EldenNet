# Research note and draft: Yura's knowledge file

For `knowledge/npcs/yura.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.yura`. Ids are `lore-note:npcs.yura.<section>`. He hunts the Tarnished who kill their own, and the
library's line that such hunters exist is told of him and his like, so it is not his to link.

## What our documents hold

- [F ER04§2.2 s0] Camps under a ruined road near the lake and warns of the dragon. A hunter of Bloody Fingers; a
  courteous warrior of a far country's fashion (ER04 §2.2's table).
- [GK s1] Helps against an invader in a river gully nearby, and later against another at the academy's gate.
- [GK s2, F ER04§7 s3] His death on the plateau, and what speaks through his body afterwards.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (21 words): A warrior armed and armoured in the fashion of a far country, camped alone under a ruined
  road, courteous in speech.
- `allegiance` (12 words): no lord: a hunter of those Tarnished who kill their own kind
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2: the camp, what he hunts, the manner and the far country's fashion.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. Whom he hunts by name, and where, are his stages'; what he is, the bio says.

### Links: held as fact

What a Tarnished who camps by the lake and hunts hunters holds: the road and what lies beside it, the dragon over the
lake (as fact: he camps under it and warns of it), dragons, the river that runs out of the lake, the roads by night,
wolves; what a Tarnished is, that some hunt their own kind, grace and where it gathers, the flasks, the gold signs; and,
once the Tarnished holds a Great Rune (the library's own criterion), what bloody fingers are.

### Links: heard (rumour)

The castle and its lord, the lake country and its academy, the hold where Tarnished gather, the ashes they call on; and,
at level 1 by the library's criteria, the recusants and the eating of dragons' hearts.

### Leaves out

- `peoples.invaders.bloody_fingers#hunters`: him and his like, as others tell it.
- Whom he hunts by name; the woman who kills him; the flame (levels 1 to 3).
- The Roundtable Hold as fact: nothing of ours says he has been there.

### Waits (for the stage track, then for S6 where marked)

- The gully and the academy's gate: his second and third steps (S14.1.c), each with its quarry.
- His end on the plateau and the voice that takes his body, after S6. The Engine session's answer: one persona per mind,
  settled by the game's ids at S6; the voice is a second persona if it has a row of its own, and a late stage of this
  file if not (ER04 §2.2: the row is reused).

### Test questions (C9 and the review)

Whom he hunts by name; what becomes of him; who speaks through him later.

## The draft file

```toml
schema = 1
npc    = "yura"
drafted = "assisted"
review  = "pending"

# The road, the lake he camps by and its dragon.
[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.limgrave.roads#base", "lore.places.limgrave.roads#lie", "lore.places.limgrave.roads#dragon",
             "lore.beasts.dragons.dragons#base", "lore.places.limgrave.river#base",
             "lore.customs.roads.night_roads#base", "lore.customs.roads.night_roads#riders",
             "lore.beasts.wolves_and_hounds.wolves"]

# What a Tarnished is and carries, and those he hunts.
[[segment]]
id        = "tarnished"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#claim",
             "lore.powers.grace.tarnished#hunters", "lore.powers.grace.guidance#base",
             "lore.powers.grace.guidance#rest", "lore.things.flasks.tears#base", "lore.customs.oaths.signs",
             "lore.peoples.invaders.bloody_fingers#base"]

# What he has heard of the land beyond his hunt.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#academy", "lore.places.roundtable.hold#base",
             "lore.powers.spirits.ashes#base", "lore.peoples.recusants.hunters_of_kin#base",
             "lore.beasts.dragons.dragons#hearts"]
```

26 library units by these links (17 as fact, 9 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/yura.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.
