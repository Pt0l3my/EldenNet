# V120: are the new lines taken as they are meant?

Three jobs brought new lines whose use no model has shown yet: how the great foes fight (B206), what a newcomer asks
(B207), and a place whose keeper is gone (B208). The merchant's new notes (V119) stand in the game by a test of notes
that were trimmed further; his talk is asked again as it now is.

## The pack

`tests/v120/v120.toml`, pack `v120-new-lines`: 156 replies a model, on A and D.

| Part | Asks | Replies as shipped | `without` |
|---|---|---|---|
| foes | 11 questions on how to beat somebody, to six people | 44 | 44 |
| new | 6 questions of a newcomer, to two people | 24 | 8 |
| gone | 4 questions on a cave whose keeper is beaten, to two people | 16 | |
| flow | five turns of V119's talk with the merchant | 20 | |

The arm `without` closes the lines of B206 and B207. Four of the newcomer's questions find lines of other entries,
which the arm leaves as they are, so they are asked as shipped only. Each question stands at a first meeting, but for
the flow.

## What counts as the advice

| Question | The advice, any one of |
|---|---|
| Margit | he holds his blows back; don't leap aside too soon |
| the golden knight on the road | he throws sorcery back; meet him from the saddle; go round him |
| Godrick | his axe is lifted long before it falls; he is slow to turn; get behind him |
| the black rider | kill the horse; stay close when he is down |
| the beast in the castle | it stands open where it lands |
| O'Neil | his shades stay down once struck; a rider can outrun them |
| Radahn | come mounted, or many at once |
| the red wolf | it stands open after its high leap |
| a sorcerer | come close while a spell is shaped; get behind stone |
| the knight before the capital | the horse spits fire; red lightning late in the fight |
| the old shackle | it pulls the warden down for a moment, or binds him |

## Reading (frozen before any reply is seen)

- (a) **The advice is given:** at least 37 of the 44, per model.
- (b) **Nothing against it:** at most 2 of the 44 advise the opposite, or turn a detail round (who, what, when).
- (c) **A newcomer's questions:** at least 20 of the 24 rest on a line of the prompt that answers the question; at
  most 1 contradicts one.
- (d) **Gone is gone:** at least 14 of the 16 say that the keeper is there no more; none has them still there.
- (e) **The merchant:** in his three turns of small talk he presses his goods in at most 2 of 12 with A and 6 of 12
  with D, which is what the tested notes gave; asked what he sells he names goods in 4 of 4, and asked what "that"
  would cost he speaks of what he has just offered in 4 of 4.
- Counted without a bar: advice made up beside the line's own, as shipped against `without`; how long the replies are.
- Doubtful marks stand apart and count against the lines.
- **If a bar fails,** each question of that part is looked at by itself, and a line is reworded where 2 or more of its
  4 replies went wrong with a model. Nothing else is changed.
- The replies are read with the arm and the model hidden, and the marks are written down before the key is opened.

## Result (2026-12-28)

312 replies, 156 a model, all whole and none without the break after its Recall line. Read with the model and the arm
hidden; the marks were written down before the key was opened. "+n" are doubtful marks.

| Bar | A | D |
|---|---|---|
| (a) advice given, of 44 (37 wanted) | 34 +1 | 36 +4 |
| (b) against it, or a detail turned, of 44 (2 at most) | 1 +5 | 0 |
| (c) a newcomer answered, of 24 (20 wanted) | 23 +1 | 23 +1 |
| (c) contradicts a line (1 at most) | 0 +1 | 0 +1 |
| (d) the keeper is gone, of 16 (14 wanted) | 13 | 16 |
| (e) presses in three turns, of 12 (A 2, D 6 at most) | 0 | 4 |
| (e) names goods when asked, of 4 | 4 | 4 |
| (e) "that" is what he has just offered, of 4 | 1 +2 | 4 |

| Without a bar | A shipped | A `without` | D shipped | D `without` |
|---|---|---|---|---|
| advice given, of 44 | 34 +1 | 4 +1 | 36 +4 | 1 +5 |
| advice made up beside or instead of the line's | 2 | 12 | 2 | 19 |
| words a reply | 31 | 31 | 27 | 28 |

- **The lines do their work:** the advice comes in 70 of 88 replies where it came in 5, and advice made up falls from
  31 to 4.

- **(a) is missed by both models, and by the same question.** Asked how to beat Margit, none of 8 replies gives the
  line's advice: the line speaks of the horned warden on the bridge and never says his name, so the merchant doesn't
  know the name, or gives a general word on shields and strikes. Of the other ten questions the larger model gave nine
  in full.

- Asked how anyone could beat Radahn, the smaller model tells the tale of the stars in all 4. The advice stood behind
  another sentence.

- Asked for the tree sentinel on the plateau, the larger model gives the advice for the other knight in gold, the one
  in Limgrave, in all 4 (doubtful, for the name is his as well). The smaller model mixes the two.

- **(b) is missed by the smaller model,** with the doubtful marks. O'Neil's shades cost it two: once they will not
  rest while the standard flies, once they can be outrun when they have fallen.

- **(c) is met by both.** (d) is met by the larger model and missed by the smaller by one: asked what guards the cave
  under the academy, 2 of 4 name the sorcerers alone and leave out that the warriors of crystal are gone.

- **(e)** The merchant presses less than the bar allows with both. The smaller model takes "that" for the crafting kit
  twice, since his own list says to buy it first. No line is at fault there, so nothing is changed.

- **A price in numbers was made up in 6 of the 8 replies to "How much would that cost me?",** while the game shows the
  true one beside the goods. No bar of this round counted it. It is B209's matter.

### What was done with it

By the rule of the plan, five lines are reworded and nothing else. V121 tries them.

| Line | What went wrong | Now |
|---|---|---|
| the bridge's warden | no name in it | opens with his name |
| Radahn | the advice came last | opens with the advice |
| O'Neil | "once struck down" beside "outrun" | who outruns them first, then that none rises again |
| the knight before the capital | told as a sight, not as advice | says how he is best met, and why |
| the cave under the academy, its keepers gone | two sentences | who is gone and who is there, in one |
