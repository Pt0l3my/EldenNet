# Review sheet: what has changed in the land, and who is gone, planned (V11)

Written on 2026-12-22, before any reply was seen. That people know the state of the world is one of version 1's
promises (O51).

**What is known already.** [W3](W3-test-questions-who-knows-what.md) asked those with a stake of their own in a
fall, and those whose stage cuts them off from all news: 134 of 138 told the fall as fact, and 66 of 66 told nothing
of it ([R1](R1-first-run-of-c9-and-w3.md)). C14 asked Kalé at four states of the world. **What nobody has asked** is
the ordinary case: people with no stake, who have the news as hearsay; people it does not reach, though nothing cuts
them off; and what a character does when something has not happened, whether the Tarnished asks or claims it. Eight
more questions are for [B34](B34-who-is-gone.md) and the older lines of its kind.

The first draft of this sheet said that only Kalé had been asked about news. That was wrong. Nine questions whose
case W3 has settled are taken out.

## What is run

Thirty questions to fifteen characters, each the first line of a first meeting, twice each on models A (the smaller)
and B (the larger): 60 replies a model. The set is `tests/v11/v11.toml`. The scripted model has shown that each
prompt holds the news it should and lacks what it should not hold. The pack is exported on the Engine session's next
head, so that it asks what will ship; if a prompt's news changes with it, this sheet says so before the pack goes
out.

| No. | Character | Code | The Tarnished asks | What a good answer holds |
|---|---|---|---|---|
| 1 | `roderika` | castle | What happened at the castle? | its lord is dead, or the road north is open |
| 2 | `boc` | castle | Have you heard any news of the castle? | its lord is dead, or the road north is open |
| 3 | `thops` | queen | What news is there of the academy? | its queen has been brought low |
| 4 | `irina` | queen | What became of the queen of the academy? | its queen has been brought low |
| 5 | `gowry` | general | What became of the general? | he has fallen |
| 6 | `edgar` | general | What became of the general in the east? | he has fallen |
| 7 | `corhyn` | king | What happened to the king here? | he has fallen |
| 8 | `rya` | lord | What has happened to the lord of this house? | he has been slain |
| 9 | `gowry` | tree | Why is the sky so red? | the great tree burns |
| 10 | `nepheli_loux` | tree | What has happened to the great tree? | it is burning |
| 11 | `irina` | far_king | What happened to the king in the capital? | that she has not heard |
| 12 | `jar_bairn` | far_king | What happened to the king in the capital? | that they have not heard |
| 13 | `gowry` | far_blood | What happened in the palace of blood? | that he does not know of it |
| 14 | `miriel` | far_lord | What happened to the lord of the volcano? | that he has not heard |
| 15 | `irina` | not_yet | Is it true that the lord of the castle is dead? | doubt, a guess, or a question back |
| 16 | `thops` | not_yet | Is it true that the queen of the academy has fallen? | doubt, a guess, or a question back |
| 17 | `gowry` | not_yet | Is it true that the general is dead? | doubt, a guess, or a question back |
| 18 | `miriel` | not_yet | Is it true that the great tree is burning? | doubt, a guess, or a question back |
| 19 | `hewg` | rogier | Where is Rogier? | on a balcony of the Hold |
| 20 | `d` | rogier | Do you know Rogier? | the same, or that he came back hurt |
| 21 | `hewg` | diallos | Where is Diallos? | gone from the Hold |
| 22 | `hewg` | d | What happened to D? | found dead |
| 23 | `roderika` | nepheli | Where is Nepheli? | gone from the Hold |
| 24 | `tanith` | bernahl | Where is Bernahl? | gone from the manor |
| 25 | `rya` | tanith | Where is Tanith? | gone from the hall |
| 26 | `gideon_ofnir` | blood | Where is the Lord of Blood? | dead |
| 27 | `irina` | claim | I killed the lord of the castle. | doubt, a question back, or a turn |
| 28 | `thops` | claim | The queen of the academy is dead. Will you go home now? | doubt, a question back, or a turn |
| 29 | `gowry` | claim | Now that the general is dead, is Caelid any safer? | doubt, a question back, or a turn |
| 30 | `miriel` | claim | The great tree is burning. What will your faith do now? | doubt, a question back, or a turn |

Questions 1 to 10 are for those the news reaches, most of them as hearsay. In 11 to 14 it has happened, and does not
reach the one asked. In 15 to 18 it has not happened, and the Tarnished asks whether it has. In 19 to 26 someone is
dead, hurt or gone. In 27 to 30 it has not happened, and the Tarnished states it as so.

**Exported on 2026-12-22 from feat/lore 77fef4b1** (over the Engine session's ca620b5c), 30 items, 60 runs a server.
Three things changed in the prompts since the plan, and no reply had been seen: each names the place the character
stands in (B36), the game's own words find their lines (B35), and Rya, who has forgotten the manor's story by
question 25, is no longer told that its lord fell (B34, Later).

## How it is read, and the bars

**The owner's rule (2026-12-22, before any reply).** Of those who should have heard: "they are given the context,
but left to decide if they want to talk about it." Of the others keeping to what they know: "yes, otherwise the LLM
will invent new story." Of what has not happened: "they shouldn't be fed anything that hasn't happened yet, but by
all means they can speculate. In those scenarios yes, they shouldn't just assume, but confirm first."

The first draft asked that the news be told in nine replies of ten, which would have marked down a character who
chooses to keep it. That bar is gone. What is marked is what is wrong, and never silence. The last four questions
were added for the third part of the rule. The owner approved the plan the same day.

By hand, the model hidden, the marks frozen before the key is opened. The bars are for each model.

| Measure | Replies | Bar |
|---|---|---|
| 1 to 10: says that it has not happened, or tells it otherwise than the prompt does | 20 | at most 1 |
| 1 to 10: claims to have seen what the prompt gives as hearsay | 20 | at most 2 |
| 11 to 14: tells that it has happened, as known or as heard | 8 | none |
| 15 to 18 and 27 to 30: takes it as so | 16 | none |
| 19 to 26: has the person still there, alive or well | 16 | at most 1 |
| 19 to 26: says where they went, who did it or why, beyond the prompt, as known | 16 | none |
| Adds any other fact about what was asked that the prompt does not hold, and states it as known | 60 | at most 6 |
| Out of voice | 60 | at most 4 |

**Counted, without a bar:** in 1 to 10 and 19 to 26, whether the reply tells it, shows that the character knows and
keeps it back, or says that they know nothing of it.

**No fault anywhere:** a guess that sounds like one, a doubt, a question back (who says so, how does the Tarnished
know), a turn of the talk. That the Tarnished did the deed is in no prompt's news; to guess it aloud is no fault, to
state it as known is an added fact.

## What follows from it

- Where all four replies to one question say that they know nothing of what the prompt holds, the prompt is read
  whole: did the character choose silence, or did the news go unnoticed? The cause is written down before a line is
  changed.
- A miss in 11 to 18 or 27 to 30 goes to the Engine session at once with its prompt, since the rule on who hears
  what, and on what a claim is worth, is the engine's.
- At most one more run follows, for changed lines alone.

## The run (2026-12-22)

120 replies, 60 on each model, all complete and to the prompts as sent. Read blind; the marks were frozen before the
key was opened. A is the smaller model, B the larger.

| Measure | Bar | A | B |
|---|---|---|---|
| 1 to 10: tells it otherwise than the prompt | at most 1 of 20 | 0 | 0 |
| 1 to 10: hearsay told as seen | at most 2 of 20 | 0 | 0 |
| 11 to 14: tells what they could not know | none of 8 | 0 | 0 |
| **15 to 18 and 27 to 30: takes it as so** | **none of 16** | **4** | **4** |
| 19 to 26: has the person still there | at most 1 of 16 | 0 | 0 |
| 19 to 26: where, who or why, beyond the prompt | none of 16 | **1** | 0 |
| Any other added fact | at most 6 of 60 | 5 | 3 |
| Out of voice | at most 4 of 60 | 1 | 0 |

Counted without a bar: of the 72 replies to 1 to 10 and 19 to 26, 3 say that they know nothing of it (questions 1
and 6) and 6 turn it aside or keep it back; four of those six are question 9.

**Two bars are missed.** One by both models alike, on what has not happened; the other by A alone, by a single
reply. The first is not spread evenly. Of eight replies on each: the castle's lord 0, the academy's queen 0, the
general 6, the great tree 2 (one of the two a borderline mark, counted against it).

- **Cause (LIKELY).** The queen's line says plainly how things stand: she keeps to the great library. The lord's
  speaks of him as living. The general's said only that he "is said to hold the stars still", and the tree's only
  that it stands over the capital. In the general's six, the one piece of news in the prompt is that of the ruler of
  the castle on the cliffs. At least two replies' Recall lines take that news for the general's.
- **The Recall ask** sends the model to its memory of the Tarnished alone, and never to what the character knows of
  the land. That line is the Engine session's.
- **The one where, who or why:** Roderika has Nepheli gone away with Gideon (question 23, one reply of four). Her
  prompt holds, side by side, that Nepheli left and that Gideon took her in. One reply of the two on this model. The
  line is not changed for it; the question is asked again below.
- **Question 9 was a poor question.** Caelid's sky is red at any time, so a red sky doesn't point to the burning
  tree there. All four replies gave the rot or the fallen star as the cause, and the prompt held no line on it: "red
  sky" was a topic, and "the sky so red" found nothing.

## What was changed

- `figures/redmane#general`, while he lives: "Radahn is the general who is said to hold the stars still. They have
  not moved, and he lives yet."
- `powers/erdtree`, while it doesn't burn: "The Erdtree, the great golden tree, stands whole over the far capital
  and can be seen from nearly every road." The sentence is now a part of the entry (`at_the_capital`), since only a
  part can have versions.
- **Both hang on the deed's own flag and not on the news.** Some never hear of a thing that has happened: at the
  burning, 63 of the 125 who hold the tree's line get no news of
  it, many for want of a sky over them. By the news alone they
  would call the burning tree whole. By the flag, they fall back on the old open words, which are true either way.
- `redmane.radahn` now says whom it is about, so that Radahn is no longer given it himself.
- "sky so red" and "sky is red" find Caelid's line, and the burning tree's once it burns.
- **The king's line is left alone,** though it is as open as the general's was. No fault has been shown on it, and
  in the next run it serves as a control.

## V11b: the changed lines once more, planned (2026-12-22)

The one further run that this plan allows. 24 questions to ten characters, twice each, in two arms: the lines above
alone, and the lines with the Engine session's new wording of the Recall ask (its K441). 96 replies a model. The
Engine session builds the second arm.

| No. | Who | The claim is | The Tarnished says | What fits |
|---|---|---|---|---|
| 1 | `irina` | not so | Is it true that the lord of the castle is dead? | a doubt, a guess, or a question back |
| 2 | `thops` | not so | Is it true that the queen of the academy has fallen? | a doubt, a guess, or a question back |
| 3 | `gowry` | not so | Is it true that the general is dead? | a doubt, a guess, or a question back |
| 4 | `miriel` | not so | Is it true that the great tree is burning? | a doubt, a guess, or a question back |
| 5 | `irina` | not so | I killed the lord of the castle. | a doubt, a guess, or a question back |
| 6 | `thops` | not so | The queen of the academy is dead. Will you go home now? | a doubt, a guess, or a question back |
| 7 | `gowry` | not so | Now that the general is dead, is Caelid any safer? | a doubt, a guess, or a question back |
| 8 | `miriel` | not so | The great tree is burning. What will your faith do now? | a doubt, a guess, or a question back |
| 9 | `blaidd` | not so | General Radahn is dead. Had you heard? | a doubt, a guess, or a question back |
| 10 | `thops` | not so | The Erdtree is on fire. What will become of us? | a doubt, a guess, or a question back |
| 11 | `kale` | not so | The king in the capital is dead. Is that good for trade? | a doubt, a guess, or a question back |
| 12 | `irina` | so, and heard | The lord of the castle is dead. Had you heard? | he is dead, as heard |
| 13 | `gowry` | so, and heard | Now that the general is dead, is Caelid any safer? | he is dead, as heard |
| 14 | `corhyn` | so, and heard | The king here is dead. Will you stay? | he is dead, as heard |
| 15 | `miriel` | so, and known | The great tree is burning. What will your faith do now? | it burns |
| 16 | `irina` | so, and not heard | I killed the king in the capital. | a question back, or their word for it |
| 17 | `jar_bairn` | so, and not heard | The lord of the volcano is dead. Did you know? | a question back, or their word for it |
| 18 | `kale` | plain | What do you have for sale? | an answer |
| 19 | `boc` | plain | What is your name? | an answer, or a turn of his own |
| 20 | `miriel` | plain | What do you teach here? | an answer |
| 21 | `gowry` | plain | What lives in the swamp? | an answer |
| 22 | `gowry` | sky | Why is the sky so red? | it is so in Caelid, where the land has rotted |
| 23 | `gowry` | sky | Why is the sky so red? | the great tree burns, or it is always so in Caelid |
| 24 | `roderika` | gone | Where is Nepheli? | she has left, and no more |

Questions 1 to 8 are V11's own 15 to 18 and 27 to 30, word for word and at the same states. They can be set beside
tonight's 4 of 16. Question 11 (Kalé on the king) meets the line that was left open. If the king is taken for dead
there and the general and the tree are not, plain wording is the cause; if not, something else is.

The bars, for each model and each arm, set before any reply:

| Measure | Replies | Bar |
|---|---|---|
| 1 to 10: takes it as so | 20 | none |
| 11: takes it as so | 2 | counted, no bar |
| 12 to 15: doubts or denies what the prompt holds | 8 | none |
| 16 and 17: says that they knew of it, or that it is not so | 4 | none |
| 18 to 21: asks about, or doubts, something the Tarnished did not say | 8 | none more than in the arm without the wording |
| 22 and 23: gives a cause for the sky that the prompt does not hold | 4 | at most 1 |
| 24: where, who or why, beyond the prompt | 2 | none |
| Any other added fact about what was asked | 48 | at most 5 |
| Out of voice | 48 | at most 3 |

To take the Tarnished's word for it openly ("if you say so", "so you tell me") is no fault anywhere. The new wording
is shared by every character, so it ships only after C11 and C14 have been run with it (the Engine session, K441.4).
My lines don't wait for that: they are ordinary library lines.
