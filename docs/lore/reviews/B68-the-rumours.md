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
| `figures/golden_lineage`, Malenia's `why` | Why Malenia came against Radahn was never made known. | Some say she wanted his Great Rune, others that she wanted a match for her blade. | 60 |
| `figures/golden_lineage`, Radagon's `why` | Why Radagon left Rennala, no one has ever learnt. | Some say that he loved the queen in the capital more, others that duty called him. | 34 |
| `figures/golden_lineage`, `since` | Where Radagon has been since the Elden Ring was broken, no one can say. | Some say that he is dead, others that he has left the land. | 34 |
| `peoples/ancients`, `offence` | What the people of the night did to anger the Greater Will, the tale does not say. | Some say that it was pride, others a broken oath. | 21 |
| `places/haligtree`, `raiser` | What became of Miquella, the tale does not say. | Some say that he lives there still, others that he is dead. | 15 |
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
