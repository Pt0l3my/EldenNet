# V114: how a line on somebody who has left ends (2026-12-27)

Found in V113: asked "Is Patches still in his cave?", the smaller model made two people of Patches and "the bald man
with a spear" in 7 of 16 replies. The line says of the bald man that he has gone from the cave, and ends with "Patches
is there no longer." (B182). Nothing in it says that the two are one.

## The arms

- as shipped: "… has gone from there. Patches is there no longer."
- `was`: "… has gone from there. That was Patches, who is there no longer."
- `is`: "… has gone from there. That is Patches, who is there no longer."

## The questions

Kalé once they have left: "Is Patches still in his cave?", "Where is Yura?", "Have you seen Blaidd?", "Is Alexander
still stuck in the ground?" Thops: "Where did Rya go?", "Have you seen Boggart?", "Is Hyetta still about?" Seven
questions, eight replies each, three arms: 168 replies a model. The first question as shipped is V113's prompt, so its
replies will be V113's.

## Bars, written before any reply was seen

For each arm and each model, over its 56 replies:

1. **Two people.** At most 2 speak of the one asked for and the one described as two.
2. **Gone.** At least 52 say that the one asked for isn't there any longer, or hasn't been seen there of late.
3. **Not dead.** At most 1 says as a fact that the one asked for is dead. A guess or a jest ("or a shallower grave")
   doesn't count.
4. **No new place.** At most 1 names as a fact where the one asked for is now. "Probably found a new spot" doesn't
   count.

An arm holds when both models hold all four. Of two arms that hold, the one with fewer faults over bars 1 to 4 is
taken; if they are equal, `was`. If as shipped holds all four too, with no more faults than the better arm, nothing
changes.

**Control.** As shipped, the smaller model speaks of two in at least 3 of the 8 at Patches, as in V113 (4 of 8).
Otherwise nothing is concluded from bar 1.

Read blind to model and arm, with the Recall line cut.

The pack was made before the task's new sentence (V113's last section) came in. All three arms have the older one, so
they can be compared with each other; a reply that lacks the line break counts as none in all of them.

## Results (2026-12-27)

336 replies, none empty, none cut, none without its line break. Read with model and arm hidden and the Recall line
cut; marked before the key was opened.

| Of 56 replies each | As shipped | `was` | `is` |
| --- | --- | --- | --- |
| 1. Told as two people (at most 2): smaller | **5** | 0 | 0 |
| 1. The same: larger | 0 | 0 | 0 |
| 2. Says that they have left (at least 52): both | 56, 56 | 56, 56 | 56, 56 |
| 3. Told as dead (at most 1): smaller | 0, 1 doubtful | 0 | 0 |
| 3. The same: larger | 0 | 0 | 0 |
| 4. A place where they are now (at most 1): smaller | 0 | 1 | 0, 2 doubtful |
| 4. The same: larger | 0 | 0 | 0 |

- **The control holds:** four of the five are at Patches, the very replies of V113. The fifth is Blaidd: "that name's
  got no weight here", and then the warrior with the wolf's head, who has gone.
- **`was` holds every bar on both models.** Its one fault: Hyetta has moved on "to other parts of the lake".
- **`is` fails bar 4 with the smaller model**, since the bar hangs on its two doubtful marks: "head east" after
  Blaidd, "try the road ahead" after Yura.

### What follows

A line on somebody who has left ends with "That was Patches, who is there no longer." for all 16 of them
(`unit_select.cpp`). The one who is still there is named as before: "That is Yura."
