# Review sheet: the two we missed (P38)

Written on 2026-12-22 by Lore, for the Engine session's second reading (O226). Two profiles:
`arghanthy.toml` and `greyoll.toml`, in `content/eldenring/characters/`.

**How Arghanthy was found.** Three of the census's name numbers had nobody behind them. Quarry's answer for one of them,
138300, holds the word "flame", and four placements of it stand around one of 138200. The wiki has their chief: a
named foe with no bar, in the guardians' fort on the Mountaintops. She stands in none of the lists the roster was
made from. LIKELY, until Quarry's next run answers for her name.

**How Greyoll was found.** After that the wiki's whole list of foes and people was read against the roster by script.
She is the only other one missing: a dragon without a bar, so in no list of bosses. She is silent, with the seen fields
alone, like the other dragons.

**What to look at in Arghanthy's.**

| Field | Rests on | The question for the reader |
|---|---|---|
| `summary`, `appearance`, `role` | what is seen, from the wiki's page, in our words | does any of it tell more than the eye does? "Commands" is seen from how the others stand around her |
| `identity`, `personality`, `voice` | ours: an old head of the watch, to whom an intruder is a clumsy recruit | is she far enough from Moongrum, the other guard, and from Juno Hoslow, who fights in the same region? |
| the 18 seeds and 3 deflections | ours, checked by script against every other line for four words in a row | does one sound like the game, or like another's? |
| what is left out | the flame's use (level 3), her people's worship of it, the thief | does a line hint at one of them? |

**In Greyoll's:** her size, her age, and that she never rises are seen; that the others are her brood is left to the
library, which tells it as hearsay. "She" stands where the other dragons have "it": the library calls her a mother.

**Checked by Lore.** The lint refused nine things in Arghanthy's first draft (time, weather, an earlier meeting, one
name, the size of the block); all are reworded, and both files pass with no error and no warning.
