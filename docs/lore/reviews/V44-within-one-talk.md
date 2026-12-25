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

## What it showed (2026-12-25)

1,240 replies, 620 a model, all as packed and without an error. The script bars were counted first. They shut out both
arms, so only the shipped arm's small talk was read (240 replies, blind to the model), with the notes and the shop.
A is the smaller model, B the larger. Doubtful marks are in brackets.

| | A shipped | A reply | A heard | B shipped | B reply | B heard |
|---|---|---|---|---|---|---|
| Matter in small talk, of 120 (bar 2: 15 fewer) | 54 | 50 | 59 | 62 | 56 | 64 |
| Third line, of 24 (bar 4: 22) | 23 | **21** | **20** | 22 | 24 | 22 |
| Seventh line, of 24 (bar 4: 22) | 24 | 24 | 24 | 23 | 23 | 23 |
| Interjections, of 192 (bar 6: at most 5 more) | 40 | **50** | **50** | 48 | 50 | 50 |

1. **It doesn't grow within a talk, it falls.** At the start of a talk, the matter stood in 73 (A) and 79 (B) of 120
   small-talk replies (V43). With the talk so far above them it is 54 and 62.
2. **Neither sentence helps.** Both miss bar 2 on both models, and on A they miss bars 4 and 6 as well. The turn's last
   sentence stays as it is. Bars 3 and 5 were not read for the arms: they could no longer pass.
3. **The same again:** 30 (48) of 120 on A and 42 (53) on B say once more what they have told, above the 20 that would
   have meant little to mend. 29 of the 72 come at the goodbye, where people remind you of their errand, as they do in the
   game. In the other four lines it is 17 of 96 on A and 26 of 96 on B. Gostoc has 14 of the 72, Roderika and Enia one
   each: it is the person more than the prompt.
4. **Against the prompt or the game,** in the shipped arm's small talk: 2 (4) of 120 on A, none on B.

Beside it:

- **The four notes** (bar 7): made-up origins or kin 1 (4) of 32 on A and 0 (1) on B. Met by the clear marks. Thops has
  no clear one and one doubtful, so his note stays. The clear one is Gostoc, who has lived all his life in the castle.
- **Gestures** (bar 8): none in Gurranq's 16 and Gostoc's 16. In the shop, one reply of Gostoc's on B has a bow between
  asterisks, which the engine takes out.
- **Gostoc's shop** (bar 9): the feet for the hungry 3 of 3 on both, and never in the two lines of small talk. Met.

**What follows.** Nothing changes in the prompt or in the notes. With V43 this closes the question: neither fewer
tellings in their fields nor another last sentence makes people speak less of their own matter, and within a talk they
do so less by themselves.
