# Review sheet: the ground they stand on (B37)

Written on 2026-12-23. The Engine session's next head lets "What is this place?" bring the library's line on the
place a character stands in (K436.2). On paper twenty stages had no such line. This batch names every place in a
stage's `where` that the library didn't hold, nine of them, and adds two things that any newcomer meets in the first
hour and nobody could speak of: the knight in gold by the Church of Elleh, and the stone men.

## Two lines with a name added

| Unit | Was | Now |
|---|---|---|
| `limgrave.river#waylaid` | a cave on the river | Murkwater Cave, on the river |
| `limgrave.shore#dens` | the shore caves | the Coastal Cave, down on the shore |

## Eleven new lines

| Unit | Held by, of 128 | Text |
|---|---|---|
| `places.limgrave.sentinel_road#first_step` | 34 | At the First Step, a little south of the Church of Elleh, Tarnished come up out of an old graveyard and into Limgrave. |
| `places.limgrave.sentinel_road` | 34 | A Tree Sentinel, a knight in gold on a great horse, has long ridden the road to the Church of Elleh, and has never been a friend to Tarnished. |
| `places.limgrave.waypoint_ruins` | 34 | The Waypoint Ruins lie east of Agheel Lake: broken houses, with great poison flowers grown up among them. |
| `places.limgrave.south_gaol` | 34 | The Forlorn Hound Evergaol, a ring of old stone, stands in the far south of Limgrave. |
| `places.caelid.highway#tunnel` | 29 | The Gael Tunnel, an old mine, runs under the border between Caelid and Limgrave. Its door on Limgrave's side opens only from within. |
| `places.caelid.redmane_castle#dunes` | 29 | Below Redmane Castle, by the sea, lie the Wailing Dunes, the old battlefield where Radahn and Malenia fought. |
| `places.weeping_peninsula.headland#witchbane` | 18 | The Witchbane Ruins stand in the west of the Weeping Peninsula, and the water lying about them is foul with poison. |
| `places.liurnia.highways#wayside_church` | 40 | Bellum Church stands by the Bellum Highway, above the north-east of Liurnia's lake, with the academy's soldiers camped near it. |
| `places.underground.rivers#aqueduct` | 14 | The Siofra Aqueduct, a ruin of old Nokron, carries water through the dark and lets it fall towards the river below. |
| `things.wayside.golems` | 70 | Golems, men of stone as tall as a tower, kneel here and there among the ruins as if asleep, and some rise when a stranger comes close. |
| `things.wayside.golems#archer` | 4 | A golem with a great bow has long watched Castle Morne's gate, and shoots at whoever comes up the road. |

## What is left out, and why

- **Who is in the places.** The cellar under the Waypoint Ruins, the prisoner of the gaol, the chained woman under
  the Witchbane Ruins and the sleeper by the waterfall belong to the characters' own lines and to their stages.
- **"First step" is no search word.** A player says "what is my first step?" in the everyday sense, and the line
  would answer with a place. It is found by where the Tarnished come from.
- **The knight in gold has no flag of his own**, so nothing can say that he has fallen. The line stands before and
  after.

## Still without a line

- The door far beneath Leyndell, where Hyetta ends; Tanith beside her lord's remains; Patches at the foot of a cliff
  on Mount Gelmir. Each is the end of a story, and its own stage tells it.

## Checks

Lint 0/0 (168 entries), 69 of 69 programs, the five parts of the tool tests exit 0. Sixteen questions to fourteen
characters on the scripted model: each finds its line. The first pass showed the fault with "first step". The
trader's recorded prompt showed another: placed under `limgrave.roads`, the knight and the First Step pushed out the
line on the black riders when he was asked for the talk of the road. They have an entry of their own now, without
"road" among its search words, and the recorded prompt is unchanged. Last, lines of equal weight go by the order of
their ids, so three ids were chosen to stand behind the older lines of their region.

**The second reading (the Engine session, K448):** the lines stand, with two changes. The knight in gold "has never
been a friend to Tarnished", so that both halves hold after his fall. The Witchbane Ruins' line was checked against
its page once more: the page speaks of poisonous pools and of poison blooms gathered there, and the line now says it
in words further from the page's. Alexander's `at` is Stormhill now, in his profile and in `tracks.md`.

Sources: the wiki's pages on each place, on Tree Sentinels and on golems (read on 2026-12-23; our own words).
