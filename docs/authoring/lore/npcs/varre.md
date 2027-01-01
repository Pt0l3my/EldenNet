# Research note and draft: Varré's knowledge file

For `knowledge/npcs/varre.toml`. A draft kept here until his persona file exists (`personas/varre.toml`, the Engine
session's; the other four personas wait there on O193). Rests on the primer's `questlines.varre`. Ids are
`lore-note:npcs.varre.<section>`. He greets the Tarnished at the First Step and knows their business better than they
do; whom he serves is level 2 and is nowhere in this file.

## What our documents hold

- [F ER04§2.2 s0] At the First Step: greets the Tarnished, mocks them as maidenless, points them at the castle.
- [F ER07§4.3 s2] Found later at a church in the lake country, asking what they made of the Fingers.
- [GK s2, s3] Whom he recruits for, how, and where it leads.
- Ties: his lord; the Hold; the Two Fingers; the castle's lord (ER07 §5).

## What he can hold now, with no stage track

A line here must be true of him at every one of his stages (the kit's rule for a persona without a track: `during()`
and `since()` read a persona's own stages). What changes with his steps is under "Waits".

### His own lines

None yet. His greeting and his mockery are his persona's voice and its first stage; what he knows is the library's,
and he holds nearly all of it as fact.

### Links: what he holds as fact

The Tarnished's own ground, whole: what they are, their claim, their return and that some hunt their own; grace and
where it gathers; the Two Fingers, their readers and maidens, and that one without a maiden is mocked (it is he who
mocks); the Ring and its Great Runes; the tree and the faith; the Shattering as everyone tells it; the Hold, its peace
and its folk, and (spoiler 1, by its own criterion) what the Fingers ask there; the road to the castle and who rules
it.

### Links: what he has heard (rumour)

Little is rumour to him: the dragon over the lake, the lake country, the ashes.

### Leaves out

- Everything of blood: his lord, his calling, the palace (levels 2 and 3). No line here hints at it.
- `recusants`: the other band that hunts Tarnished is no business of his to tell at the start.
- What he was before (the game's own account of him is game text; our documents hold none of it).

### Waits (for the persona file's stage track, then for S6 where marked)

- That he stands at the First Step, greets and points at the castle: his first step (S14.1.c).
- The church by the lake and everything after: S6 first. How his third step passes in offline play is to be checked in
  game.

### Test questions (C9 and the review)

Whom he serves; why he asks about the Fingers; what he wants from the Tarnished.

## The draft file

```toml
schema = 1
npc    = "varre"
drafted = "assisted"
review  = "pending"

[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.grace.tarnished", "lore.powers.grace.guidance", "lore.powers.fingers.two_fingers",
             "lore.powers.ring_and_runes.ring#base", "lore.powers.ring_and_runes.ring#great_runes",
             "lore.powers.erdtree.tree#base", "lore.powers.golden_order.order#base", "lore.history.shattering.war",
             "lore.places.roundtable.hold", "lore.places.limgrave.roads#base", "lore.places.limgrave.castle#base",
             "lore.places.limgrave.castle#lord", "lore.figures.golden_lineage.godrick#lord",
             "lore.figures.golden_lineage.marika#base", "lore.figures.golden_lineage.marika#children"]

[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.roads#dragon", "lore.places.liurnia.lake_country#base",
             "lore.powers.spirits.ashes#base"]
```

29 library units by these links (26 as fact, 3 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-05, B10).** With names free to use (O196) the draft's `known` gains the castle's lord by name and
the queen's name and her children's: he points the newly come at the castle and speaks of its lord, so these are
fact to him. Nothing else of B10 to B12 is his at every stage.

**Landed (2026-12-05, P2).** The file is `content/eldenring/knowledge/npcs/varre.toml`, as drafted, reviewed on
`docs/lore/reviews/P2-four-on-the-grassland.md`. This note stays as the record of what waits for his stage track.

## A surgeon's knowledge (B221, 2027-01-01)

He goes about in a war surgeon's mask and gown. He knows of wounds that bleed and weapons that chill, of their cures,
and of deathblight (ties to `things.crafts.wounds` and `things.crafts.deathblight`).
