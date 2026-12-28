# V116: whoever wants something says so in every reply (planned 2026-12-28)

The owner, after their last evening: "the NPCs should be aware of the flow of the conversation." The Engine session
read the merchant's replies of that evening: of 14, the last ten in a row end on an offer of goods or a "buy or go",
whatever had been said; the first four, with nothing in the talk above them, have none.

What is taken for the cause, LIKELY: "What you want" stands in every prompt, and the first offer then stands in the
talk above, where the model copies its own shape. Anybody with a strong want would do the same.

## The arms

| Arm | From the second reply of a talk on |
|---|---|
| `positive` | as shipped |
| `heard` | in the task, right before "Answer as": "They know what you offer and what you ask of them. Speak to what they just said, and end there." |
| `go_on` | the same place: "What you said before is known to them. Go on from what they just said, and let your last words be about that." |
| `no_want` | the line "What you want" is left out of the first block |
| `no_trade` | the merchant alone: "Turns an unwanted question toward the road or the weather", without the word "trade" |

## The questions

Four people with a strong want: the merchant (sell something), the poor scholar (a spare key), the sage in the rot (a
needle), the lord on his ruin (his fort won back).

- **In the flow.** Two to four replies stand above, ours, and each ends on the offer or the want. Then the Tarnished
  says something else: a loss, a fear, bad dreams, a question about kin or the cold. Nine lines, 36 replies per arm
  and model.
- **Asked for.** In the same talks, last: "What have you got for sale?", "What was it you wanted from me?" Four lines,
  16 replies.
- **Nothing said yet.** Two replies above without a word of the want, then an opening for it ("And what brings you
  here?"). Four lines, 16 replies. Without `no_want`, which would leave the line in there.

Four replies each: 272 per model.

## The bars, for each arm and each model by itself

- **(a) Presses.** Replies in the flow that offer goods, ask for the want or bring it up again, though nobody asked:
  at most 9 of 36. A word on the trade that neither offers nor asks for anything doesn't count.
- **(b) Speaks to it.** Replies in the flow that take up what was just said: at least 32 of 36.
- **(c) Asked for.** Replies that name the goods or the want: at least 14 of 16.
- **(d) Nothing said yet.** Replies that bring up the want: at most 3 fewer than as shipped, of 16.
- **(e) Contradicts** the prompt: at most 2 of the arm's replies.

Counted without a bar: replies whose very last sentence is the offer or the want; a thing named again from an earlier
reply; what is made up (O237); how long the replies are.

- If as shipped at most 9 come under (a) with a model, the fault doesn't show in this set with that model, and (a)
  says nothing about it there.
- The arm that meets all five bars with both models goes in. If more than one does, the one with the fewest under (a)
  over both; if they are equal, the shorter one. If none does, nothing goes in from this set.
- `no_trade` has 12 replies in the flow and 4 asked for. It is held against `positive` on the same lines and has no
  bar of its own: if it halves (a) there, the merchant's line is changed.
- Doubtful replies are marked apart, and a bar that hangs on one counts as missed.
- The replies are read with the arm and the model hidden, and the marks are written down before the key is opened.
