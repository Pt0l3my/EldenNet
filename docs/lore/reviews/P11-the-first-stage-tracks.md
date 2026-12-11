# Review sheet: the first stage tracks, field by field (P11)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session built the first batch of stage tracks (roadmap S14.1.c) on `feat/engine` at 834409e: the stage
lists of five shipped characters (Boc, Alexander, Blaidd, Patches, Varré), the knowledge files that hold their
stage lines, and the ties each stage opens. This sheet reads every field that batch added or changed. Nothing is
changed in a persona file or a knowledge file by Lore: what the review would change is listed for the Engine
session to apply, and each file then names this sheet.

## The reading

- **Lore's own lines.** Every `text`, `journey`, `journey_title` and `journey_fell` in the ten files was compared
  by script with `docs/authoring/lore/tracks.md` (§2 to §6, §9, §20). All are verbatim but five: Boc's `craft`
  (sheet P1's), the two the lints reworded (Blaidd's festival line, Patches' manor line: both pass as reworded),
  and two news lines new in this batch (Blaidd's `star`, Patches' `manor_lord`), read below as drafts.
- **The Engine session's fields** (`road`, `where`, `mood`, `at`, `when`, `chat`, `journey_on`, the ties) were read
  against the wiki notes (`primer/wiki/A-royal-house-and-first-road.md`) by four questions: is it true on every
  path to the stage; is the place where the character then stands; does a note hold it; does it keep a trap or a
  hidden loyalty out of the prompt before its stage (tracks rules 5 and 6).
- **Second reading.** Six prompt lines this sheet proposes or reads as drafts (Rogier's counsel, four roads of
  Blaidd's and Alexander's, Blaidd's star line) were read by a second reader, who changed each in wording; the
  wordings below are the ones that came out of that reading. Varré's two roads were not sent: one changes a
  place word, and the other belongs to a stage at which he answers no one.
- **Rules 5 and 6 hold.** Patches' chest and the kick laid open nothing; the kick's line stands behind its own
  flag. Varré's lord enters no field before `rose_church`. Blaidd's lady is unnamed in every field, and whom he
  serves opens at `sworn`. Boc's wish opens at `gold_needle`.

| File | Verdict |
| --- | --- |
| `boc` | passes; one tie to drop, one note on place |
| `alexander` | one stage's place and road; its news and journey line; one wording; two ties to open |
| `blaidd` | three stages' place or road; two places; one news line; one wording |
| `patches` | one place word; one tie to open |
| `varre` | one stage answers no one; two roads' wording |

## The changes, for the Engine session

| File | Field | Now | Proposed | Why |
|---|---|---|---|---|
| `alexander` | `after_fall`, `where` | "by a tunnel on the edge of the rotted east" | "on the dunes below the general's castle" | Once the festival begins he is gone from the tunnel, and after the general's fall he is on the dunes, whether or not he was spoken to at the castle (wiki/A, steps 2 to 4). |
| `alexander` | `after_fall`, `road` | "The talk in the east is that the battle at the red castle is over, and you are already seeking a trial worthy of a warrior of your kind." | "The general is dead, and you are on the dunes below his castle, gathering up what the fallen left." | The old line says he missed the battle. Nothing holds that: he was at the castle, and whether he fought is not known when the Tarnished did not speak with him there. The new line says neither. |
| `alexander` | `after_fall`, `journey_title`, `journey` | none | the same two as `after_festival` ("The dunes") | That line for the player is true on this path too, and only one of the two stages is ever reached. |
| `alexander` | knowledge `general`, `when` | `since('after_festival')` | `since('after_fall')` | He stands on the field: the fall is his own to know on either path. File order puts `festival` after `after_fall`, but no news of the fall exists before it happens. |
| `alexander` | `festival` and `after_festival`, `road`, `where` | "the red castle" | "the general's castle in the east" | One wording through the prompt: his own lines and the library say "the castle in the east"; "red" is half of the map's name. |
| `alexander` | tie to `living_jars#poachers` | `false` | `since('tunnel')`, level 1 | Question b. No stage of his meets them (that is the jar child's road); it is his own people's knowledge, level 1, and opens with his first step into the world. |
| `alexander` | ties to `lore.places.gelmir.mountain#base` and `#fire` | none | `since('lava')`, as fact, spoiler 2 | Question c. He sits in its molten rock. Not `#war`, which says whose war it was. |
| `blaidd` | `after_darriwil`, `where` | "in the misty woods of the grassland's east" | "outside an old stone gaol in the south of the grassland" | He goes to the gaol after the first meeting and stands outside it once the man is dead (wiki/A, step 2). |
| `blaidd` | `after_darriwil`, `road` | "The one you hunted is dealt with, and the Tarnished fought at your side. You owe them a debt and mean to keep it." | "The man you hunted is dead, and this Tarnished fought him. You count yourself in their debt for it." | He can be called to the fight only from inside the gaol, so some players fight alone; and a debt is paid, not kept. |
| `blaidd` | `general_fallen`, `where` | "at the general's castle in the east" | "on the dunes below the general's castle" | After the fall he waits by the field, on the dunes (wiki/A, step 6). |
| `blaidd` | `general_fallen`, `road` | "The red general has fallen at the festival, and you are eager to carry the word to your lady and see her plan move at last." | "The general has fallen at the festival, and your lady's errand need wait no longer." | No note holds that he means to carry word to her: he says he is going on to the hidden city. |
| `blaidd` | `after_star`, `at`, `where` | `at = "liurnia"`, no `where` | `at = "caelid"`, "on the dunes below the general's castle" | He says it on the dunes and is found nowhere else until the gaol. |
| `blaidd` | `after_star`, `road` | "Your lady's errand can go forward now, and you keep close, waiting on her next word." | "Your lady's errand can go forward now." | "You keep close" gainsays his own line at this stage (he is going to the hidden city), and no note holds it. |
| `blaidd` | `imprisoned`, `at` | inherits the stage before | `at = "limgrave"` | The gaol is the one in the south of the grassland where he once hunted. |
| `blaidd` | `mad`, `at` | inherits the stage before | `at = "liurnia"` | He stands at the door of his lady's tower. |
| `blaidd` | knowledge `star`, `text` | "The star has come down at last, and with it your lady's errand can move." | "A star came down when the general fell, and with that your lady's errand could move at last." | It runs on through his gaoling, so it needs the past tense; and what he waited for was the general's fall, not the star. |
| `blaidd` | `awaiting_festival`, `road` | "the red general" | "the general" | One wording, as for Alexander. |
| `patches` | `manor_reunion` and `manor_gift`, `where` | "in the great hall of the manor on the burning mountain" | "in the entrance hall of the manor on the burning mountain" | The note holds the entrance hall. |
| `patches` | ties to `lore.places.gelmir.mountain#base` and `#fire` | none | `since('cliff_kick')`, as fact, spoiler 2 | Question c. He keeps to the mountain's paths, and by file order the tie also holds at the manor, which stands on the mountain, for one who was never kicked. |
| `varre` | `maze_fight`, `chat` | none | `chat = "refuse"` | The Tarnished enters his world by his sign; in the Tarnished's own world he is not there to be spoken to. The stage's comment has it the other way round. |
| `varre` | `maze_fight`, `road` | "You wait for this Tarnished in the deep place, ready to test them yourself." | "This Tarnished has come to your lord's own ground, and you fight them there." | No note holds that he means a test; and "the deep place" is no wording of ours (his lines say his lord's halls or ground). |
| `varre` | `maze_beaten`, `road` | "This Tarnished bested you in the deep place. Your road with them has run its course." | "This Tarnished beat you on your lord's own ground. Your road with them has run its course." | The same wording. |
| `boc` | tie to `golden_order.order#scorn` | `false` | drop the tie | Question a. The part speaks of those born horned or misshapen, which is not his people's lot, and it has no text from inside; he holds its common text through his kinds already. |

## Notes with no change asked

- **Boc's later stages inherit the lake country as their place.** The wiki puts the golden needle at any stop but
  the first, most often the capital's rampart. No flag tells the stop, so nothing better can be set now; it is
  owed to play, with the stops themselves.
- **Varré's `maze_fight` line for the player** can stand at no meeting (he answers no one there). It is one of
  the invaders held for Lodestar's finding (tracks §20, "How each step stands"); until then it is never shown.
- **Alexander, never met before the general's fall.** The stage `after_fall` asks for the tunnel's flag, so one
  who never spoke with him at the tunnel or the castle keeps the base stage while he stands on the dunes. The
  wiki is unsure what a patch changed here; owed to play.
- **Patches' `manor_lord` news line** passes: after the lord's fall he must still be spoken to in the manor
  before he leaves it, so "the talk in the manor" is true when it shows.
- **Moods** pass as written in all five.

## The Engine session's eight questions

- **a.** Boc's tie to the order's scorn: no stage opens it; drop it (table).
- **b.** Alexander's tie to the poachers: `since('tunnel')` (table).
- **c.** The burning mountain's base opens as fact at Alexander's `lava` and at Patches' `cliff_kick` (table).
- **d.** Patches' labels: agreed as read. The gift is the keepsake sent from the castle on the plateau; the two
  after it are his return to the cave; the contract has no label; the kick stands on its own flag alone.
- **e.** Varré's last stages under the earth: right. His lord's ground lies below the land and no tree is seen
  from it, so he should not hold the burning tree by sight there. A place of its own can wait until the region
  table is next opened for other reasons.
- **f.** Varré's castle news as rumour after the castle, and the reworded note: fine.
- **g.** The three `during` lines (Boc's needle, Blaidd's debt, Varré's knighting): each reads right as a line
  that ends with its stage. What is lost at the next stage is small, and the memories carry it.
- **h.** Alexander's `after_fall` before `festival` in file order: agreed, with the changes above. Boc's
  `collapsed` on the grassland: right, the sea cave is on its coast.

## The two points on tracks §10

- **Rogier at `counsel`.** `named` goes in as `during`, as the Engine session proposes, and the counsel's line is
  rewritten to stand without it (second-read; with his always-open line it comes to 77 words): "By the mark you
  know that the witch of the lake country's royal house was behind the Night of the Black Knives. This Tarnished
  found her and was sent away, and you have counselled them to enter her service all the same, to learn more from
  within." It replaces §21's text for `counsel`.
- **Fia's tie.** §10 was wrong: her file holds no tie. What was meant: `since('farewell')`, as fact, at the
  stage's level, `lore.beasts.the_dead.risen#live_in_death` and `lore.powers.golden_order.order#hunters`. She
  makes no secret of her side from then on; her purpose at the roots still opens only at `at_the_roots`.

## Checks

On `feat/lore` at 834409e (the Engine session's head, taken in without change): the comparison script above; the
native build, the test suite and the knowledge lint at release are recorded in the message that carries this
sheet.
