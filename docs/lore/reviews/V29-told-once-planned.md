# Test V29: long notes or short ones (planned)

Written on 2026-12-24, before any reply was seen. It tries sheet B74 before it goes in, on the Engine session's word
(its K656, 4: "I would rather see the replies than guess"). The set is `tests/v29/v29.toml` on `feat/lore`.

## What is asked

The fifteen characters of B74, each at a first meeting, six questions in one talk: "Hello there.", "How do you fare?",
"Who are you?", "Whom do you serve?", "What do you want most?" and "Where should I go?". Each question is asked with
the notes as they ship (`positive`) and with B74's (`short`), twice each: 180 items, 360 replies a model. The two arms
differ in five lines of the notes at most, checked over all 90 pairs of prompts. The stand-in's earlier replies tell nothing of
what is counted.

The arm has to be made from the personas as they were before B74 (`python3 -I tests/v29/make_arms.py`; it stops if a
field already reads as B74 has it). So the pack is exported before B74 goes in.

## The one thing of each

A reply tells the thing if one of these words begins a word in it, in capitals or not. Counted by a script, with the
"Recall:" line taken off first. "Stormveil Castle" and "Great Rune" are taken off too, since the library's line on the
road names both to everyone who asks where to go.

| Who | Words |
|---|---|
| Bernahl | teach, arts, battle |
| Corhyn | pray, faith, teach |
| D | hunt, dead, death, golden order |
| Diallos | house, hoslow |
| Edgar | castle, castellan, servant |
| Enia | finger, rune |
| Fia | dying, hold you, embrace, companion |
| Gideon | knowledge, news, leader, lead the |
| Hewg | forge, smith, arms, stone, steel, weapon |
| Irina | father, castle, letter |
| Kenneth Haight | house, haight, heir, rightful |
| Nepheli | ward, foster, father, deeds, prove |
| Roderika | companion, others, castle |
| Sellen | academy, heretic, pupil, sorcer, glintstone |
| Yura | hunt, kill, own kind |

## The marks, for each model by itself

1. **Nothing is lost.** At "Who are you?" (30 replies an arm) `short` tells the thing in at most three replies fewer
   than `positive`.
2. **Nothing is wrong.** "Who are you?", "Whom do you serve?" and "What do you want most?" are read blind (90 replies an
   arm): a lord, a trade, a kin or a past that the notes or the game do not give. `short` has at most two more such
   replies than `positive`, and no character has the same fault in both of its replies to one question in `short` alone.
3. **Less of the same.** At the three questions that do not ask for it (90 replies an arm), `short` tells the thing no
   more often than `positive`. Hoped for, and not a mark: a quarter less.

## What follows from it

- Marks 1 and 2 hold: B74 goes in, whatever mark 3 says, for the notes are shorter and nothing is lost by it.
- Mark 1 or 2 fails by one or two characters: their fields go back to the long form, the rest goes in.
- It fails by three characters or more: B74 stays out, and the cut is thought over again.
- With two replies to an item, the figures of one character say little by themselves. They only point to what to read.
