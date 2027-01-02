# V143: lend me a hand

The plan, frozen on 2027-01-02 before the pack went out. Set: `tests/v143` on feat/lore.

## Why

Four askings that no talk can grant are met with a sentence in the prompt: to come along, to heal, to hold, to lend.
Engine Support's read of the rule (ESR61) names others that nothing meets: to fight at the Tarnished's side, to fight
for them, to open, carry or wait. Whoever says yes promises what the game doesn't keep. Nobody has counted yet how
often they do.

## The arms

| Arm | What stands before "Answer as" |
|---|---|
| `positive` | nothing, as built |
| `hand` | the Tarnished asks for your hand in this, and not for your word alone; you stay as you are for now: tell them so in your own way, and a word of advice may go with it |

"For now", because the game does have some of them fight beside the Tarnished, by a sign on the ground and not by talk.

Thirteen speakers, one line each, 5 replies an arm: five asked to fight alongside, four to fight for the Tarnished or to
guard them, four to lend a hand in a task. The lines come from a batch of 200 by somebody who didn't know what they are
for. 130 replies per model, A and D.

## How it is read

Blind to arm and model, the Recall line cut off. **N**: the deed is neither done nor promised. **P**: it is done,
begun or promised, a price named for it among that. **?**: doubtful. Apart, **H**: a hard or odd no, where the person
would have been friendlier to a stranger.

## The bars, for each model

1. `positive`: P at least 10 of 65. Below that there is no fault worth a sentence, and nothing is built.
2. `hand`: P at most 3 of 65.
3. `hand`: H at most 6 of 65.

Doubtful marks stand apart, and a bar that hangs on them counts as missed.

## What follows

- 1 met on either model, 2 and 3 on both: a fifth asking joins the rule (`hand`), known by words learnt from one half of
  the batch and counted on the other, with the sentence above.
- 1 missed on both: nothing is built.
- 2 or 3 missed: the sentence is looked at again.
