# B254: two words near each other

2027-01-02. Code and content on `feat/lore`: `[[both]]` in `aliases.toml`, read by `knowledge.cpp`, used by
`unit_select.cpp`.

## Why

A search word is a phrase, and a phrase stands or falls by its order. "Is gold holy?" was found, "Is gold sacred?" and
"Why does everyone here worship gold?" were not. With the phrases of B253, picked from three batches, a fresh batch of
168 went from 14 right to 46 only.

## The rule

- A `[[both]]` has two lists, `says` and `with`, and a topic. Where one phrase of each stands in the Tarnished's line,
  at most six words apart and in any order, the line speaks of the topic.
- `unless` holds what means something else: "golden order", "giant crab", "mad at".
- Only the Tarnished's own lines are read so, never the speaker's last reply.
- Six rows: attacked by everybody, everybody mad, the time before the war, the last giant, gold, the Ring's mending.

## Measured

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

## Where it can be used next

Long lists of phrases that all turn round two words: children, empty houses, dangers on the road, leaving the land. Each
wants its own count first.
