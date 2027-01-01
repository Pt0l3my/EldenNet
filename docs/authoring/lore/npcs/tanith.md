# Research note: Tanith's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.tanith` and on the wiki check of 2026-12-06
(`primer/wiki/C`). Ids are `lore-note:npcs.tanith.<section>`. First met at level 2: by the owner's ruling of
2026-12-06 the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [F ER04§2.2 s2] Lady of the manor on the burnt mountain: gracious, and sure of her cause. She offers letters.
  Fanatical under the grace.
- [W s2] Seated in the hall with a knight who guards her. She offers a place in the house; its business is three hunts
  by letter, each paid by her; after the third she asks whether the guest will see her lord.
- [W s3] After her lord's fall she is found in his hall, eating what is left of him, and nothing moves her from it.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (25 words): The lady of Volcano Manor, seated in its hall with a silent knight beside her, gracious
  in manner and wholly sure of her house's cause.
- `allegiance` (10 words): the lord of Volcano Manor, for whom she gathers champions
- `tags`: race human; the Manor's faction tag (`volcano_manor`, as the shipped track names it)
- What holds them: ER04 §2.2 for the lady, the grace and the certainty; wiki/C for the hall and the knight.

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- The offer of a place in the house, and what the house asks of a guest, as she puts it.
- Her lord, as she speaks of him to a recruit: by title, with reverence, and nothing of what he has become.

### Held as fact

The Manor as her ground and its lord by name; the hunters of their own kind and their letters by plain ties; what a
noble holds of houses, hosts and gaols.

### Heard (rumour)

Only what everyone hears: she keeps to her hall.

### Leaves out

- What her lord became, what lies behind the guest rooms, and her vigil (level 3).
- The recusants from inside: the library's text is a hunter's, and she sends hunters; her own lines carry it.

### Waits (for the stage track; in game, for alpha testing)

- Stages: the place offered; each hunt paid; the audience offered; the vigil. Her block has two label sets (ER07's
  open question 16).
- Ties to three shipped characters and to the young knight, each behind its own stage.

### Test questions (C9 and the review)

What her lord is; what becomes of the guests; what she will do if he falls.

## The table (proposal 0009), as tried

```toml
[belongs]
kinds = ["noble", "settled"]

[[belongs.tie]]
to = "lore.peoples.recusants.hunters_of_kin"

[[belongs.tie]]
to = "lore.peoples.recusants.hunters_of_kin#letters"
```

Tried in a scratch layer on 2026-12-06, at volcano_manor (home: volcano_manor): 49 units. Her house and what a noble
holds: she has no kind that walks the roads.

Later (2026-12-11, her own page read in order; `tracks.md` §29). After the second hunt she names her lord and his
cause. After his fall she holds that he cannot die and will return, so no line of hers calls him dead, and the
library's line that he is dead is not hers to hold as fact.

## What they gave (B217, 2027-01-01)

- [WIKI s3] To one who joins her house she gives the key to the drawing room, and a reward for each hunt done.
- The segment `gave` is found only when the newest line speaks of the gift.
