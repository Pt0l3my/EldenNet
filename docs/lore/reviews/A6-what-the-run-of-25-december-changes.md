# A6: what the owner's run of 25 December changes

Written on 2026-12-25, by Lore, on Quarry's 77 (its log, y1.127 to y1.129: read in the game's scripts; the meanings
LIKELY). **State:** done on feat/lore; for the Engine session's reading, since three of the files are its own.

| Whom it touches | What was wrong | What is done |
|---|---|---|
| **Fia** | Our stage `farewell` waited for the step at which she is gone. While she stands over the dead hunter, a step earlier and with a body of its own, she would still have spoken of a dagger to be returned | A new step `fia.by_the_body` (4126, LIKELY), and the stage reads it. If she leaves because the forge burns, the stage never comes and she never owns to a killing that didn't happen |
| **D's death as the Hold's news** | It hung on her leaving, so it would have been told while he lives, had she left as the forge burns | It reads his own number, `d.dead` |
| **Blaidd** | Passed by at the castle without a word, he is put back to his first place, and our stage held on | Quarry's change taken over as tested: the two stages read `flag()` |
| **Edgar** | The same, by his daughter's body | The same |
| **Lansseax, Adula** | Their falls were left out until it was known what sets the numbers | Three rows: both of Lansseax's, and Adula's 1034420800 alone. The other number is also set as she flies away |

**Left as it is.** The library's line on Blaidd at the festival says that he *came* to the castle. That stays true when
he has gone again.

**Looked at, and nothing to do.** Quarry's list has 70 bodies that talk and wait for a number which no step of ours
names. I read them against our stages: most are first places, and for the later ones our stages hold already. Fia's was
the only one that our stages missed. Alexander in the lava, Jerren's steps and those of Patches, Varré, Bernahl,
Kenneth and Diallos are borne out.

**Test states.** The three late states and the shared `late_on` had Fia gone and said nothing of D. They now hold what
must have gone before: the dagger given, D dead, Fia by the body. In `late_on` D counts as dead, and his list of what
he knows is shorter for it.

**For the second reader.** That body 11100741 stands by D is LIKELY, not read: both bodies' rows end alike, and hers
stands only at 4126. Her first meeting there in play will settle it (`flags/bodies.toml` has the row).
