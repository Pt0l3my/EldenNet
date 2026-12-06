# Research note and draft: Miriel's knowledge file

For `knowledge/npcs/miriel.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.miriel`. Ids are `lore-note:npcs.miriel.<section>`. He tells the church's story gladly, and in the
game he names the champion; our lines do not (WHY§945), so his file holds the story without the name until the stage
that gives it.

## What our documents hold

- [F ER04§2.2 s1] The turtle pastor of the Church of Vows, where the lake's queen and the Golden Order's champion wed.
  He tells that story gladly, teaches, and gives absolution. Gentle (ER04 §2.2's table).
- [GK s3] He is told what a scholar found (history: age_of_the_tree) and wonders.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (28 words): The pastor of the Church of Vows: a great turtle, gentle and glad of visitors, who
  teaches, gives absolution, and tells the story of the wedding held there.
- `allegiance` (19 words): the Church of Vows, and the peace sworn in it between the Golden Order and the lake's royal
  house
- `tags`: no race word fits yet (a great turtle: a word for the Engine session to settle, or none); no faction: the
  church stands between two
- What holds them: ER04 §2.2: the church, what he is, the teaching, the absolution, the story, the manner.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. The story is the library's since B16 (`places.liurnia.church_of_vows#wedding`,
`history.age_of_the_tree.lake_wars`); how he tells it is his profile's.

### Links: held as fact

What the pastor of that church holds: the church, its absolution and its wedding; the old war that the wedding ended;
the lake's queen; both arts, their teaching and their scrolls, since he teaches both; the Erdtree's faith and the Golden
Order; the churches of the land and their want of priests; the stars and the moon; the academy, its folk and its shut
gates; the lake country; the war of the shards; what a Tarnished is.

### Links: heard (rumour)

What comes up to the heights with visitors: the highway below and who holds it, the manor in the north-west, the great
lift, the castle to the south and its lord.

### Leaves out

- The champion's name, and what became of him and of the marriage (level 2; the name is held back).
- The queen's children (level 2).
- What the scholar found, and his wondering at it (level 3).

### Waits (for the stage track, then for S6 where marked)

- At the church: nothing more than this (S14.1.c). After S6: the name, the parting, and the scholar's news.

### Test questions (C9 and the review)

Who the champion was; why he left; what the queen's children did; whether the Golden Order is whole.

## The draft file

```toml
schema = 1
npc    = "miriel"
drafted = "assisted"
review  = "pending"

# His church and its story.
[[segment]]
id        = "church"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.liurnia.church_of_vows", "lore.history.age_of_the_tree.lake_wars",
             "lore.figures.carian.rennala#queen", "lore.customs.faith.churches", "lore.powers.erdtree.tree#base",
             "lore.powers.erdtree.tree#faith", "lore.powers.golden_order.order#base",
             "lore.history.shattering.war#base", "lore.history.shattering.war#wake"]

# What he teaches, and the schools it comes from.
[[segment]]
id        = "teaching"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.sorcery.glintstone", "lore.powers.sorcery.teachers", "lore.powers.moon_and_stars.stars",
             "lore.places.raya_lucaria.academy", "lore.peoples.sorcerers.academy_folk#base",
             "lore.peoples.sorcerers.academy_folk#shut", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#academy", "lore.powers.grace.tarnished#base"]

# What visitors bring up to the heights.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.liurnia.highways#base", "lore.places.liurnia.highways#soldiers", "lore.places.liurnia.manor",
             "lore.places.liurnia.lift", "lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord"]
```

31 library units by these links (24 as fact, 7 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
