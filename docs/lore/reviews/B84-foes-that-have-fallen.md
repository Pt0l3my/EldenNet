# Review sheet: a foe that has fallen is told of as gone (B84)

Written on 2026-12-24, after Quarry's messages 54 and 55. In the content since the same day, on the Engine session's yes
to the three new rows of the flag catalogue (its K699).

## What was wrong

A search of the library's `places/` and `beasts/` for lines that set one certain foe at one place, and have no later
version, found four. Each still tells of the foe as there after the Tarnished has felled it.

| Line | As it stands | After the fall | Read from |
|---|---|---|---|
| `limgrave.summonwater#boatman` | A boatman of bones is said to row among the ruins of Summonwater Village, sounding a horn that calls up the dead. | The boatman of bones who rowed among the ruins of Summonwater Village is gone from there, and his horn is heard no more. | `boss.drowned_mariner` (new), 1045390800 |
| `limgrave.roads#dragon` | A dragon is said to hunt over Agheel Lake. | The dragon that used to hunt over Agheel Lake is seen there no more. | `yura.dragon_dead`, which is the dragon's own fall |
| `limgrave.sentinel_road` | A Tree Sentinel, a knight in gold on a great horse, has long ridden the road to the Church of Elleh, and has never been a friend to Tarnished. | The Tree Sentinel, the knight in gold who long rode the road to the Church of Elleh, is seen there no more. | `boss.road_sentinel` (new), 1042360800 |
| `liurnia.academy_ways#key_where` | A key to the academy is said to lie on an islet west of the academy's rock, where a dragon sleeps. | A key to the academy is said to lie on an islet west of the academy's rock, where a dragon used to sleep. | `boss.islet_dragon` (new), 1034450800 |

The three numbers of the new rows are FACT for what the scripts do (Quarry 54 and 55): each fall sets the flag with its
own body's number. None has been seen in play yet, so all three go in unverified.

None of the texts says who felled it: the speaker need not know, and the Tarnished's own deeds are told by other means.

With them, four records of the encyclopedia open in part: the roads of Limgrave, Summonwater Village, the Tree
Sentinel's road and the ways to the academy. The late test state `ashen` has all four fallen.

## Left alone

- The troll above the Stormgate: a common foe, who comes back.
- The beast of the sanctum, the lord of blood, the dead dragon on the capital's roofs: true at every step, or versioned.

**Second reader:** read by the Engine session on 2026-12-24 (its K701), nothing against it.
