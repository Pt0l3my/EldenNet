# Review sheet: the people beside them (B29)

Twenty new units, drafted 2026-12-22 by Lore. The need: of the named characters, 104 were named by no line of the
library or of the characters' own files, and those who share a roof spoke of one another only when their own story
moved. Hewg had no word for the girl who comes to work beside him. The units, what each rests on and what each
leaves out stand in `docs/authoring/lore/figures/`: `the_hold.md`, `manor.md` and the last section of `carian.md`.

## What was decided, and why

- **What anyone there sees, and no more.** That someone has gone or lies dead is told once it is so; never why, by
  whom or where to. What the Tarnished alone is told stays with the Tarnished.
- **A membership, not a home.** Told by home, the Hold's lines also reached five who only pass through.
  `faction:roundtable` and `faction:volcano_manor` are memberships that a stage opens (`[[belongs.also]]`), so
  Roderika holds the Hold's lines from the day she comes, and Diallos the manor's only while he stays.
- **Level 1, once the Hold is reached.** At level 0 the trader on the road took all of it as rumour: a dozen people
  nobody has met yet.
- **A timeless first line, and a part for the change.** Most of these changes have no flag of the game's yet, so the
  first line is worded to hold after the person has left or died.

## Tried before any model saw it

Thirty-eight questions to sixteen characters, each checked by script for the line it should bring into the prompt.
The first round of 29 brought 23: the six misses asked in plain words that the topics lacked ("shop", "who leads",
"who else"). With those words added and nine new questions in other wordings, 37 of 38 came, and all 38 after one
more word. The questions that added words are no fair test of them; the nine new ones are, and eight of those came
at once.

The pick's golden changed in four cases, each read: asked of the smith, Rogier now has two lines on Hewg where he
had two on the Fingers.

## The second reading (batch 49)

A fresh reader, the same day, with five questions for each line: could it be seen, does it stay true, does it agree
with our notes and the persona, are the words ours, is a topic too wide. Sixteen findings and seven on topics, each
checked at its source.

- **Taken:** the first lines on Corhyn, Fia, D, Enia, Ensha, Tanith and Iji reworded to hold after the person has
  gone; a part for Gideon's leaving and one for Diallos's; Nepheli's low time without a place; "few there trust him"
  of Patches, which had no source, and the knight's height, which has one in his own profile only, dropped; Seluvis
  looks down on "the others who serve the same lady"; and the wide topics narrowed ("girl", "blood", "body", "axes",
  "sorcerer").
- **Not taken:** Hewg's chain keeps "no Tarnished who did it", which agrees with his own line; and "shop" and "your
  daughter" stay as topics, since only the Hold's own hold these lines, where there is one shop and one daughter.
- **Could not be done as asked:** a line cannot be shut by news of the land (the library's rule W11), so what
  changes is told by a part added, and the first line holds throughout.

Later (2026-12-22, B34): four of these entries have a part more, for Rogier hurt, and for Diallos, Nepheli and
Tanith gone. The sheet is [B34](B34-who-is-gone.md).

## After the numbers (2026-12-24)

With the steps read in the scripts (sheet B59), every library line that names a character who moves was read against
that character's later life. Three parts are new, all level 2, and one part closes. Second reading: asked of the
Engine session (e447).

| Line | Text | Opens |
|---|---|---|
| Patches, `left` | "Patches has gone from Volcano Manor since its lord fell." | `patches.manor` passed, the manor's lord fallen |
| Rya, `away` | "Rya has not been in her room at Volcano Manor of late." | `rya.asks_death` passed; closes with `rya.woken` |
| Rogier, `died` | "Rogier has died at the Roundtable Hold, on the balcony he kept to." | `rogier.died` (3903, LIKELY) |

Rogier's `balcony` closes with his death. Patches's own line asks `passed()`, and his contract proves the manor:
without it a Tarnished who moved him on would hear nothing of him there.

**In the castle's line** (sheet B4) "have risen against their masters, and hold it" is now "rose against their
masters and took it": Edgar heard the first beside his own word that their leader is dead.

**Left as they are.** Blaidd's entry says "is" to Iji even once Iji has word of the death; it waits for the number
of `iji.told_of_death`. Alexander's says "is" to the jars' child at the end, and to travellers who can't know
better; that would need a line that closes for one hearer alone. Seluvis's says "is" after his death, since nothing
found shows that the others know of it.

**Later (2026-12-24, y1.69 and y1.70; sheet B59).** Three lines change once those numbers go in. They are tried, and
go in after the joined tree has landed.

- Blaidd's entry closes with `iji.told_of_death`, which has its number now. Nothing says "is" to Iji after the word.
- Nepheli's low spirits (`heartsick`) end with `nepheli.restored`.
- Rogier has a new part, `asleep` (level 2): "Rogier has sunk into a deep sleep on his balcony at the Roundtable Hold,
  and nobody can wake him." It opens with `rogier.asleep` and closes with `rogier.died`. It waits for a second reader.
