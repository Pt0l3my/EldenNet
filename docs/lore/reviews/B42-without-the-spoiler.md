# Review sheet: without the spoiler (B42)

Written on 2026-12-23, after the owner's words of that day: "I was wondering if more than one version we should
supply for story related entries. one that is original, and one that removes spoilers and only ships general
knowledge without spoilers so the LLM isn't given a chance to spoil". 28 subjects of the encyclopedia had no line
that is open from the start (0015 §6.1). 22 have one now.

## Eleven people, as anyone finds them

New file `figures/as_found.toml`. A line names no name, since who tells it need not know it; the name is a search
word, so whoever asks by name finds it. Nobody is told of one of their own as of a stranger: `ranni`, `blaidd`,
`seluvis` and `boggart` have ties that keep such lines from them.

| Entry | Level | Held by, of 128 | Text | Leaves out |
|---|---|---|---|---|
| `as_found.bernahl` | 0 | 27 | A veteran knight with no lord has long kept the Warmaster's Shack on Stormhill, teaching the arts of battle to anyone who can pay in runes. | whom he joins, and that he leaves |
| `as_found.gostoc` | 0 | 12 | Stormveil Castle's main gate has long had an old keeper, humble in his manner, who tells strangers of a side way in. | what he does to the fallen, his grudge, whose court he stands in later |
| `as_found.kenneth` | 0 | 22 | A nobleman of the house of Haight has been seen on a ruin in the east of Limgrave, calling down to passers-by, sure that the land is owed to his house. | what became of the fort, and whom he serves later |
| `as_found.patches` | 0 | 24 | A bald man with a spear and a shield has been met in Murkwater Cave. He robs those who come in, and begs and bargains when he loses. | where he turns up later, and his snares |
| `as_found.roderika` | 0 | 22 | A noblewoman has been seen sitting alone in the Stormhill Shack, grieving for companions who went on up to the castle. | her name, the Hold, and what gift she has |
| `as_found.blaidd` | 1 | 23 | A tall warrior with the head of a wolf has been seen at the old ruins in the Mistwood. He was hunting a man, and did no traveller harm. | whom he serves, whom he hunts, what he is to her |
| `as_found.jerren` | 1 | 17 | An old swordsman of the Redmanes, loud and blunt, has long spoken for Redmane Castle to whoever reaches it. | the festival, and whom he hunts after it |
| `as_found.iji` | 1 | 24 | An old troll smith has long sat at an anvil by the road to Caria Manor. He has worked many a traveller's arms, and courteously told strangers to keep away from the manor. | whom he serves, and why he wears the helm |
| `as_found.seluvis` | 1 | 17 | A preceptor in sorcery has long kept one of the three towers behind Caria Manor, and has looked down on whoever came to him. | whom he serves, his draught and his puppets |
| `as_found.rya` | 1 | 29 | A shy, kind girl has been seen standing alone out on Liurnia's lake, asking passers-by for help. | the necklace, whom she serves, what she is |
| `as_found.tanith` | 1 | 32 | The lady of Volcano Manor has long received the Tarnished who came to her house as guests, gracious to each, with a silent knight beside her. | what the house asks of its guests, and who its lord is |

## Eight general lines

| Entry | Level | Held by, of 128 | Text | Rests on | Leaves out |
|---|---|---|---|---|---|
| `figures.golden_lineage.radagon_champion` | 1 | 33 | Radagon was a red-haired champion of the Golden Order, who fought in its wars on the lake country long ago. | the wiki on Radagon and the prayer of the Liurnian wars: red-haired, and in the ranks of the Erdtree's champions there | whom he wed, and all that follows |
| `places.haligtree.tale` | 1 | 14 | There is a tale of a haven hidden far to the north, and no one on the road knows the way to it. | the primer (peoples): the albinaurics seek a haven and keep the way to it secret | whose it is, what it is, and that it is a tree |
| `powers.sorcery.cast_out` | 1 | 28 | The academy has put out some of its own masters for what they went looking for in their studies. | the wiki on Azur: a grand master once, now put out | their names, and what they looked for |
| `peoples.clergy.pale_skins` | 1 | 17 | Figures wrapped in pale flayed skin, who wield a black flame, have been met in lonely villages and towers. | the wiki on the Godskin Apostle: met in a village and in a tower | what they killed, and whom they followed |
| `customs.faith.pipers` | 1 | 21 | There is an old saying that pipers will come when a new god, or a new age, is near. | the wiki on the Oracle Envoys: it is said that their piping tells of a new god or age | where they have been seen |
| `peoples.ancients.night_tale` | 1 | 19 | There is an old tale of a people of the night, who angered the Greater Will and were driven from the open sky for it. | the note on `peoples.ancients.night_folk` | the cities, where they went, and what they wait for |
| `powers.blood.blades` | 1 | 18 | Some of the Tarnished who hunt their own kind set their blades alight with blood. | the wiki on the Bloodflame Blade: a blade set alight with blood | the lord of blood and the god behind it |
| `things.wayside.sky_stones` | 0 | 36 | In several countries lie broken ruins that fell out of the sky, and small pieces near them glow faintly from within. They are believed to come from a temple up there. | the wiki on the Ruin Fragment: found where ruins fell from the sky, glowing from within, held to be of a temple there | the name of the place, and who built it |

## Four notes for the reader alone

The fighters of the festival are known to nobody before it, so no character holds a line on them. Their records get
a note that says how they look, from their public profiles.

| Record | Note |
|---|---|
| Tragoth | A huge knight in heavy plate set with two great horns, leaning on a hammer, easy in his manner and glad of company. |
| Therolina | A slight young woman in a maiden's white dress and hood, who bows to strangers and says nothing. |
| Lionel | A very broad knight in heavy, rounded plate, with a long thrusting sword, who is courtly to everyone he meets. |
| Okina | A slender swordsman in white, his face behind a carved, snarling mask. He is still, and very polite. |

## Six stay shut

There the subject is the secret: The Deeproot Depths, Crumbling Farum Azula, The Consecrated Snowfield, The palace
of blood, Death, sealed away, The Three Fingers. The stones from the sky are a record of their own, open from the
start, and nothing on the page links them to the city they came from until that is open.

## What to look at

- **No line hangs on a "not yet".** A condition such as `!flag('bernahl.at_manor')` is unknown while its sign has no
  number, and the line would be silent from the first day. So the lines say what has been so, or has been seen,
  which stays true when the person has moved on.
- **Radagon by name at level 1.** His name opened with the capital. The new line says only that he was a champion in
  the old wars. Beside it stands an older line at level 1, that the champion who wed Rennala left her for Marika.
  Put together, the two tell whom he wed. Miriel tells as much in Liurnia, so I hold it for general knowledge. Say
  so if you don't.
- **One recorded pick changed**: Thops, asked of the champion by his name, now has the line on him, in place of one
  on the Study Hall.
- **Search words.** 13 likely questions were held against the library; all find their line.

## Checks

Lint: 206 entries, 0 errors, 0 warnings. All 69 test programs and the five parts pass, 158 of 158 question files
run, and `check.py` finds no fault in 183 records.

**Later (2026-12-23):** by V13's own rule the lines that name Radagon open at level 3, once the capital's king has
fallen. V13b asks whether they may come forward again.
