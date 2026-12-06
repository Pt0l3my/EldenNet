# Research note and draft: Edgar's knowledge file

For `knowledge/npcs/edgar.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.irina and edgar`. Ids are `lore-note:npcs.edgar.<section>`. He holds his post; what he does after
he leaves it is level 2, and the yellow madness is not his to link.

## What our documents hold

- [F ER04§2.2 s1] The castellan of the castle the misbegotten have taken; Irina's father. Dutiful (ER04 §2.2's table).
- [GK s1] He will not leave his post until the castle's sword is safe.
- [GK s2] He comes for his daughter too late, and swears vengeance. [F ER04§2.2 s2] Met later in Liurnia as an avenger,
  far gone, with the yellow madness on him.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (21 words): The castellan of a castle its own servants have taken: a soldier who has stayed at the
  post, dutiful above all.
- `allegiance` (20 words): the castle at the land's end and its charge: the post is not left while the castle's sword is
  unsafe
- `tags`: `race = "human"`; no faction (`castle_garrison` is another castle's)
- What holds them: ER04 §2.2 and the primer's first two steps.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. The sword and the letter are his first stage's.

### Links: held as fact

What the castellan of the land's end holds: the headland whole (its rain, its bridge, the walking tomb, the castle and
the rising); the misbegotten as servants and how they are held; the hosts, the masterless knights, how a host holds its
ground, the horns; the war and its wake; the common folk; the demi-humans; the eagles of the sea cliffs; the churches,
the Erdtree, its faith and its lesser trees.

### Links: heard (rumour)

The road north, the castle at its end and its lord by name and repute, the lake country, what a Tarnished is.

### Leaves out

- `lore.powers.frenzy.yellow_madness`: his own end (level 2).
- His daughter's death and his vengeance.

### Waits (for the stage track, then for S6 where marked)

- At his post: the sword and the letter (S14.1.c).
- After S6: his leaving, his oath, and the avenger in the lake country. The Engine session's answer: the same mind, so a
  late stage of this file, not a second persona.

### Test questions (C9 and the review)

What happens to his daughter; what he becomes; where he is met again.

## The draft file

```toml
schema = 1
npc    = "edgar"
drafted = "assisted"
review  = "pending"

# The headland he holds, its people and its faith.
[[segment]]
id        = "post"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.weeping_peninsula.headland", "lore.peoples.misbegotten.servants",
             "lore.peoples.soldiery.hosts", "lore.customs.war.hosts_at_war#base",
             "lore.customs.war.hosts_at_war#horns", "lore.history.shattering.war#base",
             "lore.history.shattering.war#wake", "lore.peoples.commoners.folk#base",
             "lore.peoples.demi_humans.packs#base", "lore.beasts.birds.birds#base", "lore.customs.faith.churches#base",
             "lore.powers.erdtree.tree"]

# The land north of the bridge, as word of it reaches him.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.roads#base", "lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.liurnia.lake_country#base",
             "lore.powers.grace.tarnished#base"]
```

26 library units by these links (20 as fact, 6 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/edgar.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.
