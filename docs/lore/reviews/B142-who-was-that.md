# B142: "Who was that?"

Lore, 2026-12-26. People and creatures are found by how they look. One new field, one rule, one lint. Asked for in
e625 and e626, allowed with its conditions in K1023 and K1024.

## What was wrong

A player who has just met somebody doesn't know the name. He says what he saw: "Who's the skinny one-armed fellow
sneaking around the castle gate?" Our lines hold the name and what is known of the person, seldom how they look, so the
one asked had nothing to go by. B141 gave the creatures more search words, but a search word has to be the exact
phrase, and it brings its line into every talk that holds it.

## What is new

**A field, `looks`**: single words for what one sees or hears of the one a line tells of. 146 lines have it, 68 of named
people and 78 of creatures, peoples and the like. The words never stand in a prompt and are no search words. They count
only where a question describes and names nothing, which is the rule of B57 (`described` in aliases.toml).

The rules, each with its test:

1. **Nothing new is told.** Stage, knower and spoiler checks stand before it, as for every other text.
2. **Whoever the line names is the one asked about.** Once the newest line has found a person, nobody else comes by
   their looks. A place or a thing named leaves the question open ("the man in the white mask by the road").
3. **A look is no name and no search word.** KN20 refuses a name of aliases.toml, and warns where a look is the search
   word of another shipped entry. Our own library must have no such warning.
4. **Of two who fit the same words** the one of the land at hand goes first. Where the land isn't known, all stays.
5. **A turn full of what the talk named** gives up its last place, and only that one, to a line with three looks or
   more. With two looks none gives way.
6. **A stricter bar than B57's**: the words that fit must come to 1.0 (`kLooksSum`) and not to 0.6, where a word that
   n lines hold gives one by the root of n. The next section says why.

## Wrong people

My first counts asked only whether the right line came. Then I drew fifty changed turns by lot for a test pack and read
them. In 28 of the 50 only somebody or something else had come: the commander of a swamp for the hermit in it, one
young lady for another. The one asked could well name the wrong person then, where before they had nobody to name.

So I counted both, over ten people, five lands and all the questions of the two readers who had the names alone:

| Rule | Turns | Right line there | Newly right | Newly only a wrong one |
|---|---|---|---|---|
| Before | 4,107 | 1,419 | | |
| With looks, the bar at 0.6 | 4,107 | 1,850 | 432 | 309 |
| With looks, the bar at 1.0 | 4,107 | 1,729 | 310 | 46 |

(One line less than 1,419 + 432: a turn lost its right line at the bar of 0.6.) I chose the bar on the first reader's
questions and confirmed it on the second's. By set, at 1.0:

| Questions | Turns | Right before | Right after | Newly right | Newly only a wrong one |
|---|---|---|---|---|---|
| First reader, people | 728 | 161 | 209 | 48 | 5 |
| First reader, creatures | 726 | 335 | 445 | 110 | 13 |
| Second reader, both | 2,664 | 924 | 1,076 | 152 | 28 |
| Used while choosing the words | 1,456 | 355 | 503 | 148 | 46 |

"Right line there" is low in all of them because most of the ten can't tell of most of the people: a gatekeeper of
Stormveil knows nobody in Caelid.

**The other talk:** all 1,473 test questions, put to two people in each of three lands. 5 of 8,838 turns changed, and
none lost a line. At 0.6 it had been 54 turns.

**Time:** 3.99 ms a turn before and 4.05 after, best of three, in Limgrave.

## What to know of the words

- They come from what I know of the game and the pages read for earlier sheets. I didn't check each word against a page
  one by one. A wrong word would find somebody by mistake; no character can ever say it.
- What a person does in secret is left out (Seluvis has neither puppets nor a potion), and so is every name.
- The serpent men of the Volcano Manor have none (B141).
- The words were settled before I read the second reader's questions. Six people's words stood on entries that have no
  text of their own, where they did nothing. The loader said so, and I moved them to the first part. After that I took
  out one word ("cute"), whose stem is that of "cut": it had brought the jars to a player who hurts themselves.

## Tests

129 of 129 tests, 1,130 core cases three times over. Eight cases are new: seven of the pick and one of KN20. Lint: 278
entries, no error and no warning.

Changed beside my own files, all with the Engine's leave: units.hpp, knowledge.hpp, units_lint.hpp, units.cpp,
unit_select.cpp, units_lint.cpp and test_pick.cpp. Beyond that leave, a few lines each in test_units_lint.cpp,
test_recall.cpp and knowledge_cli_test.py, which count KN20's warnings beside KN18's. The invented library's one-word
searches ("fire", "road") meet our looks, and that is no fault of either.

The loader's messages on `near` (B140) held the word itself. They now give its place in the list, as the header asks.

## For the second reader

The rule in `describes` and the last place in `pick_turn`; and of the words those of Seluvis, Gowry, the Dung Eater and
Rya, whose looks come nearest to what they hide.

## Seen on the way

B57 itself brings only somebody else in many turns: 341 of the 4,107 before this sheet. A bar of 0.8 for it too would
cut that by more than half on the second reader's set (206 to 94) at the cost of 42 right ones of 1,076. That rule was
settled on other questions, so it gets a sheet of its own.
