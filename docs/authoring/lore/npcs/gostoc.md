# Research note and draft: Gostoc's knowledge file

For `knowledge/npcs/gostoc.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.gostoc`. Ids are `lore-note:npcs.gostoc.<section>`. He keeps the gate, and what he takes from those
who fall inside it is his own secret: nothing here tells it.

## What our documents hold

- [F ER04§2.2 s1] Keeps the castle's gate, recommends the side way, and robs the fallen. A swindler, fawning and
  treacherous (ER04 §2.2's table).
- [GK s2] After the lord's fall he sells what he took, and is seen stamping on his dead lord. [GK s3] Turns up in the
  new lord's court.
- [F ER05§5] A flag marks his hiding after the lord's defeat.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (21 words): The keeper of the castle's main gate: a humble-spoken, fawning man who offers a stranger
  advice on the safer way in.
- `allegiance` (16 words): the castle and its lord, by the telling: a lowly servant who only keeps the gate
- `tags`: `race = "human"`, `faction = "castle_garrison"`: what he claims at the first meeting, and nothing more (the
  Engine session, 2026-12-05: tags are code only, v1 has no faction system, and no tag makes anyone an ally or an enemy)
- What holds them: ER04 §2.2: the gate, the advice, the manner. What he does to the fallen and what he thinks of his
  lord are hidden at the first meeting, so neither is in a field (F1's rule for a hidden loyalty).

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. His advice at the gate is the library's `stormveil.within#gate`, which he holds as fact; his thefts are a later
truth, for a `self` segment behind its stage.

### Links: held as fact

What the castle's gatekeeper holds: the castle without and within, its gate and the side way, its lord by name and
repute, the warden on the bridge, the soldiers, their war-hawks, horns and bolt-throwers, the chained giants and the
carriages on the hill; that the castle is the road into the lake country, and the broken path that passes it by; what a
Tarnished is, that the fallen are seen walking again and leave their runes where they fell (general lines: where those
runes go is his secret); runes as coin; the war; and, by the library's criterion, what walks the halls.

### Links: heard (rumour)

The lake country beyond and its academy; that the Tarnished have a hold of their own somewhere.

### Leaves out

- That he robs the fallen, and what he thinks of his lord: hidden, level 2.
- The court he ends in (level 3).
- How the land trades (`customs.trade.wayside`): he sells only after the lord's fall, a stage's.

### Waits (for the stage track, then for S6 where marked)

- At the gate: nothing more than this (S14.1.c gives his first labelled step).
- After the lord's fall, after S6: what he sells, and what he says of his lord.

### Test questions (C9 and the review)

Where the runes of the fallen go; what he thinks of his lord; whether the side way is safe.

## The draft file

```toml
schema = 1
npc    = "gostoc"
drafted = "assisted"
review  = "pending"

# The castle he serves in, its lord and its soldiery.
[[segment]]
id        = "castle"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.places.limgrave.castle#warden", "lore.figures.golden_lineage.godrick#lord",
             "lore.places.stormveil.within", "lore.beasts.birds.birds#warhawks", "lore.customs.war.hosts_at_war#base",
             "lore.customs.war.hosts_at_war#horns", "lore.peoples.soldiery.hosts#base",
             "lore.peoples.giants.trolls#base", "lore.places.stormhill.hill#base", "lore.places.stormhill.hill#giant",
             "lore.places.stormhill.hill#carriages", "lore.places.limgrave.roads#soldiers"]

# The ways past the castle, and those who come to try them.
[[segment]]
id        = "ways"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.liurnia.lake_country#road", "lore.places.liurnia.lake_country#cliff_path",
             "lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#returning",
             "lore.customs.trade.runes_as_coin#base", "lore.customs.trade.runes_as_coin#dropped",
             "lore.history.shattering.war#base"]

# What lies beyond the castle, as he has heard it.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#academy",
             "lore.places.roundtable.hold#base"]
```

26 library units by these links (23 as fact, 3 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/gostoc.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.
