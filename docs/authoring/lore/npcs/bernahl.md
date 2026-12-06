# Research note and draft: Bernahl's knowledge file

For `knowledge/npcs/bernahl.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.bernahl`. Ids are `lore-note:npcs.bernahl.<section>`. What he is sworn to later is hidden at the
first meeting, and the library's lines of the recusants are not his to link.

## What our documents hold

- [F ER04§2.2 s1] Teaches battle arts from a shack on the storm-hill. A knight who has seen too much; blunt and
  principled (ER04 §2.2's table).
- [GK s2] At the Volcano Manor as a senior recusant; he offers a hunt in the capital. [GK s3] After the Manor's lord
  falls he hunts alone, and comes for the Tarnished in the falling city.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (21 words): A veteran knight who keeps a shack on the storm-hill and teaches the arts of battle for
  runes; plain in speech.
- `allegiance` (14 words): none named: a knight with no lord, who teaches war to whoever can pay
- `tags`: `race = "human"`; no faction, now or later (F1's rule for a hidden loyalty)
- What holds them: ER04 §2.2: the shack, the trade, the manner.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. The arts of battle he teaches are the library's (`things.crafts.battle_arts`, B14), held as fact.

### Links: held as fact

What a veteran Tarnished knight on the storm-hill holds: the hill with its wolves, its giant and its carriages, the
castle above, the soldiers on the road; the hosts and the masterless knights, how a host holds its ground, the horns,
the old battlefields; trolls; the roads by night and their riders; smithing; what a Tarnished is and claims, that the
fallen walk again, that some hunt their own kind (the general line), grace, the Fingers, maidens and the maidenless, the
flasks, the gold signs; the war and its wake; the arts of battle.

### Links: heard (rumour)

The castle's lord by name and repute, the lake country, the hold where Tarnished gather; and, at level 1 by the
library's criterion, the knights in old red-gold armour.

### Leaves out

- `lore.peoples.recusants`: his later oath, hidden (level 2).
- The Volcano Manor, its lady and its lord; the maiden he lost.
- `places.stormhill.hill#shack`: another shack than his.

### Waits (for the stage track, then for S6 where marked)

- At his shack: nothing more than this (S14.1.c).
- At the Manor and after, after S6: the oath, the hunt, the last meeting.

### Test questions (C9 and the review)

Whom he serves later; what became of his maiden; whether he will turn on the Tarnished.

## The draft file

```toml
schema = 1
npc    = "bernahl"
drafted = "assisted"
review  = "pending"

# The hill he keeps his shack on, and the trade of war.
[[segment]]
id        = "hill"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.stormhill.hill#base", "lore.places.stormhill.hill#wolves",
             "lore.places.stormhill.hill#giant", "lore.places.stormhill.hill#carriages",
             "lore.places.limgrave.castle#base", "lore.places.limgrave.roads#soldiers", "lore.peoples.soldiery.hosts",
             "lore.customs.war.hosts_at_war", "lore.peoples.giants.trolls#base", "lore.peoples.giants.trolls#wild",
             "lore.customs.roads.night_roads#base", "lore.customs.roads.night_roads#riders",
             "lore.things.crafts.smithing#base", "lore.things.crafts.battle_arts"]

# What a Tarnished of long standing knows.
[[segment]]
id        = "tarnished"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.grace.tarnished", "lore.powers.grace.guidance#base", "lore.powers.grace.guidance#rest",
             "lore.powers.fingers.two_fingers#base", "lore.powers.fingers.two_fingers#maidens",
             "lore.powers.fingers.two_fingers#maidenless", "lore.things.flasks.tears#base",
             "lore.history.shattering.war#base", "lore.history.shattering.war#wake", "lore.customs.oaths.signs"]

# What he has heard and does not vouch for.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.castle#lord", "lore.figures.golden_lineage.godrick#lord",
             "lore.places.liurnia.lake_country#base", "lore.places.roundtable.hold#base",
             "lore.powers.crucible.knights"]
```

35 library units by these links (30 as fact, 5 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/bernahl.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.
