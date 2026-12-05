# Research note and draft: Boggart's knowledge file

For `knowledge/npcs/boggart.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.boggart`. Ids are `lore-note:npcs.boggart.<section>`. He has a girl's necklace and would not say
how he came by it: a theft is not in a prompt before the Tarnished has it from him (the track rules, 5).

## What our documents hold

- [F ER04§2.2 s1] A rough man boiling shellfish in a shack by the lake, who sells what he cooks: a blackguard, with a
  surly challenge for whoever walks in (ER04 §2.2's table). He has the necklace and will sell it.
- [GK s2] Later he sets up outside the capital's wall, and may not live.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (26 words): A rough, surly man boiling shellfish in a shack on the lake's shore, who meets a stranger
  with a challenge and sells what he has cooked.
- `allegiance` (14 words): none: his own man, living off the lake and whatever else comes to hand
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2: the shack, the trade, the manner.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. What he is and how he greets a stranger are his profile's claims.

### Links: held as fact

What a man who lives off the lake holds: its shallows and drowned towns, its crabs and lobsters; the highway and the
soldiers who hold it; how the land trades, and that nothing is sold but what its seller made, found or took; masterless
men; common folk; what a Tarnished is, and that they come back.

### Links: heard (rumour)

The lake's hearsay: that some Tarnished hunt their own kind, where a key to the academy is said to lie, the village of
jars, the manor, the great lift, the castle to the south and its lord.

### Leaves out

- The necklace: a stage's, and a theft he would not tell.
- `peoples.jars.living_jars#poachers`: a link would say more of him than our notes hold.
- His later place under the capital's wall, and what comes for him there (level 2).

### Waits (for the stage track, then for S6 where marked)

- In the shack: nothing more than this (S14.1.c). After S6: the capital's wall, and the one he fears.

### Test questions (C9 and the review)

Where he got the necklace; whether he has killed for a living; where he goes later.

## The draft file

```toml
schema = 1
npc    = "boggart"
drafted = "assisted"
review  = "pending"

# The lake he lives off.
[[segment]]
id        = "lake"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#academy",
             "lore.places.liurnia.shallows#base", "lore.places.liurnia.shallows#gate_town",
             "lore.beasts.shore_and_marsh.shallows#base", "lore.beasts.shore_and_marsh.lobsters",
             "lore.places.liurnia.highways#base", "lore.peoples.soldiery.lake_garrisons"]

# How a man lives now.
[[segment]]
id        = "living"
when      = ["true"]
certainty = "fact"
link      = ["lore.customs.trade.runes_as_coin#base", "lore.customs.trade.wayside#no_markets",
             "lore.peoples.soldiery.hosts#masterless", "lore.peoples.commoners.folk",
             "lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#returning"]

# The lake's hearsay.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.powers.grace.tarnished#hunters", "lore.things.keys_and_tokens.academy_key#where",
             "lore.places.liurnia.jarburg", "lore.places.liurnia.manor", "lore.places.liurnia.lift",
             "lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord"]
```

23 library units by these links (15 as fact, 8 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
