# B224: a player's own words

2027-01-01, Lore. Players speak of bosses, levels, loot, mana and fast travel. The library has a line for most of these
things and calls them by the land's own names, so the player's word found nothing and the character had to guess.

## What was found

90 questions in such words, put to 14 characters each: 60 found nothing with anybody.

## What changed

- **The player's words lead to the lines that were there already**, as rows of `knowledge/aliases.toml` or as search
  words of the line: "level up" to what finger maidens do, "mana" and "HP" to the flasks, "fast travel" to passing
  between graces, "loot" to the cellars under the ruins, "backstab" to passing unseen, and so on.

- **Two new entries:**

  | Entry | Level | Who knows it | Text |
  |---|---|---|---|
  | `customs.war.too_strong` | 0 | everybody | A foe who is too strong today need not be fought today: many go another way first, and come back stronger and with a better blade. |
  | `things.wayside.false_walls` | 0 | Tarnished and robbers; travellers as a rumour | In old tombs and halls a wall is sometimes only the likeness of one. Strike it once and it is gone, and the way behind it lies open. |

- **Mended on the way:** "What are ashes of war?" found the spirit ashes, since these had the bare word "ashes"; it
  finds the arts of battle now, with those who know of them. "How do I summon my horse?" finds the steed.
  "How many regions are there?" finds the lie of the land and not the traders' routes.

- **A question that points back:** 80 bare ones ("Is it far?", "Why did she do it?") and 84 ordinary sayings ("I can't
  sleep.") were put to the same 14. Three of the first brought a line of their own by mistake. "Is there another way?"
  found the path under Stormveil's cliffs; it needs "another way past", "round" or "north" now.

- **A row of the table holds up to 24 phrases, not 8.** The table of 255 rows was all but full, and the same topic
  stood in up to seven rows. Rows of one topic without a note of their own are joined, and a new word goes into a row
  that exists: 253 rows became 248 with the 17 new topics, and no phrase was changed or lost (the script compares
  them).

- **Left without a line on purpose:** words of the machine ("Are you an NPC?", "Is there an easy mode?"); "Do you have
  a quest for me?" and "Will you fight with me?", which each person answers from what their card says they want; and
  what a thing in the player's hand does, which no line can know.

## Measured

| | Questions | Found nothing with anybody | Now |
|---|---|---|---|
| The ones the words were chosen from | 90 | 60 | 12 |
| 60 fresh ones, with the words of the first 90 alone | 60 | 37 | 33, and 18 with words added for them |
| 50 fresh ones, with the words of both lists | 50 | 20 | 9, and 4 with words added for them |

- **The first figure of the last row is the honest one.** Unlike turns of phrase (B222), a player's words are few and
  come again, so a table of them helps with questions it has not seen.

- The usual 21,740 turns: 28 changed, in three questions, none for the worse ("Is Alexander still stuck in the
  ground?" no longer brings the sword mounds). The first try changed 122 in 36: "teleport" and "potion" by themselves
  came into talk of other things, and common folk who knew of the arts of battle told of them to whoever asked for
  Bernahl.

## Checks

- Two test talks: `b224-own-words-kale` and `b224-own-words-rogier`. Together with B223 and B225: 1,315 of 1,315 core
  tests, all 1,375 test talks, and the lint without an error over the 14 states of the fixtures and the 305 of the
  talks, with the 62 warnings there that were known.

- The book has 401 records and 728 links without a fault. The golden lists of the pick stay as they were; the book's
  and the speakers' move by the two new entries.
