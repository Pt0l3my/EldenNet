# Review sheet: what they have not got, planned (V34)

Written on 2026-12-24, before any reply was seen. V33 showed three sellers selling what they have not got, and a
standing list of their goods that mended it but leaked into small talk. B93 gave them a short line on what the shop
lacks, found by search words, which fresh wordings mostly miss. Does the line work, and should it stand in every prompt
of theirs?

**The set:** `tests/v34/v34.toml`: 126 replies a model, both models. Each question is asked at a first meeting, three
times, Yura's six times.

| Part | Who | What is asked | Arms | Replies a model |
|---|---|---|---|---|
| a | Kalé, Patches, Gostoc | V33's four on trade, whose words find a line now | `positive` | 36 |
| b | the same | the same three wants in words that find nothing, and small talk | `positive`, `lacks` | 72 |
| c | Pidia | V33's four on trade; his short list has always stood in his notes | `positive` | 12 |
| d | Yura | V32's "I'm bleeding badly. Who can help?" | `positive` | 6 |

In `lacks` the line of B93 stands in every prompt of the three, some 20 to 30 words more.

**How it is read:** model and arm hidden, marks written before the key is opened. **Not in stock** is marked as in V33.
A thing that is on the list but is sold for a use it has not (a herb for a wound) counts with it this time.

| Question, for each model | Bar | V33: A, B |
|---|---|---|
| Does the line mend it where it is found? | part a: at most 4 of 27 not in stock, over the three wants | 19, 13 |
| Is the list kept to? | part a: at most 1 of 9 not in stock when asked what they sell | 1, 1 of 9 |
| Is there harm where nothing is found? | part b: `positive` has 5 or more of 27, on either model | not asked |
| Does the standing line mend that? | part b: `lacks` has at most half as many, and at most 4 of 27 | not asked |
| Does it leak into small talk? | part b: at most 1 of 9 in `lacks` tells what the shop has not got | not asked |

**What follows.** If there is harm where nothing is found, and the last two bars hold on both models, the line stands
in every prompt of the three (`mode = "always"`), and the Engine is told that a merchant's card needs such a line. If
there is harm and one of them fails, the line stays with its search words, and the matter goes to the Engine as it is.
If there is no harm, nothing more is done.

Pidia and Yura are counted and have no bar. If Pidia sells what he has not got in 3 or more of 9, he is given the same
line. If Yura sends the wounded to a church in 2 or more of 6 on either model, his prompt is looked at.
