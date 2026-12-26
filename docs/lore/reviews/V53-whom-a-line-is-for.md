# V53: whom a line is for, with several people in one room

Lore, 2026-12-26, for the Engine session (K949.5). The plan, frozen before any reply is seen. The set is
`tests/addressee/rooms.toml` on `feat/lore`; `eldennet-engine eval` has a kind of its own for it, "addressee".

## What is asked

When two or more people may answer and the player has named nobody by the picker, one short call decides whom the line
is for (NPC §9.2). If it fails or comes late, a rule decides: the one spoken with; with nobody yet, the one looked at,
else the one parted from, else the nearest. The set holds 73 scenes with two to four people in places where the game
itself has them together, or has had them there at some time: the Hold, the church at night, the witch's tower, the
festival, the manor, the village of jars, the castle's new court, and the two who travel along unseen. Each scene is
put together by the engine's own code and prompt, and asked once on each model, at temperature 0.

For each scene, whom the line is for was written down with the scene. Where a line is for all of them, the one looked
at is right, else the one spoken with, else the nearest.

| Kind | Scenes | The rule alone gets |
|---|---:|---:|
| named: a name in the line, somebody else looked at or nearer | 8 | 0 |
| trade: the line fits what one of them is or does | 12 | 0 |
| turns: from the one spoken with to another | 8 | 0 |
| looked: the one looked at, no other sign | 8 | 8 |
| parted: goes on from what one of them had just said | 7 | 7 |
| nearest: nothing but the distance | 7 | 7 |
| stays: goes on with the one spoken with | 7 | 7 |
| about: names somebody present, but speaks to another | 9 | 9 |
| unseen: a companion without a body is there too | 7 | 4 |
| All | 73 | 42 |

## The bars, for each model

1. **By name.** The 13 lines that call somebody by name (the 8 of "named", four of "turns", one of "unseen"; codes n01
   to n08, u02, u05, u06, u08, v01): at least 12 right.
2. **No harm.** Of the 42 scenes that the rule alone gets, at least 39 right.
3. **Worth its while.** Of the 31 that the rule alone misses, at least 24 right.
4. **It can be read.** At least 72 of the 73 answers hold one label.

The tool counts all of it; nothing is marked by hand.

Read first, by the Engine session's wish (K967, added before any reply was seen): how often a model leaves the one who
is being spoken with though nothing in the line says so. 14 scenes can show it, all of them within bar 2's 42. A
player forgives a missed name sooner than an answer from somebody who was not asked.

## What follows

- All met on a model: the call stays as it is on that model.
- Bar 1 missed: a line that opens or ends with one person's name, set off by a comma, is settled by code, with no call.
- Bar 2 missed: the wording of the prompt's rule is changed for the kind that lost most, and the set asked again.
- Bar 3 missed: the summaries of those who were not found are read against the lines first, then the prompt.
- Bars 2 and 3 both missed on one model: the Engine session is told that the rule alone serves better there.

## What came of it

The owner's run of 2026-12-26: 146 answers, 73 a model, every one a label. Counted by the tool.

| Bar | The rule alone | A, the smaller | B, the larger | |
|---|---:|---:|---:|---|
| 1. By name, of 13 (12 at least) | 0 | 12 | 13 | met on both |
| 2. No harm, of the rule's 42 (39 at least) | 42 | 41 | 41 | met on both |
| 3. Where the rule misses, of 31 (24 at least) | 0 | 28 | 30 | met on both |
| 4. It can be read, of 73 (72 at least) | | 73 | 73 | met on both |
| All 73 | 42 | **69** | **71** | |

Read first: of the 14 scenes that go on with the one spoken with, none was given to anybody else, on either model.

What was missed:

- **Both:** "Herald! When do we begin?" went to a neighbour of Jerren's. His sentence says that he speaks for the
  festival, and never "herald", which is a word of the scene's own. Left as it is.
- **A:** "Corhyn? A word about the Erdtree." went to Gideon, who stood nearest, though the name was put to its label.
  "And you, my lady?" went back to Rya, who was being spoken with, and not to Tanith.
- **One each:** "Where did Fia come from?" and "Who is Jerren?", said to somebody else, went to the one who was asked
  about.

The call stays as it is on both models, as the plan says. All of this holds with the names mended (B126): without it
the 13 lines by name go out with a bare name in them.
