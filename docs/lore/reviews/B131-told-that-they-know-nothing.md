# B131: told that they know nothing of their own

Lore, 2026-12-26. When a question names somebody on whom the speaker holds no line, the prompt says "You know nothing
of this yourself: X." So it was said to Irina of Edgar, her father, to Gowry of Millicent and to Blaidd of Kalé, whom
their own profiles name a few lines higher. A sweep at the first stage asked 35 people about the names in their own
files, 81 questions, and met the sentence some two dozen times.

## What they are

| Pairs | What was done |
|---|---|
| Three contradict the person's own profile: Irina and Edgar, Gowry and Millicent, Blaidd and Kalé | mended in the engine |
| Eleven are names kept back until later in the game | a wording is tried first (V63) |
| The rest are right as they are, rare, or can't be met in play | left alone |

**The cause:** the sentence was held back only where the stage's `road` or a line of the library names X. The ties of
the profile (`private.ties`), which stand in every prompt, were not looked at. Now they are (`unit_select.cpp`,
`knowledge.cpp`, `knowledge.hpp`; claimed in e610, agreed in K993). The new test holds the three as shipped, beside an
invented question that must still bring the sentence.

## The rest of the profile (K993.2)

Can a name that stands elsewhere in a person's block 3, or in a stage, meet the same sentence? A script took every title
of the encyclopedia out of those fields: 204 names over 140 stages. A small program then asked "What do you know of X?"
for each.

- In the 288 test states, 88 of the 140 stages are reached: 11,337 questions, and the sentence came in none.
- With every stage set by hand in the 14 fixture states, four pairs met it, because there the flags don't fit the
  stage: Albus and Latenna, Kenneth and Nepheli, Alexander and Bernahl with Crumbling Farum Azula. In states that fit,
  the first three are answered, and Bernahl doesn't speak there.
- A control (Kalé asked of Edgar and Millicent) brought the sentence both times, so the program can see it.

So the ties were the only gap. The check covers names that are titles of the encyclopedia, in one wording.

## The academy

"Who rules the academy?" reached nobody's line on its queen. `carian.rennala#queen` has seven more topics.
