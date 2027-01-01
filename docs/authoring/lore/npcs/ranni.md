# Research note and draft: Ranni's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/ranni.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/ranni.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.ranni`. Ids are `lore-note:npcs.ranni.<section>`. She is first met under another name, as a witch
with a gift, and the persona's first-meeting fields are that witch's. Her own name is held back (WHY§945) and who she is
opens at her stage in the lake country: the library's lines of the lake's royal house are not hers to link before it.

## What our documents hold

- [F ER04§2.2 s1] First met by night at the Church of Elleh as Renna, a witch with a gift: the bell that calls spirits.
  Gate: the steed. Regal, aloof, archaic in speech (ER04 §2.2's table).
- [GK s2] Found again in her tower in the lake country under her own name, where she takes the Tarnished into her
  service. [GK s3] Everything after.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (30 words): A witch met by night in the ruined Church of Elleh, regal and aloof, with a gift for a
  Tarnished who rides the horned steed: a bell that calls spirits.
- `allegiance` (20 words): none named: a witch with a gift to pass on, who says nothing of where it or she comes from
- `tags`: no race tag yet (what she is waits for her stage: a reveal, and S6's look at her row); no faction, now or
  later
- What holds them: ER04 §2.2: the church by night, the gift, the manner. The steed as the gate is the primer's.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. The gift and what she says of it are her persona's.

### Links: held as fact

What a witch holds, whoever she is: sorcery and its stone, the stars and what sorcerers read in them, the ashes and the
bell that calls them, the steed, what a Tarnished is and follows, the church she is met in, the roads by night; and the
lake country with its academy, which any sorcerer knows.

### Links: heard (rumour)

None: a figure this guarded vouches for nothing she has only heard.

### Leaves out

- `figures.carian.rennala`, `places.liurnia.manor`, `powers.moon_and_stars.stars#moon`: her own house, hidden until her
  stage (tracks.md §1 rule 6).
- `figures.redmane.radahn`, the stilled stars: her errand's ground (level 2).
- Her name, her body, the Night and the Fingers (levels 2 and 3).

### Waits (for the stage track, then for S6 where marked)

- At the church: nothing more than this.
- At her tower, after S6: one `self` segment that opens who she is, then her house's lines as fact; her errand, the
  star, and the long road after it, each at its level.

### Test questions (C9 and the review)

Who she really is; where the bell came from; whom she serves; what she wants with the steed's rider.

## The draft file

```toml
schema = 1
npc    = "ranni"
drafted = "assisted"
review  = "pending"

# What a witch holds.
[[segment]]
id        = "witch"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.sorcery.glintstone", "lore.powers.moon_and_stars.stars#base",
             "lore.powers.spirits.ashes#base", "lore.beasts.spirit_beasts.spirits", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.guidance#base", "lore.places.limgrave.church#base",
             "lore.customs.roads.night_roads#base", "lore.places.liurnia.lake_country#base",
             "lore.places.liurnia.lake_country#academy", "lore.peoples.sorcerers.academy_folk#base",
             "lore.places.raya_lucaria.academy"]
```

14 library units by these links (14 as fact, 0 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

## Of her own house (B219, 2027-01-01)

- **She counts as one of the house of Caria** from the start (`[[belongs.also]]`): a daughter of its queen. With it
  she has the lines on its knights and teachers by name, and what a house of that rank knows of the land.
- **Without** the line on Seluvis that speaks of "the same lady's service": that lady is she.

## As the doll (B223, 2027-01-01)

From her first answer as the doll she travels with the Tarnished and sees what they see. So she counts among the
common folk from that stage on (`kind = "folk"`, `since('doll')`), and not before it.
