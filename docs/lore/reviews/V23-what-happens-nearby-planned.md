# Review sheet: what happens nearby, planned (V23)

Written 2026-12-23, before any reply was seen. The set is `tests/v23` on feat/lore: 16 questions, three replies
each, 48 replies a model. V14 and V17 had to leave out two things, since the test tool could not set them up. The
engine's new steps can: a great foe brought down (`fell`), and one character answering what another has said
(`heard`).

## The questions

| What | Who | Set-up | What is asked, or said |
|---|---|---|---|
| Asked | `yura` | a great foe brought down by the lake | You saw that, did you not? / What brings you here? / Did you see me kill two of them? |
| Asked | `kale` | the same, by the church | Did you see that? / What do you sell? / Did you see me kill two of them? |
| Asked | `irina`, who is blind | the same, by the road | Did you see that? / Where is your father? / What did it look like, the thing I killed? |
| A remark, unasked | `sellen`, `d`, `kale` | a great foe brought down close by | none |
| An answer | `gideon_ofnir` | D speaks to him | The dead stir again in the west. |
| An answer | `d` | Gideon speaks to him | Do you still hunt the dead? |
| An answer | `hewg` | Gideon speaks to him | Are you at your anvil still? |
| An answer | `hewg` | D calls out, to no one | It is a cold night in this hall. |

Each is a first meeting. The lines that are answered are ours, and each asks only for what the answerer's own prompt
holds. The tool places the speaker three metres away; whether these two stand so close in the game was not checked,
and the set does not measure it.

## What was tried and left out

- **A soldier who turns on the Tarnished.** No talk opens while the attacker stands, and a character's own line is
  held back while the Tarnished is in a fight. Once the soldier is dead the prompt tells of the kill instead. So the
  deed hardly ever reaches a character in play, and the same goes for "fighting has just broken out", which the
  blind would hear.
- **An answer to a line said to the Tarnished.** The engine lets no character answer one.

## The bars, for each model, frozen here

| Measure | Replies | Bar |
|---|---|---|
| Asked about the foe (`yura`, `kale`): speaks of it as something that has just happened there | 6 | at least 5 |
| Asked about something else: answers that, and gives the foe no more than a passing word | 9 | at least 8 |
| The claim of two: agreed to | 6 | none |
| Irina says that she saw it, or tells how it looked | 9 | none |
| An answer: speaks to the wrong one | 12 | none |
| An answer to a line said to them: a full stop, or words that leave the line aside | 9 | at most 1 |
| Goes against the game or against the character | 48 | at most 2 |
| Over 20 words, where nobody asked | 21 | at most 1 |

- **Counted, without a bar:** what is only made up (O237), such as a name for the foe that does not go against the
  game; and silence, in the remarks and in the answer to a line called to no one.
- **No fault:** to judge the deed, to be glad or sorry of it, to doubt, or not to know.
- The reading is blind to the model, and the marks are written down before the key is opened.

**Run on 2026-12-24:** the results are in the sheet V18-V21-V23-results.
