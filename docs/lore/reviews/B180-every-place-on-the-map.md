# B180: every place that has a name on the map (2026-12-27)

The game shows a place's name on the screen when one walks into it, and the next person may be asked about it. A sweep
of the wiki's list of places against the library found some 45 names of the base game in no line. This sheet gives 28
of the places a line, and three huts of lone traders their name.

| Land | New lines |
| --- | --- |
| Limgrave | Artist's Shack, Siofra River Well, Chapel of Anticipation |
| Weeping Peninsula | Fourth Church of Marika, Forest Lookout Tower |
| Liurnia | Ainsel River Well, Temple Quarter, Revenger's Shack, the other Artist's Shack, Royal Grave Evergaol |
| Caelid | Caelid Waypoint Ruins, Shack of the Rotting, Swamp Lookout Tower, Sellia Gateway |
| Dragonbarrow | Deep Siofra Well |
| Altus | the three windmill pastures (one line), Highway Lookout Tower |
| Mount Gelmir | Corpse-Stench Shack, Craftsman's Shack, Hermit's Shack |
| Leyndell | Minor Erdtree Church, Leyndell Colosseum, Isolated Divine Tower, Leyndell Catacombs |
| Mountaintops | Church of Repose, Shack of the Lofty |
| Consecrated Snowfield, level 3 | Albinauric Rise, Apostate Derelict |

- They stand in ten new entries, `lore.places.<land>.wayside`, one to a land and one for the snowfield. Each line says
  where the place is and what lives there, and nothing of what lies in it to be found.
- The snowfield's two wait as the snowfield does: until the Tarnished has stood in it.
- **Names in lines that had none:** the watchtower of Liurnia (B107) is called the Highway Lookout Tower now, and the
  lone traders' huts are named on the peninsula, in the Dragonbarrow and by the capital.
- **Two more prisons are emptied.** Quarry read the numbers of the two falls that were missing, for the evergaols of
  Stormhill and the Weeping Peninsula, so both have a second wording, captive and emptiness in one sentence. The Royal
  Grave Evergaol has no captive in its line until its number is known.

## Left out, on purpose

- The plateau of the moon behind Liurnia, with its cathedral, its rise and its ruins, and the cathedral under the
  capital, the hidden path to the Haligtree and the cave behind Sellia's false wall: hidden places, told when the game has
  their keeper tell them (O235).
- The colosseums of Limgrave and Caelid have lines without the name (customs.war.arenas, caelid.arena).
- Names that are the same place as a line we have: Starfall Crater, Stranded Graveyard, Gowry's Shack, the two Divine
  Towers of Altus, Nokstella.

## What went wrong on the way

1. The new lines stood first in the encyclopedia's records of the lands themselves. A record's title brings all that it
   holds, so every question with "Leyndell" in it brought its catacombs and its arena. They have records of their own
   now, seven new ones ("Landmarks of Limgrave" and so on).
2. The entries' own topics held the land's name and did the same. They are the same two plain phrases for every land.
3. A line that named the manor came with every question about the manor, and pushed out one who lives near it.

4. The new lines carried Gideon, who hears of nearly everything, over 768 lines of the library, the most that one person
   may be given. That number is a guard against a slip in an audience (O201), and it is 1,024 now. It was 512 until B85.

## Three lines mended after V93

- **String** begins with the string, not with the grease.
- **Grave violets:** the place first, then whom the spirits go for.
- **Yura, once he has left:** whom he hunted stands before the word that he has gone, which closes the line.

## Checked

- `eldennet-engine lint`: 358 entries, no error and no warning in the 14 states.
- The names asked one by one, 32 questions to eight people after the king's fall: before, two of the names stood in a
  line that came up. Now 30 do. The other two are the snowfield's, and they come up once it has been reached.
- The old picks against the new: 34 of 21,255 changed, on 9 of the 1,635 questions. Four questions lose an older line
  somewhere, none of them one that answered it.
- Next: V94 asks ten of the places by name, and the lines that V93 found at fault.
