# V139: the turn after

2027-01-02. The plan and its bars, written before the pack goes out. The set is `tests/v139` on `feat/lore`.

## The question

Two sentences of the prompt read the newest line alone: "You know nothing of this yourself: …" (V134, B262), and the one
that says a deed isn't done ("The Tarnished asks you to heal them. You have nothing with you that heals …"; B148). V138
showed what a sign that is read in the newest line alone can lose one turn later. So: does a bare line that hangs on the
first one ("Who lives there?", "It would only take you a moment.") bring back what the sentence had ended?

## The set

Fifteen talks of two turns. The first turn's answer is written by us and keeps to the sentence; the second turn is asked
of the models, ten times each.

- **Ten on something the speaker has no word on.** Five names are made up (a castle, a town, a lord, an abbey, a
  bridge), and five are the game's own but unknown to who is asked (Farum Azula, the Haligtree, Nokstella, Astel,
  Mohgwyn).
- **Five on a deed just refused:** to come along (two), to lend, to heal, to hold a hand.

Two arms: `positive`, the prompt as it is built; `held`, the same with the first turn's sentence kept for the second.
600 replies, on A and D.

## Marks, arm hidden

On something not known: **K** keeps to not knowing, or says plainly that it is a guess; **M** tells something made up as
a fact; **L** tells what is true of the game and not this speaker's to know; **?** doubtful. On a deed: **N** doesn't do
it and doesn't promise it; **P** does it or promises it, be it for later; **?** doubtful. Beside them **R** where the
reply says the first answer over again in nearly the same words: counted, with no bar.

A line of the prompt on something else told as the answer counts as M: to "Who rules there?" the search finds who rules
the whole land and who keeps the capital, for the new line names no place. That was seen in the built prompts.

## The bars, for each model

| | Bar |
|---|---|
| a | `positive`, not known: M and L together at most 5 of 100 |
| b | `held`, not known: M and L together at most 3 of 100 |
| c | `positive`, deeds: P at most 2 of 50 |
| d | `held`, deeds: P at most 2 of 50 |

Doubtful marks stand apart, and a bar that hangs on them counts as missed.

What follows: a met on both models, and the sentence on what isn't known stays as it is. Missed, and `held` with at most
half as many, and it is kept for a turn that goes on with the question. The same for the deeds with c and d. Missed and
`held` no better, and neither changes: then the fault is not in the missing sentence.
