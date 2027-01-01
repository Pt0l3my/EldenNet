# B245: a place told by its land, and the king

2027-01-01, Lore. Found while V133's prompts were read.

## Who rules the castle in the snow?

Kalé, asked this in Limgrave, was given the line on Limgrave's own lord; so were Thops with Liurnia's, Corhyn with
Altus's and Gowry with Caelid's. The words "who rules" stand for the land at hand, and a castle told by its land alone
holds no name that says the talk is of another land. Now a name in `whole_names` that is a place of another land says
so.

## The manor by the lake

Asked from outside Liurnia, "the manor by the lake" found the Volcano Manor. It finds Caria Manor now, and "the manor on
the mountain" finds the other. Both are in `whole_names`, with a row each in `aliases.toml`.

## Is the king still alive?

"Who is the king?" found the line on the capital's king, whom no one sees. "Is the king still alive?", "Where is the
king?", "What happened to the king?" and five more didn't, so the news of Stormveil's dead lord was all that
V132's prompt held, and both models took him for the king. They find the king's line now.

## Measured

| Questions | Changed |
|---|---|
| 22 on kings, queens and lords, to ten speakers | 9 wordings |
| 20 on places of other lands, to five speakers | 11 wordings |
| 13,450 single questions | 0 |

A case of its own stands in `test_pick.cpp`. 251 rows of `aliases.toml` are used now, of 253 that may ship.
