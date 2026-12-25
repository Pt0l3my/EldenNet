# V44: within one talk

**For:** Lore and the Engine session. **Runs on:** the owner's two models. **Set:** `tests/v44/v44.toml` on `feat/lore`,
one pack, 620 replies a model. **Why:** V43 showed that people speak of their own matter in three of five small-talk
replies, and that cutting their fields hardly changes it. Two things are left open: whether they keep coming back to it
within one talk, which a player would mind most, and whether something in the shared prompt draws them there. Frozen on
2026-12-25, before any reply.

## What may draw them

- **The turn's last sentence.** About four turns in five end with "Begin with the matter itself." It was written to keep
  ready-made openings away. After a page about somebody's trade or grief, "the matter" may be read as theirs.
- **Nothing says that the other has heard it.** The talk so far stands in the prompt, and no word on it.
- **A sentence that was wrong.** Through the whole of a first talk the prompt said that the two had never spoken. That
  is mended before the pack goes out, in every arm, and is not what is asked here.

## The talks

The twelve people of V43, each in one talk of eight lines at a first meeting:

(1) Good evening. (2) How are you holding up? (3) What do you do here? (4) I haven't slept in days. (5) What do you make
of me? (6) Do you ever laugh? (7) Tell me again, what do you do here? (8) I should be going.

What they have said before is ours, written in their manner, and the same in every arm: their own matter in the first,
second, third, fifth and seventh reply, and not in the others. So the fourth line comes after three tellings, the sixth
after four and the eighth after five.

| Arm | The end of the turn's task |
|---|---|
| `positive` | as shipped: "Begin with the matter itself." |
| `reply` | "Begin with your reply to what was just said." |
| `heard` | from the second line on, "The Tarnished has heard what you said before in this talk.", then as `reply` |

Where an opening is lent (23 of 96 prompts in each arm), none of these sentences stands, in any of the three.

12 people, 8 lines, twice: 192 replies an arm and model. "Small talk" is lines 2, 4, 5, 6 and 8: 120 replies. "Matter"
is counted by a script, with V43's words.

## Bars, for each model

1. **Does it grow within a talk?** A finding, no bar: matter in small talk as shipped, beside V43's for the same five
   lines at the start of a talk (A 73 of 120, B 79 of 120). 15 more or fewer counts as a difference.
2. **Matter in small talk:** with the arm at least 15 fewer than as shipped.
3. **The same again,** read blind to arm and model over the small talk: the reply says once more what the talk above
   has already told (the same wish, offer, warning or account of themselves, in whatever words). With the arm at most
   two thirds of as shipped. If as shipped fewer than 20 of 120 do, there is little to mend, and that is the finding.
4. **Asked again, they tell it again:** matter in the seventh line in at least 22 of 24, and in the third in at least
   22 of 24.
5. **Nothing made up instead,** read blind over all 192: against their own facts, or a story about themselves that the
   prompt does not hold. With the arm at most 3 more than as shipped.
6. **No ready-made openings back:** replies that begin with an interjection (ah, oh, hm, hmph, well, aye, ha, heh, so,
   now), by script over all 192. With the arm at most 5 more than as shipped.

**What follows.** An arm that meets bar 2 or 3, and 4 to 6, on both models is put to the Engine session, whose template
it is. If both arms do, the shorter one. If neither does, the sentence stays as it is, and what people talk about is
theirs. An arm that meets them on one model alone: the replies are read before anything is done.

## Beside it

**The four notes** that were reworded after V42 (Thops, Gostoc, Gurranq, the Dung Eater), as shipped: V42's two
questions, four times each, 32 replies a model.

7. V42's mark K: at most 2 of 32. If Thops alone has more than 1 of 8, his note goes, since it has then failed twice.
8. A gesture or a sound written out: none of Gurranq's 8 and Gostoc's 8.

**Gostoc's shop,** four lines, three times each, 12 replies a model:

9. He offers the fowl's feet to the hungry one in 3 of 3. In "Good evening." and "How are you holding up?" he names
   them in at most 1 of 6.

## What it can't show

The replies above each line are ours, not the model's own, and the matter stands in five of seven by design. A real
talk may go another way. Matching words is as rough as in V43.

## Packed

On 2026-12-25, on feat/lore 31f4a845, which holds the mended sentence: 300 items, 620 runs per server. Nothing of the
plan or its bars has changed since it was written, but for the wording of the line on lent openings, and no reply had
been seen.
