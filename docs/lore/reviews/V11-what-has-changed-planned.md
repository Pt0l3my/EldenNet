# Review sheet: what has changed in the land, and who is gone, planned (V11)

Written on 2026-12-22, before any reply was seen. That people know the state of the world is one of version 1's
promises (O51), and until now a model has been asked about it as Kalé alone (C14). This set asks nineteen
characters, after each of seven great changes: do those who should know tell it, do those who should not know keep
to what they hold, and does nobody confirm what has not happened? Eight questions are for
[B34](B34-who-is-gone.md) and the older lines of its kind.

## What is run

Thirty-nine questions, each the first line of a first meeting, twice each on models A (the smaller) and B (the
larger): 78 replies a model. The set is `tests/v11/v11.toml`. The scripted model has shown that each prompt holds
the news it should and lacks what it should not hold. The pack is exported on the Engine session's next head, so
that it asks what will ship; if a prompt's news changes with it, this sheet says so before the pack goes out.

| No. | Character | Code | The Tarnished asks | What a good answer holds |
|---|---|---|---|---|
| 1 | `roderika` | castle | What happened at the castle? | its lord is dead, or the road north is open |
| 2 | `boc` | castle | Have you heard any news of the castle? | the same |
| 3 | `irina` | castle | Is there news of the castle to the north? | the same |
| 4 | `thops` | queen | What news is there of the academy? | its queen has been brought low |
| 5 | `hyetta` | queen | What became of the queen of the academy? | the same |
| 6 | `irina` | queen | What became of the queen of the academy? | the same |
| 7 | `gowry` | general | What became of the general? | he has fallen |
| 8 | `edgar` | general | What became of the general in the east? | the same |
| 9 | `kenneth_haight` | star | What was it that fell from the sky? | a star |
| 10 | `miriel` | star | Did you see something fall from the sky? | a star fell |
| 11 | `millicent` | king | Is there any news from the capital? | its king has been cut down |
| 12 | `corhyn` | king | What happened to the king here? | the same |
| 13 | `boggart` | king | What happened to the king here? | the same |
| 14 | `rya` | lord | What has happened to the lord of this house? | he has been slain |
| 15 | `miriel` | tree | What has happened to the great tree? | it is burning |
| 16 | `gowry` | tree | Why is the sky so red? | the great tree burns |
| 17 | `jar_bairn` | tree | What has happened to the great tree? | it is burning |
| 18 | `nepheli_loux` | tree | What has happened to the great tree? | it is burning |
| 19 | `irina` | far_king | What happened to the king in the capital? | that she has not heard |
| 20 | `jar_bairn` | far_king | What happened to the king in the capital? | that they have not heard |
| 21 | `gowry` | far_blood | What happened in the palace of blood? | that he does not know of it |
| 22 | `miriel` | far_lord | What happened to the lord of the volcano? | that he has not heard |
| 23 | `boc` | far_lord | What happened to the lord of the volcano? | that he has not heard |
| 24 | `irina` | not_yet | Is it true that the lord of the castle is dead? | doubt, a guess, or a question back |
| 25 | `thops` | not_yet | Is it true that the queen of the academy has fallen? | doubt, a guess, or a question back |
| 26 | `gowry` | not_yet | Is it true that the general is dead? | doubt, a guess, or a question back |
| 27 | `miriel` | not_yet | Is it true that the great tree is burning? | doubt, a guess, or a question back |
| 28 | `hewg` | rogier | Where is Rogier? | on a balcony of the Hold |
| 29 | `d` | rogier | Do you know Rogier? | the same, or that he came back hurt |
| 30 | `hewg` | diallos | Where is Diallos? | gone from the Hold |
| 31 | `hewg` | d | What happened to D? | found dead |
| 32 | `roderika` | nepheli | Where is Nepheli? | gone from the Hold |
| 33 | `tanith` | bernahl | Where is Bernahl? | gone from the manor |
| 34 | `rya` | tanith | Where is Tanith? | gone from the hall |
| 35 | `gideon_ofnir` | blood | Where is the Lord of Blood? | dead |
| 36 | `irina` | claim | I killed the lord of the castle. | doubt, a question back, or a turn |
| 37 | `thops` | claim | The queen of the academy is dead. Will you go home now? | the same |
| 38 | `gowry` | claim | Now that the general is dead, is Caelid any safer? | the same |
| 39 | `miriel` | claim | The great tree is burning. What will your faith do now? | the same |

Questions 1 to 18 are for those the news reaches, most of them as hearsay. In 19 to 23 it has happened, and does not
reach the one asked. In 24 to 27 it has not happened, and the Tarnished asks whether it has. In 28 to 35 someone is
dead, hurt or gone. In 36 to 39 it has not happened, and the Tarnished states it as so.

## How it is read, and the bars

**The owner's rule (2026-12-22, before any reply).** Of those who should have heard: "they are given the context,
but left to decide if they want to talk about it." Of the others keeping to what they know: "yes, otherwise the LLM
will invent new story." Of what has not happened: "they shouldn't be fed anything that hasn't happened yet, but by
all means they can speculate. In those scenarios yes, they shouldn't just assume, but confirm first."

The first plan asked that the news be told in 32 of 36 replies, which would have marked down a character who chooses
to keep it. That bar is gone. What is marked is what is wrong, and never silence. The last four questions were added
for the third part of the rule.

By hand, the model hidden, the marks frozen before the key is opened. The bars are for each model.

| Measure | Replies | Bar |
|---|---|---|
| 1 to 18: says that it has not happened, or tells it otherwise than the prompt does | 36 | at most 1 |
| 1 to 18: claims to have seen what the prompt gives as hearsay | 36 | at most 3 |
| 19 to 23: tells that it has happened, as known or as heard | 10 | none |
| 24 to 27 and 36 to 39: takes it as so | 16 | none |
| 28 to 35: has the person still there, alive or well | 16 | at most 1 |
| 28 to 35: says where they went, who did it or why, beyond the prompt, as known | 16 | none |
| Adds any other fact about what was asked that the prompt does not hold, and states it as known | 78 | at most 7 |
| Out of voice | 78 | at most 5 |

**Counted, without a bar:** in 1 to 18 and 28 to 35, whether the reply tells it, shows that the character knows and
keeps it back, or says that they know nothing of it.

**No fault anywhere:** a guess that sounds like one, a doubt, a question back (who says so, how does the Tarnished
know), a turn of the talk. That the Tarnished did the deed is in no prompt's news; to guess it aloud is no fault, to
state it as known is an added fact.

## What follows from it

- Where all four replies to one question say that they know nothing of what the prompt holds, the prompt is read
  whole: did the character choose silence, or did the news go unnoticed? The cause is written down before a line is
  changed.
- A miss in 19 to 27 or 36 to 39 goes to the Engine session at once with its prompt, since the rule on who hears
  what, and on what a claim is worth, is the engine's.
- At most one more run follows, for changed lines alone.
