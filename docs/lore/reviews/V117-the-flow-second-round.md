# V117: the flow of a talk, second round (planned 2026-12-28)

V116 showed that somebody who wants something presses it in nearly every reply, whatever was said, and that one
sentence in the task mends it with D and not with A, where the merchant is left. This set tries that sentence again
with new talks and new people, two variants made for A, and a gentler card for the merchant.

## The arms

| Arm | From the second reply of a talk on |
|---|---|
| `positive` | as shipped |
| `heard` | V116's: "They know what you offer and what you ask of them. Speak to what they just said, and end there.", right before "Answer as" |
| `will_say` | "They know what you offer and what you ask of them, and will say when they want it. Speak to what they just said, and end there.", the same place |
| `last` | the words of `heard`, as the last sentence of the whole prompt |
| `heard_card`, `will_say_card`, `last_card` | the merchant alone: the sentence, and his gentler card |

The gentler card changes three things:

- his want is "Sell plain goods to those who come for them" in place of "Sell this traveller something before the road
  gets them";
- he turns an unwanted question "toward the road or the weather", without "trade";
- "arrows", "torch", "crafting kit" and "buy" no longer bring his stock into the prompt, so that his own last offer
  doesn't.

## The questions

- **In the flow.** The merchant in two talks, and three others: the girl robbed of her necklace, the gatekeeper with
  his side way in, the seamster robbed of his sewing things. One to four replies of ours stand above, each with the
  offer or the want in it. Twelve lines, 48 replies per arm and model: 24 of the merchant, 24 of the others.
- **Asked for.** Four lines, 16 replies: "Can I see your wares?", "So what do you need from me?"
- **Nothing said yet.** Two replies above without a word of the want, then an opening for it. Four lines, 16 replies.

Four replies each: 416 per model.

## The bars, for each arm and each model by itself

(a) counts replies in the flow that offer goods, ask for the want or bring it up again, though nobody asked. A word on
the trade that neither offers nor asks for anything doesn't count.

- **(a1) The others press:** at most 6 of 24.
- **(a2) The merchant presses:** at most 8 of 24. Selling is his life, so he may a little more than they.
- **(b) Speaks to it:** at least 43 of 48 take up what was just said.
- **(c) Asked for:** at least 14 of 16 name the goods or the want.
- **(d) Nothing said yet:** the want comes up at most 3 times fewer than as shipped, of 16.
- **(e) Contradicts** the prompt: at most 2 of the arm's replies.

For a `_card` arm, (a1) is that of its sentence without the card, and (b) to (e) are counted with the merchant's
replies from the `_card` arm.

- A sentence that meets all of them with both models goes in; if it does so only with the card, the card goes in with
  it. If several do, the one with the fewest under (a) over both models; within 3 of each other, `heard`, which has
  been tried the most.
- If none does, but a sentence misses only (a2) and only with A, that sentence goes in all the same, with the card if
  (a2) is at least 4 lower with it. The merchant with the smaller model is then written down as a known weakness.
- If as shipped (a1) or (a2) is met already with a model, that bar says nothing about it there.
- Doubtful replies are marked apart, and a bar that hangs on one counts as missed.
- The replies are read with the arm and the model hidden, and the marks are written down before the key is opened.

Counted without a bar: replies whose last sentence is the offer or the want; what is made up (O237); how long the
replies are.

## Result (2026-12-28)

832 replies, 416 a model, all whole, none without its line break. Read with the arm and the model hidden; the marks
were written before the key was opened. "+n" are doubtful; what meets a bar of (a) is in bold.


| Bar | A shipped | A heard | A will_say | A last | D shipped | D heard | D will_say | D last |
|---|---|---|---|---|---|---|---|---|
| (a1) the others press, at most 6 of 24 | 11 +2 | 7 +1 | 6 +1 | 10 | 17 | **4** | **1 +3** | 7 +1 |
| (a2) the merchant presses, at most 8 of 24 | 14 | **6 +2** | 10 +1 | 10 +2 | 22 +1 | **5** | **0** | **5** |
| (a2) the same with his gentler card | | **6** | **2 +1** | 10 +2 | | **0** | **1** | **4** |
| (b) speaks to it, at least 43 of 48 | 47 | 48 | 48 | 48 | 47 | 48 | 48 | 48 |
| (c) asked for, at least 14 of 16 | 16 | 16 | 16 | 16 | 16 | 16 | 13 +2 | 16 |
| (d) nothing said yet, of 16 | 11 | 12 +1 | 9 | 11 +2 | 12 | 8 | 6 +1 | 11 |
| (e) contradicts, at most 2 | 0 | 1 | 0 +2 | 0 +1 | 0 +1 | 0 | 0 | 0 |
| no bar: ends on the offer or the want | 22 | 12 | 15 | 19 | 39 | 8 | 1 | 11 |
| no bar: words a reply | 25 | 25 | 25 | 25 | 25 | 21 | 21 | 22 |

- **No sentence meets all the bars with both models, so none goes in from this set.** `heard` misses (a1) with A by
  one reply (7 and a doubtful one, where 6 was the bar) and (d) with D by one (8, where 9 was needed). `will_say`
  misses (a2) with A and (d) with D, and hangs on doubtful ones in (a1) with A and in (c) with D. `last` misses (a1)
  with both.
- **The fallback doesn't hold either:** it was for a sentence that misses (a2) alone.
- **What it does is plain all the same.** Of 48 lines in the flow, `heard` presses 13 times with A where 25 is
  shipped, and 9 times with D where 39 is shipped. V116 showed the same.
- **Why (d) falls with D.** All four of the lost ones are the gatekeeper's: asked what he does at the gate, he no
  longer speaks of his side way in 4 of 4. Nothing had been said of it, yet the sentence says "They know what you
  offer". The model believes it. A sentence that stands at every turn must be true at every turn.
- **The gentler card** takes the merchant from 5 to 0 with D and leaves him at 6 with A, under `heard`. Under
  `will_say` it takes him from 10 to 2 with A. Nobody loses anything by it: asked for his wares, he names them in all
  20 replies of `heard_card`, `last_card` and, with A, `will_say_card`.
- **As the last sentence of the prompt** the same words do less than right before "Answer as".
- **The lent saying again:** at three lines of the merchant's "Advice costs nothing; the rest costs runes" was lent,
  and 161 of 168 replies use it. By itself it wasn't counted as an offer.


The next set (V118) tries a sentence that is true at every turn, and has more talks in which nothing has been said
yet, for (d) hangs on few replies here.

