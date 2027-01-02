# B254: two words near each other

2027-01-02. Code and content on `feat/lore`: `[[both]]` in `knowledge/words.toml`, read by `knowledge.cpp`, used by
`unit_select.cpp`. It stands there because `aliases.toml` is nearly as large as a content file may be.

## Why

A search word is a phrase, and a phrase stands or falls by its order. "Is gold holy?" was found, "Is gold sacred?" and
"Why does everyone here worship gold?" were not. With the phrases of B253, picked from three batches, a fresh batch of
168 went from 14 right to 46 only.

## The rule

- A `[[both]]` has two lists, `says` and `with`, and a topic. Where one phrase of each stands in the Tarnished's line,
  at most six words apart and in any order, the line speaks of the topic.
- `unless` holds what means something else: "golden order", "giant crab", "mad at".
- Only the Tarnished's own lines are read so, never the speaker's last reply.
- Fifteen rows. First six: attacked by everybody, everybody mad, the time before the war, the last giant, gold, the
  Ring's mending. Then nine on eight matters more: empty houses and where everybody is, children, dangers, leaving the
  land, dying and coming back, growing stronger, healing, a place to sleep.

## Measured: the first six

A second writer, who knew the six matters and nothing of the search words, wrote 84 questions on them, 14 each, and 40
lines that use the same everyday words for something else. Each was put to four speakers. The rows stood before the
questions were read.

| Matter | of | Before | With B253's phrases | With the rule |
|---|---|---|---|---|
| attacked by everybody | 56 | 7 | 15 | 19 |
| everybody mad | 56 | 10 | 10 | 24 |
| the time before the war | 56 | 4 | 16 | 16 |
| the last giant | 56 | 37 | 37 | 44 |
| gold | 56 | 0 | 12 | 28 |
| the Ring's mending | 56 | 0 | 20 | 36 |
| **all six** | 336 | 58 | 110 | 167 |
| lines on something else that found one of the six | 160 | 0 | 0 | 0 |

- After that the rows were widened by what this batch had shown: 226 of 336, and still 0 of 160. That number is no fair
  measure, for the words were picked with the batch in sight.
- On the 13,450 test questions the rule changes two wordings more than B253's phrases do, 21 questions: "Are there any
  giants left?" finds its line more surely, and "Why does everyone attack me?" gains the line that answers it.
- Phrases that a row now covers were taken out of the aliases again.
- What still finds nothing tells a story and names the matter nowhere: "I said hello and he stabbed me." No list of
  words will find those.

## Measured: eight matters more

Another writer, again with the matters alone, wrote 96 questions, 12 each, and 40 lines on something else. Each was put
to four speakers. All eight matters had lines with ten or twelve search words each. The rows stood before the questions
were read.

| Matter | of | Before | With the rule | Widened afterwards |
|---|---|---|---|---|
| empty houses | 48 | 16 | 24 | 48 |
| children | 48 | 8 | 28 | 40 |
| dangers | 48 | 12 | 16 | 48 |
| leaving the land | 48 | 11 | 20 | 44 |
| dying and coming back | 48 | 24 | 28 | 44 |
| growing stronger | 48 | 12 | 36 | 44 |
| healing | 48 | 12 | 15 | 27 |
| a place to sleep | 48 | 31 | 36 | 48 |
| **all eight** | 384 | 126 | 203 | 343 |
| lines on something else that found one of the eight | 160 | 0 | 0 | 0 |

The last column is no fair measure, for the rows were widened with the batch in sight. Healing stays low in part because
some speakers find the perfumers' healers instead, and who asks for a cure of the rot finds the lines on the rot. Both
are right answers that the count doesn't take.

## What else changes

- The nine rows change 8 wordings of the 13,450 test questions, 112 questions. Each gains the line it asks for. Only
  "What is the most dangerous thing around here?" loses others for it.
- Of the 1,667 questions on people and their deeds (B251) none change, and none of Support's 107.

## What may come next

A row per matter that strangers ask after, each with a batch written by somebody else before its words are picked.
