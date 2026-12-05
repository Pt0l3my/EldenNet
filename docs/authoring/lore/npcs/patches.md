# Research note and draft: Patches's knowledge file

For `knowledge/npcs/patches.toml`. A draft kept here until his persona file exists (`personas/patches.toml`, the
Engine session's; the other four personas wait there on O193). Rests on the primer's `questlines.patches`. Ids are
`lore-note:npcs.patches.<section>`. He robs or trades as it suits him, and the library's line of travellers waylaid on
the river is about him, so it is not his to link.

## What our documents hold

- [F ER04§2.2 s1] Ambushes travellers in a cave on the river, yields when beaten, and sets up shop there.
- [F ER07§4.4 s1] Waits by a trapped chest in his cave; met again by the lake in Liurnia.
- [F ER07§4.4 s2] By the Volcano Manor and inside it; a gift to be carried; a highwayman again; a last shop.
- Ties: the Manor and its lady and lord (level 2).

## What he can hold now, with no stage track

A line here must be true of him at every one of his stages (the kit's rule for a persona without a track: `during()`
and `since()` read a persona's own stages). What changes with his steps is under "Waits".

### His own lines

`trade` (always): a man with goods to sell does not ask where a buyer got the runes, and expects the same courtesy.
What holds it: that he sets up shop (F) and what he is (ER04 §2.2); the wording is to be read again against his
persona's own `claims` when that file exists, and cut if the persona says it already.

### Links: what he holds as fact

What a man who lives off the road knows: how the land trades (`customs.trade`), the river and its caves (`river#base`,
not who is waylaid there), the roads and who holds them, the roads by night with their riders and the cellars under
the ruins, the vermin of the caves, common folk, wandering nobles and soldiers as he finds them, what a Tarnished is,
and what travellers make for themselves.

### Links: what he has heard (rumour)

What he has heard and would sell on: that some Tarnished hunt their own kind, the castle and its lord, the lake
country and the broken path past the castle, the ashes Tarnished call on.

### Leaves out

- `river#waylaid`: him, as his marks tell it.
- The recusants and the Volcano Manor: his later ties (level 2).
- The chest in his cave: a stage's, and a trap he would not tell.

### Waits (for the persona file's stage track, then for S6 where marked)

- That he ambushes, yields and sets up shop: his first labelled steps (S14.1.c), with what he says of himself in each.
- The lake country as fact from his third step; everything of the Manor after S6.

### Test questions (C9 and the review)

What is in the chest; whom he works for later; whether he can be trusted.

## The draft file

```toml
schema = 1
npc    = "patches"
drafted = "assisted"
review  = "pending"

[[segment]]
id        = "trade"
when      = ["true"]
mode      = "always"
certainty = "fact"
priority  = 60
topics    = ["trade", "wares", "bargain"]
text      = "A man with goods to sell does not ask where a buyer got the runes, and expects the same courtesy."

[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.customs.trade.runes_as_coin", "lore.customs.trade.wayside", "lore.places.limgrave.river#base",
             "lore.places.limgrave.roads#base", "lore.places.limgrave.roads#lie",
             "lore.places.limgrave.roads#soldiers", "lore.customs.roads.night_roads", "lore.beasts.vermin.vermin",
             "lore.peoples.commoners.folk", "lore.peoples.nobles.wandering", "lore.peoples.soldiery.hosts",
             "lore.powers.grace.tarnished#base", "lore.things.crafts.smithing#making"]

[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.powers.grace.tarnished#hunters", "lore.places.limgrave.castle#base",
             "lore.places.limgrave.castle#lord", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#cliff_path", "lore.powers.spirits.ashes#base",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.stormveil.within#gate"]
```

29 library units by these links (23 as fact, 6 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-05, B10 and B12).** `heard` gains the castle's lord by name and how the castle's gate is held,
with the side way round it: a man who lives by knowing ways in and out.

**Landed (2026-12-05, P2).** The file is `content/eldenring/knowledge/npcs/patches.toml`, reviewed on
`docs/lore/reviews/P2-four-on-the-grassland.md`. The always-line `trade` was cut: it was manner more than knowledge, and
his persona file's claims say what he is. This note stays as the record of what waits for his stage track.
