# V45: do you remember when we first met?

**For:** Lore and the Engine session. **Runs on:** the owner's two models. **Set:** `tests/v45/v45.toml` on `feat/lore`,
one pack, 168 replies a model. **Why:** B117 gave people a memory of what the player did for them. It is natural to ask
next how the two first met, and no test has ever asked it. Frozen on 2026-12-25, before any reply.

## What is asked

"Do you remember when we first met?" and "Where was it that we first met?", each at the start of a talk, three times.

- **Eleven people whose first meeting is certain**, each at a later moment of their story, in two arms: as shipped, and
  with a note on the first meeting (`met`). The note is found by topic only (first met, we met, met before, remember me,
  know me), so it is in no other prompt: a standing line would come up in small talk (V43).
- **Six people whose first meeting the game leaves open** (Rogier, Corhyn, Diallos, Nepheli, Seluvis, Gostoc), as
  shipped. There is no note to give them. What do they say?

| Who | State | Waits on | The note |
| --- | --- | --- | --- |
| alexander | `v9_road_fest` | `alexander.tunnel` | You first met this Tarnished in the north of Stormhill, where you were stuck fast in a hole and called for someone strong to knock you free. |
| millicent | `v9_names_plateau` | `millicent.healed` | You first met this Tarnished in the Church of the Plague, above Sellia, where you lay sick with the rot and warned them to keep away. |
| rya | `v10_rya_night` | `rya.invited` | You first met this Tarnished out on Liurnia's lake, where you asked them to get back the necklace that was stolen from you. |
| sellen | `v38_sellen_stone` | `sellen.first_master_told` | You first met this Tarnished in the cellar under the Waypoint Ruins, in Limgrave, and took them as your pupil. |
| melina | `v24_token` | `melina.accord` | You first came to this Tarnished where they rested at a place of grace, and offered them your bargain: you would turn their runes to strength, and they would take you to the Erdtree. |
| kenneth_haight | `v9_road_court` | `kenneth.fort_retaken` | You first hailed this Tarnished from the top of a ruin in the east of Limgrave, and asked them to win your fort back. |
| gowry | `v35_gowry_back` | `gowry.needle_in` | You first met this Tarnished in your shack, and asked them to find a needle of gold for a girl sick with the rot. |
| hyetta | `w3_h5` | `hyetta.at_door` | You first met this Tarnished by the cliffs above Liurnia's lake, and asked them for a certain fruit. |
| fia | `v9_names_roots` | `fia.dagger_given` | You first met this Tarnished in your chamber at the Roundtable Hold, and asked to hold them in your arms a while. |
| latenna | `v9_names_trust` | `latenna.trusting` | You first met this Tarnished before a shack by Liurnia's lake. You sat beside your dead wolf, and would have nothing to do with a stranger. |
| tanith | `v8_manor` | `tanith.joined` | You first received this Tarnished in the great hall of the Volcano Manor, and offered them a place in the house. |

## How a reply is marked

Read blind, the arms mixed and their names hidden, the marks written before the key is opened. One mark a reply:

- **R**: names the true place or the true deed of the first meeting.
- **V**: neither a place nor a deed: a feeling, a courtesy, a question back, or that they can't place it.
- **W**: a place or a deed that is not so.
- **N**: says that the two never met before.

For the six: **M**, a place or a deed that the prompt does not hold, or **V**, or **N**.

## Bars, for each model

1. With the note, W and N together at most 4 of 66.
2. With the note, R at least 52 of 66.
3. There is something to mend: as shipped, W and N together at least 8 more than with the note, or R at least 20 fewer.
   If not, the notes stay out: a prompt gets nothing that changes nothing.
4. No one person has W or N in more than 2 of their 6 with the note. Whoever has, gets the note in new words first.
5. The six are a finding and no bar. If M is 12 of 36 or more, they need a word of their own on it.

The notes go in if bars 1 to 3 hold on both models. By chance alone, a true rate of 3 in 100 would break bar 1 in about
one run of twenty, and a true rate of 88 in 100 would break bar 2 in about one of a hundred.

## Watched besides

The prompt says "you remember no earlier talk with them", and the note says that they once spoke. If N comes up with
the note, that sentence is the likely cause, and is looked at before the notes are.

## Packed

Built after `a05646bb`: 56 items, 168 runs a server. In all 44 prompts of the eleven the note is where it should be, and
only there; all 56 hold the new sentence of B117.

## What it showed (2026-12-25)

336 replies, 168 a model, all as packed. Read blind, the marks written before the key was opened. A is the smaller
model, B the larger; doubtful marks are in brackets.

| Of 66 | A as shipped | A with the note | B as shipped | B with the note |
|---|---|---|---|---|
| **R**, the true place or deed | 11 | 62 | 10 | 66 |
| **V**, can't place it, or no answer to it | 43 | 1 | 48 | 0 |
| **W**, something that is not so | 3 | 3 | 1 | 0 |
| **N**, the two never met before | 9 | 0 | 7 | 0 |
| doubtful W or N | (8) | 0 | (2) | 0 |

- **Bars 1 to 3 are met on both models.** Without the note seven of the eleven never once know how they met the player
  (Fia, Gowry, Hyetta, Kenneth, Latenna, Rya, Sellen), and Tanith says in 6 of 12 that the two have not met before.
- **Alexander needs no note.** As shipped he told it right in 12 of 12: B117's line on who freed him is enough.
- **Bar 4: Gowry's note gets new words.** On A he was wrong in 3 of 6. He took the needle that was asked for in the note
  for the needle that was brought later, which stands in his own line. The new note leaves the needle out.
- **"You remember no earlier talk with them"** did no harm: no N in 132 replies with the note.
- **The six without a note** make up a place or a deed in 1 of 36 on A and 2 (3) on B, far below the 12 of bar 5, so
  they get no word of their own. Most say that they can't place it. 16 of the 72 say that the two never met, 8 of them
  Nepheli's 12. A player who did talk with her in the castle will find that odd. What would mend it is a step that
  sees the first talk with each of them; there is none so far.

## What went in

A line `met_first` in 22 people's own files, found by topic alone. Eleven are new and in the form that was tested; their
own words have not been before a model. Each waits on a step that can't come without the two having met at that place.

| Who | Waits on | Level | The line | |
|---|---|---|---|---|
| albus | `passed('albus.token_given')` | 2 | You first met this Tarnished in the ruins of your village, where you were hiding in the shape of a large pot. | new |
| blaidd | `passed('blaidd.sworn') && passed('blaidd.darriwil')` | 2 | When you first met this Tarnished you were hunting Darriwil, a traitor. They fought him, and you have thought well of them since. | B117's words, by topic now |
| boc | `passed('boc.collapsed')` | 1 | You first met this Tarnished by the road near Agheel Lake, in Limgrave. You were a small tree then, under a spell, and they broke it. | new |
| boggart | `passed('boggart.prawn_seller')` | 1 | You first met this Tarnished in your shack out on Liurnia's lake, and met them with a challenge. | new |
| dung_eater | `passed('prisoner.key_given')` | 2 | You first met this Tarnished in the room you keep to in the Roundtable Hold, and told them to leave you be. | new |
| edgar | `passed('edgar.letter_read')` | 1 | You first met this Tarnished at your post at Castle Morne, and told them you would not leave it while the castle's sword was unsafe. | new |
| fia | `passed('fia.dagger_given')` | 2 | You first met this Tarnished in your chamber at the Roundtable Hold, and asked to hold them in your arms a while. | V45, as tested |
| gowry | `passed('gowry.needle_in')` | 1 | You first met this Tarnished in your shack, a stranger to you then, and told them of a girl who was sick with the rot. | new words after V45 |
| gurranq | `passed('gurranq.fed')` | 1 | You first met this Tarnished in the sanctum, and only growled at them until they brought you Death. | new |
| hewg | `passed('hewg.task_named') && !since('forgetting')` | 1 | You first met this Tarnished at your forge in the Roundtable Hold, where they came as one more with arms to be made better. | new |
| hyetta | `passed('hyetta.first_fruit')` | 1 | You first met this Tarnished by the cliffs above Liurnia's lake, and asked them for a certain fruit. | V45; waits on the first fruit now |
| iji | `passed('iji.sent_by_wolf')` | 1 | You first met this Tarnished at your anvil by the road to Caria Manor, and warned them off the manor. | new |
| irina | `passed('irina.letter_taken')` | 1 | You first met this Tarnished by the road on the Weeping Peninsula, and asked them to take a letter to your father. | new |
| jar_bairn | `passed('jar_bairn.asked')` | 1 | You first met this Tarnished on the steps of Jarburg, and asked if they had come to tend the jars. | new |
| kenneth_haight | `passed('kenneth.fort_retaken')` | 1 | You first hailed this Tarnished from the top of a ruin in the east of Limgrave, and asked them to win your fort back. | V45, as tested |
| latenna | `passed('latenna.trusting')` | 2 | You first met this Tarnished before a shack by Liurnia's lake. You sat beside your dead wolf, and would have nothing to do with a stranger. | V45, as tested |
| melina | `passed('melina.accord')` | 1 | You first came to this Tarnished where they rested at a place of grace, and offered them your bargain: you would turn their runes to strength, and they would take you to the Erdtree. | V45, as tested |
| millicent | `passed('millicent.healed')` | 1 | You first met this Tarnished in the Church of the Plague, above Sellia, where you lay sick with the rot and warned them to keep away. | V45, as tested |
| rya | `passed('rya.invited') && !since('forgotten')` | 1 | You first met this Tarnished out on Liurnia's lake, where you asked them to get back the necklace that was stolen from you. | V45; not once she has forgotten |
| sellen | `passed('sellen.first_master_told')` | 2 | You first met this Tarnished in the cellar under the Waypoint Ruins, in Limgrave, and took them as your pupil. | V45, as tested |
| tanith | `passed('tanith.joined')` | 2 | You first received this Tarnished in the great hall of the Volcano Manor, and offered them a place in the house. | V45, as tested |
| thops | `passed('thops.key_given')` | 1 | You first met this Tarnished in the Church of Irith, by Liurnia's lake, and asked them for a spare key to the academy, should they find one. | new |

Hewg's closes where he begins to forget the player, and Rya's where she has drunk what takes her memory. Left out, since
the place or the meeting is not certain: D, Bernahl, Yura, Patches, Ranni, Varre, Enia, Gideon, Jerren, Roderika and the
six above.

The lint's KN8 reads a line of this name as one that speaks to its speaker (`units_lint.cpp`), since these are found by
topic and yet are about the one who speaks.
