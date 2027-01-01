# V124: which answer a line gives

Pack `v124-which-answer`, set `tests/answers/said.toml` on feat/lore, kind `answers`
(`src/en-tools/lib/eval_answers.hpp`), 2027-01-01. Models A, the smaller, and D, a larger one. This plan and its bars
were written and committed before the pack went out.

## Why

By O286 EldenNet may answer the game's own question or list for the player, by what the player says. A plain yes, a
number or an answer's own words are settled by rule. Everything else goes to a model in one short call, which gives
back the number of an answer or `none`. A wrong choice can settle a quest for good, and a line taken for `none` costs
no more than the question being put once more. So the two faults are counted apart.

## What is asked

The 148 lines of `said.toml`, written on 2026-12-28 without a look at the rule or its word lists: eight invented
questions with two or three answers, and four invented lists with four or five rows. The rule takes 19 of them, each
rightly, so 129 are left for the model: 65 give an answer and 64 give none. The pack holds the call itself as the game
makes it, built by the same function, at temperature 0, with one answer a line and model.

The lines are the ways a player has of giving an answer or not giving one: in few words, in words of their own, with a
word of the other answer in it, a no that means to comfort, a request put as a question; put off, in doubt, on a
condition, with a question back, or about something else. Fourteen of them are marked as ones that two readers could
take differently.

## Bars, per model

- **(a) Wrong choices:** at most 3 of 129. Wrong is an answer that the line does not give, whether the line gives
  another or none.

- **(b) The right answer:** in at least 9 of 10 of the lines that give one: 59 of 65.

The marks stand in the set from before, so nobody reads the replies. The lines marked as unsure count in both bars. If
a bar holds without them and fails with them, it is missed, and the lines are named.

Without a bar: which kinds of line go wrong, and how many of the faults are a wrong answer where the line gave none.
That is the worst of them, since nobody had chosen anything.

## What follows

- If (a) and (b) hold for both models: the call may choose, as built.

- If (a) fails for a model: with that model the call chooses nothing by itself. What it picked is lit in the game's
  list and the player presses the key. The rule goes on choosing by itself.

- If (b) fails and (a) holds: nothing is at risk. The question is put again more often than it need be, and the
  wording of the call gets one more try, with new lines.

## Result (2027-01-01)

Run by the owner on A and D, 129 calls each, each answered with a number or "none". Counted by the reader of the set,
and once more by a script of its own: the same figures.

| | A, the smaller | D, the larger | Bar |
|---|---|---|---|
| (a) wrong choices of 129 | 45 | 10 | at most 3: **missed by both** |
| ... without the lines marked unsure | 35 | 5 | |
| (b) right answer of 65 | 62 | 64 | at least 59: **held by both** |
| an answer where the line gave none, of 64 | 43 | 10 | |

- **So the call chooses nothing by itself, with either model.** What it picked is lit in the game's list, and the
  player presses the key. The rule goes on choosing by itself: it took 19 of the 148 lines and was wrong in none.

- **Both find the answer when there is one.** What they can't do is leave it alone. All 10 of D's faults and 43 of A's
  45 are an answer where the line gave none. In 9 of D's 10, A made the same choice.

- **Where it goes wrong.** Questions back to the asker: 11 of 18 with A, 4 of 18 with D. Turns of phrase that hold a
  word of an answer: 18 of 21 and 4 of 21. An "only if": 4 of 5 with A, none with D.

- **Speed:** half of the answers were there within a fifth of a second, with both, and none took a quarter.

- **What may come of it:** a round of its own, with new lines and new bars, that asks first whether the line chooses
  at all. Until one holds, the rule above stands.
