# B143: the bar for a description

Lore, 2026-12-26. Built the same day under the Engine's leave (K1029).

## The question

B57 lets a question that names nothing find a line by the words they share. The words must come to 0.6. B142 showed that
its new part needed a higher bar, because it brought too many wrong people. Does the old part need one too?

B57 was measured on whether the right line came, and on small talk. Nobody had counted how often only a wrong one came.

## Measured

**On the questions of B142** (people and creatures described, ten people asked, five lands):

| Bar for the text's words | Right line there, of 5,574 turns | Only a wrong one by description |
|---|---|---|
| 0.6, as now | 2,233 | 542 |
| 0.7 | 2,185 | 397 |
| 0.8 | 2,175 | 317 |
| 0.6, and 0.8 for named people alone | 2,227 | 474 |

**On the four sets B57 was built with** (184 questions on things, beasts, peoples and customs):

| Bar | Right | Of these by description alone | Wrong lines brought |
|---|---|---|---|
| 0.6, as now | 141 | 13 | 33 |
| 0.7 | 137 | 9 | 20 |
| 0.8 | 136 | 8 | 12 |
| 0.9 | 134 | 6 | 5 |
| 1.0 | 132 | 4 | 2 |

These figures were taken before any search word was added.

**Whose right lines go at 0.8.** On the two sets written blind, 11 questions of 377 lose the right line for some of the
people asked. Among them are the thing of stone that walks with bells, the crow with embers, the winged thing of stone
and the smith with the mask. They were left as they are: words fitted to a known question do nothing for the next one,
and these two sets are the only blind ones there are.

**In the other talk** (1,473 test questions, two people in each of three lands): 411 of 8,838 turns change, and 95
questions lose a line. I read the 92 that still do with the first five search words. Nearly all lost what had no
business there: tailoring for "May I sit with you a while?", Radahn for "Who keeps this village safe?", the academy's
stone crowns for "Why do you wear a mask?". I looked up what is left in the 19 that seemed to lose something of use.
Most still have their answer by a search word. Four did not: who sent the knives that night, whom the lake's queen wed,
the key shaped like a sword, and "Can you mend a sword?".

## What is built

- **The bar:** `kDescribedSum` is 0.8 (knowledge.hpp). The looks keep their 1.0.
- **The test:** B57's case in test_pick.cpp keeps its form, and its counts follow the bar. Two words that six lines hold
  come to 0.816 and are enough; that seven hold, to 0.756, and are not.
- **Search words** on eight lines and one synonym, for what the bar would have cost in the sets B57 was built with and
  in the test questions: the statue that points, stones that glow, glowing insects, small people, knights who throw
  lightning, the knives that night, the lake queen's wedding, the sword-shaped key, the mending of a sword. The first
  five bring those four sets back to 141 of 184. That shows only that known questions are mended.

## What it means for the packs that are out

V70's prompts were built at the old bar. At the new one 12 of its 50 turns change: two lose the right line (thops 2 and
4), nine lose a line on something else, and one loses a line on a siege that has to do with the matter. Its reading
plan stands, since both of its arms were built alike.

## What V70 adds (2026-12-26)

A stray line does harm on both models. V70's arm without the looks has 33 turns that lack the right line. There A gave a
wrong or doubtful answer in 29 of 66 replies, and B a wrong one in 18. Some of those lines came by a search word, which
this bar doesn't touch. In three of the fifty turns a line that misled a model came by the old bar and is gone at 0.8:
the Tree Sentinel for D (kale 5), the lordless knights for the wandering nobles (thops 9), and the fighters of the Land
of Reeds for the lord of blood's nobles (corhyn 3).

The price shows there too. Two turns lose the right line, on the crawling albinaurics (thops 2) and on the tall people
of stone (thops 4). Both lines get a few more looks in the next change of the library.
