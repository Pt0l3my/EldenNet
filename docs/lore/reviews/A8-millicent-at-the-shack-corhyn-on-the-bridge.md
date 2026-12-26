# A8: Millicent at the shack, Corhyn on the bridge

Written on 2026-12-25, by Lore, on Quarry's 80 (y1.131; its branch test/still-there 6dd5f3a2). **State:** taken over
unchanged on feat/lore; for the Engine session's reading, since the files are its own.

**What was wrong.** Quarry held every body's exact conditions against our stages, as A6 and A7 did for three people.
Two stages more began too early:

| Whom | What was wrong | What is done |
|---|---|---|
| **Millicent** | `on_plateau` began with the talk in which she says that she is going north. She still stands in the shack then, so EldenNet held her as away until the next load, LIKELY silent right after her goodbye | The stage reads `millicent.went_on` (4197), which that load sets |
| **Corhyn** | With the step of the capital his body still stands on the plateau's bridge while 1040549254 is set. Our stage had him in Leyndell already | A new alias `corhyn.on_bridge`; the stage of the capital waits until it is clear. What sets that number isn't known: LIKELY |

**What comes with it.** The alias in the pilot's catalogue, `millicent.went_on` in one flag state, and a test case of
its own for the two and for Blaidd in the gaol (A7): who says that they go on is still here, in the stage of this
place, until the load.

**The rule behind it.** The game moves a person at a load, not in the talk that sends them on. So a stage of the next
place never begins with that talk's own number. Quarry has looked at the 16 stages that move their person to another
region on such a number, and no other begins too early.
