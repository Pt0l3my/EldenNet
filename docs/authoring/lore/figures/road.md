# People met on the road (`figures/road.toml`)

Research note for library batch B30, the second about people who can speak of one another. The first is
[the_hold.md](the_hold.md), with [manor.md](manor.md). Written in our own words from the primer's wiki notes
(`docs/authoring/lore/primer/wiki/`) and from the characters' own files.

## Why

Of 41 pairs who meet in the story, in 28 neither had the other's name in their own files (counted by script on
2026-12-22, over personas, profiles and knowledge files, the journey page's lines left out). B29 covered those who
share a roof. This batch takes those who meet elsewhere and stay beside each other for a while.

## Who hears it, and when

| Group | Told apart by | Open | Level |
|---|---|---|---|
| The fighters at the festival | a tie to Jerren's entry | the festival on, the general not yet beaten | 2 |
| The new court at Stormveil Castle | a tie to Nepheli's entry | the capital's king beaten, the castle's seat taken | 3 |
| The jars' village | the tie its people have to Jarburg | the lake country reached; its keeper once he has come | 1, 2 |
| Latenna, of Albus | a tie to his entry | the lake country reached | 1 |

- One row in each speaker's file opens the group: Jerren, Alexander, Blaidd, Nepheli, Kenneth, Gostoc and Latenna. The
  jars' village needs none. For Blaidd's row the most ties a file may hold went from sixteen to twenty.
- Tragoth, Lionel, Okina and Therolina are spoken of, and hold none of these lines: they have one short first meeting.
- Not by a tie to the festival itself, which some of them hold already: a tie to one part of an entry is none to the
  whole. Not by the group of the red soldiers either, which was tried: it would have given the general himself, whose
  mind is gone, a list of those who came to fight him.
- Alexander's line follows his own stage, and so does Blaidd's: either may be elsewhere. Tragoth's does not say that he
  came to the festival, since the manor may have had him killed before it.
- The line on the jars' keeper closes when the raid leaves him dying.
- "Okina" is what the man is called, after the old man's mask he wears, and the game's own text on his sword uses it as
  his name. The line says it that way.

## The lines

| Entry | Level | Opens when | Text |
|---|---|---|---|
| `jerren` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn')` | Jerren is the old swordsman who calls the fighters together at Redmane Castle, loud and plain-spoken. |
| `alexander_festival` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn') && flag('alexander.festival')` | Alexander is a great living jar and a hearty warrior, who came to Redmane Castle for the festival. |
| `blaidd_festival` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn') && flag('blaidd.festival_wait')` | Blaidd is a tall swordsman with the head of a wolf, who came to Redmane Castle for the festival. |
| `tragoth` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn')` | Tragoth is a great man in horned armour with a heavy hammer, glad to answer anyone who calls for help in a fight. |
| `therolina` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn')` | Therolina is a finger maiden who came to Redmane Castle for the festival. She bows to everyone, and says nothing. |
| `lionel` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn')` | Lionel is a very large knight in round plate, courtly to everyone, who came to Redmane Castle for the festival. |
| `okina` | 2 | `runes >= 2 && flag('story.festival_on') && reached('caelid') && !boss('radahn')` | Okina is what people call the masked swordsman from the Land of Reeds, who came to Redmane Castle for the festival. |
| `nepheli_court` | 3 | `runes >= 2 && flag('boss.morgott') && flag('nepheli.lord')` | Nepheli Loux holds Stormveil Castle's seat as its lord. She is a warrior, steady and sparing of words. |
| `kenneth` | 3 | `runes >= 2 && flag('boss.morgott') && flag('nepheli.lord')` | Kenneth Haight is a noble of eastern Limgrave, proud of his birth. He looked for a true lord to serve, and serves at Stormveil Castle now. |
| `gostoc` | 3 | `runes >= 2 && flag('boss.morgott') && flag('nepheli.lord')` | Gostoc kept Stormveil Castle's gate under its last lord. He stands in the new lord's court now, and still has goods to sell. |
| `jar_bairn` | 1 | `reached('liurnia')` | Jar-Bairn is a small living jar of Jarburg, full of questions, who means to be a warrior one day. |
| `diallos_keeper` | 2 | `runes >= 2 && reached('liurnia') && flag('diallos.in_jarburg') && !(flag('diallos.dying') && boss('radahn'))` | Diallos, a knight of House Hoslow, has come to Jarburg to tend its jars, and is gentle with them. |
| `alexander_jarburg` | 1 | `reached('liurnia')` | Alexander is a great living jar and a warrior, who went out into the world to test himself. |
| `albus` | 1 | `reached('liurnia')` | Albus is an old albinauric who hid in the ruins of his village after it was destroyed. |

## What each line rests on

- **Jerren** calls the festival and explains the general's state (primer C, `jerren` 2); his manner is his file's.
- **Alexander and Blaidd** stand among the fighters (primer C, `alexander`; primer A, `blaidd`).
- **Tragoth, Lionel, Okina and Therolina** wait there too: the wiki's pages on the festival and on the general both
  list them (checked 2026-12-22). Their looks are their profiles'.
- **Nepheli, Kenneth and Gostoc** stand in the castle's throne room at the end of her road (primer B).
- **Jar-Bairn, Alexander and Diallos**: primer C, `jar_bairn` and `diallos`.
- **Albus** gives his half of the token for Latenna, and she takes his trust in the Tarnished as her own ground for it
  (primer C, `albus` and `latenna`).

### sellen: what the academy remembers of her (B31, 2026-12-22)

- **Held to be so:** the wiki's page on Thops: he studied at the academy when she did, far below her; she was held to be
  its best; it cast her out over what she was said to have done to other sorcerers, and he does not believe it.
- **Who would know it, and from when:** the academy's people as fact, once the lake country is reached (level 1). Thops
  holds a version from inside, by a tie of his own.
- **Leaves out:** what the charge was, and the name it was made under (hers to tell; level 2).
- **Test questions:** do you know Sellen; why was she sent away; do you believe it.

### Leaves out

- That Jerren hunts Sellen, and that Sellen has a hunter: it shows only over her body.
- Why Blaidd came to the festival, and for whom: his own stage says it.
- What Gostoc took from the fallen, and what he thought of his last lord.
- What becomes of Diallos and the jars, and of Alexander.
- Whom Latenna carries her errand to.

### Waits

- Looked at in B31: Sellen names her masters in her own lines; Corhyn has named his teacher since his stage track; Rya
  and the thief never say each other's name. Gowry's other daughters still wait.

### borealis: borealis
- **Held to be so:**
  - [WIKI] A dragon named Borealis is told of on the frozen lake of the Mountaintops. A freezing fog goes with it, and
    its breath is ice.
  - [WIKI] The dragon Borealis is seen no more on the frozen lake of the Mountaintops. A freezing fog went with it, and
    its breath was ice.
- **Rests on:** the wiki on Borealis the Freezing Fog; read again on 2026-12-27.
- **Who would know it:** `home:mountaintops`, `kind:learned~rumour`. The sheet is B104.

### niall: niall
- **Held to be so:**
  - [WIKI] The commander of Castle Sol was one Niall, an old soldier with a blade in place of a leg.
- **Rests on:** the wiki on Commander Niall; read again on 2026-12-27.
- **Who would know it:** `home:mountaintops`, `kind:soldier~rumour`, `kind:learned~rumour`. The sheet is B103.
