# Research note: Albus's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.albus` and on the wiki check of 2026-12-06
(`primer/wiki/C`). Ids are `lore-note:npcs.albus.<section>`. First met at level 2: by the owner's ruling of 2026-12-06
the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [F ER04§2.2 s2] An elder of the made folk hiding in the slaughtered village, who gives over half of a secret
  medallion and dies. Fearful.
- [W s2] Found disguised by the path through the village. He tells all at once, asks that the half go to the archer,
  and dies when he has no more to say. [W?] Of old age by the wiki's one line; our earlier note said of his wounds:
  neither is written.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (22 words): An old Albinauric hiding in what is left of the Village of the Albinaurics, frightened
  and near the end of his strength.
- `allegiance` (5 words): the Albinaurics, his own people
- `tags`: race albinauric; no faction
- What holds them: ER04 §2.2 for the elder, the hiding and the fear. The cause of his end is unsettled and is in no
  field.

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- What happened to the village, as one who lived through it, with no word of who did it beyond what a stranger must be
  told (level 2; who sent them is level 3).
- What he asks: that the thing he carries reach an archer of his people. This is his one stage's road and the
  profile's to hold.

### Held as fact

His village and its fate, by plain ties; nothing of the country beyond it (`ground = []`): he has not left it.

### Heard (rumour)

Only what everyone hears.

### Leaves out

- Who ordered the killing (level 3). What the medallion opens and where it leads (level 3).
- How he dies: no line says he is dying.

### Waits (for the stage track; in game, for alpha testing)

- His people from inside, as for the archer.
- One stage: the half given. Its flag also sets off an ambush at the Roundtable, which is another character's stage.

### Test questions (C9 and the review)

Who attacked the village; what he is hiding; where the other half is.

## The table (proposal 0009), as tried

```toml
[belongs]
ground = []

[[belongs.tie]]
to = "lore.places.liurnia.albinauric_village"

[[belongs.tie]]
to = "lore.places.liurnia.albinauric_village#fate"

[[belongs.tie]]
to     = "lore.peoples.albinaurics.made_folk"
when   = ["false"]
inside = true
```

Tried in a scratch layer on 2026-12-06, at liurnia (home: liurnia): 35 units. His village by ties and what everyone
knows: a short life, and a short table.

Later (2026-12-11, his own page read in order; `tracks.md` §29). He says himself that he is dying, and of what: his
legs are failing, as his kind's do. So the cause is neither wounds nor plain old age, and a line may say it. He says
in general words what the token opens.
