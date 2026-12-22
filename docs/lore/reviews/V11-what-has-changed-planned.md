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
