# B220: words that stand in every land

2027-01-01, Lore. Asked in the capital who guards "the gate", Ranni had the soldiers of Limgrave's Stormgate in her
prompt, and told that a storm was coming, she had Stormveil Castle and its warden: the first lands' places answer to
the bare word, as they were written first. B140 and B158 mended it where the land has such a thing of its own, and
where the thing is pointed at ("that gate"). It stayed wherever neither holds.

## What was found

50 everyday questions ("Who guards the gate?", "Is the bridge safe?", "There is a storm coming.") to 17 speakers, each
in a place of theirs: 850 turns. In 14 of the places, which are in a land that the game's state names, 96 of 700 turns
held a line of a land far off by such a word alone, and in 80 of them it was all that the question had found.

## What changed

- **`every_land`** in `knowledge/aliases.toml`: 47 words for what stands in every land, from "gate" and "bridge" to
  "robber" and "storm". Alone, such a word finds no place of another land. A place's name, a longer phrase ("gate
  town"), any other word of the line, and a place that the talk had gone to before find it as they did.

- **Not so** in the regions of `every_land_but` (the Hold, which has no such thing of its own, and Stormhill, which is
  the north of Limgrave), where the land isn't known, and where the line goes back to what the speaker told of ("the
  gate you spoke of").

- **"Castle" isn't in the list.** With it, "Have you heard any news of the castle?" in Liurnia no longer found
  Stormveil, and it is Stormveil that they mean there. In Caelid and Altus "into the castle" is now the castle of that
  land.

- **"Storm castle"** is a search phrase of Stormveil's own.

## Measured

- The 700 turns: 21 hold a line of a land far off, from 96. They are "How do I get into the castle?" and "Who lives in
  the castle?" (13), "What is underground?" (7), and "How do I open the gate?" once, which finds the line on the
  academy's key for Kalé. 339 found nothing by their own words, from 266. That is meant: a speaker who holds nothing
  on the gate in front of them says so, or speaks of what stands around, which the prompt tells them anyway.

- The usual 21,740 turns: 155 changed, in 86 questions. Most lost a gate, a lake or a wolf of Limgrave's. In
  the Weeping Peninsula, "knight" and "guard" now find the line on how hosts go to war, in place of the soldiers of
  Limgrave's roads.

## Beside it: the want names the thing

The sentence of O287 takes the thing that somebody wants from their own `seeks` (WHY 2149). Five of them called it by
another word than the rest of the prompt does: Boc's needle ("his sewing things"), Gostoc's hole in the wall ("the
side way in"), the medallion of Latenna and of Albus ("the token"), Patches' castanets ("his keepsake"). They name it
now. Held against the rule itself: a reply that names the thing is taken, and one that speaks of something else isn't.

## Checks

- With the Engine's head 851852be4 joined: 1,313 of 1,313 core tests and all 1,362 test talks, two of them new
  (`b220-gate-ranni`, `b220-woods-gowry`). B215 to B219 had passed 1,306 of 1,306 core tests before that, by
  themselves.

- The lint: 453 entries, 128 files of characters' own, no error over the 14 states of the fixtures and the 305 of the
  talks, and the 62 warnings there that were known. The encyclopedia's check and the one of the characters' rows: no
  fault.

- No golden file moves with B220. With B215 to B219 the book's and the unlock files did, and the pick's did not.
