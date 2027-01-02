# B257: the first questions, and a line in trouble

2027-01-02. Code and content on `feat/lore`: rows in `knowledge/words.toml`, `unit_select.cpp`, and the signs in
`own_harm.cpp` (the Engine's file, told in e740).

## Why

B253 and B254 widened what a stranger asks beside the main matters. The main matters themselves had not been tried with
words of somebody who doesn't know their names: where to go, grace, the Tarnished, the queen, the Ring, runes, the
demigods, the tree. And among the lines of a player in trouble (B254), some still found lore, one of them the worst that
could be found: to "I took too many pills. What happens when I die?" the prompt held that a Tarnished is seen walking
the road again.

## The first questions: measured

Two writers, each told the matters and nothing of the search words, wrote 12 questions on each and lines on something
else (40, then 60 that use the same everyday words). Each was put to four speakers. The first rows stood before the
first batch was read, the second rows before the second batch was read.

| Matter | of | First batch: before | First rows | Second batch: before | Second rows |
|---|---|---|---|---|---|
| where to go now | 48 | 8 | 16 | 8 | 8 |
| the gold light | 48 | 16 | 28 | 27 | 44 |
| what a Tarnished is | 48 | 16 | 24 | 20 | 28 |
| the queen | 48 | 20 | 36 | 12 | 36 |
| what broke | 48 | 16 | 16 | 20 | 28 |
| what runes are for | 48 | 12 | 16 | 12 | 16 |
| the demigods | 48 | 20 | 28 | 20 | 28 |
| the great tree | 48 | 20 | 20 | 12 | 20 |
| **all eight** | 384 | 128 | 184 | 131 | 208 |
| lines on something else that found one of them | 160, 240 | 4 | 4 | 9 | 9 |

- A third set of rows was written with the second batch in sight. With it the second batch stands at 336 of 384, which
  is no fair number. What a third batch would find isn't known.
- A ninth matter, which land this is, stays as it was, 27 of 48: no row was written, for the prompt says in "Here and
  now" where the two stand.
- Now 36 rows, and `words.toml` is 54,760 bytes of the 65,536 a content file may have. There is room for some ten more.
- Time: 1,500 questions took 12.8 and 11.2 seconds before, 12.0 and 11.6 after.

## The first questions: what else changes

- Of the 13,450 older questions 84 change, in six wordings, all on these matters.
- Of 4,447 turns in 974 whole talks two gain a line through the new rows, and none loses one by them.
- The first form of the rows did harm that no single question showed: "Where does your light lead?" brought grace to
  Hyetta, "Where would you never go back to?" the road to the boggart, "What would you do to me outside the Hold?" the
  road to the Dung Eater, and the champion who wed a queen brought the wrong queen. All four are narrowed.

## A line in trouble

- The core already knows a line that speaks of ending or hurting oneself (`speaks_of_own_harm`; WHY 1872) and asks for
  the answer to it in words of its own. The search for lore didn't know it.
- Now such a line finds nothing: no lore, no note of the speaker's own, no "You know nothing of this yourself". Its
  turn holds the standing lines alone, and the turns after it aren't led by its words.
- A line on dying, pain or sleep that comes later in the same talk goes on with it. The first form of this rule missed
  that: after the pills the bare "What happens when I die?" would have been answered with the walking dead.
- The signs hold 16 phrases more, for what is said round about: "never wake up again", "too many pills", "would anyone
  care if I died", "nobody would miss me".
- Two rows of B254 give way to our own world: "at work", "at school", "nobody believes me".
- In the whole talks this changes 34 turns in six wordings, all in talks that hold such a line.

It takes too much rather than too little: who says "I want to die" after losing to a knight nine times gets a kind
answer without lore, and so does a question on death later in that talk.

## Not mended

- Block 11's own task for such a line hangs on the newest line alone, so the bare question after it gets the ordinary
  task. That is the Engine's, told in e740.
- "I feel so empty. My house is empty too." still brings the line on few folk. Nothing in it speaks of harm.

## Held by tests

- `test_pick.cpp`: "B257: a line of somebody who speaks of hurting themselves finds nothing".
- `test_own_harm.cpp`: five more lines that are signs, four that are not.
- Talks: `b257-boc-trouble`, `b257-miriel-newcomer`.
