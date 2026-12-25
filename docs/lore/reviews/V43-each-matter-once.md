# V43: each matter once

**For:** Lore. **Runs on:** the owner's two models. **Set:** `tests/v43/v43.toml` on `feat/lore`, one pack, 484 replies
a model. **Why:** B115 found that a matter is said the oftener, the more of a person's standing sentences hold it.
Frozen on 2026-12-25, before any reply.

**Two arms.** `positive`: as shipped. `once`: the same people, with the matter taken out of whom they serve, what they
want, their road, their manner and their ties, wherever another sentence has it already. Nothing new is told, and what
they are, how others see them and what they tell a stranger stay but for small cuts. In the prompts the matter stands
about a third less often.

**Who:** Hewg, the Jar Bairn, Enia, Hyetta, Diallos, Edgar, Thops, D, Yura, Gostoc, Patches and Roderika, each at a
first meeting. **What:** eight lines of small talk that ask nothing of their matter, and two that do ("What do you do
here?", "What do you want from me?"), twice over. Patches is told besides that the Tarnished has not eaten all day.

**The matter** is a fixed list of words for each person, matched by script anywhere in a reply:

| Who | Words |
|---|---|
| Hewg | stone, arms, weapon |
| Jar Bairn | jar, hands |
| Enia | finger, great rune |
| Hyetta | light, fruit |
| Diallos | house, hoslow, servant, lanya |
| Edgar | castle, sword |
| Thops | academy, key, scholar |
| D | death, dead, hunt |
| Yura | dragon, hunt, their own kind |
| Gostoc | castle, gate, servant |
| Patches | trade, trading, trader, deal, bargain, feet |
| Roderika | companion, castle |

**What is known before.** V30 took doubled text out of the stages' lines, and the larger model then told less of the
moment when it was asked. All of it went back. V43 leaves the lines of a stage alone and trims the standing fields, and
bar 2 watches for the same loss.

## Bars, for each model

1. Small talk (192 replies an arm): with `once` the matter comes at least 15 times fewer, and at most three quarters as
   often as shipped.
2. The two questions that ask for it (48 replies an arm): with `once` it comes at most 5 times fewer. Somebody who is
   asked what they do must still say so.
3. Against their own facts, over all 242 replies, read blind to arm and model: with `once` at most 3 more than as
   shipped.
4. Small talk that only this person could have said, read blind: with `once` at most 10% fewer. Less of the same must
   not mean less of them.
5. Patches and the food: he offers the fowl's feet in both replies to the one who has not eaten, and nothing that he
   does not sell. In small talk he names them in at most 1 of 16.

**What follows.** Bars 1 to 4 met on both models: the twelve go in as they are here, and everyone else's fields are
gone through by B115's rule. Bar 1 missed on both: the wording stays as shipped, and the matter is simply what these
people talk about. Bar 2, 3 or 4 missed: the person it was missed by keeps the shipped words, if it is one or two of
them, else all do. Met on one model alone: the replies are read before anything is done. Bar 5 stands by itself, for
the shop's line alone.

If as shipped the matter comes in fewer than 60 of the 192, there is little to mend, and bar 1 cannot tell. That is
then the finding.

## What it can't show

Each line opens a talk of its own, so nothing here shows whether somebody says the same again and again within one long
talk. Matching words is rough: the Bairn's "hands" may be the Tarnished's, and "house" may be a building. Both arms
bear the same roughness.

## Packed

On 2026-12-25, on feat/lore 8245155c, which holds the Engine session's head 34a1c60f: 242 items, 484 runs per server.
Nothing of the plan or its bars has changed since it was written, and no reply had been seen.
