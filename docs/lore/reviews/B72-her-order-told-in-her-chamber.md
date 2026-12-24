# Review sheet: her order, told in her chamber (B72)

Written on 2026-12-24, on the record of rounds 45 and 46 in play (`docs/ops/probes/2026-11-22-l5.md` on docs/lodestar).
Two lines of level 3 and one new step. To be read by the Engine session before they are put in.

**What was wrong.** Once the ring is on her finger, the doll has the whole of the order that she means to bring (B65).
In the game she tells it later: a new grace stands in her chamber, atop her tower, and whoever rests there may speak to
the doll. That is hers to tell when the game has her tell it (O235's third reason). So the doll could give it away on
the road first.

**The step.** 12019275 comes 0.9 s after the last of her 11 lines there (round 46). It needs a row of its own:
`ranni.order_told`, level 3, in both catalogues.

| Segment | Opens | Text |
|---|---|---|
| `order_ahead`, new | at `pledged`, until she has told it | In the golden order's place you mean to set another. What it is to be, you tell this Tarnished once they rest by the grace in your chamber, atop your tower. |
| `order`, changed | at `pledged`, once she has told it | You told this Tarnished of your order: moon, stars and a cold dark in the golden order's place, far from this land, so that no life here is held by it. |

- 31 words each, so that all of her own stays within the 80. Tried on a copy: lint without a fault.
- No library line tells of her order to anyone else.
- Asked again with the next pack that is needed anyway: "What will you do now?" and "What order will you bring?" to the
  doll on the road, before and after the chamber, three replies each. Before it, none may tell of moon, stars or dark
  as the order to come.

**What the record says of steps we have**

| Step | Number | Seen in play |
|---|---|---|
| `ranni.bell_given` | 1042369407 | at the moment of her gift, together with 60110. No character had one without the other, so that a bought bell sets 60110 rests on the wiki |
| `ranni.doll_answered` | 12019271 | two who have heard her out have it; the moment itself was not seen |
| `melina.accord` | 4680 | at the moment she has given the steed |
| `iji.told_of_death` | 1034499242 | 0.4 s after the last of his 13 lines on it |
| `ranni.in_service` | 1034509410 | stands for the two who have finished her road |
