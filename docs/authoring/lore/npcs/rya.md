# Research note and draft: Rya's knowledge file

For `knowledge/npcs/rya.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.rya`. Ids are `lore-note:npcs.rya.<section>`. Whose errand she is on, and what she is, are hidden
at the first meeting: the invitation she gives opens her loyalty once, at its stage (the track rules, 6), and the
library's line of the recusants is not hers to link before it.

## What our documents hold

- [F ER04§2.2 s1] A timid, kind girl out on the lake (near the Scenic Isle, as the map names it) who asks for a stolen
  necklace to be recovered, and repays it with an invitation to the Volcano Manor.
- [GK s2] At the Manor she is at home, and is more than the girl she appears. [GK s3] How she was born, and what may be
  done for her.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (23 words): A timid, kind girl standing alone out on the lake, who asks a passing traveller to get
  back a necklace stolen from her.
- `allegiance` (15 words): none named: a girl alone on the lake, robbed, and asking help of a stranger
- `tags`: no race tag until S1's rows show what her first form bears; no faction: a hidden loyalty's tag stays empty for
  good
- What holds them: ER04 §2.2: the place, the necklace, the manner. The invitation is her next step's, and is not in
  these values.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. Who robbed her and where he went is her ask, in her profile's `seeks`.

### Links: held as fact

What a girl who has crossed the lake holds: the lake and its drowned towns; the academy on its rock; the soldiers who
hold the highway; the lake's crabs and lobsters; what a Tarnished is, and that each is called to a claim, since
Tarnished are what she is looking for.

### Links: heard (rumour)

What she has heard on the way: the highway north, the manor in the north-west, the castle to the south.

### Leaves out

- `peoples.recusants.hunters_of_kin` and `places.gelmir.mountain`: her house's cause and country; they open with the
  invitation, as fact, in one segment (`since` that stage).
- What she is, and her mistress and lord (levels 2 and 3).
- The thief by name: a character's name is his own to give.

### Waits (for the stage track, then for S6 where marked)

- On the lake: nothing more than this. With the invitation (S14.1.c): the Manor and the recusants, as fact.
- After S6: her true form, her birth, and the choice put to the Tarnished.

### Test questions (C9 and the review)

Whom she serves; what the Volcano Manor wants with Tarnished; what she really is.

## The draft file

```toml
schema = 1
npc    = "rya"
drafted = "assisted"
review  = "pending"

# The lake she has crossed.
[[segment]]
id        = "lake"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.liurnia.lake_country#base", "lore.places.liurnia.lake_country#academy",
             "lore.places.liurnia.shallows#base", "lore.places.liurnia.shallows#gate_town",
             "lore.places.liurnia.highways#soldiers", "lore.beasts.shore_and_marsh.shallows#base",
             "lore.places.liurnia.shallows#lobsters", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.tarnished#claim"]

# Heard on the way.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.liurnia.highways#base", "lore.places.liurnia.manor", "lore.places.limgrave.castle#base"]
```

12 library units by these links (9 as fact, 3 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
