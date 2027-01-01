# Research note: Latenna's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.latenna` and on the wiki check of 2026-12-06
(`primer/wiki/C`). Ids are `lore-note:npcs.latenna.<section>`. First met at level 2: by the owner's ruling of
2026-12-06 the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [F ER04§2.2 s2] An archer of the made folk mourning her wolf in a shack by the lake. Bitter: greets a stranger with
  contempt, trusts no one.
- [W s2] The shack is reached only through a cave on the lake. Shown the elder's half of a secret medallion she
  accepts the bearer, takes leave of her wolf and asks to be carried to the far tree's land, as a spirit.
- [W s3] In the mountains she says where the other half is kept; in the hidden snowfield she gives a great woman of
  her people what she carried. [W?] That taking the other half before meeting her leaves her dead: one statement, to
  be tried in game.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (24 words): An archer of the Albinaurics, sitting beside a dead wolf in a shack by Liurnia's lake,
  who wants nothing to do with a stranger.
- `allegiance` (8 words): the Albinaurics, her own people, and no lord
- `tags`: race albinauric; no faction
- What holds them: ER04 §2.2 for the archer, the wolf, the shack and the manner.

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- That her village was put to the sword, as one of its own: held at every state, which the library's line (two Great
  Runes) is not.
- That her wolf was taken from her, and that she will not say by whom to a stranger (who it was is level 3).

### Held as fact

The lake country as her ground; her village's fate by a plain tie; beasts, gaols and those who hunt Tarnished, as a
hunter knows them.

### Heard (rumour)

The plateau beyond the lift and the castle to the south, as the lake country hears of them.

### Leaves out

- Her errand, the medallion and the far tree (level 2 and 3): they open with the stage at which she is shown the half.
- Who destroyed the village and who killed her wolf (level 3).
- From `trusting` on, the lift at the lake's north end and its medallion (B231): hers is the other one.

### Waits (for the stage track; in game, for alpha testing)

- Her people from inside (`peoples.albinaurics.made_folk` has no `inside` texts yet: kept back behind `false`, P6's
  rule).
- As a spirit she is a companion, the bio's third layer (O46): its own design.
- Stages: the half shown; carried north; the errand given over.

### Test questions (C9 and the review)

Who killed her wolf; where she wants to go; what the medallion opens.

## The table (proposal 0009), as tried

```toml
[belongs]
kinds = ["hunter"]

[[belongs.tie]]
to = "lore.places.liurnia.albinauric_village#fate"

[[belongs.tie]]
to     = "lore.peoples.albinaurics.made_folk"
when   = ["false"]
inside = true
```

Tried in a scratch layer on 2026-12-06, at liurnia (home: liurnia): 82 units. The lake country as fact; her people
from inside kept back until the entry has its texts.

Later (2026-12-11, her own page read in order; `tracks.md` §29). She says where the other half lies at the shack, when
her request is taken up. Her first words already speak of the token and of the Tarnished who took her wolf, by an
epithet. She is going back to the land she set out from, not seeking it. She sits before the shack, not in it.

## Common knowledge (B221, 2027-01-01)

She counts among the common folk as well (`folk`), and so knows what anybody in the land knows: its beasts, its
soldiers, the jars, the traders. Much of it is hearsay.
