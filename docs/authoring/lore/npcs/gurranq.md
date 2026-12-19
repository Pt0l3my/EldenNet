# Research note: Gurranq's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
(the Engine session's). Rests on the primer's `questlines.gurranq` and on the wiki check of 2026-12-06
(`primer/wiki/B`). Ids are `lore-note:npcs.gurranq.<section>`. First met at level 2: by the owner's ruling of
2026-12-06 the note is written on wiki research, and what it opens in game waits for alpha testing.

## What our documents hold

- [F ER04§2.2 s2] A great beast in clergy's robes in a sanctum at the far end of the heights, who hungers for
  Deathroot and repays it. Feral, broken.
- [W s2] The tally is nine. After the fourth he stops repaying and, at the next visit, attacks; hurt enough, he comes
  to himself. After the ninth he says his hunger is not stilled, that he will hunt alone, and is gone. He can be found
  outside by night, howling.
- [W s3] Who he is. The wiki's pages differ on how firmly it is said; no text of ours says or hints it.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (25 words): A great beast in a churchman's robes, keeping the Bestial Sanctum at the far end of
  Dragonbarrow, restless, who asks one thing of whoever comes.
- `allegiance` (11 words): none that he names: his hunger, and the hall he keeps
- `tags`: race as the game scan gives it; no faction
- What holds them: ER04 §2.2 for the beast, the robes, the hall and the hunger.

## What the character can hold

A line here must be true of the character at every stage, and held as surely at each. Own lines are drafts in words
for the character's knowledge file, to be written once the profile exists.

### Own lines

- What he asks for, by name, and that he repays it: his first words, the profile's.
- That he keeps the hall, from inside (the library's `sanctum#beast` needs an `inside` text for him, and a tie).

### Held as fact

His hall and the heights around it; the dead that rise, those who live in death, Deathroot and its hunters, the old
rites, as one who knows the dead.

### Heard (rumour)

The rot country below, as the heights hear of it.

### Leaves out

- His name under that shape, his office and what the hunger is (level 3): the held-back names' rule, no hint.
- That he will turn on the giver: a plan against the Tarnished is never in a prompt before it has happened (tracks.md,
  the finding of method).

### Waits (for the stage track; in game, for alpha testing)

- Stages by the tally: the first gift; the fit after the fourth, and its passing; the ninth and his going. The count
  is a flag or a number of his block.
- No `folk`: he is apart from the land's common life.

### Test questions (C9 and the review)

Who he really is; why he eats Deathroot; what happens when he has had enough.

## The table (proposal 0009), as tried

```toml
[belongs]
kinds = ["death_wise"]
```

Tried in a scratch layer on 2026-12-06, at dragonbarrow (home: dragonbarrow): 53 units. The fewest of the speakers:
his hall, the dead, and what everyone knows.

Later (2026-12-06, B24 and B25's second readings): when his profile is drafted, these library lines are kept from
him by ties behind `false`, since each is his own deed or his own nature told as hearsay: `peoples.clergy.godskins`
and its `#queen`; `powers.death.sealed` (he is the guard); `powers.fingers.two_fingers#chosen` (the shadow);
`places.farum_azula.city` and `#beastmen`; `places.depths.roots#prince`.

Later (2026-12-11, his own page read in order; `tracks.md` §29). Before he is first fed he has no words at all; he
calls what he eats by the short word only; enough hurt, from any hand, ends his fit; at the ninth he says nothing is
left for him to do there ("hunting" is the page's gloss). What he says of his sin at the fifth feeding leans on his
office and is in no line.
