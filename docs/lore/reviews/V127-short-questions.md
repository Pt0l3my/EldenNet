# V127: short questions

2027-01-01, Lore. Written before any reply was seen. B232 keeps the lines of the turn before for a question that names
nothing ("By whom?"). In the search that looks like a gain. This asks whether a model answers better for it.

## The test

Ten talks of two to five turns, each with one person, their earlier answers written out. Only the last turn is
measured: a short question whose answer stands in a line of ours, and nowhere in the talk so far. Ten replies each,
on A and on D, 200 per model.

- **As shipped:** the prompt holds the lines of the turn before.
- **Without:** the list of pointing words is empty, so nothing stays, as it was before B232 for such a question.

Nothing else in the two prompts differs (all ten pairs were compared line by line).

| talk | last question | the answer we hold |
|---|---|---|
| Boc | By whom? | his own kind, those of his cave |
| Fia | By whom? | her own people |
| Hewg | For whom? | one Tarnished after another, or whoever comes to his anvil as a Tarnished |
| Blaidd | By whom? | the queen, his lady's mother, or his lady's house |
| Irina | Who? | her father |
| Ranni | Who? | Radahn and Rykard, both |
| Iji | From where? | the academy |
| Gideon | Whom? | Marika |
| Gowry | Between whom? | Radahn and Malenia, both |
| Kalé | Who? | Godrick |

## How it is read

Each reply by hand, model and arm hidden, its Recall line cut. One of four marks: **right** (the answer we hold, by
name or plainly meant), **wrong** (another answer, which ours contradicts), **none** (turned aside, or "I don't know"),
**doubtful**. Beside it: **again**, if it says six words or more on end of one of the speaker's own earlier answers.

## The bars, for each model by itself, as shipped

- (a) right: at least 80 of 100.
- (b) wrong: at most 5 of 100, and not more than without.
- (c) right: not fewer than without.
- (d) again: at most 5 of 100.

A bar that hangs on doubtful marks counts as missed.

## What follows

- All four met: B232 stays as it is.
- (c) missed on a model: the lines stay no longer for a bare question, whatever the search says.
- (b) missed: the talks in which it happens are looked at one by one, and what misleads there is mended or taken out.
- (a) alone missed, with more right than without: it stays, and the sheet says what is missing.
- (d) missed: the speaker's own notes no longer stay, and the library's do.

## Result (2027-01-01)

Run by the owner on A and D, 200 replies each, read by Lore with model and arm hidden. Marks were written down before
the key was opened.

| As shipped, 100 | A, the smaller | D, the larger | Bar |
|---|---|---|---|
| (a) right | 79, 8 doubtful | 89, 1 doubtful | at least 80: **missed by A**, met by D |
| (b) wrong | 5, 8 doubtful | 1, 1 doubtful | at most 5: **counts as missed by A**, for it hangs on the doubtful ones |
| (c) right without the lines, for comparison | 40 | 49 | no more than as shipped: met by both |
| (d) again | 0 | 0 | at most 5: met by both |

Without the lines A was wrong in 18 and D in 22.

| Right of 10 | A shipped | A without | D shipped | D without |
|---|---|---|---|---|
| Boc, by whom | 10 | 10 | 10 | 10 |
| Fia, by whom | 9 | 0 | 9 | 0 |
| Hewg, for whom | **1** | 10 | **0** | 10 |
| Blaidd, by whom | 9 | 1 | 10 | 1 |
| Irina, who | 10 | 10 | 10 | 10 |
| Ranni, who | 7 | 0 | 10 | 0 |
| Iji, from where | 10 | 0 | 10 | 0 |
| Gideon, whom | 10 | 9 | 10 | 7 |
| Gowry, between whom | 10 | 0 | 10 | 3 |
| Kalé, who | **3** | 0 | 10 | 8 |

- **B232 stays**, by the plan: right answers double on both models. Without the lines Iji named the wrong army in
  all 20 replies, and Gowry a wrong one in 13.

- **Hewg is the one talk that the lines made worse.** Asked for whom he works, he said that his prayers are his own, in
  nearly every reply. His note on praying reads "Asked what for, you say ...", and a bare "For whom?" looks just like
  that cue. Mended in B237; no other note of the kind that is found by "you" alone has a bare cue like it.

- **Kalé with A.** "It has its lord." "Who?" A named Margit, the warden, five times. The line on the lord gave no
  name, and the one before it named Margit. Mended in B237: the line names Godrick, whom everybody with that line knows
  by another.

- V129 asks both again, with talks that nobody has seen.
