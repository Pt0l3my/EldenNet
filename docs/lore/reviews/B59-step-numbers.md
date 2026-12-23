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
| `gowry.needle_in` | 400310 | SPECULATION | the mended needle handed back, which comes a little later than the broken one given |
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

- **An item's number says that the item was handed over.** It can come a moment after the step, never before it.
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

## What went in (2026-12-23, feat/lore 6b24d5eb)

The Engine session agreed to the three groups (K537). **21 of the 22 are in the catalogue**, with two proof rows
that follow: the witch was met in her tower if she sent the Tarnished away or took them into service, and the blind
traveller was told what the grapes are if she stands anywhere later, since her quest goes no further until she is
told.

**`melina.accord` waits.** Its number is as LIKELY as the others, but none of her later steps has one. With it alone
she would stand at every grace for the rest of the journey: after she has taken her leave in the capital, after the
flame of frenzy, and after the fire. It goes in together with the flags for `burnt` and `forsaken`, which the Engine
makes out of others, and with one for `parted`. For that the capital's first visit (136) would do: it comes a little
early, and all it costs is her silence. She then stays silent until `token_given` has a number.

**Steps with a gap after them.** The game takes a stage's number back at the next stage. Where that next one has no
number yet, the character falls back to the first stage of the quest, as if nothing had happened. That is no worse
than before, when every stage was unknown, but it can be better: five characters have such gaps (Jerren, Hyetta,
Fia, Millicent and Corhyn). If their stages ask `passed()` instead of `flag()`, they keep the last step that
EldenNet saw. The lint accepts it; the stages are the Engine's, so it is proposed and not done.
