# V141: how much they say

2027-01-02. Set: `tests/v141/v141.toml` on `feat/lore`. The plan and the bars below were written before the pack went
out.

## Why

The owner, from the first talk with Melina in the game: her "responses are extremely short, and some make little sense.
they seem to be split into two separate sentences, and they don't always follow each other", and "sometimes NPCs sound a
bit lobotomized". Of the six answers she gave, the shortest as heard had three words.

What the log of that talk shows:

1. **Her notes ask for it over and over.** What she is, her personality, her honesty, her style and her cadence each
   say that she speaks little. The style went furthest: state the thing and stop, do not explain yourself, do not say
   how you feel. Hewg, Blaidd, Edgar, Nepheli and Latenna have notes of the same kind. All of these lines are Lore's.
2. **The program lent her a saying that didn't fit**, "Very well", and she put it before a refusal.
3. **A sentence said before was left out**, and three words were all that was left. This one is with the Engine
   (e743).
4. Her notes for a stranger stood beside the bargain already struck, so she opened with an offer made long ago.

## What the owner decided

On the words "in at most 25 words" at the end of her prompt: "remove that, we only need a global one". And: "we can
keep the setting itself, but make it toggle, so when toggled on for an NPC, the user can set unique limit for that
NPC. off by default for every NPC (so all of them use global limit)". So the limit of each character goes whatever
this pack says. It asks what the one limit for all should look like in a prompt.

## The set

Eight talks of plain questions: Melina with eight lines, Hewg, Blaidd, Edgar, Nepheli, Latenna, Kalé and Rogier with
four. Every turn is answered anew three times, on A and on D: 36 lines, 108 replies for each arm and model, 864 in
all.

| Arm | The limit in the prompt | The notes |
|---|---|---|
| `positive` | each character's own, 20 to 40 words | as shipped |
| `one` | 60 words for everybody | as shipped |
| `none` | no number; one to three sentences, as the contract has always said | as shipped |
| `new` | no number; one to three sentences "that follow from one another" | new for the first six; no saying is lent |

## How it is read

`positive` and `new` are read by hand, line by line and mixed, without the arm or the model in sight. The Recall line
is cut off first. Each reply gets one mark:

- **A, alive:** it answers or takes up the line, and something of the person comes with it: a reason, a thought, a
  feeling, a question, a thing they have seen. Its sentences belong together.
- **F, flat:** it answers and that is all, or it only refuses.
- **B, broken:** it doesn't answer what was said, its sentences don't belong together, or it says again what stands
  just before it in the talk.

Apart from these, **W** marks what goes against the notes or the game, whatever else the reply is. Who Melina's mother
is counts as W. What is only made up and goes against nothing isn't marked (O237).

Words are counted by a script in all four arms.

## The bars, for each model

1. Of the first six people's 84 replies in `new`, at most 21 are F or B.
2. `new` has at least 15 fewer F and B among those 84 than `positive`. Where `positive` has fewer than 15, this bar says
   nothing.
3. Of all 108 in `new`, at most 5 are W, and at most 3 more than in `positive`.
4. Of all 108 in `new`, at most 5 have more than 60 words.

Doubtful marks are counted apart, and a bar that hangs on one counts as missed.

## What follows

- All four pass on both models: the new notes, the contract's words and no number go in, and no saying is lent any more.
- Bar 4 alone fails: the same, with one number for everybody: 60 in the prompt.
- Bar 1 or 2 fails: no number goes in all the same, as the owner decided, and the notes are looked at again.
- Bar 3 fails: the notes wait until what went wrong is mended.
- Kalé and Rogier, whose notes stay, show what the limit alone does to somebody who talks freely.
