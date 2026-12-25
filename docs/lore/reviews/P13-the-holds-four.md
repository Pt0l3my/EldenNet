# Review sheet: the Hold's four, field by field (P13)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session built the stage tracks of Roderika, Nepheli, Gideon and Corhyn (roadmap S14.1.c) on
`feat/engine` at 4592c8e, from `docs/authoring/lore/tracks.md` §11 and §20. This sheet reads every field the batch
added or changed, as sheets P11 and P12 read the batches before. Nothing is changed in a persona file or a
knowledge file by Lore.

## The reading

- **Lore's own lines.** Every `text`, `journey` and `journey_title` in the eight files is verbatim in `tracks.md`
  (checked by script). The lexicons pass. The modes the word cap asked for (`during` for all but each character's
  last line, Roderika's tuner line and Nepheli's `restored` kept `since`) pass: each line reads right as one that
  ends with its stage, and no line is left without its ground.
- **The guard** on a `since` after an optional step (Roderika's tuner line and tie, Gideon's three ties) passes.
- **The Engine session's fields** were read against the wiki notes (`primer/wiki/B-castle-headland-dead.md`,
  `C-academy-manor-north-hold.md`) by P11's four questions. Roads, places and moods pass but for the two below.
- **Rules 5 and 6 hold.** Gideon's man's attack opens only once it is over; the village's killing and whose
  direction it was done at open at his daughter's telling and nowhere before; Corhyn's files say nothing of the
  riddle's answer.

| File | Verdict |
| --- | --- |
| `roderika` | passes |
| `nepheli_loux` | one line for the player reworded (Lore's); one place |
| `gideon_ofnir` | his last stage is a foe's, not a meeting |
| `corhyn` | passes |

## The changes, for the Engine session

| File | Field | Now | Proposed | Why |
|---|---|---|---|---|
| `nepheli_loux` | `hold_after_castle`, `journey_title`, `journey` | "Back at the Hold"; "With the castle's lord dead she was back in the Roundtable Hold." | "At the Hold"; "With the castle's lord dead she was met in the Roundtable Hold, a warrior." | A player who missed her in the castle first meets her here (wiki/B), so the line must read true as a first meeting. Second-read. |
| `nepheli_loux` | `restored`, place | inherits the Hold from `heartsick` | no place, if a stage may go without one | Question a. Given the ashes she leaves the Hold at once and is found nowhere until the castle's throne room (wiki/B, steps 5 and 6). The `where` already says so; the Hold as her region gainsays it. |
| `gideon_ofnir` | `bars_the_way`, `chat`, `journey_on` | none | `chat = "refuse"`, `journey_on = "seen"` | In the ashen capital he is a foe who cannot be passed (wiki/C, step 7): there is a fight, not a meeting. As with Blaidd's `mad`, the step stands at the sighting. |

## Notes with no change asked

- **Gideon's two optional steps and the capital.** File order puts his man's attack and his daughter's telling
  before `capital_reached`. A player who reaches the capital first and has either step afterwards never sees that
  stage current, so its line for the player never shows; the guarded ties still open. No file order can follow
  the order of play; noted, not asked.
- **Nepheli's lock-outs** (gone if the Hold burns before the village's business is done; a puppet; dead with her
  father) leave her last stage standing with no one to meet. Nothing is shown falsely; no change.
- **Roderika first met in the Hold** (she moves there on her own): `hold_idle`'s line reads true as a first
  meeting. So do Gideon's `first_rune` and Corhyn's `seeking`.

## The Engine session's four questions

- **a.** She leaves the Hold as soon as the ashes are given (table).
- **b.** Right: she is in the Hold after the fall whether or not she was met in the castle, and the line is
  reworded to stand at a first meeting (table).
- **c.** Right, both: the rune count for `first_rune`, the capital's region reached for `capital_reached`.
- **d.** As sheet P12's answer b: the library's part `lore.places.roundtable.hold#burning` gives the Hold's own
  burning, by the flag, as fact to those at home there; neither a sky path nor a news item is needed.

## First meetings at later stages: the rest of the lines for the player

Sheet P12 took up the rule that a character first met at a later stage is shown that stage's line. All the lines
of `tracks.md` §20 were read again for it. Five lean on an earlier meeting at a stage where a first meeting can
fall, and are reworded (second-read; rows in `tracks.md` §21). Nepheli's is in the table above; the other four
land with their own batches:

| Who | Stage | Now | New |
|---|---|---|---|
| Bernahl | `at_manor` | "At the Volcano Manor he proved to be one of its recusants, and no newcomer among them, and traded there still." | "At the Volcano Manor he was one of its recusants, of long standing among them, and traded in the arts of battle." |
| Iji | `in_service` | "… he named himself her war counsellor, and asked pardon for the warning that had misled them." | "Once the Tarnished had entered his lady's service, the troll smith at his anvil named himself her war counsellor." |
| Hewg | `forgetting` | title "His memory gone"; "In the changed hall he no longer knew the Tarnished, and went on smithing." | title "His memory failing"; "With the capital in ash and the Roundtable Hold changed, its smith kept at his forge, his memory failing." |
| Gostoc | `new_court` | "… and still had things to sell." | "He served in the hall of the storm castle's new lord, and sold things there." |

## Steps that no meeting can reach

A met step stands at the first meeting at which its stage is current. Some stages are scenes, or acts of the
Tarnished's own, after which the character is gone or the stage has moved on before any meeting: by the rule
for an event stage (`tracks.md` §20, "How each step stands") these should be `journey_on = "event"`, each `when`
being an act of the Tarnished's own or a scene they are in:

- Patches `cliff_kick` (the kick itself; he is next met at the manor, a later stage).
- Ranni `pledged` (the ring put on her finger) and `drugged` (the draught given).
- Sellen `stone_given` (the glintstone handed over; she is next met in the new body).
- Melina `accord`, `hold_shown`, `parted`, `door_refused`, `at_forge` and `forsaken`, if her comings at a place
  of grace do not count as meetings: each is a scene she plays to the Tarnished.

One question goes with it, for the Engine session: when a stage becomes current during a talk (a thing given, a
thing told) and the character is gone at the next load (Thops `key_given`, Rya `invited`, Nepheli `restored`),
does that talk count as a meeting at the new stage? If not, those three are event stages too.
