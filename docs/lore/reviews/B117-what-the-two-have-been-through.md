# B117: what the two have been through

**For:** the Engine session, as second reader. **Files:** 16 people's own files under
`knowledge/npcs/`, Boggart's road and Gowry's style in the personas, on `feat/lore`. **By:** Lore, 2026-12-25.

## The fault

Past somebody's first stage, and with no talk remembered, the prompt says: "What has passed between you and this
Tarnished is told above, and you remember no earlier talk with them." I read the late prompts of eight later moments
whole, and saw that the sentence is untrue where nothing above it tells of this Tarnished. A script that goes through
every later stage with talk (188 of them) found 37 such stages, in 20 people. Millicent on the plateau, for one, said
nothing of who had brought her the needle that keeps her alive: the line that tells it stood for one stage only.

## The mend

A line of their own that stays once its stage is over, for what the game has surely seen happen. Each is worded as the
person knows it, and waits on the step itself (`passed(...)`) wherever a player can come to the later stage by a road
that leaves the deed out.

| Who | When | The line | Level | Ground |
| --- | --- | --- | --- | --- |
| alexander `us_freed` | `since('tunnel') && passed('alexander.tunnel')` | It was this Tarnished who knocked you out of the hole you stuck in on your way to the festival. | 2 | wiki: he is stuck near Stormhill and is freed with a blow |
| blaidd `me_first_met` (when asked) | `passed('blaidd.sworn') && passed('blaidd.darriwil')` | When you first met this Tarnished you were hunting Darriwil, a traitor. They fought him, and you have thought well of them since. | 2 | his own stage `after_darriwil` |
| boc `us_tree` | `since('collapsed') && !during('gold_needle')` | It was this Tarnished who broke the spell that had made a small tree of you. | 0 | wiki: the tree near Murkwater, freed by a blow, and the cave only after it |
| corhyn `us_master` | `since('capital') && passed('corhyn.found_master')` | It was this Tarnished who told you where to find the master you were looking for. | 2 | his own stage `found` |
| edgar `us_castle` | `during('bereaved') && passed('edgar.released')` | This Tarnished killed the great misbegotten that held your castle, and so left you free to go to your daughter. | 1 | his own stage `released` |
| fia `us_dagger` | `since('at_the_roots') && passed('fia.by_the_body')` | This Tarnished carried your dagger to the hunter of the dead, and you killed him with it. | 2 | her own stage `farewell` |
| gideon_ofnir `us_rune` | `during('hall_lost')` | You have counted this Tarnished worth your attention since they won a Great Rune, and have been ready to share what you know of the shardbearers with them. | 1 | his own stage `first_rune` |
| gowry `us_needle` | `since('back_trading') && !during('weeping')` | This Tarnished found you the broken needle in the swamp, and took it to the girl once it was mended. | 1 | wiki: he asks for the broken needle, mends it and sends it to her |
| jar_bairn `us_hands` | `since('keeper_come') && passed('jar_bairn.asked')` | You once looked at this Tarnished's hands, to see if they would do to tend the jars. They were too rough. | 1 | his own stage `asked` |
| jerren `us_general` | `since('after_festival')` | It was this Tarnished who brought your general down, and you thank them for it: it was the death you had wished him. | 2 | wiki: his thanks after the festival |
| kenneth_haight `us_fort` | `since('at_fort')` | This Tarnished beat the knight who had taken your fort, and gave it back to you. | 1 | his own stage `fort_retaken` |
| millicent `us_needle` | `since('at_the_shack') && !since('armed')` | The needle that holds back your rot was brought to you by this Tarnished. But for them you would never have left the church. | 1 | her own stage `healed` |
| nepheli_loux `us_ashes` | `since('lord_of_castle') && passed('nepheli.restored')` | When you had lost heart, this Tarnished brought you the ashes of a king of the storm's hawks. | 3 | her own stage `restored` |
| rya `us_necklace` | `since('on_plateau') && !since('hidden_way') && passed('rya.invited')` | Out on the lake this Tarnished got your stolen necklace back for you. | 1 | her own stage `invited` |
| yura `us_dragon` | `since('after_gully') && !during('at_gate') && passed('yura.dragon_dead')` | The dragon of the lake died by this Tarnished's hand, and you respect them for it. | 1 | his own stages `dragon_dead` and `at_gate` |
| yura `us_gate` | `since('dying') && passed('yura.at_gate')` | At the academy's gate this Tarnished came into your fight with a Bloody Finger, and helped you end it. | 1 | his own stages `dragon_dead` and `at_gate` |

Reworded, so that the eighty words that a person's own lines may have together are kept, or because the line was the
place for it:

| Where | Now |
| --- | --- |
| `roderika.tuner` | This Tarnished spoke for you to Hewg, the Hold's smith. He teaches you, and you work beside him as the Hold's spirit tuner: you strengthen the ashes that Tarnished bring you. |
| `millicent.armed` | This Tarnished brought you the needle that holds your rot back, and then a made limb to fight with. |
| `fia.roots`, its opening | The dead prince who lies here beside you is Godwyn. You are his companion, and name him openly. |
| Boggart's road at the moat | You trade now in the capital's outer moat. This Tarnished bought shellfish from you by the lake, and you will warn them of a man you dread, the Dung Eater. |
| Gowry's style (rule V15: no sound in a voice field) | "Sigh before you ask." is now "Ask as if reluctant." |

Blaidd's own lines stand near the eighty already, so his is a note for when he is asked. In a built talk the question
"Do you remember when we first met?" brings it, at the head of what he knows.

## The 14 that still say nothing

Corhyn seeking; Diallos over his servant, after he learns who killed her, in the house, in Jarburg and dying; Jerren
before the festival; Kalé after he has told of the howling; Nepheli back at the Hold, at the village and with the heart
gone out of her; Patches by the lake; Roderika by the fire; Rogier at the Hold. For these I know of no deed of the
player's that the game has surely seen by then: they have met, or may have, and no more. A line would be made up.

So the sentence itself was still wrong there. It now reads "You know of this Tarnished only what is told here, and you
remember no earlier talk with them." (`journal.cpp`, with the Engine's yes, K895). The wording I had proposed first, "is
told above", would have been untrue as well: that they fought side by side, or that the Tarnished struck them, stands
below it in the same block. V44's pack carries its prompts whole and has the old sentence in all its arms, so its
comparison stays true.

## Less sure

- Boc's line rests on the wiki, which has him go to the cave after the tree. If play shows him in the cave without it,
  the line goes.
- Corhyn's step has a number that is only LIKELY, and so have Kenneth's `at_fort` and Millicent's `healed`.

## Checked

Read by the Engine session line by line: it stands (K895). Both lints without an error (16 known warnings), 124 of 124
tests, 1,046 core cases, the bindings and the encyclopedia without a fault. Not tried on a model.
