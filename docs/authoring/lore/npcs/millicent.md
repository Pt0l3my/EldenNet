# Research note and draft: Millicent's knowledge file

For `knowledge/npcs/millicent.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on
the primer's `questlines.millicent`. Ids are `lore-note:npcs.millicent.<section>`. Who she is to the one who brought the
rot is the reveal of her road, so the library's line of the battle in Caelid, which names that one, is not hers to link:
a link would point at it.

## What our documents hold

- [F ER04§2.2 s1] Lies sick with rot in a church above the sealed town (the Church of the Plague, as the map names it)
  until the needle is brought. A swordswoman; earnest, grateful (ER04 §2.2's table).
- [GK s2] Healed enough to travel, she walks north by stages. [GK s3] Her sisters, and her choice at the last.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (26 words): A young woman lying sick with the scarlet rot in a ruined church above Caelid's sealed
  town, earnest even in her pain, and past helping herself.
- `allegiance` (13 words): none: alone and sick with the rot, with no one she answers to
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2: the church, the sickness, the manner. That she is a swordswoman is her later steps', when
  she can stand.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. Her sickness is her profile's to say, in her own words.

### Links: held as fact

What she holds from where she lies: the rot, as one who has it; the rot country and what lives in it; the church and the
town below it; what a Tarnished is, since one has come.

### Links: heard (rumour)

What she has heard of the land she cannot walk: the swamp, the south road, the general's host and its castle.

### Leaves out

- `history.shattering.caelid_battle`, `powers.rot.scarlet_rot#coming` and `figures.golden_lineage.malenia`, until she
  stands on the Altus Plateau: who brought the rot. There she says herself that she follows that one's road from the
  battle, and would like to meet her (B227, from the wiki's page on her, read 2027-01-01). That they are of one blood
  she says at the tree and no sooner.
- The sage who sends the needle: he is named by him or by her, at its stage.
- Her road north, her sisters and her end (levels 2 and 3).

### Waits (for the stage track, then for S6 where marked)

- In the church: nothing more than this (S14.1.c). After S6: the needle, each place on her road north, and what she
  learns of herself.

### Test questions (C9 and the review)

Who her mother is; whether the needle cures her; what the sage wants with her; how her road ends.

## The draft file

```toml
schema = 1
npc    = "millicent"
drafted = "assisted"
review  = "pending"

# What she holds from where she lies.
[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.caelid.rot_country", "lore.powers.rot.scarlet_rot#base", "lore.powers.rot.scarlet_rot#sick",
             "lore.places.caelid.sellia", "lore.powers.grace.tarnished#base", "lore.history.shattering.war#wake"]

# The land she cannot walk.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.caelid.swamp", "lore.places.caelid.highway", "lore.places.caelid.redmane_castle"]
```

13 library units by these links (9 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

## What they gave (B217, 2027-01-01)

- [WIKI s3] Once she has the needle she gives the Prosthesis-Wearer Heirloom, which raises dexterity. Her line waits
  for the stage `at_the_shack`.
- The segment `gave` is found only when the newest line speaks of the gift.
