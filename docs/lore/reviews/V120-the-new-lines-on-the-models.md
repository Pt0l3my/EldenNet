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
