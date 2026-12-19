# Research note: Jerren's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.jerren` and on the wiki check of 2026-12-06
(`primer/wiki/C`). Ids are `lore-note:npcs.jerren.<section>`. First met at level 2: by the owner's ruling of
2026-12-06 the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [F ER04§2.2 s2] Of the red castle and herald of its festival; an old witch-hunter. Gruff, a veteran.
- [W s2] He can be visited before the festival. At the festival he tells what has become of the general and opens the
  fight. He was once a guest of the lake's royal house, before he took up the general's banner. "Castellan" is not a
  word of the wiki's and is in no field.
- [W s3] After the general's fall he sits in the castle; later he hunts the sorceress of the grassland's cellar to her
  true body and then to the academy's library, where one of the two must be fought for.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (19 words): An old swordsman among the Redmanes of Redmane Castle, gruff and plain-spoken, who
  receives those who come to it.
- `allegiance` (6 words): Radahn, the general of the Redmanes
- `tags`: race human; the Redmanes' faction tag
- What holds them: ER04 §2.2 for the castle, the manner and the veteran; wiki/C for the swordsman. That he heralds the
  festival is true only while it is held, so it is his stage's to say (WHY§982).

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- What has become of the general, as his soldier tells it at the festival: held from the first meeting, which the
  library's line (the news of the fall) is not.
- The festival, while it is on: what it is for and who has come. After the fall, his vigil.

### Held as fact

The rot country as his ground, the castle and its host; the lake country as one who has lived there; war, hosts and
battle arts as a veteran; beasts and gaols as a hunter; the academy's folk by a plain tie, as a hunter of their kind.

### Heard (rumour)

Dragonbarrow and the grassland as the rot country hears of them; those who hunt Tarnished; living jars.

### Leaves out

- The sorceress and what he holds against her (level 3): nothing of it before the stage at which he goes after her.
- The name of the one his general fought (level 3).

### Waits (for the stage track; in game, for alpha testing)

- Stages: before the festival; the festival; the vigil; the hunt. The festival's own flag is asked of the Engine
  session.
- His past at the lake's court as a line of his own, with the stage at which it is told (the troll smith tells it
  first).

### Test questions (C9 and the review)

Whom he hunts; who fought the general; what the festival is for (before it is held).

## The table (proposal 0009), as tried

```toml
[belongs]
been  = ["liurnia"]
kinds = ["soldier", "warrior", "hunter", "settled"]

[[belongs.tie]]
to = "lore.peoples.sorcerers.academy_folk"
```

Tried in a scratch layer on 2026-12-06, at caelid (home: caelid): 138 units. Two countries at first hand (`been` for
the lake) and a veteran's kinds make this the widest of the eight.

Later (2026-12-11, his own page read in order; `tracks.md` §29). The page does give him first as the castle's
castellan (its opening line), so the word is the wiki's after all. Before the festival the gate is shut and he sends
a comer off. At the festival he names whose rot it was, so that name is his stage's to say, not kept back.
