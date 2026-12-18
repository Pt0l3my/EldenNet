# Review sheet: `inside` texts for the made folk and the Manor's hunters (I2)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4
step 7), with a second reader on all six texts because one of them is level 2. It follows sheet I1: one of a
people is told that people's entry from inside, not as strangers tell it (proposal 0009 §2.3).

What is here, all on `feat/lore`:

- an `inside` beside each of the six texts of two entries, `lore.peoples.albinaurics.made_folk` and
  `lore.peoples.recusants.hunters_of_kin`, each entry now `review = "I2-the-made-folk-and-the-hunters"`, which is
  this sheet, the whole entry read again with its new lines;
- no new unit, no new tie, and no golden moved: the one tie that will use them is Bernahl's, kept back until his
  stage at the Manor exists (tracks rule 6), and the two albinaurics' ties come with their profiles.

## The texts

Each `inside` tells the same thing as its text, in the second person, under the same criteria and spoiler level.

| Unit | As others know it | As one of them is told it |
| --- | --- | --- |
| `peoples.albinaurics.made_folk` (1) | Albinaurics are people made by hand, not born. The older kind lose the use of their legs. | You are an albinauric: one of a people made by hand, not born. The older kind of your people lose the use of their legs. |
| `#scorned` (1) | The Golden Order counts no albinauric as living rightly. | The Golden Order counts none of your people as living rightly. |
| `#younger` (1) | The younger kind of albinauric are small and grey-skinned, with heads like frogs', and, unlike the older kind, keep the use of their legs. | The younger kind of your people are small and grey-skinned, and, unlike the older kind, keep the use of their legs. |
| `#haven` (2) | Albinaurics tell of a haven raised far off for those the Erdtree never blessed, and they seek it. | Your people tell of a haven raised far off for those the Erdtree never blessed, and seek it. |
| `peoples.recusants.hunters_of_kin` (1) | Recusants are Tarnished who have turned on their own kind and hunt them, sworn to the Volcano Manor. | You are a recusant: you turned on your own kind, the Tarnished, and hunt them. You swore yourself to the Volcano Manor. |
| `#letters` (1) | A recusant is sent after a quarry by letter, and is rewarded when it is done. | A recusant is sent after a quarry by letter, and rewarded when it is done. That has been your work. |

## The review (2026-12-06)

- **Nothing more than the text.** No `inside` adds a fact. The younger kind's line says less than the text: how
  their heads look is a stranger's eye, wrong in the mouth of kin and worse told to one of that kind.
- **True of each who holds it, at every stage.** The first line says "the older kind of your people" in the third
  person, so it is true of a holder of either kind; which kind a holder is belongs to its profile. The haven's
  line is about the people, so it holds for one who seeks it and for one in hiding, and after the place is
  reached. The recusant's two lines are in the past where the Manor's fall would make the present false: he
  swore himself to the house, and the letters have been his work; that he hunts stays true.
- **Levels.** Unchanged. The haven stays behind two Great Runes and the plateau reached, from inside as from
  outside, and names no tree and no way.
- **No names.** None of the six names anyone.

### The second reading

Three passed as drafted (`made_folk`, `#scorned`, `#haven`). Three were changed:

- `#younger` lost "with heads like frogs'" (above).
- `hunters_of_kin` read "sworn to the Volcano Manor" in the present: false once its lord has fallen and the house
  is ended. Now two sentences, the oath in the past.
- `#letters` read "Like every recusant, you are sent": a universal claim the text does not make, and false once
  the requests close. Now the text's own general sentence, and "That has been your work."

Two points it left for later work, both noted in the research notes:

- **Holders of the recusant's lines.** They go by a character's own tie, never by a faction audience: "you hunt
  them" would be false of others of the house, such as the young knight who joins and never hunts.
- **The archer and the haven.** She may speak of the haven on her own road before two Great Runes and the
  plateau. That is for her stage lines; the library line keeps its condition.

## Checked

- `lint --knowledge --release`: 117 entries, 35 NPC files, 11 states: no finding.
- No unlock, pick or fixture golden moves; no C11 or C14 prompt moves.
- The unit test names this sheet for the two entries.
- Linux tests, and both Windows builds under Wine: see the release message and PLAN part 67.

## Found 2026-12-18: the haven is never given

The haven's `inside` was written to be told to the albinaurics with a profile, behind the same criteria as the
text beside it. As built it reaches neither of them. A tie to the whole entry does not take a part that has an
audience of its own, and the same tie, being from inside, holds that part back on every other path; so the old
man in the pot and the archer are never told it. The engine's listing of ties from inside now says so
("held back, never given"); its first form printed the text under the whole-entry tie as if it were given,
which is how sheet I1's note of this day came to count 34 holdings where the reader gives 32.

The mend is the one the troll smith already has for his war-leader's part: a tie to the part itself.

| Persona | Tie to add |
|---|---|
| `albus`, `latenna` | `to = "lore.peoples.albinaurics.made_folk#haven"`, `when = ["runes >= 2 && reached('altus')"]`, `inside = true`, `spoiler = 2` |

The old man has the haven in one own line already, at the step where he gives up the token; the archer's own
lines speak of her errand and the token and never of what her people seek. The tie gives both what their
people say of it, at the level and criteria sheet B23 set. The other parts held back and never given were read and are meant
so: what was done to the albinaurics' village (Gideon, whose deed it is), the first sufferer of the yellow
madness (the one it speaks of), the queen left by her champion (Ranni, Blaidd), the demi-human queens' staff
(Boc), and the three late parts of the giants' war (the smith).
