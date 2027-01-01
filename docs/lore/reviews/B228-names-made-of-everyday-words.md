# B228: names made of everyday words

2027-01-01, Lore. "What is a Great Rune?" brought the lines on the runes one pays with, "the Lake of Rot" Caelid's
swamp, "Redmane Castle" the lord of Stormveil, and "the Elden Beast" the beasts of the Mistwood. The words inside such a
name found lines of their own. For the names of caves and tombs that was mended in B155, but only where the speaker can
tell of the place itself.

## How the names were found

Each of the book's titles of two words or more, and 65 names of the game that are no title, 324 in all, was put to 14
characters as "What do you know of the …?". Listed was each line found by a word inside the name that isn't the name's
own. Most are right as they are: who asks of the Academy's sorcerers may well hear of the Academy.

## What changed

- **`whole_names`** in `knowledge/aliases.toml`, 25 names ("great rune", "lake of rot", "three fingers", "twin maidens",
  "tree sentinel", "shaded castle"). Where one stands in the newest line, its words find nothing but lines that have the
  whole name for a search word, and the book's own record.

- **Whoever is asked.** Who has no line on the name is told that they know nothing of it. That is better than a near
  name's line, since the models take two near names for one thing (V100).

- **What stands beside the name counts as before:** "Is there rot by the Lake of Rot?" still asks of the rot.

- A search word that holds such a name within a longer one counts as the name. That is so for B155's places now as well.

## Measured

| | Turns | Changed | Questions |
|---|---|---|---|
| The names themselves | 4,536 | 343 | 27 |
| The usual ones | 21,740 | 133 | 14 |
| The newcomer's and the later game's | 7,588 | 223 | 20 |

Each of the 34 questions of the last two rows was read: all are mends. "How do I get to Castle Morne?" no longer finds
Stormveil, "What is a rune arc for?" no longer the price of things.

What is lost: "What is a furled finger?" finds nothing now. It found the Two Fingers, which was wrong, and no line of
ours says what it is.

## Checks

- The whole set of 140 tests in an optimised copy of the tree: 139 passed. The 140th (`en_tools_speed_package`) asks git
  for the head, which the copy hasn't; it passes in the real tree.

- Lint: no error over the 14 and the 305 states, 62 warnings of the known kind. Encyclopedia check: no fault.

- A core test of its own and the test talk `b228-whole-names`. `pick.txt` does not move.
