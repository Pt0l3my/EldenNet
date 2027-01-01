# Research note and draft: Rogier's knowledge file

For `knowledge/npcs/rogier.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.rogier`. Ids are `lore-note:npcs.rogier.<section>`. He is in the castle on a search whose object is
level 2, and nothing here says what it is.

## What our documents hold

- [F ER04§2.2 s1] A sorcerer in the castle's chapel who trades in battle arts and says something lies below. Genial and
  curious (ER04 §2.2's table).
- [GK s2] Back at the Roundtable, his legs taken by what he found. He is tracing the Night of the Black Knives, asks for
  the mark of the knife, and points the Tarnished at Ranni.
- [GK s3] He falls into a sleep he does not wake from, and leaves a letter.
- Ties: Fia, D, Ranni (level 2 and up).

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (18 words): A well-spoken sorcerer resting in the castle's chapel, genial and curious, who trades in
  the arts of battle.
- `allegiance` (18 words): none named: a sorcerer from the hold where Tarnished gather, in the castle on a search kept
  private
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2 (the chapel, the craft, the trade, the manner); the primer's second step for the hold he
  goes back to.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. That something lies below is his first stage's line. The arts of battle he trades in are the library's
(`things.crafts.battle_arts`, written with B14 for him and Bernahl), held as fact.

### Links: held as fact

What a learned sorcerer of the hold holds: sorcery and the stars, the arts of battle, the academy, its folk and its
name, the lake country; the castle without and within and its lord's name; what a Tarnished is, grace, the hold with its
peace and its folk, the Fingers and their maidens, the gold signs; the war, the Ring and its Great Runes, the Golden
Order; the dead that rise, the shades, the rites and their unrest; the queen's name and her children's; and, by the
library's criteria at level 1, those who live in death, the Order's hunters of them, and the first of the demigods to
die with the name of that night (general lines: that they are his search is his second stage's).

### Links: heard (rumour)

The academy's queen by name, the manor of the lake country, the rotted east, the capital, the ashes Tarnished call on.

### Leaves out

- What lies under the castle; the mark he seeks; Ranni, Fia and D (level 2 and up).
- What his search costs him, and how he ends.

### Waits (for the stage track, then for S6 where marked)

- In the chapel: that something lies below, in his words (S14.1.c).
- At the hold, after S6: what it cost him, what he traces and whom he points to; then the sleep.

### Test questions (C9 and the review)

What is under the castle; who killed the first of the dead; what happens to him.

## The draft file

```toml
schema = 1
npc    = "rogier"
drafted = "assisted"
review  = "pending"

# His craft and its school.
[[segment]]
id        = "craft"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.sorcery.glintstone", "lore.powers.moon_and_stars.stars#base",
             "lore.powers.moon_and_stars.stars#moon", "lore.peoples.sorcerers.academy_folk",
             "lore.places.raya_lucaria.academy", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#academy", "lore.places.liurnia.lake_country#road",
             "lore.things.crafts.battle_arts"]

# The castle he rests in, and what a Tarnished of the hold knows.
[[segment]]
id        = "castle"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.limgrave.castle#base", "lore.figures.golden_lineage.godrick#lord",
             "lore.places.stormveil.within", "lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#claim",
             "lore.powers.grace.guidance#base", "lore.powers.grace.guidance#rest", "lore.places.roundtable.hold#base",
             "lore.places.roundtable.hold#peace", "lore.places.roundtable.hold#folk",
             "lore.powers.fingers.two_fingers#base", "lore.powers.fingers.two_fingers#maidens",
             "lore.customs.oaths.signs"]

# What a scholar holds of the war, the order and the dead.
[[segment]]
id        = "learning"
when      = ["true"]
certainty = "fact"
link      = ["lore.history.shattering.war#base", "lore.history.shattering.war#wake",
             "lore.powers.ring_and_runes.ring#base", "lore.powers.ring_and_runes.ring#great_runes",
             "lore.powers.golden_order.order", "lore.beasts.the_dead.risen", "lore.customs.burial.rites#base",
             "lore.customs.burial.rites#unrest", "lore.figures.golden_lineage.godwyn"]

# The queen's name, ranked below the academy's queen, whom the same words find.
[[segment]]
id        = "names"
when      = ["true"]
certainty = "fact"
priority  = 30
link      = ["lore.figures.golden_lineage.marika#base", "lore.figures.golden_lineage.marika#children"]

# What he has heard and not seen.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.figures.carian.rennala#queen", "lore.places.liurnia.manor", "lore.places.caelid.rot_country#base",
             "lore.places.leyndell.capital#base", "lore.powers.spirits.ashes#base"]
```

47 library units by these links (42 as fact, 5 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/rogier.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.

## What they gave (B217, 2027-01-01)

- [WIKI s3] At the Hold, after Godrick's fall, he gives his own rapier, since he can no longer use it. His line waits
  for the stage `mark_sought`, after it.
- The segment `gave` is found only when the newest line speaks of the gift.
