# B26: the flame of frenzy and the great caravan (drafted, not yet landed)

Reviewed by Lore, as the owner delegated (O194). Five units, one new entry and four parts, the two subjects kept
back from B21. Drafted on 2026-12-06 from the notes `docs/authoring/lore/powers/frenzy.md` and
`docs/authoring/lore/peoples/merchants.md` (their B26 sections). It lands on `feat/lore` once the Engine session has
merged B22 to B25, after its second reading.

| Unit | Level | Opens when | Held by | Text |
|---|---|---|---|---|
| `lore.powers.frenzy.yellow_madness#teaching` | 2 | `runes >= 2 && reached('altus')` | the learned, as rumour | "Those the yellow flame has taken speak of every separate thing melted back into one." |
| `lore.powers.frenzy.yellow_madness#first_man` | 2 | `runes >= 2 && reached('altus')` | the learned, as rumour | "The tale of where the yellow madness began names one man, hated above all others: he was blinded for the lies he told, and the flame took root where his eyes had been." |
| `lore.powers.frenzy.three_fingers` | 3 | `flag('boss.morgott') && reached('depths')` | the learned and the guided, as rumour | "The Three Fingers are shut away far beneath the capital, below its sewers, and the flame of frenzy is theirs to give." |
| `lore.peoples.merchants.road_traders#buried` | 3 | `flag('boss.morgott') && reached('depths')` | the traders, from inside; the learned, as rumour | "The road traders were once one great caravan. They were accused of heresy, and the whole people were taken and buried alive far under the earth." Inside: "Your people were once one great caravan. They were accused of heresy, and all of them were taken and buried alive far under the earth." |
| `lore.peoples.merchants.road_traders#curse` | 3 | `flag('boss.morgott') && reached('depths')` | the same | "It is told that the buried caravan, in its despair, called up the flame of frenzy." Inside: "It is told that your people, buried and despairing, called up the flame of frenzy." |

## Ties

- Hyetta: a tie from inside to `lore.powers.frenzy.three_fingers`, opening at her stage `at_the_door`
  (`tracks.md` §12); until the stage exists, kept back.
- Melina: kept back from `lore.powers.frenzy.three_fingers` (what she knows of the flame is her own road's).
- Kalé holds the two caravan lines from inside by his faction, at their own criterion.

## What Lore checked

- Each line asks its floor and a place reached (O207, KN12). `depths` counts the capital's sewers, which is where
  these lines belong.
- No line names the flame's voice, the door's condition, or what taking the flame does.
- The caravan's guilt is left open: "accused", "it is told".

## Second reading

Owed before landing.
