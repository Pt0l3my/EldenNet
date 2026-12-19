# Research note: Goldmask's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.corhyn and goldmask` and on the wiki check of 2026-12-06
(`primer/wiki/C`). Ids are `lore-note:npcs.goldmask.<section>`. First met at level 2: by the owner's ruling of
2026-12-06 the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [GK s2; W s2] A silent scholar found at the end of a broken bridge at the north of the Altus Plateau, whom the
  prayer-teacher of the Roundtable leaves the Hold to follow. He never speaks.
- [W s3] He does not reason the secret out: he is stuck on a riddle in the capital until the Tarnished uncovers the
  answer and tells him. He ends dead in the ash with a rune of a perfected Order. If the tree burns with the riddle
  unsolved he is lost, and his rune with him.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (23 words): A silent scholar of the Golden Order standing at the end of a broken bridge on the Altus
  Plateau, who answers no one.
- `allegiance` (8 words): the Golden Order, as a scholar of it
- `tags`: race human; no faction
- What holds them: The primer and wiki/C for the bridge, the silence and the scholar.

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- None: he does not speak. What he concludes reaches the Tarnished only through his follower's words, which are the
  follower's stages.

### Held as fact

What the learned and the faithful hold, and the plateau as his ground. It is there for the pick and for memories; no
reply of his uses it.

### Heard (rumour)

The capital below the plateau, as the plateau hears of it.

### Leaves out

- The secret, and what he makes of it (level 3).

### Waits (for the stage track; in game, for alpha testing)

- Whether a silent character takes a profile at all, or a generic card with a fixed manner: the Engine session's to
  say.
- The follower's stages carry him: the bridge, the capital, the snows, the ash.

### Test questions (C9 and the review)

What he is thinking; what the riddle is; why he does not speak.

## The table (proposal 0009), as tried

```toml
[belongs]
kinds = ["learned", "faithful"]
```

Tried in a scratch layer on 2026-12-06, at altus (home: altus): 111 units. A learned man's knowledge with no voice to
use it: the table matters only if he takes a profile.

Later (2026-12-06): the Engine session rules that he takes none: a character with no voice is tier F (DESIGN §7.1,
§7.8; O61) and has the seen fields only (a brief, the display name, a pronoun, an allegiance, a home), drafted with
the roster index (S14.2.b). So of this note only "What they are, and whom they serve" is used, and the table above
stays a trial.

Later (2026-12-19): the seen fields, drafted for the Engine session's file (K226). He moves (the bridge on the
plateau, the capital's arena, the mountaintops, and dead in the capital's ash: wiki, Goldmask) and his fields have no
stage, so each is read at every place: none names where he stands, and `what_they_are` above, which sets him on the
bridge, is not used as it reads. That he is a Tarnished is his follower's to tell, not seen.

- `brief` (23 characters): a silent masked scholar
- `public.summary` (43 words): A scholar of the Golden Order who never speaks. He stands for long hours without moving,
  one arm held out, as if working at something only he can see. He answers no greeting and no question, and gives no
  sign of hearing one.
- `public.appearance` (34 words): A gaunt man in a few worn rags, his face hidden behind a mask of gold whose rim
  spreads in a ring of rays. He stands straight, one arm held out, a finger pointing.
- `public.role` (7 words): a scholar of the Golden Order's teaching
- `pronouns`: he. `allegiance`: the Golden Order, as a scholar of it. `home`: altus (where he is first met).
- What holds them: the wiki's page for the places, the silence, the rags and the mask [W]; the pose from general
  knowledge [GK], to be looked at in the owner's game (LIKELY).
