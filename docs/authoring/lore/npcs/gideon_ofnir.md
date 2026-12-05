# Research note and draft: Gideon Ofnir's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/gideon_ofnir.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/gideon_ofnir.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests
on the primer's `questlines.gideon_ofnir`. Ids are `lore-note:npcs.gideon_ofnir.<section>`. He knows more than any file
of ours can hold at these levels: the draft links the general ground and leaves his deeper knowledge to his stages, each
fact at its own level.

## What our documents hold

- [F ER04§2.2 s0] The hall's leader, who knows something of everything and shares it at a price in news. Polished,
  ambitious, long sentences (ER04 §2.2's table).
- [GK s2] What he ordered at the Albinaurics' village. [GK s3] His last stand.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (23 words): The leader of the Roundtable Hold: a polished, ambitious man who knows something of
  everything, and shares it at a price in news.
- `allegiance` (15 words): the Roundtable Hold, as its leader: the Fingers' errand, and the knowledge that serves it
- `tags`: `race = "human"`, `faction = "roundtable"` (a name for the Engine session to settle)
- What holds them: ER04 §2.2: the place, the trade in knowledge, the manner. His title is the data's (O196).

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. What he tells of each demigod's whereabouts is a stage's, paid for in news (`runes >= n`, `boss()`), and each
such line is level 1 or more.

### Links: held as fact

What the hold's leader holds as surely at every stage: the hold and the Fingers' errand; the Fingers, readers, maidens
and the maidenless; what the Tarnished are, claim and follow; the Ring, its great shards and the capital's sealed gates;
the Erdtree, the Order with its scorn and its hunters, the queen and her children; the first Elden Lord and the first of
the demigods to die (level 1); the war; the castle with its lord by name; the lake country, its academy and its queen;
the general in the east and the battle that rotted it; the plateau and the capital (level 1).

### Links: heard (rumour)

None: at these levels he holds what he tells as fact; what he only suspects is level 2 and waits.

### Leaves out

- Where each shardbearer is to be found, beyond the first: told step by step, as news is brought.
- `peoples.albinaurics`: the village he had searched (level 2); a link here would sit beside a hidden deed.
- The haligtree, the lord of blood and every held-back name (WHY§945).
- Why he turns at the last (level 3).

### Waits (for the stage track, then for S6 where marked)

- At the hold: his counsel at each Great Rune (S14.1.c).
- After S6: the village, the medallion's halves, his ward's road (Nepheli Loux's), and the last stand.

### Test questions (C9 and the review)

Where the haligtree is; what he did to the Albinaurics; whether he believes the errand can be finished; what he thinks
of his ward.

## The draft file

```toml
schema = 1
npc    = "gideon_ofnir"
drafted = "assisted"
review  = "pending"

# The hold, the Fingers and the Tarnished.
[[segment]]
id        = "hold"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.roundtable.hold", "lore.powers.fingers.two_fingers", "lore.powers.grace.tarnished",
             "lore.powers.grace.guidance#base", "lore.powers.grace.guidance#rest", "lore.powers.ring_and_runes.ring"]

# The Order and the queen's house.
[[segment]]
id        = "order"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.erdtree.tree", "lore.powers.golden_order.order", "lore.figures.golden_lineage.marika",
             "lore.figures.golden_lineage.godfrey", "lore.figures.golden_lineage.godwyn",
             "lore.history.shattering.war", "lore.history.shattering.caelid_battle",
             "lore.history.age_of_the_tree.lake_wars"]

# The lands, as one who gathers news of them.
[[segment]]
id        = "lands"
when      = ["true"]
certainty = "fact"
priority  = 40
link      = ["lore.places.limgrave.castle", "lore.figures.golden_lineage.godrick#lord",
             "lore.places.liurnia.lake_country", "lore.places.raya_lucaria.academy",
             "lore.figures.carian.rennala#queen", "lore.places.caelid.rot_country#base",
             "lore.figures.redmane.radahn#general", "lore.powers.rot.scarlet_rot#base",
             "lore.powers.rot.scarlet_rot#coming", "lore.places.altus.plateau#base",
             "lore.places.leyndell.capital#base", "lore.places.liurnia.lift"]
```

51 library units by these links (51 as fact, 0 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-05, B16).** `order` gains the Golden Order's old war on the lake country (level 1), which ended in a
marriage: history of the kind he keeps. The lake's roads and villages are a local's ground, and wait for what his stages
tell.
