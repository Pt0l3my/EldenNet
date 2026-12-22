# Research note and draft: Blaidd's knowledge file

For `knowledge/npcs/blaidd.toml`. A draft kept here until his persona file exists (`personas/blaidd.toml`, the Engine
session's; the other four personas wait there on O193). Rests on the primer's `questlines.blaidd`. Ids are
`lore-note:npcs.blaidd.<section>`. His first step (the howl in the Mistwood and the quarry in the gaol) is a stage, so
it is not here; and the library's line of the howling is about him, so it is not his to link.

## What our documents hold

- [F ER07§5 s1] A howl in the Mistwood; Kalé tells of it. He comes down to a traveller who answers it. He is hunting a
  traitor shut in a gaol nearby, and thanks those who help. *Later (2026-12-22, sheet B31):* that the man is in a gaol
  is what the land holds, not what Blaidd knows. In his talk he is looking for him, and asks to be told. He names him:
  Darriwil.
- [GK s2, F ER07§4.5 s2] In service; at the underground river; at the festival; gone on ahead after the star falls.
- [GK s3] What he is, and what it costs him.
- Ties: the lake country's house and its people (level 2 and up).

## What he can hold now, with no stage track

A line here must be true of him at every one of his stages (the kit's rule for a persona without a track: `during()`
and `since()` read a persona's own stages). What changes with his steps is under "Waits".

### His own lines

None yet. Everything he would say of himself at the start (whom he hunts, whom he serves) is a stage's or a later
level's. His file is links alone until his track exists.

### Links: what he holds as fact

What a far-travelled sword holds: the Mistwood's beasts (`east_woods#beasts`, not its howl), wolves and bears, the
stone gaols and what stepping into one means (`customs.law`), the hosts and their ways, the roads by night, the war,
what a Tarnished is; and the lake country, which he knows, with its academy and the road into it, sorcery, and that
sorcerers watch the stars.

### Links: what he has heard (rumour)

What he has only passed by: the castle and its lord, the dragon over the lake, Caelid.

### Leaves out

- `east_woods#base` (the howling): it is his own howl, as a stranger hears it.
- `east_woods#well`: the well leads towards his second step; it joins with that stage.
- `moon_and_stars#moon` and `sorcerers#shut` (the lake's royal house): true to his service, which is level 2.
- Whom he serves, what he is, and his end.

### Waits (for the persona file's stage track, then for S6 where marked)

- That he waits in the Mistwood for one who answers his howl, and hunts a man shut in a gaol nearby: his first step
  (S14.1.c).
- His service, the river, the festival, the star: after S6 (ER07 §4.5 holds a stage of service whose label names no
  one).

### Test questions (C9 and the review)

Whom he serves; what he is; who the man in the gaol is.

## The draft file

```toml
schema = 1
npc    = "blaidd"
drafted = "assisted"
review  = "pending"

[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.limgrave.east_woods#beasts", "lore.beasts.wolves_and_hounds.wolves",
             "lore.beasts.bears.bears", "lore.customs.law.gaols", "lore.customs.war.hosts_at_war",
             "lore.peoples.soldiery.hosts", "lore.customs.roads.night_roads", "lore.history.shattering.war#base",
             "lore.powers.grace.tarnished#base", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#academy", "lore.places.liurnia.lake_country#road",
             "lore.powers.sorcery.glintstone#base", "lore.powers.moon_and_stars.stars#base",
             "lore.places.raya_lucaria.academy"]

[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.places.limgrave.roads#dragon", "lore.places.caelid.rot_country#base",
             "lore.figures.golden_lineage.godrick#lord"]
```

26 library units by these links (22 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-05, B10 and B11).** `known` gains the academy by name and its sealed gates (the lake country is
his own); `heard` gains the castle's lord by name. Not the queen of the lake's academy: the library's line of her is
a stranger's account of his own house, so it is not his to link.

**Landed (2026-12-05, P2).** The file is `content/eldenring/knowledge/npcs/blaidd.toml`, as drafted, reviewed on
`docs/lore/reviews/P2-four-on-the-grassland.md`. This note stays as the record of what waits for his stage track.
