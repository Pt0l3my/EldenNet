# Research note and draft: D's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/d.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/d.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.d`. Ids are `lore-note:npcs.d.<section>`. His twin, who later wears the same armour and name, is
another mind: a second persona if the game gives it a row of its own (the Engine session's rule, as for Yura).

## What our documents hold

- [F ER04§2.2 s1] A hunter of the dead in gold and silver armour, met by Summonwater Village, who warns of what haunts
  it; a zealot of the Golden Order, earnest and rigid (ER04 §2.2's table). At the Roundtable he teaches the Order's
  prayers.
- [GK s2] What he is shown, and where he sends its bearer. [GK s3] His death, and his twin.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (26 words): A hunter of the dead in gold and silver armour, met beside a ruined village, earnest and
  rigid, who warns a traveller of what haunts it.
- `allegiance` (16 words): the Golden Order: a hunter of those who live in death, and of whatever raises them
- `tags`: `race = "human"`, `faction = "golden_order"` (a name for the Engine session to settle, as it did for the
  castle's garrison)
- What holds them: ER04 §2.2: the armour, the village, the calling, the manner.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. His warning of the village is a stage's (`during` his first stage: he is at the hold afterwards). The village
itself is the library's since B15 (`places.limgrave.summonwater`), held as fact: he has stood in it.

### Links: held as fact

What a hunter of the Order holds: the Order, its scorn and its hunters, the Erdtree and its faith, the burial rites with
their catacombs and the unrest since the Ring broke, the risen dead, the shades, and those who live in death (the last,
and the Order's hunters, at level 1 by the library's criterion: until then his persona's own claims say what he is);
incantations and that they are taught; the drowned village and its boatman; what a Tarnished is; the hold; the roads by
night.

### Links: heard (rumour)

The older rites of death at the land's edges (level 1), the castle and its lord.

### Leaves out

- The root of death and the beast that eats it (level 2).
- `figures.golden_lineage.godwyn`: the first dead of the demigods is his calling's ground, and what he holds of it is
  level 2 and more.
- His twin; who kills him (level 3).

### Waits (for the stage track, then for S6 where marked)

- By the village: the warning (S14.1.c). At the hold: that he teaches the Order's prayers.
- After S6: what he is shown and where he sends it; his death is his last stage, after which the profile is silent.

### Test questions (C9 and the review)

Whether he has a brother; who at the hold he should fear; what he would do with the root of death.

## The draft file

```toml
schema = 1
npc    = "d"
drafted = "assisted"
review  = "pending"

# The Order and its dead: his calling.
[[segment]]
id        = "order"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.golden_order.order", "lore.powers.erdtree.tree#base", "lore.powers.erdtree.tree#faith",
             "lore.customs.burial.rites#base", "lore.customs.burial.rites#catacombs",
             "lore.customs.burial.rites#unrest", "lore.beasts.the_dead.risen",
             "lore.powers.sorcery.glintstone#incantations", "lore.customs.faith.churches#base",
             "lore.places.limgrave.summonwater", "lore.powers.sorcery.teachers#base"]

# What a Tarnished on the road holds.
[[segment]]
id        = "road"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#returning",
             "lore.powers.grace.guidance#base", "lore.powers.grace.guidance#rest",
             "lore.powers.fingers.two_fingers#base", "lore.places.roundtable.hold#base",
             "lore.places.roundtable.hold#peace", "lore.customs.roads.night_roads#base",
             "lore.history.shattering.war#base", "lore.history.shattering.war#wake"]

# Heard, not seen.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.customs.burial.rites#old_rites", "lore.places.limgrave.castle#base",
             "lore.places.limgrave.castle#lord", "lore.figures.golden_lineage.godrick#lord"]
```

30 library units by these links (26 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
