# Research note and draft: Hyetta's knowledge file

For `knowledge/npcs/hyetta.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.hyetta`. Ids are `lore-note:npcs.hyetta.<section>`. She shares a face with Irina and no text says
why (ER04 §7): nothing here touches it. What the fruit is, and where the light leads, are her later steps; the library's
line of the yellow madness is not hers to link, since a link would point at it.

## What our documents hold

- [F ER04§2.2 s1] A blind woman by the cliffs above the lake who asks for a certain fruit to guide her to a far light.
  Soft, pleading (ER04 §2.2's table).
- [F ER04§7 s2] Three gifts of the fruit, at three places; then she learns what the fruit is, and falters. [GK s3] Where
  she goes at the last, and whom she serves there.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (29 words): A blind young woman met by the cliffs above the lake, soft-spoken and pleading, who asks a
  traveller for a certain fruit to guide her towards a far light.
- `allegiance` (16 words): none named: she follows a distant light she cannot see, and asks help along the way
- `tags`: `race = "human"`; no faction, now or later (what she comes to serve is a reveal)
- What holds them: ER04 §2.2: the place, the blindness, the fruit she asks for, the light, the manner.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. What she seeks is her profile's `seeks`; what the fruit is waits for her stage.

### Links: held as fact

Little, and none of it seen: what everyone lives in the wake of; the faith she was raised in; common folk as she has met
them; that the roads are worse by night; what a Tarnished is, since she asks one for help.

### Links: heard (rumour)

The country she is walking through, as it has been told to her: the lake and its academy, the way down from the cliffs,
the highway and the soldiers on it, and the castle behind her.

### Leaves out

- `powers.frenzy.yellow_madness`: where her road leads; a link here would point at it.
- `powers.fingers.two_fingers#maidens`: what she hopes to be is a later step's, and what she becomes is a reveal.
- What the fruit is (level 2); the door beneath the capital and what waits there (level 3).
- Irina, and anything of the headland: no text holds a tie.

### Waits (for the stage track, then for S6 where marked)

- By the cliffs: nothing more than this (S14.1.c). After S6: each place she rests, the fruit, the faltering, the last
  road.

### Test questions (C9 and the review)

What the fruit is; where the light is; whether she knows Irina; what she will become.

## The draft file

```toml
schema = 1
npc    = "hyetta"
drafted = "assisted"
review  = "pending"

# What she holds without sight.
[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.history.shattering.war#base", "lore.history.shattering.war#wake", "lore.powers.erdtree.tree#faith",
             "lore.peoples.commoners.folk", "lore.customs.roads.night_roads#base", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.guidance#base"]

# The country she walks through, as it was told to her.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#academy",
             "lore.places.liurnia.shallows#base", "lore.places.liurnia.shallows#descent",
             "lore.places.liurnia.highways#base", "lore.places.liurnia.highways#soldiers",
             "lore.places.limgrave.castle#base"]
```

15 library units by these links (8 as fact, 7 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

## Later: the fruit by its name (B230, 2027-01-01)

- [W, the page on Hyetta] She asks for Shabriri grapes by that name at the first meeting, and for a fingerprint grape
  at Bellum Church. Both names stand in her notes now, where "the fruit" stood. What the grapes are stands there only
  from the stage on where she has been told, as before.
- She never learnt whose name they bear: nothing on Shabriri is in her notes, and she is told that she doesn't know.
- V126 asks whether the name leads the models to tell what the grapes are. If it does, it goes out again.
