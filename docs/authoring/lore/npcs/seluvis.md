# Research note: Seluvis's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.seluvis` and on the wiki check of 2026-12-06
(`primer/wiki/A`). Ids are `lore-note:npcs.seluvis.<section>`. First met at level 2: by the owner's ruling of
2026-12-06 the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [F ER04§2.2 s2] Preceptor of the lake's princess, in a tower of his own; greets a new servant with contempt.
  Condescending, a schemer.
- [W s2] First seen as a sending in her tower once the Tarnished serves her, then in person in his own tower among the
  Three Sisters. He gives a letter for the sorceress of the grassland's cellar, and a draught, asked as a favour, for
  a woman of the Roundtable.
- [W s3] What the draught does; its three possible takers; the cellar under a ruin between two of the towers; the
  second draught meant for the princess; that he dies when she leaves her tower, or when that draught is given.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (25 words): A sorcerer who holds the title of preceptor, keeping a tower of his own among the Three
  Sisters, who meets a newcomer with open contempt.
- `allegiance` (12 words): Ranni, the witch of the Three Sisters, whom he serves as preceptor
- `tags`: race as the game scan gives it; the faction tag Iji and Blaidd carry for her household, if they carry one
- What holds them: ER04 §2.2 for the title, the tower and the manner; wiki/A for the place by its map name. He is met
  only by one who already serves her, so the service is no reveal.

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- The favour, as he puts it: a draught to be carried to a certain woman of the Roundtable, and nothing of what it does
  (the primer's content note).
- His scorn for the others of her household, in general words.

### Held as fact

The lake country as his own ground, with the three towers; the lake's queen and her house, and the moon's part in
sorcery, by plain ties; sorcery, its teachers and the academy as one who teaches it; what the learned hold.

### Heard (rumour)

The road's far hearsay as the learned have it: the rot in the east, the capital and its unseen king, the general's
fate once that is news.

### Leaves out

- What the draught does, and the cellar (level 3): no text of his holds either, and no line hints that the favour is
  more than a favour.
- His plan for the princess (level 3). His death.

### Waits (for the stage track; in game, for alpha testing)

- His stages: the favour asked; the favour done, refused or handed to another; the second errand; his death. Each
  needs a flag of his block.
- The Roundtable's woman by name, with the stage at which he asks.

### Test questions (C9 and the review)

What the draught does; what he keeps under the ruin; what he wants of the princess.

## The table (proposal 0009), as tried

```toml
[belongs]
kinds = ["learned", "sorcery", "teacher", "settled"]

[[belongs.tie]]
to = "lore.figures.carian.rennala"

[[belongs.tie]]
to = "lore.powers.moon_and_stars.stars#moon"
```

Tried in a scratch layer on 2026-12-06, at liurnia (home: liurnia): 120 units. The lake country's ground and its
people's talk as fact; the far country as the learned hear it.

Later (2026-12-11, his own page read in order; `tracks.md` §29). The first errand is a task set to an inferior, not a
favour, and he names the woman at the visit itself. Asked about the hidden city he sends the Tarnished to the
sorceress with a letter. He says at the scheme's first telling that it is to trick his lady.
