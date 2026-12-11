# Review sheet: the castle and the headland, field by field (P15)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session built the stage tracks of Gostoc, Kenneth Haight, Irina, Edgar and Hyetta (roadmap S14.1.c) on
`feat/engine` at 0accf51, from `docs/authoring/lore/tracks.md` §12, §20 and §21. This sheet reads every field the
batch added or changed, as sheets P11 to P13 read the batches before. Nothing is changed in a persona file or a
knowledge file by Lore.

## The reading

- **Lore's own lines.** Every `text`, `journey` and `journey_title` in the ten files is verbatim in `tracks.md`
  (checked by script), §21's reworded line for Gostoc's `new_court` among them. The lexicons pass.
- **Modes and guards.** Every `self` line is `during` but Gostoc's `trading` and Hyetta's `told` and `maiden`,
  which are `since`; the two that follow a step a player can skip carry that step's own flag, so a later stage
  cannot open them on a path that never took it (WHY§1171). All pass.
- **The Engine session's fields** (`road`, `where`, `mood`, `at`), read as drafts against
  `primer/wiki/B-castle-headland-dead.md`: every place is where the research has the character at that step, and
  no `road` says a thing has been said before the talk it belongs to.
- **Rule 5, Gostoc.** The dark room is in no field before `trading`; his share of the runes of the castle's dead
  is in none; his contempt for his lord shows first at `lord_dead` (the mood there). Passes.
- **Rule 6, Hyetta.** Before `at_the_door` her fields say only a far light, the fruit and a maiden of the
  Fingers; what the fruit is appears first at `told`; her tie to the Three Fingers opens `since('at_the_door')`,
  level 3. Passes.
- **First meetings at later stages** (the Engine's check of K95). Gostoc can be first met at `lord_dead` or at
  `new_court`, and Edgar at `bereaved`: all three lines read true of a first meeting. Hyetta moves only when she
  is given what she asks for, and Kenneth and Irina only when spoken to, so none of their later stages can be a
  first meeting.

## Changes

None. This batch passes as built.

## The Engine session's questions

- **a. Gostoc's `lord_dead` on the castle's fall alone.** Right as written. The line for the player ("He stood
  where his lord had fallen and ground what was left of him under his heel.") leans on no earlier meeting.
- **b. Kenneth's regions.** Right: the ruin and his fort are in the grassland, the new court in the storm castle.
- **c. Irina's track ends at `letter_taken`.** As wanted. The research gives her no later talk: she waits, and is
  then found dead. Her end is a body found, held with the others for Lodestar's finding (§20).
- **d. Hyetta's `maiden` in the depths.** Right: she speaks one last time before the same door.

## Owed to play, none of them a change now

- Whether Edgar, first spoken to only after the castle's beast is dead and with no letter given, says what
  `released` has him say (the research has him "spoken to again").
- Whether Kenneth stands in the new court for a player who never met him; if he can, his line there ("the lord he
  had been looking for") needs a wording that stands at a first meeting.
- What makes Hyetta first appear (the research's pages differ), and whether Gostoc's shop needs a word at the
  gate first. Neither is in a line.
