# B196: any news? (2026-12-27)

A second hundred of plain questions was asked of eight speakers. "Any news?", "Heard any rumours?", "What's new?" and
"What do people talk about these days?" found a line with nobody. Once a great foe has fallen, the prompt holds that
news by itself. At the start of the game it holds none, and the model has to make some up.

## The talk of each land

Seven new entries, `places.<land>.talk`. Each holds what is spoken of there, as a standing fact that the library holds
already. Five have a second wording, for the fall of the land's own lord, queen, general or king. All seven have one
for the burning of the Erdtree. They are found only while the two stand in that land.

| Land | From the start | Later |
| --- | --- | --- |
| Limgrave, Stormhill, Stormveil | its lord, and those who go up to serve him and do not come down whole | his death, and the open road |
| Weeping Peninsula | Castle Morne, whose servants rose | |
| Liurnia, the academy | the academy, and why its gates are shut | its queen, brought low |
| Caelid, Dragonbarrow | the rot, and the soldiers who burn it back | the great general's death |
| Altus Plateau, Leyndell | Leyndell, and the king whom no one sees | the king's death |
| Mount Gelmir, the manor | the manor, and the Tarnished it takes in | the death of its lord |
| Roundtable Hold | who has gone out after a Great Rune, and has not been seen since | |

## A search word with a full stop

"Any news" also stands in "Any news of the castle?", which asks for the castle. The talk of the land then took the
place of the castle's own lines. So a search word may now end in a full stop: it holds only where a sentence ends in
it. A few small words may follow ("Any news today, friend?"). It is in `unit_select.cpp`, with a test of its own.

## The rest

| Question | Its line |
| --- | --- |
| Why does the sky look gold? Why is there so much light? | new, `powers.erdtree.light`: All that gold comes from the Erdtree, which shines over nearly every part of the land. Closed once it burns. |
| What is that bell I hear? | `things.wayside.walking_tombs`, by "that bell". Whoever lives in Liurnia, on the Weeping Peninsula, in the Mountaintops or the snowfield knows of them now: they walk there. |
| Do you know any legends? Tell me something interesting. | the old tales, by two more phrases |
| Does it ever rain here? | `customs.daily.weather` names Limgrave and the country about Liurnia's lake instead of "the south" (V110) |

- The search words for the gold in the sky stand in an alias, not on the line: on the line they made "sky" and "light"
  too common, and two questions told by their looks (a city in the sky, a blue light) lost their answers.
- The alias table takes 255 rows, and one of the unit tests adds two of its own to the shipped ones: 253 is the most
  that we can ship. Two pairs of rows for one topic are joined, so 252 stand there now.
- The first comment of fourteen test talks (V108 to V110) named the wrong subject. It is mended.

## Checked

- 21,255 picks, before and after: 71 differ, on 10 questions. Four ask for news and two for the bell. In the other
  four only side lines come or go: "What news of the manor on the mountain?" still finds the manor first.
- Rain in Limgrave and about the lake is LIKELY, as before: no page that we could read lists the weather by land.

## Sources

[W] the wiki's page on the walking mausoleums, for the lands where they walk. Otherwise our own notes.