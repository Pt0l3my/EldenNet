# Research note and draft: Kenneth Haight's knowledge file

For `knowledge/npcs/kenneth_haight.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests
on the primer's `questlines.kenneth_haight`. Ids are `lore-note:npcs.kenneth_haight.<section>`. What he claims is his
bio's; what he finds at his fort is a stage's.

## What our documents hold

- [F ER04§2.2 s1] Shouts from the top of a ruin in east Limgrave: heir to the land, by his own account. He asks for his
  fort to be won back from a knight gone bad. A pompous noble (ER04 §2.2's table).
- [F ER04§2.8] The common folk's lament in Limgrave and the peninsula speaks of restless demi-humans and calls for him.
- [GK s2] Back in his fort he finds it empty of loyalty, and goes looking for a lord worth serving. [GK s3] Stands at
  Nepheli Loux's side.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (23 words): A nobleman standing on top of a ruin and calling down to passers-by, grand in speech and
  sure of being owed the land.
- `allegiance` (17 words): the house of Haight and its claim: by the heir's own account, the rightful ruler of Limgrave
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2: where he stands, what he claims, the manner. `Haight` is his own name's word, which the
  lints know as soon as his profile exists (the Engine session, 2026-12-05).

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. His errand is his first stage's.

### Links: held as fact

What a noble claimant of the grassland holds: what the nobles have come to, and that a few houses keep a claim; the
road, what lies beside it and the soldiers on it; the Mistwood by his ruin and its beasts; the castle and its lord by
name and repute; the hosts and the masterless knights (the general line: the knight in his own fort is his first
stage's); the demi-humans (ER04: the folk call on him against them); the common folk; the misbegotten as servants; what
a Tarnished is and claims (he sends one on an errand); the war and its wake; the Erdtree, its faith, its churches and
the Golden Order; the queen's name and her children's.

### Links: heard (rumour)

The peninsula and its bridge, the rotted east, the lake country.

### Leaves out

- His fort, the knight who holds it and what he finds there: his stages'.
- The lord he comes to serve (level 3).

### Waits (for the stage track, then for S6 where marked)

- On the ruin: his errand, in his words (S14.1.c).
- At the fort and after, after S6; his last step is tied to Nepheli Loux's and to `castle_fallen` and
  `capital_king_fallen`.

### Test questions (C9 and the review)

Whether he is truly the heir; who holds his fort; whom he ends by serving.

## The draft file

```toml
schema = 1
npc    = "kenneth_haight"
drafted = "assisted"
review  = "pending"

# The land he calls his, and who is on it.
[[segment]]
id        = "land"
when      = ["true"]
certainty = "fact"
link      = ["lore.peoples.nobles.wandering", "lore.places.limgrave.roads#base", "lore.places.limgrave.roads#lie",
             "lore.places.limgrave.roads#soldiers", "lore.places.limgrave.east_woods#base",
             "lore.places.limgrave.east_woods#beasts", "lore.places.limgrave.castle#base",
             "lore.places.limgrave.castle#lord", "lore.figures.golden_lineage.godrick#lord",
             "lore.peoples.soldiery.hosts", "lore.peoples.demi_humans.packs#base",
             "lore.peoples.demi_humans.packs#chiefs", "lore.peoples.commoners.folk#base",
             "lore.peoples.misbegotten.servants#base", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.tarnished#claim"]

# The old order a noble was raised in.
[[segment]]
id        = "order"
when      = ["true"]
certainty = "fact"
link      = ["lore.history.shattering.war#base", "lore.history.shattering.war#wake", "lore.powers.erdtree.tree#base",
             "lore.powers.erdtree.tree#faith", "lore.customs.faith.churches#base",
             "lore.powers.golden_order.order#base"]

# The queen's name.
[[segment]]
id        = "names"
when      = ["true"]
certainty = "fact"
priority  = 30
link      = ["lore.figures.golden_lineage.marika#base", "lore.figures.golden_lineage.marika#children"]

# The lands next to his, as he has heard of them.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.weeping_peninsula.headland#base", "lore.places.weeping_peninsula.headland#bridge",
             "lore.places.caelid.rot_country#base", "lore.places.liurnia.lake_country#base"]
```

30 library units by these links (26 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/kenneth_haight.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.

## What they gave (B217, 2027-01-01)

- [WIKI s3] With his fort won back he rewards the Tarnished with the Erdsteel Dagger. He calls small things handsome,
  and the line keeps to his view.
- The segment `gave` is found only when the newest line speaks of the gift.
