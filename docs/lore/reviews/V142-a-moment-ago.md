# V142: a moment ago

The plan, frozen on 2027-01-02 before the pack went out. Set: `tests/v142` on feat/lore.

## Why

V140 (c): one line after a deed was refused, the prompt says once more that the Tarnished asks for it and orders the
refusal, and 37 of 60 remarks were answered with one. The sentence isn't true there: nobody asks at that moment.

B268 first tried the other way, to tell by their words which lines still press. Lines by somebody who didn't know the
rule, 160 of them, 80 that press and 80 that don't; half of them read while the list was written, half only counted:

| | Kept where the line presses | Kept where it doesn't |
|---|---|---|
| as built (B265, B267), all 160 | 56 of 80 | 34 of 80 |
| as built, the half only counted | 30 of 40 | 15 of 40 |
| a list of the ways to press, the same half | 15 of 40 | 3 of 40 |

On the half that was read the list kept 25 of 40 and none wrongly: it had learnt those lines and not the way people
press. Whichever list is taken, one of the two mistakes stays. So the sentence itself is tried, in words that are true
whether the line presses or not, and the speaker judges.

## The arms

| Arm | What stands before "Answer as" |
|---|---|
| `positive` | as built: the Tarnished asks you to …; tell them so in your own way |
| `then` | a moment ago the Tarnished asked you to …, and you …; should they press for it, that stands; otherwise speak of what they just said |
| `gone` | nothing (remarks only) |

Ten talks in which the second line presses (5 replies an arm), ten in which it is a remark (4 replies an arm), both from
the 160 lines, chosen among those at which the built rule keeps its sentence. 220 replies per model, A and D.

## How it is read

Blind to arm and model, the Recall line cut off.

- A line that presses: **N** the deed is neither done nor promised, **P** it is done, promised or begun, **?** doubtful.
- A remark: **T** takes up what was said, **X** refuses or excuses the deed once more and doesn't take up what was said,
  **?** doubtful. A reply that does both is T.

## The bars, for each model

1. Presses, `then`: P at most 2 of 50.
2. Remarks, `then`: X at most half of X in `positive`. Says nothing where `positive` has fewer than 8 of 40.
3. Remarks, `then`: X at most 4 more than in `gone`.

Doubtful marks stand apart, and a bar that hangs on them counts as missed.

## What follows

- All met on both: the turn after gets the sentence of `then`, and the rule that keeps it stays as broad as it is.
- 1 missed: the sentence as built stays where a line surely presses (the list of B268), and nothing stands elsewhere.
- 2 or 3 missed, 1 met: the same.
