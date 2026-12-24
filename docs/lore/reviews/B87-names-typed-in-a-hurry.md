# B87: names typed in a hurry

Drafted by Lore, 2026-12-24, on `feat/lore` (e518; the Engine's six conditions, K717). For the Engine to read: the code,
since it is on the way to a reply's first word, and the lists.

## What was wrong

The pick compares whole words. Whoever types "who is malania" or "where is leyndel" named nothing it knows, and the
speaker answered with no line of the library on the subject. Fresh questions with every name spelled right had stood
at 35 of 40.

## The rule

In a line of the Tarnished's, for matching alone:

1. A word of four letters or more that is no name and no known word is read as the one name it comes nearest to:
   the same by sound (ck and k, y and i, ph and f, a letter doubled or not), else one letter added, lost, changed or
   swapped with the next; two where both words have eight letters or more. One vowel for another, and a swap, count a
   little less than another letter, so "sellea" is Sellia and not Sellen.
2. Short names ask for more: the first letter for five letters, and for four only a swap or one letter too many.
3. Two names equally near: nothing is read.
4. Two known words that together are a name are read as it: "erd tree", "storm veil", "round table".
5. Where half or more of the line's other words are unknown, it is taken for another language and nothing is read.

Known words are those the library writes small, every search word, every title, and the everyday words of `ordinary`.

## Where it stands

- `knowledge/aliases.toml`: `names` (194 names and game words) and `ordinary` (171 everyday words that lie near one, and
  the words a talk is full of). New aliases for slips that lie nearer to another name, or to none: "melania" is one
  letter from Melina, and is meant for Malenia.
- `src/en-core/src/knowledge/spelling.cpp`, pure, and its use in `unit_select.cpp` for the Tarnished's lines alone.
- `tools/encyclopedia/check.py` finds a listed name that nothing is searched by, and a title's name that is in neither
  list, so a new record asks for its names.
- `eldennet-engine explain --knowledge content/eldenring --line "who is malania"` shows what is read, and how long the
  longest line took.

## The Engine's six conditions

| Condition | How it is met |
|---|---|
| The pick alone reads the corrected word | It is made inside the pick and the look-up; no text leaves them changed |
| Never the Tarnished's own name, or one in hearing | `TurnTalk::leave`: the game's name for the player, the speaker's, those near |
| Another language | Rule 5; 80 lines in German, French, Spanish and Polish gain no name |
| What a character may know is decided after | Six pairs, misspelled and right, choose the same lines at two states (test) |
| Said where the reasons are shown | `explain --line`; `TurnAsked::read` holds it for the payload's row, which is the Engine's page |
| Time | 96 microseconds for a line of 408 characters with twelve names wrong (Release build) |

The 80 foreign lines gain no name without rule 5 either, so they don't show that it is needed; the unit test does, on
invented words.

## Figures

An answer counts when the line that answers reaches one of seven speakers in mid-game.

| Questions | Before | First asked | Now | Spelled right |
|---|---|---|---|---|
| 64 as a hurried player types them (the rule was built on these) | 20 | 62 | 63 | - |
| 40 fresh ones, before the lists were finished | 7 | 35 | 37 | - |
| 40 fresh ones, asked last, many with two or three slips | 13 | 30 | 32 | 38 |

"First asked" is the true figure of the two fresh sets; "now" counts the few aliases written after their misses.

No name is read in 110 everyday sentences, nor in 1,326 questions spelled right.

## What stays unread, by choice

Matching by sound with one letter off as well would have found two more of the 144, and would have read "seven" as
Sellen, "layer" as a name and "grail" as another. Left out.

The names of a content plugin are matched as written: only names in `aliases.toml` are read for a slip.

## In the same commit

Quarry's note 57: the line on Nepheli's going on (`figures.as_found.nepheli`) asks `!passed('nepheli.lord')` where
it asked `!flag(...)`, since the game takes the flag back at the next stage, and the line could have come back beside
the one that has Nepheli on the castle's seat.
