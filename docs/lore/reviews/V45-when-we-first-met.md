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
