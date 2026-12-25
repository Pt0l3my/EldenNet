# Review sheet: numbers for the quest steps, matched by hand (B59)

Written on 2026-12-23. Quarry's table y1.60 (docs/quarry/log.md) says that our own lead file,
`docs/research/eldenring/leads/npc-flags.json` (O59), names 171 flags for the steps of 23 characters, of which the
catalogue uses 18. The file holds numbers alone, in the order of each quest. This sheet sets them beside our own
steps. One row, `melina.accord`, is not in the file and comes from y1.60 itself.

**49 steps of ours get a number: 38 LIKELY and 11 SPECULATION.** None is confirmed in the game. Which went into
the catalogue is told in the last section.

## How they were matched

- **By order.** The file lists each quest's steps in turn. Where a step names several flags, the lowest is the stage
  that opens it; the higher ones are later stages, which mean that it is past.
- **By what is known of a number.** A number with ten digits that ends in 0800 is a fight at a place on the map;
  some of these are in the catalogue already.
- **By what is handed over.** Numbers from 400000 on belong to items. The order in which a character hands things
  over is on the wiki. Which item a number belongs to was not looked up: that is what is least sure here.
- **LIKELY** means that order and kind both fit and no other step of ours would. **SPECULATION** means that a
  neighbour would fit as well.

## The matches

| Step | Number | How sure | Why |
|---|---|---|---|
| `ranni.met_in_tower` | 1034509410 | LIKELY | Quarry, y1.60: by order and by her tower's place on the map |
| `ranni.in_service` | 1034509416 | LIKELY | the same |
| `ranni.blade_given` | 400391 | LIKELY | the item she gives once the treasure is brought; next after it in the order |
| `ranni.shadow_dead` | 400394 | LIKELY | the key that the doll gives; before the fight at the lake's end in the order |
| `ranni.pledged` | 400393 | LIKELY | the sword given for the ring; the last of the order |
| `ranni.bell_given` | 1042369411 | SPECULATION | may mark the talk at the church and not the bell |
| `melina.accord` | 4680 | LIKELY | goes with the steed's whistle, given as the bargain is taken |
| `tanith.joined` | 400090 | LIKELY | the key to the drawing room, given on joining; the first of the order |
| `tanith.first_letter` | 400072 | SPECULATION | seven items follow the key; the wiki's order of letters and rewards would make the first letter this one |
| `tanith.lord_told` | 400075 | SPECULATION | by the same count, the reward for the second hunt |
| `tanith.audience_offered` | 400077 | SPECULATION | by the same count, the reward for the third hunt |
| `varre.knighted` | 400032 | LIKELY | after the cloth and before the last item in the order; the medal of the knight |
| `jerren.at_the_body` | 3369 | LIKELY | the first stage of his after the festival |
| `jerren.hunt_done` | 3371 | SPECULATION | the next group; it may also be the hunt still open |
| `hyetta.first_fruit` | 3386 | LIKELY | the first step; the stage just after her first |
| `hyetta.maiden` | 3393 | LIKELY | the last stage, with the last step |
| `hyetta.at_bellum` | 3391 | SPECULATION | between the third step (3390) and the last; 3389 to 3392 are open |
| `diallos.joined` | 3449 | LIKELY | three stages follow the gap: the manor, the village of the jars, the raid |
| `diallos.in_jarburg` | 3450 | LIKELY | the same |
| `diallos.dying` | 3451 | LIKELY | the same; an item follows it (400451) |
| `sellen.first_master_told` | 400100 | LIKELY | the breaker of seals, given once she hears of the first of her masters; the first of the order |
| `sellen.stone_given` | 400440 | LIKELY | her stone; before the fight for the academy's queen in the order |
| `sellen.took_academy` | 400107 | LIKELY | the blade she gives in the library; the last of the order |
| `seluvis.potion_given` | 400140 | LIKELY | the potion; the first item of the order |
| `seluvis.letter_given` | 400143 | LIKELY | the letter; the second item |
| `seluvis.draught_made` | 400148 | LIKELY | the draught comes after the charm, which would be 400145 |
| `alexander.stuck_again` | 3669 | LIKELY | the stage between the festival (3668) and the burning mountain |
| `alexander.lava` | 3670 | LIKELY | after the general's fall and before the fire giant's in the order |
| `alexander.duel` | 3671 | LIKELY | the last stage; an item follows it (400174) |
| `patches.contract` | 400181 | LIKELY | his contract; the first item after he is met in the manor |
| `bernahl.hunt_offered` | 400290 | LIKELY | the letter with his own hunt; the first of three items |
| `bernahl.hunt_done` | 400291 | LIKELY | the reward for it; the second |
| `fia.clue` | 400333 | LIKELY | the clue to the mark; the first item in the order |
| `fia.dagger_given` | 400331 | LIKELY | the worn blade; the second |
| `fia.left_hold` | 4127 | LIKELY | the stage after the hold; the next step |
| `fia.at_roots` | 4128 | LIKELY | before the fight with the champions at the prince's side in the order |
| `gowry.needle_in` | 400310 | SPECULATION | the mended needle handed back, a little after the broken one is given; or the note he hands over before, which would be too early |
| `gowry.girl_healed` | 4167 | SPECULATION | the next step after the needle |
| `millicent.healed` | 4186 | LIKELY | the first stage after the needle |
| `millicent.sisters_beaten` | 400323 | SPECULATION | one of the two last items; which is which, the order does not say |
| `corhyn.left_hold` | 4206 | LIKELY | the first stage after the hold |
| `corhyn.found_master` | 4207 | LIKELY | the second |
| `corhyn.in_capital` | 4209 | SPECULATION | the third step of the order; 4208 stands before it and has no step |
| `corhyn.in_snow` | 4210 | LIKELY | the fourth step, before the last stage |
| `corhyn.in_ash` | 4211 | LIKELY | the last stage; the scholar's rune (9500) comes with it |
| `nepheli.heartsick` | 4228 | SPECULATION | after the storm castle's lord has fallen; 4227 and 4228 are open |
| `nepheli.lord` | 4229 | LIKELY | the last stage and the last step |
| `kenneth.at_fort` | 3586 | LIKELY | the first of two stages after the ruin |
| `kenneth.in_court` | 3587 | LIKELY | the second |

## What should go in, and when

Since O209 the game reads every number in the catalogue as it is: `verified = false` holds nothing back. A step
without a number is Unknown, and its lines stay silent. With a wrong number they would speak at the wrong time. So:

1. **The 22 LIKELY rows that rest on a stage, a place or a talk** can go in now.
2. **The 16 LIKELY rows that rest on an item** wait until it is known which item each number belongs to.
3. **The 11 SPECULATION rows** stay out until something confirms them; the same look at the items would settle 5 of
   them.

## What to mind

- **An item's number says that the item was handed over.** It can come a moment after
  the step, never before it, except where the item is only picked up.
- **A stage's number says where someone stands now.** The next one takes it back. So lines that tell what has
  happened keep asking `passed()`.
- **`melina.burnt`** is worked out in y1.60 from two flags in the catalogue: 118 set and 108 not. The wiki's page on
  the Three Fingers reads as if a player can also take the flame of frenzy after the burning. Then both flags are
  set, and the rules for `burnt` and for `forsaken` both say no. So `burnt` has to be remembered from the moment it
  is seen.
- **Steps without a match:** those that rest on a talk alone, which our own lead file does not name.

## What would make them sure

1. **Which item each number from 400000 on belongs to.** Quarry can read it on the owner's PC as numbers (y1.60, its
   last point). It would settle the 21 rows here that rest on items.
2. **The watch in the owner's game.** If it notes when any of the 171 numbers changes, playing a quest confirms its
   steps in passing, and shows which are taken back.

## Words for the items (for Quarry, before any run)

The owner has allowed the run (Quarry's 26). Each word is a whole word that the item's English name should hold.
**Please ask every number of a row for every set of words in it**, not only the one that this sheet guesses: the
whole order of a road is then settled at once, and a wrong guess shows itself.

| Whose | Numbers | Words | What a match settles |
|---|---|---|---|
| Ranni | 400391, 400394, 400393 | inverted, statue | `ranni.blade_given` |
|  | the same | palace, key | `ranni.shadow_dead` |
|  | the same | moon, greatsword | `ranni.pledged` |
| Tanith | 400090, 400072 to 400078, 400293 | drawing, key | `tanith.joined` |
|  | the same | letter, volcano | the first letter picked up, a little before `tanith.first_letter` |
|  | the same | magma, shot | the first hunt's reward, which proves `tanith.first_letter` |
|  | the same | serpentbone | `tanith.lord_told` |
|  | the same | cameo | `tanith.audience_offered` |
|  | the same | tonic | `tanith.draught_given`, which has no number so far |
| Varré | 400030, 400031, 400032, 400033, 400037 | medal | `varre.knighted` |
|  | the same | favor | `varre.last_trial` |
| Sellen | 400100, 400430, 400440, 400107 | sealbreaker | `sellen.first_master_told` |
|  | the same | primal, glintstone | `sellen.stone_given` |
|  | the same | glintstone, kris | `sellen.took_academy` |
| Seluvis | 400140, 400143, 400145, 400148 | potion | `seluvis.potion_given` |
|  | the same | introduction | `seluvis.letter_given` |
|  | the same | amber, draught | `seluvis.draught_made` |
| Patches | 400181, 400182, 400189 | letter, patches | `patches.contract` |
| Bernahl | 400290, 400291, 400294 | letter, bernahl | `bernahl.hunt_offered` |
|  | the same | fury | `bernahl.hunt_done` |
| Fia | 400333, 400331 | knifeprint, clue | `fia.clue` |
|  | the same | weathered, dagger | `fia.dagger_given` |
| Gowry and Millicent | 400310, 400312, 400320, 400323, 400324 | secret | the note, given before `gowry.needle_in`: no use for that step |
|  | the same | unalloyed, needle | `gowry.needle_in`, or the needle given back at the very end |
|  | the same | heirloom | proves `millicent.healed` |
|  | the same | insignia | `millicent.sisters_beaten` |
|  | the same | prosthesis | the other end of her road: it must not be read as `sisters_beaten` |
| Melina | not known | rold, medallion | `melina.token_given` |

**Two items are picked up and not handed over.** The sword of `ranni.pledged` lies where she stood, and the letters
of the manor lie on a table. So the sword's number can come long after the ring, or never, if the Tarnished walks
past it.

## What went in (2026-12-23, feat/lore 6b24d5eb)

The Engine session agreed to the three groups (K537). **21 of the 22 are in the catalogue**, with two proof rows
that follow: the witch was met in her tower if she sent the Tarnished away or took them into service, and the blind
traveller was told what the grapes are if she stands anywhere later, since her quest goes no further until she is
told.

**`melina.accord` waits for the Engine's own commit.** Its number is as LIKELY as the others, but none of her later
steps has one. With it alone she would stand at every grace for the rest of the journey: after she has taken her
leave in the capital, after the flame of frenzy, and after the fire. So the Engine adds it together with `burnt` and
`forsaken`, each made of two flags (K542). Her leave needs no number: her stage `parted` asks whether the Tarnished
has stood in the capital. She then stays silent until `token_given` has a number.

**Steps with a gap after them.** The game takes a stage's number back at the next stage. Where that next one has no
number yet, the character fell back to the first stage of the quest, as if nothing had happened. Since the Engine's
yes (K542) such stages ask `passed()` and not `flag()`, and keep the last step that EldenNet saw: Jerren, Hyetta,
Fia, Millicent, Corhyn, Ranni, Boc and Melina, and also Alexander at the tunnel and Patches at the lake, after whom
the game has a step that is none of ours. The last stage in the file that holds is the one that counts, so a file's
stages stand in the order of the road. Of 3,029 pairs of a character and a test state, one changed: Melina in the
capital, where she is silent now.

## What the game's items say (2026-12-23, Quarry's y1.62)

The owner's two jobs (en-0071, en-0072) checked the 21 rows that rest on an item. **Nine held and twelve did not**,
so matching by order alone was right in fewer than half of them. This table takes the place of those rows above.

| Step | Number | What the items say |
|---|---|---|
| `ranni.blade_given` | 400391 | holds |
| `ranni.pledged` | 400393 | holds; the sword is picked up, so it can come long after the ring |
| `varre.knighted` | 400032 | holds |
| `seluvis.potion_given` | 400140 | holds |
| `seluvis.letter_given` | 400143 | holds |
| `seluvis.draught_made` | **400145** | 400148 was wrong |
| `bernahl.hunt_offered` | 400290 | holds |
| `bernahl.hunt_done` | 400291 | holds |
| `fia.dagger_given` | 400331 | holds |
| `gowry.needle_in` | 400310 | holds: the needle, not the note |
| `tanith.lord_told` | **400077** | 400075 was wrong |
| `tanith.audience_offered` | **400078** | 400077 was wrong |
| `sellen.stone_given` | **400100** | 400440 was wrong |
| `melina.token_given` | **400001** | new: the medallion |

- **Out until the last job:** `tanith.joined` (LIKELY 400072) and `tanith.first_letter` (LIKELY 400076), by order
  and not asked; `ranni.shadow_dead`, `sellen.first_master_told`, `sellen.took_academy`, `patches.contract`,
  `fia.clue` and `millicent.sisters_beaten`, whose numbers were wrong and whose right ones are not known.
- **`varre.last_trial`** needs no item: it has its stage.
- **`sellen.stone_given`** should stay out although its number is known. In that stage she is mute, being in the
  stone. Neither her new body nor the library has a number, so she would stay mute for the rest of the journey.
- **The 24 stage numbers** are each taken back by the event of their own block, as was thought. The stages that ask
  `passed()` are right for that reason.

## The second look at the items (2026-12-23, Quarry's y1.64)

28 of the 31 items asked for by their names' words were found, each with its flag. All 28 numbers are in the shipped
catalogue since feat/lore 3fc505ec; the 13 of y1.62 went in with f7be26e9. The table with every remark is Quarry's.

- **Seven are LIKELY** and say so in the catalogue: ranni.body_seen, ranni.bell_given, millicent.sisters_beaten,
  gurranq.calmed, kenneth.fort_retaken, yura.at_gate, boggart.prawn_seller.
- **Three can be set without the step:** albus.token_given, irina.letter_taken and boggart.prawn_seller, LIKELY by
  taking the thing from the body. The person is dead then and talks no more; a line of someone else's that asks for
  the step would be wrong.
- **gurranq.calmed is the fifth gift,** so between the fit's end and the next root he refuses talk. A refusal, not a
  wrong word.
- **sellen.took_academy has no later number,** so once she is changed she still counts as talking. To be mended with
  sellen.changed.
- **The shadow's fall proves the doll's first answer** (`ranni.doll_answered`): the shadow comes only on her errand.
- **Not found:** the weapon for yura.dying, and the gestures for kale.howl_told and thops.key_given. Quarry asks for
  the weapon by its number next.

**The doll waits for her first dialogue (the owner, 2026-12-24, O244).** `ranni.doll_found` (400394) does not open
her. Her first answer, `ranni.doll_answered`, still needs its number. No lead has one: none of her nine steps in the
leads lies between the doll and the fight after it. Two ways to it: a watch on flags while a player hears that
dialogue, or the number of the game's own line, if the engine can read which line is being spoken. The second would
serve every step that is a talk.

## For the next run: more steps that hand something over (2026-12-23)

Read off the wiki's pages of the characters and of the items. Each is a step that still has no number.

| Step | Item | How | To mind |
|---|---|---|---|
| `gurranq.leaving` | Ancient Dragon Smithing Stone | handed over for the ninth root | LIKELY 400230, by his row that runs downwards; he drops it as well when killed |
| `jerren.hunt_done` | Ancient Dragon Smithing Stone | handed over after the fight at the library | |
| `latenna.errand_done` | Somber Ancient Dragon Smithing Stone | handed over in the hidden snowfield | near 400410, LIKELY |
| `rogier.named` | Black Knifeprint | handed back once he has read it | the same thing is picked up earlier, in a catacomb |
| `seluvis.cellar_owned` | the Finger Maiden Therolina's puppet or the Jarwight's, at the player's choice | handed over when asked about the cellar | one flag each, or one for both; the others are only sold |
| `seluvis.scheme`, as its proof | Magic Scorpion Charm | handed over for the amber shard | comes after the plan is told |
| `jar_bairn.after_raid` | Diallos's Mask, Numen's Rune | picked up in the jars' village, m60_39_44 | the mask falls as well when he is killed |
| `sellen.changed` | Witch's Glintstone Crown | picked up beside her, m14_00 | the other ending gives it by the fight |
| `boggart.dying` | Seedbed Curse | picked up from his body, m60_44_52 | one of several |
| `devin.gone` | Inseparable Sword | picked up in the deep roots, m12_03 | would prove devin.avenged |

**Two need no item.** `yura.dragon_dead` is the fall of the lake's dragon, 1043360800 (FACT for the fall,
`great-fights.json`), and can go in as it is. `edgar.released` is the fall of the castle's beast, 1043300800 or
9180, and must wait for `edgar.at_body`. With the first alone he would stand at his daughter's body and speak of
going to her.

**Not a step's item:** the twig Edgar gives is for the first talk, not for the letter.

**Three may rest on a death (2026-12-24).** The leads give every character a flag for being dead, the fourth of
their block (`leads/npc-flags.json`). If a death in the quest sets it as well, and not only a killing by the player,
it tells a step of someone else:

| Step | Death flag | Only with |
|---|---|---|
| `jar_bairn.after_raid` | the knight's, 3443 | `diallos.dying` passed, the general fallen |
| `gowry.bereft` | the girl's, 4183 | `millicent.healed` passed |
| `jerren.hunt_done` | the sorceress's, 3463 | `jerren.at_the_body` passed |

To ask in en-0075: which events set 3443, 4183 and 3463 (within DP44 and DP48). The blind daughter has no block of
her own in the leads, so `edgar.at_body` waits for the body.

**Stages that can go stale.** With a number for a stage and none for the next on the same ground, the first goes on
after its time. Of the 23 such stages found by a script, one said something false by then: the jars' child told of
the knight that he lies badly hurt. It now says that he was badly hurt, which holds after his death too. The others
stay true, or no worse than the stage before them. `bernahl.hunt_done` gives way to the lord's fall, since the hunt
proves that he had joined the house.

**Lines kept shut by a "not yet" (2026-12-24).** A condition that asks that a step has not come is Unknown while
that step has no number, and the line stays shut in the game although the tests show it. Two such lines rested on
steps that can be read by now, or will be soon, and open again: Melina's own story, and Ranni's line on her first
body. Before the stage of the missing step only the order of the stages is asked, since `since()` can always be
read. The stages `plateau_told` and `past_told` ask `passed()` for the same reason.

**Still shut:** Tanith's line on the draught (it waits for `tanith.daughter_forgot` and `tanith.daughter_dead`;
without the "not yet" her lines pass the 80 words of KN7), and those whose own step has no number either: Nepheli
heartsick, Roderika the newcomer, and three more of Tanith's on her daughter. DP50 may give their numbers.

**A line of level 2 or 3 asks for more (2026-12-24, Engine Support's KN16).** It opens only if every step that its
criterion names can be read, and every step in the condition of the stage the character stands in, also where an
"or" would let it pass (MEM §7.4). So the "or" that let Iji's and the jar child's stages be read from others' steps
(K548) opened the stages and kept their lines of level 2 shut.

**Mended:** the other's step is now a proof in the catalogue, and the stage asks `passed()` of its own step.
`iji.in_service` is proved by `ranni.in_service`, `jar_bairn.keeper_come` by `diallos.in_jarburg`,
`jar_bairn.raided` by `diallos.dying`; Gowry's row was there already. That opens three lines of Iji's (whom he
serves, the hidden city, his lady's childhood) and two of the child's. Ranni's line on her first body stands as two
criteria, since one with an "or" stays shut at level 3. Melina's `hold_shown` keeps its "or": no line of level 2
rests on it.

**The rule for a new row:** a step told by another character's step goes into `proved_by`, never into an "or" of the
stage.

**Checked as the game sees it.** A test state reads a step without a number as "not set", the game as Unknown, so a
test can show a line open that stays shut in play. A state with `unproved = [...]` over all 107 steps without a
number reads as the game does. Eight such states, the content before against after: Iji's three lines open, the
child's two and the library's `living_jars#poachers`, Ranni's line on her body, and in her star's stage four she had
never had in the game: the news of the general and of the star, his fate, and the stars that move again. Nothing
closed.

**The way to the doll's first dialogue** (from the wiki's page on her, in our words): the general in Caelid beaten;
the hidden city's treasure brought to Ranni in her tower; she is gone, and the tower beside hers is open; at its top
a portal leads under the earth, where the doll lies in an open stone coffin close by; at the grace of Ainsel River
Main the list has an entry for speaking to the doll; the third time it is chosen, she answers. A save made at that
grace, with the doll taken and the entry not yet chosen, serves a round.

**The same for everyone (2026-12-24, on feat/lore 4d5439a9).** Two sweeps, each state read both ways. The first: the
95 test states that differ once the steps without a number are taken out, for all 128 characters. On the content
before the change it finds eight lines, on the content after it none. The second: for each of the 44 characters with
stages, every stage that can be read, early in a journey and late in it, with and without the character's other
steps, 632 states. It finds three lines that the tests show and the game keeps shut:

| Line | Shut in the game | Waits for |
|---|---|---|
| Tanith, `draught_given` | always | `tanith.daughter_forgot`, `tanith.daughter_dead` |
| Melina, `story` | from the capital to the forge; she is met only from the refused door on | `melina.plateau_told` |
| Ranni, `body` | from the shadow's fall, so for the doll after the ring too | `ranni.past_told` |

None of them can simply stand beside the line that follows it: together they pass the 80 words (Ranni's come to
104). The last two wait for a talk of the game's own, and mend themselves once such a talk can be told by itself
(O244). For Ranni that means her second talk below as well as her first: at Nokstella's grace she tells her past,
and at the basin by the waterfall there is one more.

## Read in the scripts (2026-12-24, y1.65)

Quarry's runs en-0075 (items) and en-0076 (what switches each body on) are back. A character's body at a place asks
for the stage of their quest, so the place tells which step a stage is. This table replaces the matches above
wherever the two differ. None of it is seen in play yet.

| Step | Number now | Before | Told by | How sure |
|---|---|---|---|---|
| `boc.reborn` | 3949 | none | body | LIKELY |
| `alexander.festival` | 3667 | 3668 | body | as read |
| `alexander.on_field` | 3668 | new row | body | as read |
| `blaidd.darriwil` | 3607 | 3606 | body | LIKELY |
| `blaidd.sworn` | 3609 | 3607 | body | as read |
| `blaidd.searching` | 3610 | 3608 | body | as read |
| `blaidd.festival_wait` | 3611 | 3609 | body | as read |
| `blaidd.at_castle` | 3612 | new row | body | as read |
| `blaidd.after_star` | 3613 | 3610 | body | as read |
| `blaidd.imprisoned` | 3615 | 3611 | body | as read |
| `blaidd.mad` | 3617 | 3612 | body | as read |
| `rogier.named` | 400357 | none | item | as read |
| `devin.avenged` | 4066 | none | body | as read |
| `devin.gone` | 400348 | none | item | as read |
| `roderika.in_hold` | 3707 | none | body | as read |
| `roderika.tuner` | 3708 | none | body | as read |
| `roderika.settled` | 3709 | new row | body | as read |
| `nepheli.at_village` | 4227 | none | body | as read |
| `nepheli.heartsick` | 4228 | none | body | as read |
| `corhyn.in_capital` | 4208 | none | body | as read |
| `corhyn.riddle_answered` | 4209 | none | body | as read |
| `corhyn.not_gone` | 11009554 | new row | body | as read |
| `corhyn.in_snow` | 4209 | 4210 | body | as read |
| `corhyn.in_ash` | 4210 | 4211 | body | as read |
| `corhyn.lost` | 4211 | none | body | LIKELY |
| `gostoc.in_court` | 3270 | none | body | LIKELY |
| `edgar.released` | 1043300800 | none | item | as read |
| `edgar.at_body` | 3408 | none | body | as read |
| `hyetta.at_bellum` | 3391 | none | body | as read |
| `hyetta.at_door` | 3392 | none | body | as read |
| `sellen.took_academy` | 3468 | 400101 | body | as read |
| `sellen.blade_given` | 400101 | new row | item | as read |
| `sellen.changed` | 3469 | none | body | as read |
| `rya.on_plateau` | 3426 | none | body | as read |
| `rya.at_home` | 3427 | none | body | LIKELY |
| `rya.asks_death` | 3429 | none | body | as read |
| `rya.woken` | 3430 | none | body | LIKELY |
| `diallos.at_body` | 3446 | none | body | as read |
| `diallos.learned` | 3447 | none | body | as read |
| `diallos.joined` | 3448 | 3449 | body | as read |
| `diallos.in_house` | 3449 | new row | body | as read |
| `bernahl.at_manor` | 3886 | none | body | as read |
| `boggart.at_moat` | 4146 | none | body | as read |
| `boggart.dying` | 4147 | none | body | as read |
| `gowry.bereft` | 4183 | none | body | LIKELY |
| `millicent.at_shack` | 4187 | none | body | as read |
| `millicent.on_plateau` | 1050389266 | none | body | as read |
| `millicent.went_on` | 4197 | new row | body | as read |
| `millicent.at_windmill` | 4188 | none | body | as read |
| `millicent.in_snows` | 4189 | none | body | as read |
| `millicent.at_tree` | 4190 | none | body | as read |
| `jar_bairn.after_raid` | 3443 | none | body | LIKELY |
| `yura.dying` | 3630 | none | body | as read |
| `seluvis.scheme` | 400141 | none | item | as read |
| `latenna.errand_done` | 4106 | none | body | as read |
| `jerren.herald` | 3366 | none | body | LIKELY |
| `jerren.hunt_done` | 3371 | none | body | as read |
| `gurranq.leaving` | 400230 | none | item | LIKELY |
| `prisoner.freed` | 35009315 | none | body | LIKELY |
| `prisoner.asks_curses` | 4248 | none | body | LIKELY |

**Ten of the older numbers were wrong:** seven of Blaidd's, two of Corhyn's and one of Alexander's. They came from
the older labels of ER07 §4.5, which sit a step or two off for these three. `diallos.joined` and
`sellen.took_academy` had a number of a later moment, which stays as a helper row.

**The stages ask `passed()` now, for all of these.** Some numbers between two steps switch no body the list knows,
and with `flag()` a character would fall back to the first stage at each of them. Every number was tried held alone
against the shipped catalogue, and each gives its own stage, with three exceptions on purpose: 3443 is the young
knight's death and counts for the jars' child only after the raid, 4210 waits for the burnt tree, and 11009554 says
nothing without 4209.

**Two numbers for one step** have a helper row that proves the step: Blaidd at the castle, Diallos in the house,
Roderika at her trade, Alexander on the field, Millicent on the plateau, Sellen's blade. `corhyn.not_gone`
(11009554) tells the riddle's answer in the capital from the snow, since both are 4209.

**Left out, with why.** Sellen's true body, her stone and the puppet: her bodies ask for 1034509256 and 1041339259
as well, and if the first were matched wrongly she would be mute until the academy. The stages 3370 and 3372
(Jerren), 3428 (Rya), 3566 to 3568 (Seluvis), 3765 to 3768 (Iji), 3825 to 3828 (the jars' child), 3907 to 3909
(Rogier), 4045 to 4047 (D) and 4165 to 4171 (Gowry): one body stands in one place for several of them, so the talk
scripts must tell. The puppets asked about were not found.

**Two texts outlast their moment** until the next step has a number of its own. `rya.asks_death` holds on once the
draught is given, so she can be talked to, and asks for death, while the game shows her asleep (`rya.forgotten` is
wanted). `nepheli.heartsick` holds on once she has the ashes, until she is lord (`nepheli.restored` is wanted). Both
are on the list for the talk scripts and should be read among the first. The other new stages with an unread step
after them were read too, and stay true: Millicent on the plateau, Rogier with the name, Rya at home.

**In all,** 160 of the 201 stages after a character's first can be read, counting the three rows for Melina that the
Engine adds. It was 112 on 4d5439a9, counted the same way, wrong numbers included. The other 41 wait, most of them
for a talk.

## For the talk scripts (2026-12-24)

The owner has allowed a reading of the game's talk scripts, as the Engine reports it (K574): flags by number, no
text and no number of a line. [B59-talk-steps.json](B59-talk-steps.json) is the list for its first job: 61 steps
without a number, of 26 characters, and 148 flags to look for (102 steps before y1.65 came in). Three more steps
need nothing, as the Engine has their numbers (Melina's accord, forsaken and burnt), and two are regions.

**The flags are places to look, not matches.** Most are the open stage numbers of a character's block in the lead
file. For Ranni, Iji and Latenna, who have more steps than open numbers, a longer part of the block is taken;
for Ranni the open numbers beside her two at the tower as well. Melina's part of the list, 4681 to 4699, rests on
4680 being the first of a block of twenty like the others.

**Two may stand elsewhere:** speaking to the doll is an entry in a grace's own list, and Melina comes at graces and
has no body in the census. So both talks may belong to the script of the grace and to no character's.

**How a match will be judged.** By the order of the steps: a step's flag should ask for the one before it, or be
asked for by the one after it, and the numbers known already are the fixed points. `by` in the file says how we
think a step is set, by a talk, by an event or by either; it is our guess.

[B59-as-the-game.py](B59-as-the-game.py) is the script behind the 632 states above.

## Read in the talks (2026-12-24, y1.68)

Quarry's runs en-0077 and en-0078 read all 358 talk scripts. No talk sets a character's stage: a talk sets a flag of
its own, and an event LIKELY waits for it. Only Ranni's talk in her tower tells steps of this sheet, by what it asks
for before each. It replaces the two rows on her tower in the first table.

| Step | Number now | Before | What the talk shows | How sure |
|---|---|---|---|---|
| `ranni.sent_away` | 1034509405 | none | Set when the Tarnished comes on an errand from the Hold and is not in her service | LIKELY |
| `ranni.met_in_tower` | 1034509411 | 1034509410 | Her offer declined, and the same offer opens again; the two other steps prove the meeting too | LIKELY |
| `ranni.in_service` | 1034509410 | 1034509416 | Her offer taken; what she says in service comes after it | LIKELY |

1034509416 is a later talk in the tower, and what it means isn't known, so no step has it. The doll's two talks set none
of the flags asked for. `millicent.on_plateau` is set in two talks, as filed.

Of the 201 stages that follow a character's first, 161 can be read now and 40 wait. The owner has allowed two more looks
(DP53: what an event asks before it sets a stage; DP54: every flag of ten talks). The talks asked for in DP54 are
the doll's two, Ranni in her tower, D, Rogier, Boc, Edgar, Kalé and Tanith. Melina's was asked for too, but no script
that was read holds it (y1.69).

## Read in the events and the talks (2026-12-24, y1.69 and y1.70)

y1.69 tells what each stage waits for: the stage before it and one more flag, mostly one that a talk sets. A stage is
taken back at the next one, and that flag isn't. So a step that something was told or given takes the talk's flag, and
a step of where somebody is, or in what state, takes the stage. Each number below was set beside the order of the
steps in the game before it was taken.

| Step | Number | Why this one | How sure |
|---|---|---|---|
| `kale.howl_told` | 1042369328 | Set beside the gesture he teaches with it, and it closes the choice | LIKELY |
| `d.deathroot_shown` | 1045399205 | In his list right before the next one. Neither proves the other: the next can be set while this one is clear, on two ways of seven, and the rest is not looked at yet (Quarry's 45) | LIKELY |
| `d.way_marked` | 1045399206 | His offer taken: he goes to the Hold after it. The same flag by the village and in the Hold | LIKELY |
| `d.comrade` | 1051439205 | The beast clergyman has spoken with the Tarnished, which D asks | LIKELY |
| `rogier.counsel` | 11109518 | His talk in the Hold sets it, and Ranni waits for it before she takes in one she sent away | LIKELY |
| `rogier.sleeping` | 11109532 | The talk after which he is found asleep | LIKELY |
| `rogier.asleep`, a new step | 3908 | The stage itself: also once Ranni has slept, or the forge is reached | LIKELY |
| `nepheli.restored` | 11109921 | Without it she leaves once the lord of the crumbling city falls, as in the game | LIKELY |
| `corhyn.draught_offered` | 1051569361 | With it he is lost, 4211; without it he sits in the ash, 4210 | LIKELY |
| `edgar.letter_read` | 1043319206 | His second stage waits for it | LIKELY |
| `hyetta.told` | 1038439209 | The last talk before she goes to the church in the north | LIKELY |
| `sellen.in_puppet` | 1034509256 | Said by the body behind the manor | LIKELY |
| `sellen.stone_given` | 400100 | The number of the table on her items. It was left out only while the puppet had none | LIKELY |
| `thops.key_given` | 1039399220 | He goes to the academy after it | LIKELY |
| `rya.true_shape`, `tanith.daughter_seen` | 16009306 | The first of four that Tanith's talk asks, in the order of our four lines | LIKELY |
| `rya.hint_ready` | 3428 | The stage after it: she speaks of noises at the next visit | LIKELY |
| `tanith.daughter_troubles` | 16009315 | The second of the four | LIKELY |
| `rya.forgotten`, `tanith.daughter_forgot` | 16009327 | The third | LIKELY |
| `tanith.daughter_dead` | 3423 | The fourth: the flag of her death, as 3903 is Rogier's | LIKELY |
| `gowry.girl_healed` | 1050389255 | His stage and hers both wait for it | LIKELY |
| `gowry.back` | 1050389266 | The number of `millicent.on_plateau`: he is back once she has gone north | LIKELY |
| `gowry.weeping` | 1050389227 | He has told what he wants done. One of two flags that a late stage of hers at the tree waits for | LIKELY |
| `millicent.armed` | 1038519257 | Her stage at the windmill waits for it | LIKELY |
| `iji.told_of_death` | 1034499242 | His last talk; he is dead at the next visit | LIKELY |
| `ranni.asleep` | 3748 | The stage, and not 1034509416, for she is awake when she gives the warning | LIKELY |
| `ranni.drugged` | 1034509425 | Set with 1034509424 by the draught. That it is cleared once she forgives is SPECULATION | LIKELY |
| `ranni.doll_answered` | 12019271 | The first of the doll's two talks was heard | LIKELY |
| `boc.told_beautiful` | 1039409260 | It closes both of his other ends, and its choice opens once a flag nearby is set by an event | LIKELY |
| `devin.armed` | 4077 | His stage over the companion waits for it | LIKELY |
| `prisoner.asks_curses` | 11109959 | It had 4248, which comes with the moat's fight, before he asks | LIKELY |

**Read otherwise than y1.69 first had it** (Quarry agrees, and says so there): 11109625 is the dagger given to D, for
his death follows on it; 11109659 is Gideon's first greeting, since his next stage waits for it with the first Great
Rune; 11109506 is Rogier's second errand, the witch's mark, and not his first.

**Changed in the stages:** Rogier has one more, `asleep`, in which nobody can talk to him. Ranni's `drugged` asks her
one flag alone, and `ranni.absolved` is gone, as no step needs it. What the Hold knows of Rogier has a line for his
sleep, and the line on Nepheli's low spirits ends once she is given the ashes.

**Tried** on the joined tree 5d019e01 (2026-12-24): every test passes, the lint finds nothing, and none of the packs
V11b, V14b, V18, V21, V22 and V23 changes by a word. They go in once that tree has landed. The numbers of what the
talks ask and set are Quarry's to keep; only the steps matched here are told.

**Still without a number,** 21 of 202 stages: Boc with the golden needle; Enia once the tree has refused; Gideon after
his servant's attack and after his ward's leaving; Gostoc found out; Hewg's task; Iji's first word of the half-wolf,
the gaol and the letting out; the jars' child asked and asleep; Latenna's two in the snow; Melina's three; the doll's
second telling; Rogier's first errand; Sellen asking for her true body; and Seluvis's two. The next run looks at Enia,
Gideon, the prisoner's body and the doll's second talk (Quarry's 43 and y1.70).

**Later, 2026-12-24 (Quarry's 49).** The batch is in, with two more numbers from the next run: `enia.refused` and
`prisoner.potion`, both LIKELY. So 33 steps got a number, and the game can read 181 of the 202 stages after a first one,
161 of 201 before. The doll's three talks keep none until the watch on them is back; her two that a flag is known for
don't wait for each other. D's two flags don't prove each other either. Latenna's two in the snow are her voice with no
body there, and no flag for them is known.

**Later the same day (Quarry's 51 and 52).** Thirteen more, each LIKELY by its talk's script:

| Step | Number | Note |
|---|---|---|
| `sellen.at_body` | 1044369221 | once the general has fallen |
| `hewg.task_named` | 11109206 | after any of six great foes |
| `iji.sent_by_wolf` | 1034499212 | |
| `iji.wolf_gaoled` | 1044359255 | set by the half-wolf's own talk in the gaol; read only while he sits there (`blaidd.imprisoned`) |
| `gideon.ambush_done` | 11109656 | an event of the Hold: the attack is over |
| `gideon.cast_out` | 11109923 | set by his ward's own talk |
| `gostoc.caught` | 10009356 | |
| `seluvis.pupil` | 1034509312 | |
| `melina.plateau_told` | 1038509251 or 1038509252 | set under the same terms: the second has a row of its own and proves the first |
| `melina.own_choice` | 11009276 | the talk that waits for the voice in the hunter's body |
| `melina.at_forge` | 1054539216 | |
| `jar_bairn.asked` | 1039449255 | the end of its first talk |
| `jar_bairn.awake` | 3826 | in place of `jar_bairn.asleep`: the child sleeps from its first talk until then |

The witch's forgiveness is borne out: 1034509425 is cleared then. So the game can read 194 of the 202 stages. The eight
that are left: the seamster's needle, which no lasting flag tells; the archer's two in the snow; the sorcerer's first
errand; Seluvis on his cellar; the doll's two, which wait for the watch on them; and Iji told of the release (below).

**Iji and the release: a step that no source tells of.** The wiki's pages on him and on the half-wolf give two talks:
why the half-wolf is in the gaol, and the news of his death. The shock, the mistake owned and the hope to be forgiven
all stand in the second. Our `wolf_freed` had them as a talk of its own, on being told of the release. Quarry offered
1034499241 for it; by the wiki that is the answer to the first talk. So `wolf_freed` gets no number, and its words
belong to `told_of_death`: sheet B67.

**From play, 2026-12-24** (Lodestar's round 45, told by the Engine session; its record is still to be read here):

| Step | Number | |
|---|---|---|
| `ranni.doll_answered` | 12019271 | two characters who have heard the doll have it, one who has not lacks it. LIKELY until the record is read |
| `ranni.past_told` | 12019260 | one of those two has it, so the talk can be passed by |
| `ranni.wolf_told` | 12019265 | neither has it; by her talk it asks that the half-wolf was met. Not seen in play |
| `ranni.bell_given` | 1042369407, before 60110 | set with her gift at the church |

- **Why the bell's number changes.** 60110 is the bell's own. By the wiki's pages on the bell and on the twin husks, the
  husks sell it to one who missed her at the church. If a bought bell sets 60110 too, she would say "the witch who gave
  this Tarnished a bell was you" to one she never met there. The new number goes with the gift itself.
- **No stage waits for a talk that can be passed by.** `past_told` is a stage of its own between the doll's first answer
  and the shadow's fall, and both of those have numbers of their own.

*Later the same day:* the record is on docs/lodestar and read. It bears out these four rows as they stand. 60110 and
1042369407 came in one look, and no character had one without the other, so that a bought bell sets 60110 still rests
on the wiki. What more it says of our steps, and a new one for her order, is in sheet B72.
