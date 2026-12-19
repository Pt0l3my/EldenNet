# Review sheet: batches sixteen and seventeen as built (P25)

A record, not a request: Lore wrote and reviewed these itself, as the owner delegated on 2026-12-04 (O194).
Nothing is changed in a persona or knowledge file by Lore: the Engine session applies it.

Read at the Engine session's head 7637489: the stage tracks of Hewg, Enia and Jar Bairn (batch 16, tracks §16)
and of Iji and Yura (batch 17, tracks §17), with sheets P23 and P24 as applied. Five characters pass with small
changes. The reading also found that the 80-word cap silently drops a line at two stages the lint does not see,
one of them in batch 15, which sheet P23 passed.

## 1. What was applied, and how it was checked

- **Sheets P21 and P22** (the fields read at every stage, the first stage against the first meeting): every value
  for the five is in the files as written. Hewg's `allegiance`; Jar Bairn's `personality`, `claims` and empty
  `seeks`; Iji's seven fields and his first road; Yura's six.
- **Sheet P23:** Corhyn's two greetings, Edgar's deflection, Gowry's road at `weeping`, Boggart's at `dying`, and
  the review names of batch 15: all as written.
- **Sheet P24:** 82 lines named on the sheet; 78 are in the files word for word. The other four are the ones the
  sheet itself sets aside: the jars' child's old profile line, and Melina's three, which wait for batch 18.
- **The lines of the five** (`text`, `journey`, `journey_title`): 76 lines, 74 word for word as tracks.md had
  them. Two were reworded by the Engine session to fit the cap, and it said so (K134). Both are taken, and
  tracks.md now holds them (§27):
  - Hewg's promise: "as long as" for "for as long as", which brings `unbound` to 80 words exactly.
  - Iji at `wolf_gaoled`: "You have shut the half-wolf Blaidd in a gaol. Asked why, you say the Two Fingers gave
    him to your lady, and his wish does not settle whom he serves." The draft's 47 words came to 90 beside his
    two open lines. The three things the draft said are all still there.
- **The build** on 7637489: no warnings; 56 of 56 tests; the release lint shows five errors, each the pending
  review of one of the five knowledge files, which this sheet's name clears.

## 2. The cap drops a line at two stages

The lint counts the open `self` lines at its eleven test states. A stage that opens on a step with no number yet
is in none of those states, so it is never counted. Every stage of every character's file was therefore walked by
script, taking each `since` and `during` as file order gives it. Two stages pass 80 words. In play the engine
keeps the lines in file order until the count would pass 80, and drops the rest without a word.

| Stage | Words | Dropped in play | Change | After |
|---|---|---|---|---|
| Enia `refused` | 106 | `way_asked`: how the thorns could be burnt | the `refused` segment ends as a `self` line | 76 |
| Gowry `back_trading` | 84 | `pride`: his pride in the girl | the `back_trading` segment ends as a `self` line | 57 |

Each segment that ends is word for word its stage's road, so nothing leaves the prompt: the road holds the state
and the `self` lines hold what the character will say of it, as tracks §26 settled for Ranni and Melina.

Gowry's is a miss of sheet P23, which read that stage's lines and did not add them up. The count by stage is now
part of every sheet on a batch.

**For the Engine session, as its own choice:** the lint's count could walk each persona's stages as well as the
test states, so that a stage on an unnumbered step is counted. Twenty-nine of the 134 `self` lines are word for
word a road; only these two cost anything, and the rest are left alone.

## 3. Hewg's greeting between the first day and the forgetting

Sheet P21 held "Hm. Another Tarnished." against the first day and `forgetting`, where it is right, and not
against the two stages between, where he has promised this Tarnished his work.

| Stage | Key | Lines |
|---|---|---|
| `task_named` | `greet` | "What d'you want?" / "Hm. You again." / "Got arms for the anvil?" |
| `forgetting` | `greet` | the profile's own |

The set is kept at `unbound` by file order. His beckonings serve every stage. The one new line was held against
his page for nearness by Lore (the page's own greetings are worded otherwise); it had no second reading.

## 4. Where they are

A stage's `where` is not kept by the stages after it, and two tracks lean on it as though it were.

| Character | Stages | `where` |
|---|---|---|
| Iji | `sent_by_wolf`, `in_service`, `wolf_gaoled`, `wolf_freed`, `told_of_death` | "at the anvil by the road to Caria Manor" |
| Yura | `dragon_dead` | "under a ruined road by the lake" |

By his page Iji does not move, and Yura's step for the dragon is his only while he is still at the camp. Three
other stages have none and are left: one refuses talk (Varré `maze_fight`), and the roads of the other two give
the place (Patches `cliff_kick`, Varré `maze_beaten`).

## 5. Read and left as they are

- **The Engine session's own roads:** Hewg `unbound` and `forgetting`, Enia `second_rune` and `death_loosed`,
  Jar Bairn `asleep`, Iji `sent_by_wolf` and `wolf_freed`, and the two written for sheet P23's closed stages,
  Blaidd `mad` and Boc `reborn`. Each says what its stage's line or the character's page holds, and nothing more.
- **Enia's stages:** two runes, the refusal, the tree alight, the capital in ash, in that file order, so that a
  later one always wins. At the last, talk is refused and the line for the player shows on being seen.
- **Iji's first line for the player** ("said he had once served its house"). By his page he gives his name at the
  first meeting and says he once served the royal house; that he serves it still, and whom, waits for
  `in_service`. The line stands, and so does P22's road.
- **"Traveller" in Iji's deflections** after he knows this Tarnished: as a form of address it passes, as it did
  for Yura's middle stages on sheet P24. It was the greeting "Ah, a traveller", a stranger's, that had to go.
- **The fields read at every stage, the voice and the lines shown directly** of all five, against every stage
  of their tracks: no other change. Enia's tic and deflections hold while the Fingers are still, since their
  stillness is what she reads; the jars' child's tic holds whether or not the village has a keeper.
- **Yura's trade from the first stage,** and his three ties without a stage: his page has him name it in his
  first words.
- **Aliases at id 0:** every step of the five waits for a number, so none of these stages is reached in game yet
  (O209).

## 6. The review name

`P25-batches-sixteen-and-seventeen`, for the five personas and their five knowledge files.

## 7. Added the same day: "since" reads the file's order, not what happened

`since('stage')` holds when the active stage is that stage or any after it in the file. It does not ask whether
the stage itself was ever reached. Where a later stage can be reached past it, a line that tells of something
done with this Tarnished is shown although it never happened. The Engine session already guards five such lines
with the stage's own flag (Gostoc, Hyetta, Patches, Roderika, Gideon's ties). All 95 uses of `since` in the built
files were read for the same fault. Four more lines have it, each by the wiki's own account of the road:

| Line | What goes wrong | Change |
|---|---|---|
| Iji `sent_by_wolf` | The half-wolf's word is an optional talk. One who enters his lady's service without it is told "Blaidd sent this Tarnished to you". | `since('sent_by_wolf') && flag('iji.sent_by_wolf')` |
| Iji `in_service` | He gaols the half-wolf whatever the Tarnished has done, so `wolf_gaoled` is reached by one who never served: "This Tarnished has entered your lady's service". | `since('in_service') && flag('iji.in_service')` |
| Blaidd `sworn` | He comes to the festival even when the great lift opened it and the witch was never met; from there on, "this Tarnished has entered her service too". | `since('sworn') && flag('blaidd.sworn')` |
| Boc `as_he_is` | His ends exclude one another; at `reborn` he would still hold "told you that you are beautiful ... put away the thought of being made anew". | `during('told_beautiful')` |

The roads of Blaidd's and Iji's later stages say "your lady" on every path, as the game's own talk does there,
and stay. Ties opened by `since` are what a character knows of a place or a people, and claim no meeting with
this Tarnished; they were read and are left.

From now on every `since` line on a sheet is asked of each later stage: can this stage be reached without that
one? Batch 18 is read with it (Melina's line on what she told at the plateau rests on an optional talk).

## Checks

- Applied values, by script: P21 and P22 for the five, P23's six values, P24's 82 lines (four set aside).
- Lines word for word against tracks.md: 76, with no miss once §27 was written.
- The count by stage over all 35 knowledge files: two stages over 80, both above.
- Roads within 30 words, lines for the player within 48, titles within five.
- Every `since` in the built files, 95 uses, read against the stages after it: four lines above.
- The privacy sweep on this sheet and on tracks.md: clean.
