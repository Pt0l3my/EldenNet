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
