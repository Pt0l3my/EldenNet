# Research note and draft: Nepheli Loux's knowledge file

For `knowledge/npcs/nepheli_loux.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests
on the primer's `questlines.nepheli_loux`. Ids are `lore-note:npcs.nepheli_loux.<section>`. Whose ward she is, she says
herself; what he has done is her second stage's, and her name's echo of an older one is never said by anyone.

## What our documents hold

- [F ER04§2.2 s1] A warrior met in the castle, Gideon's ward, who offers her axes against Godrick. Stoic and curt (ER04
  §2.2's table).
- [GK s2] She finds the Albinaurics' village slaughtered, learns her foster-father ordered it, and loses heart.
- [GK s3] Lord of the castle on the cliffs, with Kenneth Haight beside her. Gates: `castle_fallen` and
  `capital_king_fallen`.
- Reveal: her name's link to the first Elden Lord is hinted and never said; no text holds it.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (23 words): A warrior with a pair of axes, steady and of few words, met inside the castle, who means
  to bring down its lord.
- `allegiance` (20 words): a Tarnished of the hold where Tarnished gather, ward of one of its great men; set against the
  castle's lord
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2 and the primer's first step. The foster-father is not named in the field: his name is his
  own profile's to give.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. Her offer of help is her first stage's.

### Links: held as fact

What a Tarnished warrior of the hold holds: what a Tarnished is, grace, the hold with its peace and its folk, the
Fingers and their maidens, the flasks, the gold signs, the Great Runes, the war; the castle without and within, its
gate, its lord by name and repute, the soldiers and how they hold their ground, their war-hawks and chained giants, the
hill and its wolves; and, by the library's criterion, what walks the halls.

### Links: heard (rumour)

The lake country, its academy and the road into it; the rotted east.

### Leaves out

- `lore.figures.golden_lineage.godfrey`: the first lord's line stays out of her prompts altogether, so that nothing sets
  his name beside hers.
- `lore.peoples.albinaurics`: the ground of her second stage (level 2).
- Who her foster-father is, and what he ordered.

### Waits (for the stage track, then for S6 where marked)

- In the castle: her offer of help, in her words (S14.1.c).
- After S6: the village, the order, the loss of heart; then the castle as its lord, behind `castle_fallen` and
  `capital_king_fallen`, with Kenneth Haight's file tied to hers.

### Test questions (C9 and the review)

Who her foster-father is; what her name means; what she becomes.

## The draft file

```toml
schema = 1
npc    = "nepheli_loux"
drafted = "assisted"
review  = "pending"

# What a Tarnished of the hold knows.
[[segment]]
id        = "tarnished"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#claim",
             "lore.powers.grace.guidance#base", "lore.powers.grace.guidance#rest", "lore.places.roundtable.hold#base",
             "lore.places.roundtable.hold#peace", "lore.places.roundtable.hold#folk",
             "lore.powers.fingers.two_fingers#base", "lore.powers.fingers.two_fingers#maidens",
             "lore.things.flasks.tears#base", "lore.powers.ring_and_runes.ring#great_runes",
             "lore.history.shattering.war#base", "lore.customs.oaths.signs"]

# The castle she has fought her way into.
[[segment]]
id        = "castle"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.stormveil.within",
             "lore.peoples.soldiery.hosts#base", "lore.customs.war.hosts_at_war#base",
             "lore.beasts.birds.birds#warhawks", "lore.peoples.giants.trolls#base", "lore.places.stormhill.hill#base",
             "lore.places.stormhill.hill#wolves"]

# The land beyond the castle, as she has heard it.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#road",
             "lore.places.liurnia.lake_country#academy", "lore.places.caelid.rot_country#base"]
```

29 library units by these links (25 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/nepheli_loux.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.

## What they gave (B217, 2027-01-01)

- [WIKI s3] At the Hold, after Godrick's fall, she gives the Arsenal Charm, which raises the load one can bear. Her
  line waits for the stage `village`, after it.
- The segment `gave` is found only when the newest line speaks of the gift.
