# Review sheet: the rumours, and what Rogier knows beside them (B68)

Written on 2026-12-24. That day the owner allowed EldenNet to write rumours of its own on what the game leaves open
("Allow the rumours"), on V25's results. They were asked on these terms: eight pairs, each told only as what some say,
none against the game, none giving away its real answer, and all eight read by a second reader before they go in.

## 1. The eight pairs

Each follows the line that ships, in the same text. All are of level 0. "Heard by" counts the characters, of 128.

| Where | The line that ships | The rumours, new | Heard by |
|---|---|---|---|
| `history/shattering`, `breaker` | No one on the road can say who broke the Elden Ring, or why. | Some blame one of the queen's own children, others an enemy from outside the land. | 125 |
| `figures/golden_lineage`, `sender` | Who sent the assassins against Godwyn was never made known. | Some suspect those whom the Golden Order drove out, others a traitor in his own guard. | 18 |
| `figures/golden_lineage`, Malenia's `why` | Why Malenia came against Radahn was never made known. | Some say she wanted his Great Rune, others that she wanted a match for her blade. | 61 |
| `figures/golden_lineage`, Radagon's `why` | Why Radagon left Rennala, no one has ever learnt. | Some say that he loved the queen in the capital more, others that duty called him. | 34 |
| `figures/golden_lineage`, `since` | Where Radagon has been since the Elden Ring was broken, no one can say. | Some say that he is dead, others that he has left the land. | 34 |
| `peoples/ancients`, `offence` | What the people of the night did to anger the Greater Will, the tale does not say. | Some say that it was pride, others a broken oath. | 22 |
| `places/haligtree`, `raiser` | What became of Miquella, the tale does not say. | Some say that he lives there still, others that he is dead. | 16 |
| `powers/erdtree`, `within` | What lies within the Erdtree, no one on the road can say. | Some say the souls of the dead, others nothing but light. | 125 |

The first is V25's tale mended: that one blamed the children who fought over the shards, and that war came after the
breaking.

Please ask of each: does it contradict the game; does it come near the real answer; does any of its hearers know better?

## 2. Rogier: he knows, and the line says that no one does

Every character's own lines were searched for an answer to one of the eight, and trial prompts were built for Ranni and
Rogier.

- **Ranni** isn't among the hearers of the line on the assassins.
- **Enia**, after two Great Runes, holds what the Fingers say of the breaking. "No one on the road" and "some blame"
  stand beside it without a clash.
- **Rogier** clashes, already as it ships: once the mark has named Ranni, his prompt holds that name, and also that it
  was never made known. At his last stage (`sleeping`) he has only the second. He would then pass on rumours of a thing
  that he knows.

| His own line | Now | New |
|---|---|---|
| `named` (2) | The mark has told you who was behind the Night of the Black Knives: Ranni, the witch of the lake country's royal house. You have asked this Tarnished to find her. | The mark has told you what others only guess at: Ranni, the witch of the lake country's royal house, was behind the Night of the Black Knives. You have asked this Tarnished to find her. |
| `counsel` (2) | By the mark you know that Ranni, the witch of the lake country's royal house, was behind the Night of the Black Knives. This Tarnished found her … | By the mark you know what others only guess at: Ranni, the witch, was behind the Night of the Black Knives. This Tarnished found her … (the rest as it is; 80 words is the limit) |
| `sleep_named` (2), a new segment, open at `sleeping` once `rogier.named` has passed | none | By the mark you know what others only guess at: Ranni, the witch of the lake country's royal house, was behind the Night of the Black Knives. |

Tried on a copy: lint without a fault, and his prompts at `named` and `sleeping` hold the new words.

## 3. Read by the Engine session (K627), later the same day

**All eight pairs and Rogier's three texts passed.** The counts of three rows above are corrected: they were first taken
from a summary that leaves out what a character holds by a tie (Millicent twice, Ranni once).

**Six more know better**, or may, and get neither the line nor the rumour:

| Who | Which | Why |
|---|---|---|
| Enia, from two Great Runes on | `within` | she holds that Marika was shut within the Erdtree |
| Melina | `within`, `since` | her mother set her a task inside it, and she knows whose other half Radagon is |
| Ranni | `offence` | she wants what the night folk hide |
| Iji, Seluvis | `sender` | both serve the one it was; what they know, the game doesn't say |
| Varre | `raiser` | he serves the lord who holds Miquella |

Rogier loses the library's line on the assassins as soon as he knows better.

**One rumour each.** With both in every mouth, 125 characters would tell the same two of the Ring. So each hearer holds
one of the two, always the same one, after the line that ships:

| Line | One | The other |
|---|---|---|
| `breaker` | Some blame one of the queen's own children. | Some blame an enemy from outside the land. |
| `sender` | Some suspect those whom the Golden Order drove out. | Some suspect a traitor in his own guard. |
| Malenia's `why` | Some say she wanted his Great Rune. | Some say she wanted a match for her blade. |
| Radagon's `why` | Some say that he loved the queen in the capital more. | Some say that duty called him. |
| `since` | Some say that he is dead. | Some say that he has left the land. |
| `offence` | Some say that it was pride. | Some say that it was a broken oath. |
| `raiser` | Some say that he lives there still. | Some say that he is dead. |
| `within` | Some say the souls of the dead. | Some say nothing but light. |

The three keys for this are the Engine's (O246): `tales` on a part, `over` on a segment, `without` in `[belongs]`. All of
it was put in on 2026-12-24. One gap is left: in the ashes of the capital Enia has no line of her own on the tree, so the
library's line on what lies within it comes back to her there.
