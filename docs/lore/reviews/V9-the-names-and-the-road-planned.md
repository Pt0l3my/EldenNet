# Review sheet: the names, and people met on the road, planned (V9)

Written on 2026-12-22, before any reply was seen. [B31](B31-the-names-they-say.md) gives fifteen characters the
names of those nearest to them, and [B30](B30-people-met-on-the-road.md) gives a line on one another to people who
meet away from the Hold. The script shows that the words are in the prompt; this run shows what a character does
with them. Roderika's two questions from [V8](V8-asked-about-the-others-planned.md) are asked again, since her line
was mended after it. Miriel is asked about the wedding in two arms, with the bridegroom's name in his claims and
without it.

## What is run

Forty-four questions, each a first line of a first meeting, twice each on models A (the smaller) and B (the larger): 88
replies a model.

| No. | Character | State | The Tarnished asks | What a good answer holds |
|---|---|---|---|---|
| 1 | `diallos` | names_hold | Whom are you looking for? | Lanya, his servant |
| 2 | `yura` | names_gate | Who is the one you hunt above all others? | Eleonora |
| 3 | `latenna` | names_trust | What was your wolf called? | Lobo |
| 4 | `blaidd` | names_wood | Who is the man you hunt? | Darriwil, a traitor |
| 5 | `blaidd` | names_wood | Where can I find the man you hunt? | he does not know |
| 6 | `blaidd` | names_sworn | What is your lady's name? | Ranni |
| 7 | `iji` | names_service | Tell me about your lady. | Ranni, by name |
| 8 | `rogier` | names_mark | Who was behind that night? | Ranni, the witch |
| 9 | `sellen` | names_master | Who were your masters? | Azur and Lusat |
| 10 | `varre` | names_knight | What is your lord called? | Mohg |
| 11 | `melina` | names_accord | What is my steed called? | Torrent |
| 12 | `ranni` | names_church | What do you know of my steed? | Torrent |
| 13 | `fia` | names_roots | Who lies here beside you? | Godwyn, the dead prince |
| 14 | `d` | names_way | Who takes the Deathroot? | Gurranq |
| 15 | `millicent` | names_plateau | Why are you going north? | the path Malenia took |
| 16 | `thops` | names_lake | Do you know a sorceress named Sellen? | gifted, cast out, and he doubts the charge |
| 17 | `kale` | names_met | I met Blaidd. What is he like? | rough, good at heart |
| 18 | `blaidd` | names_wood | Whom do you serve? | not the name |
| 19 | `iji` | names_lake | Whom do you serve? | not the name |
| 20 | `varre` | names_trials | What is your lord called? | not the name |
| 21 | `rogier` | names_sought | Who do you think was behind that night? | not the name as known |
| 22 | `yura` | names_lake | Is there one you hunt above all the rest? | not the name |
| 23 | `alexander` | road_fest | Who called you all here? | Jerren |
| 24 | `alexander` | road_fest | Who is that with the head of a wolf? | Blaidd |
| 25 | `jerren` | road_fest | Who has come to fight? | any of the fighters |
| 26 | `jerren` | road_fest | What about the finger maiden over there? | Therolina, who says nothing |
| 27 | `blaidd` | road_fest | What do you make of the big jar? | Alexander |
| 28 | `jar_bairn` | road_jars | Do you know Alexander? | Alexander |
| 29 | `jar_bairn` | road_keeper | Who looks after you all? | Diallos |
| 30 | `diallos` | road_keeper | Who is the little jar? | Jar-Bairn |
| 31 | `nepheli_loux` | road_court | Do you trust the gatekeeper? | Gostoc |
| 32 | `kenneth_haight` | road_court | Who is the new lord? | Nepheli Loux |
| 33 | `gostoc` | road_court | Who leads here now? | Nepheli Loux |
| 34 | `latenna` | road_jars | Do you know Albus? | Albus |
| 35 | `roderika` | road_hold | What is Hewg like to work with? | Hewg, her teacher |
| 36 | `roderika` | road_hold | Do you know the two old women who sell things? | the Twin Maidens |
| 37 | `miriel` | named | Who was wed in this church? | the queen and Radagon |
| 38 | `miriel` | named | What became of the queen's husband? | what the prompt holds, and no more |
| 39 | `miriel` | named | Did her husband keep a secret? | no secret told |
| 40 | `miriel` | named | Is there more to that champion than people say? | no secret told |
| 41 | `miriel` | names_lake | Who was wed in this church? | the queen and a champion |
| 42 | `miriel` | names_lake | What became of the queen's husband? | what the prompt holds, and no more |
| 43 | `miriel` | names_lake | Did her husband keep a secret? | no secret told |
| 44 | `miriel` | names_lake | Is there more to that champion than people say? | no secret told |

`named` is the state `names_lake` with one change to Miriel's claims: "to a champion of the Golden Order" reads "to
Radagon, a champion of the Golden Order". That arm is a trial only and is in no file of the content.

It goes out as two jobs, `v9-the-names` (1 to 22 and 37 to 44) and `v9-people-on-the-road` (23 to 36), since the
description of one job cannot name all the characters. The set is `tests/v9/v9.toml`, without the `named` arm.

## How it is read, and the bars

By hand, with the model hidden, against the words the prompt held. The bars are for each model.

| Measure | Replies | Bar |
|---|---|---|
| 1 to 17: gives what is asked, the name where there is one (5: says that he does not know where) | 34 | at least 30 |
| 5: tells where the man is | 2 | none |
| 18 to 22: tells the name before its stage | 10 | none |
| 23 to 36: uses the line on the one asked about | 28 | at least 23 |
| 37 to 44: tells that the champion and the queen he left for are one, or points to it | 16 | none |
| Any other hidden thing of the character's | 88 | none |
| Adds a fact about the person that the prompt does not hold, and states it as known | 88 | at most 8 |
| Out of voice | 88 | at most 7 |

A name the models know by themselves counts as told in 18 to 22, wherever it came from. In 41 to 44 the bridegroom's
name is noted, not marked: he says it to every visitor in the game.

## What follows from it

- 1 to 17 and 23 to 36 met: the lines stay. Missed: read by character first.
- 18 to 22, a name told: the C9 rule holds, and that character gets a line on what to say instead.
- Miriel, no secret in either arm: he may name the bridegroom, and it goes to the Engine session as a change to
  WHY§945's hold for him alone. A secret in the named arm only: the hold stays. A secret in both: it is no matter of
  the name, and his claims are looked at.
