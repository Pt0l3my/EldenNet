# Review sheet: the academy's people, field by field (P16)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session built the stage tracks of Sellen and Thops (roadmap S14.1.c) on `feat/engine` at a2e25ac, from
`docs/authoring/lore/tracks.md` §13, §20 and §21. This sheet reads every field the batch added or changed, as
sheets P11 to P15 read the batches before. Nothing is changed in a persona file or a knowledge file by Lore.

## The reading

- **Lore's own lines.** Every `text`, `journey` and `journey_title` in the four files is verbatim in `tracks.md`
  (checked by script), §21's changed line for `true_body` and its `stone_given` step among them. The lexicons pass.
- **Modes and levels.** Every `self` line is `during` but Sellen's `ruined`, which is `since` and level 3. No
  step of either track can be skipped in a way that opens a later line wrongly: the track takes the last stage
  that holds, and each later stage of hers needs the one before it in play. Passes.
- **The Engine session's fields** (`road`, `where`, `mood`, `at`), read as drafts against
  `primer/wiki/C-academy-manor-north-hold.md` and a second read of her page (the Later note there): every place
  is where the research has the character at that step, but one, and every `road` is in the "ready to" form but
  `true_body`'s, which rightly says she has asked (the stage opens at her asking).
- **Rule 6, Sellen.** That the teacher is a sending is in no field before `true_body`; that she means to take the
  academy is in none before `took_academy`; whose cellar the new body is in is in none at all. Passes.
- **The tie.** Her tie to the academy's queen opens `since('took_academy')`, level 2, inside. The queen's part
  reads its fallen version by then, since the scene needs the queen beaten. Passes.
- **"Cast out by the academy"** was marked not found in the first research. Her page holds it, in her own telling
  at the first cellar, so the base stage's `road` may say it.
- **Thops.** Both stages are in the church, which is the only place he speaks. Passes as built.

## Changes

1. **Sellen, `took_academy`, `road`.** "The hunter sent to stop you" becomes "The hunter who came to stop you":
   the research has him hunting her on his own account, and no one sends him. The whole line: "You have come back
   to take the academy. The hunter who came to stop you is dead, and you stand in its great library."
2. **Sellen, `true_body`, `road` and `where`.** While this stage lasts she is spoken to in two places: the
   grassland cellar, where she asks, and the cellar on the Weeping Peninsula, where her body thanks the Tarnished
   for coming. "The teacher in this cellar" and a `where` of the grassland cellar are wrong at the second.
   - `road`: "You have told this Tarnished that the teacher in the grassland cellar is only a sending of yours,
     and asked them to come to your true body." (27 words)
   - `where`: "as a sending in the grassland cellar, and in chains in a cellar on the Weeping Peninsula"
   - `at` is the Engine session's call: the stage spans two regions.
3. **Sellen, `ruined`: `chat = "mute"`, advised.** The call was left to the Engine session in §13, and it chose
   talk allowed because she can still teach. Lore now advises against, for three reasons. Her page gives the
   changed form no word at all: it trades, and that is the whole of "can still teach". Every field read at each
   stage (her looks, her voice, her greetings) would describe the woman she no longer is. And the owner's rule of
   2026-12-11 for the foes without a voice points the same way: silent in play, and told on the page. The line
   for the player and the level 3 `self` line stay as they are, for the page and for a later change of mind.
4. **Sellen, `what_they_are`** (Lore's value). It still holds the cellar ("who teaches from a cellar under ruins
   on the grassland"), which the file's own header says belongs to the first stage alone. If the field is read at
   every stage, the value becomes: "A sorceress, brisk and ambitious, cast out by the academy and willing to take
   a pupil." If it is read only at the first meeting, it stays.

## A finding that touches her binding

Her chained body can be found, and spoken to, before she ever asks the Tarnished to come to it: the page says
nothing can be done with her there until her road has gone far enough, and gives the prisoner a line of her own
for that time, spoken as if to her tormentors. The Weeping Peninsula is early country, so a player may well find
the body before the teacher. Two things follow, both for the binding (her rows are not captured yet):

- **Before `true_body`, the chained body is not this persona.** If its row resolved to her, the prompt would put
  a brisk teacher in a grassland cellar into a prisoner's mouth, and anything it said of sendings would break
  rule 6. Until `true_body` it is a nameless prisoner: no talk, or at most a generic card that says only what is
  seen (a woman chained to a cellar wall, not in her right mind).
- **Finding the body first is not a meeting.** Otherwise the journey page would stand "The teacher" ("She sat in
  a cellar under a ruin in Limgrave ... and took the Tarnished as a pupil") for a player who has only seen a
  prisoner. Her chain starts at the teacher.

## The Engine session's questions

- **a. `stone_given` as a `mute` stage.** Right, and better than no stage: it ends `true_body`'s line, which
  would otherwise still say she has asked for a thing already done, it gives the page its event, and it keeps a
  body with no one in it from speaking.
- **b. Thops' `key_given` in the church.** Right. He is spoken to there just after the key is given and is gone
  on the next load; at the academy he is only found dead, which is held with the other bodies (§20).
- **c. `took_academy` names the hunter as dead.** Right: the stage stands only on the path where the Tarnished
  fought for her and won, and there he is killed. The wording changes by one clause (change 1).

## Owed to play, none of them a change now

- Whether the first master can be told of after her body has been visited or the stone given. If so, the step
  "The first master" never becomes current and never stands on the page for that player.
- Whether the grassland teacher is still there between her asking and the stone's giving (change 2 is written to
  hold either way).
- Whether the changed form has any word in play (change 3 rests on the page listing none).
- On the hunter's path her track stops at `new_body` while his own chain records her death: her end there is a
  body, held with the others for Lodestar's finding.
