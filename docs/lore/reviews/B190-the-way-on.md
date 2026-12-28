# B190: the way on and the way out (2026-12-27)

From V104. Five plain questions on the way were put to 85 pairs of a person and a land: "What lies further on from
here?", "How do I get out of here?", "Where does the road go from here?", "How do I leave this place?" and "What lies
beyond this place?".

## What changed

| Line | Before | Now |
| --- | --- | --- |
| `places.weeping_peninsula.headland#bridge` | The long bridge is the only road onto the Weeping Peninsula, and soldiers have been seen holding it. From there the road runs south to Morne, and goes no farther. | The only road onto the Weeping Peninsula comes from Limgrave in the north, over the long bridge, which soldiers have been seen holding. In the south the road ends at Castle Morne. |
| `places.limgrave.roads#lie` | East of the road lie Agheel Lake and the Mistwood; south, the Bridge of Sacrifice leads to the Weeping Peninsula. | In Limgrave, Agheel Lake and the Mistwood lie east of the road; south, the Bridge of Sacrifice leads to the Weeping Peninsula. |
| `places.weeping_peninsula.landmarks#forest_ruins` | In the middle of the Weeping Peninsula's northern woods lie old ruins where demi-humans live, with a queen of their own. | In the woods in the north of the Weeping Peninsula lie old ruins where demi-humans live, with a queen of their own. |
| `places.stormveil.beyond`, new | | Behind Stormveil Castle, to the north, the cliffs fall to Liurnia and its lake, and a path winds down to the shore. |

- The peninsula's bridge line now tells both ways, out and on, and is true wherever on the peninsula it is told.
- The lines on the way in most lands now listen for "how do I leave", "beyond this", "further on" and "where does the
  road go". Stormhill, Mount Gelmir with the manor, the Dragonbarrow, the snowfield and the Hold had none of these
  words before.
- Limgrave's road no longer counts as one of the peninsula's own lines. It still comes along as a neighbour.

## Checked

| Question | No line before, of 85 | Now |
| --- | --- | --- |
| What lies further on from here? | 1 | 1 |
| How do I get out of here? | 36 | 21 |
| Where does the road go from here? | 49 | 37 |
| How do I leave this place? | 51 | 19 |
| What lies beyond this place? | 51 | 1 |

- Most of those left are in a test state that sets the player where the person doesn't stand (B189). At the Hold no
  road goes anywhere, and nobody has a line on one.
- 21,255 picks, before and after: 92 differ, on 69 questions. 69 are Edgar's, who now gets the peninsula's own road
  before Limgrave's.
- A first try had the castle's line as a part of `places.stormveil.within`, and wider words: 309 picks changed, on 144
  questions. Dropped.
