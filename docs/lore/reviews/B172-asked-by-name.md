# B172: asked by name (2026-12-27)

A player reads a name on a foe's health bar, or hears one in talk, and asks for it: "Who is Ekzykes?", "Where can I
find Goldmask?", "Who commands Castle Morne?" The encyclopedia has a page for each of them, but no line of the library
answered, so the prompt held the page's neighbours, or a line on another castle's lord.

All 128 characters were asked for in seven lands, "Who is X?" and "Where can I find X?". For 62 of them no line
answered anywhere. For 52 none does now.

## New lines

| Line | From when | Level | Text |
| --- | --- | --- | --- |
| `figures.dragons.ekzykes` | from the start | 0 | Beside the highway in the south of Caelid lies a dragon that is rotting alive. It still rises at whoever comes near. Its name is Ekzykes. |
|  | `flag('boss.ekzykes')` | 1 | The dragon Ekzykes, which lay rotting beside the highway in the south of Caelid, is seen there no more. |
| `figures.dragons.greyll` | from the start | 0 | On the long bridge of the Dragonbarrow, on the way to the Bestial Sanctum, a grey dragon falls on whoever crosses. Its name is Greyll. |
|  | `flag('boss.greyll')` | 1 | The grey dragon Greyll, which kept the long bridge on the way to the Bestial Sanctum, is seen there no more. |
| `figures.dragons.smarag` | from the start | 0 | In the shallows by the academy's rock, in Liurnia, a dragon lies asleep, its back grown over with blue crystal. Its name is Smarag. |
|  | `flag('boss.islet_dragon')` | 0 | The dragon Smarag, which slept in the shallows by the academy's rock in Liurnia, is seen there no more. |
| `figures.dragons.adula` | from the start | 0 | About the three towers behind Caria Manor a crystal dragon has long hunted, and its breath is cold. Its name is Adula. |
| `figures.dragons.makar` | from the start | 0 | At the top of the Ruin-Strewn Precipice, across the old way up to the Altus Plateau, lies a great crawling wyrm with fire dripping from its jaws. Its name is Makar. |
|  | `flag('boss.cliff_wyrm')` | 1 | The wyrm Makar, which lay across the way at the top of the Ruin-Strewn Precipice, is seen there no more. |
| `figures.dragons.lansseax` | from the start | 0 | On the roads of the Altus Plateau a four-winged dragon of the old kind comes down on travellers, with red lightning for a blade. Her name is Lansseax. |
|  | `flag('boss.lansseax')` | 1 | The four-winged dragon Lansseax, which came down on travellers on the roads of the Altus Plateau, is seen there no more. |
| `figures.as_found.edgar` | from the start | 0 | Castle Morne is commanded by a knight named Edgar, stern and dutiful, who has kept his post there since the castle's servants rose. |
|  | `passed('edgar.at_body')` | 1 | The knight Edgar, who commanded Castle Morne, has left the castle. |
| `figures.as_found.goldmask` | from the start | 0 | At the end of the broken Forest-Spanning Greatbridge, on the Altus Plateau, stands a gaunt man in a great golden mask. He holds out his arms, and answers no one. |
| `places.altus.shaded_castle#holder` | from the start | 0 | The hall of the Shaded Castle is held now by a knight wound about with red briars. His name is Elemer. |
|  | `flag('boss.shaded_lord')` | 2 | Elemer, the knight in red briars who held the hall of the Shaded Castle, is dead. |

One is of level 2 and goes to the Engine for the second reading: that the knight in red briars is dead.

A dragon that has fallen "is seen there no more". The line says neither who felled it nor that anyone did (B84). Adula
has one text only, because she is met in two places and the first fight doesn't end it.

## New search words

- Greyoll's name finds the line on the grey mother of the Dragonbarrow, and stands in it now. The player's own map
  calls that land after her.
- "Fortissax" finds the line on Godwyn and the dragon that he befriended. The line keeps the name out, as B19 decided.
- "Goldmask" finds the two later lines on his disciple, who stands beside him in them.
- The plain words "dragon" and "lake" belonged to the dragon of Agheel Lake in every land. They find it in Limgrave
  only now. Elsewhere it takes its name, or "the dragon at the lake".

## The mend in the search

Since B167 a person's plain words count only in their own land, and only while their own story has them there. A
character without a persona file has one stage, which names no place, and the rule took that for "not there". So it
never found any of them. Now such a stage counts as where the line says. "A dragon attacked me near here" brings
Ekzykes in Caelid and nothing of the kind in Limgrave but Agheel's own.

## Who doesn't hear it

- The disciple of the man in the golden mask seeks his master, and asks the Tarnished where he is. A tie keeps the line
  from him until he has been told, so no hearsay tells him first.

## Left alone

Those whom nobody could know: invaders without a story, the ones under the earth and behind sealed doors, and those
whose place is a secret of somebody's story.

## Checked

- Scenes `b172-named-kale`, `b172-named-gowry` and `b172-named-corhyn`: each question brings its line, and the disciple
  gets none on his master.
- The 1,635 test questions, 21,255 turns in ten states, against the lines of B171 with the search of then: 66 turns
  differ, over 13 questions. They were read one by one. Five of them, with 35 turns, are on dragons or on the towers
  where Adula hunts, and 28 of these turns gain a dragon in place of lines that only stood beside. "What sort of man
  did the lake's queen wed?" and three like it lose the dragon of Agheel Lake, which had nothing to do with them.
  "Where does the scarlet rot come from?" keeps its four lines on the rot, and in three turns loses one beside them:
  "rot" now stands in one line too many to count as a rare word. One question on a pickpocket gains a line on the
  capital's walls, in 11 turns: "for a time" left eight lines with B173, and "time" weighs more now. That does no harm.
  Two slips were mended on the way. "gurranq" as a topic of the sanctum's line brought neighbours that pushed out the
  lines on Deathroot, so it was taken back. And Adula's "cold light" did to "light" what "rotting" does to "rot", so
  her line says it otherwise.
- All 132 tests and the core's 1,174 cases pass. The lint over 281 states has 0 errors.
