# B243: which manor is meant

2027-01-01, Lore. Two houses in the land are called "the manor": Caria Manor, on the heights by the lake, and the
Volcano Manor, on Mount Gelmir. V131 showed what happens when a line on one castle answers a question about another, so
the same was looked for here.

## By the lake

"The manor" alone meant Caria Manor there already. But "Who rules the manor?" and "Who is the lord of the manor?" were
search words of the Volcano Manor's lord, and brought its lines to Iji, Thops and Latenna; once he has fallen, they say
that the lord of the manor is dead. Caria Manor has those words now in its own land, and the answer is its line on the
royal house: it is Rennala's.

## At the Volcano Manor

"What is this manor?" and "What is that manor?" found nothing, even in its own hall, since only "the manor" was a search
word. They find the house now.

## Who has just asked you there

Rya gives the Tarnished her invitation on the lake, and "How do I get to the manor?" is the next thing to ask. She was
given the lines on Caria Manor, because it stands in the land where the two are. The same went for Diallos, who has left
the Volcano Manor and lives in the jars' village.

The rule, in `unit_select.cpp`: where a speaker's own standing line names a place of another land ("the Volcano
Manor"), its bare word means that place, wherever the two stand. The land at hand keeps the word:

- where its own place is named ("What is Caria Manor?");
- where the line is on what both can see ("that manor up there");
- where it is no known one ("I came past a manor on the lake");
- where the speaker's own lines name both.

The place must have a name in it: "the sealed town" in Gowry's line takes nothing from Sellia. Of all the characters'
standing lines only Rya's and Diallos's meet the rule today.

## Measured

| Questions | Changed |
|---|---|
| 23 on the manor, to Rya with her invitation given | 15 |
| the same 23, to Diallos in the jars' village | 15 |
| 206 on the manor, to eleven speakers in six states | 11, all four wordings on its lord |
| 48 on "this manor" and "that manor" | 12, all at the Volcano Manor |
| 13,450 single questions, against B242 | 0 |
| 1,700 on the later lands and small talk | 0 |

Tests: a case of its own in `test_pick.cpp`, and two talks, `b243-rya` and `b243-iji`.

What is left: "manor?" alone finds nothing where the rule holds.

## The other news that names no name

The news of the general, of the manor's lord and of the capital's king tell of them by a description too: "the red
general who held the eastern wastes", "the one the manor served". In the replies of V124 to V131 the general's line
stood in 280 prompts and was never taken for an answer; the other two stood in none. They stay as they are until V132
shows whether the castle's name is enough.
