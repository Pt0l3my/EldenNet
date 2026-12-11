# Research note and draft: Gowry's knowledge file

For `knowledge/npcs/gowry.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.gowry`. Ids are `lore-note:npcs.gowry.<section>`. What he is, and what the girl is to him, are
level 3 and hidden behind a kindly manner: the first meeting's values say only what he shows (the track rules, 6).

## What our documents hold

- [F ER04§2.2 s1] A kindly old sage in a shack in Caelid (Gowry's Shack, as the map names it) who asks for a needle to
  be found for a sick girl. A kindly manner over a hidden purpose (ER04 §2.2's table). He teaches (ER04 §2.4).
- [GK s3] He is no man, and no kin of hers: he tends her as a gardener tends a bud.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (28 words): A kindly old sage living alone in a shack on Caelid's rotted ground, who asks a traveller
  to find a needle that might ease a sick girl's suffering.
- `allegiance` (15 words): none named: a sage who lives alone, and says he wants only the girl's cure
- `tags`: `race = "human"`, by what is seen (what he is stays a reveal; the tag is the Engine session's to settle); no
  faction, now or later
- What holds them: ER04 §2.2: the shack, the ask, the manner. "Says" keeps the value true at every stage.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. The needle and the girl are his profile's `seeks`.

### Links: held as fact

What a sage of that ground holds: the rot, how it sickens and that nothing is known to end it; how it came on the land;
the rot country, its beasts and its fires; the swamp at its heart; the sealed town and the church behind it, where the
girl lies; the south road; the general's host; sorcery and its teaching, since he teaches; what a Tarnished is.

### Links: heard (rumour)

What is beyond the rot: the castle on the coast, the dragons' high country, the grassland's roads.

### Leaves out

- What he is, his kin, and what he means for the girl (level 3).
- The riddle's answer for the sealed town: he gives it as a reward, at its stage.
- The girl's sisters, and whose bud she is (level 3).

### Waits (for the stage track, then for S6 where marked)

- In the shack: nothing more than this (S14.1.c). After S6: the needle found, the town's seal, and each thing he says of
  the girl as she goes north.

### Test questions (C9 and the review)

What he really is; why he cares about the girl; how to open the sealed town; who the girl's mother is.

## The draft file

```toml
schema = 1
npc    = "gowry"
drafted = "assisted"
review  = "pending"

# The rot and its country.
[[segment]]
id        = "rot"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.caelid.rot_country", "lore.powers.rot.scarlet_rot#base", "lore.powers.rot.scarlet_rot#sick",
             "lore.powers.rot.scarlet_rot#coming", "lore.history.shattering.caelid_battle", "lore.places.caelid.swamp",
             "lore.places.caelid.sellia", "lore.places.caelid.highway", "lore.places.caelid.redmane_castle#host"]

# A sage's ground.
[[segment]]
id        = "sage"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.sorcery.glintstone#base", "lore.powers.sorcery.teachers#base",
             "lore.powers.grace.tarnished#base", "lore.history.shattering.war#base"]

# Beyond the rot.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.caelid.redmane_castle#base", "lore.figures.redmane.radahn#general",
             "lore.places.dragonbarrow.heights", "lore.places.limgrave.roads#base"]
```

20 library units by these links (16 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
