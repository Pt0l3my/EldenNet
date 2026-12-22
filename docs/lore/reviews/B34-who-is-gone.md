# Review sheet: who is dead, hurt or gone (B34)

Written on 2026-12-22, after V10 found that Gideon still put Godrick at Stormveil for a Tarnished who had killed
him. The question asked of everything else: is there another line that tells of someone or something as it was,
after the game has changed it?

## What was read

- **The library's 164 entries with their parts, and the characters' own lines,** wherever one names a person or
  place that one of the nine world stages changes. Most of it is history, or stays true: Stormveil's garrison is
  still there without its lord.
- **Everyone the library describes for those who share a roof or a road with them,** each set beside that person's
  own stages.
- **The always-present fields of the cards, the profiles and the personas.** None speaks of a fallen lord as living.
- **Every line that tells of a leaving or a death,** by asking for it plainly: "Where is Corhyn?", "What happened to
  D?", nine questions in all. Eight came up. The ninth was put to Hewg at the stage where he forgets, when by his
  persona nothing new reaches him: as meant.

## The five lines

| Entry | Part | Level | Opens with | Text |
|---|---|---|---|---|
| `figures.the_hold.rogier` | `balcony` | 1 | the castle's lord fallen | Rogier came back crippled from Stormveil Castle, and keeps to a balcony of the Roundtable Hold. |
| `figures.the_hold.diallos` | `left` | 2 | `diallos.joined` | Diallos has left the Roundtable Hold. |
| `figures.the_hold.nepheli` | `left` | 3 | `nepheli.lord`, the capital's king fallen | Nepheli Loux has left the Roundtable Hold. |
| `figures.manor.tanith` | `gone` | 3 | `tanith.devouring`, the capital's king fallen | Tanith is gone from the hall where she received Volcano Manor's guests, since its lord fell. |
| `figures.golden_lineage.shardbearers` | `blood_lord` | 2 | the blood lord fallen | The one known as the Lord of Blood, who held a Great Rune, is dead. |

- **Rogier:** B29 left out what the castle did to him. What anyone in the hall can see is now told; the cause stays
  out. In the game D speaks of him in the same way: that he hides away on the balcony, and is no longer the man he
  was.
- **Nepheli** goes only when she takes the castle's seat. With the king's ashes in hand she still stands in the
  lower hall.
- **Where they went, and why, is not said,** as on B29's sheet.
- **The blood lord is Gideon's alone,** as the rest of that entry. In the game he hears of it from the Tarnished and
  pays for it. Mohg's name stays out.

**One topic, found while V11 was written.** No news of the burning tree reaches those who live in the Hold, which
has no sky, but they hold that the Hold has burned from within since the Erdtree began to burn (B18). That line came
up only when the fire in the Hold was named. It now comes up when the tree is asked about too
(`places.roundtable.hold`, part `burning`: the topics "erdtree" and "great tree"). Its text and audience are as they
were.

## Known limits

- **Rogier asleep or dead** has no line: his flag has no number, and the balcony line stays true enough.
- **Malenia's fall** has none in Gideon's entry. No fixture state of the tests has it, so the lint could not vouch
  for the line; and what he holds ("long sought and not found") is told as past.
- **Seluvis dead, Blaidd turned, Iji dead:** nobody in the game tells of the first, and the other two are in Iji's
  and Ranni's own lines as far as they know of them.
- **Rya gone from the manor** has no line; Tanith has her own.

## Checks

Lint 0/0, 164 entries; all 63 programs and the five parts of the tool tests pass; twelve questions of the kind above
on the scripted model, 12 of 12, two of them for the time before the change. No model has been asked. The unlock
goldens changed for the Hold's people alone, by added lines.

**For the second reader:** the five lines, and whether Tanith's may say "since its lord fell".

## Later (2026-12-22)

The second reading (the Engine session, K433): the five lines are good. It asked how the holders of Tanith's line
would know that she is gone, and that sent me to their stages. Rya holds it when she has woken without her memory,
and at that stage she hears no news and does not know why the house stands empty (W3, H6). "Since its lord fell"
told her. The words are cut, and the line now reads: "Tanith is gone from the hall where she received Volcano
Manor's guests." Rya, Bernahl and Patches have each been in that house and can see an empty hall. V11's question 25
now fails if her prompt holds the lord's fall by those words.
