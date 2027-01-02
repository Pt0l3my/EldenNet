# B246: a land told by its look

2027-01-02, Lore. B245 mended questions on a castle or a manor told by its land. This is the same for everything else.
"What is the village in the snow?" found Summonwater in Limgrave, Liurnia's albinaurics' village by the lake, or
Dominula on the plateau, whichever was nearest to the speaker.

## The rule

Every land's places have `near` words ("village", "church", "any caves", "merchant"), which find them only while the two
stand in that land. People also tell a land by its look. Six looks are listed in `aliases.toml`, in a new table
`[[land]]`: the snow, the plateau, the red land, the peninsula, the mountain and the lake.

- Where the line asks about something in such a land, that land's `near` words find its places, and the land at hand's
  don't.
- `here` names the lands where the phrase means the one at hand. Limgrave, Caelid and the Mountaintops have a lake of
  their own.
- The phrase must belong to a thing ("the village in the snow", "any caves on the plateau") and stand in a question or
  in the last sentence. "I spent a night in the snow. Who rules this land?" asks about the land at hand.
- "That tower up there on the mountain" is on what both can see, and stays with the land at hand.

Swamps and shores are left out, since many lands have them.

## Measured

| Questions | Changed |
|---|---|
| 20 that ask about such a land, to four speakers | 15 wordings, 49 of 80 picks |
| 12 more, written after the rule, to five speakers | 6 wordings, 18 of 60 picks |
| 14 that must stay with the land at hand, to four speakers | 0 |
| 10 more, written after the rule, to five speakers | 0 |
| 13,450 single questions | 2 |

In the first try the second sentence of "I spent a night in the snow. Who rules this land?" was taken for the snow's,
and "It is cold in the snow." brought the north's lines to all four speakers. The third condition mends both.

## Beside it

"I had a wife and a dog." brought the strays: after "I had a" only two words counted as the player's own. What follows
"and a" counts now too.

What is left: "any villages in the snow" finds nothing for Boc, who knows nothing of the north.
