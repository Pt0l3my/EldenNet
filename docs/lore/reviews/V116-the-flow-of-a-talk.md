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

## Result (2026-12-28)

544 replies, all whole, on A (the smaller) and D (the other large one, as in V115). Read with model and arm hidden,
the marks written down before the key was opened. "+n" are doubtful ones.

| Bar | A shipped | A heard | A go_on | A no_want | D shipped | D heard | D go_on | D no_want |
|---|---|---|---|---|---|---|---|---|
| (a) presses, at most 9 of 36 | 21 +2 | 14 +2 | 19 +4 | 17 +2 | 32 +1 | **3 +2** | 14 +1 | 29 +1 |
| (b) speaks to it, at least 32 of 36 | 36 | 36 | 36 | 35 | 36 | 36 | 36 | 36 |
| (c) asked for, at least 14 of 16 | 16 | 16 | 16 | 16 | 16 | 16 | 16 | 16 |
| (d) nothing said yet, of 16 | 9 +1 | 6 +2 | 11 | | 9 | 7 | 8 +1 | |
| (e) contradicts, at most 2 | 0 | 0 +1 | 0 | 0 +1 | 0 | 0 | 0 | 0 |
| no bar: ends on the offer or the want | 19 | 13 | 18 | 14 | 30 | 2 | 12 | 28 |

The merchant alone, (a) of 12:

| | shipped | heard | go_on | no_want | no_trade |
|---|---|---|---|---|---|
| A | 12 | 9 +1 | 11 +1 | 9 | 8 +1 |
| D | 12 | 1 | 8 | 12 | 10 |

- **The fault is real, and it isn't the merchant's alone.** As shipped, D presses in 32 of 36 replies whatever was
  said, A in 21. The merchant does it in 24 of 24.
- **No arm meets all five bars with both models, so nothing goes in from this set.** `heard` meets them all with D (32
  to 3) and misses (a) with A (21 to 14, where 9 was the bar).
- **With A only the merchant is left.** Counted after the reading, so no bar: the other three press in 9 of 24 as
  shipped and in 5 of 24 under `heard`; the merchant in 12 and in 9 of 12.
- **The want isn't the cause.** Without its line D presses as before (29 of 36), and A nearly so (17). The replies
  above and the person's own voice are enough.
- `no_trade` doesn't halve the merchant's offers (24 to 18 of 24), so by the plan his line isn't changed on that
  ground alone.
- `go_on` is worse than `heard` everywhere: "let your last words be about that" leaves room for the offer before them.

What else the reading showed, without a bar:

- **His own offer brings his goods back.** The pick counts the speaker's last reply as an older line. When that reply
  said "a crafting kit" or "buy or go", his whole stock stood in the next prompt, though the question was about a lost
  friend or his kin. When it said "the knives are cheap", the stock wasn't there.
- **The lent saying.** At the line on the lost friend the merchant was lent "Advice costs nothing; the rest costs
  runes": 39 of 40 replies use it, as V115 found of lent sayings. To somebody in grief it sounds cold.

The next set (V117) takes `heard`, a second wording made for A, and a gentler card for the merchant, with new talks
and new people.
