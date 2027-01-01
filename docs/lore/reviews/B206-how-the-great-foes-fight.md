# B206: how the great foes fight (2026-12-28)

"How do I beat him?" is what a Tarnished asks most, and nobody had an answer. Forty-odd such questions, each put to
somebody in place, brought who the foe is and nothing that helps. Ten new entries (`customs/counsel.toml`) each give
somebody one or two true things to say about how one foe fights.

## The ten

| Entry | Who can tell it |
|---|---|
| `bridge_warden`, with `#shackle` | folk about the castle; fighters by rumour; the shackle: the thief who sells it |
| `castle_lord` | the castle's folk; soldiers and fighters by rumour |
| `golden_rider` | who lives by the road; fighters and Tarnished by rumour |
| `gate_rider` | the plateau and the capital; soldiers, the learned and Tarnished by rumour |
| `risen_lion` | the peninsula; soldiers by rumour |
| `sorcerers` | fighters and sorcerers; folk by rumour |
| `red_wolf` | the academy's own |
| `general` | Caelid and his own men; soldiers and fighters by rumour |
| `swamp_commander` | Caelid; soldiers by rumour |
| `night_riders` | fighters and hunters; travellers and folk by rumour |

- **An entry each.** As parts of one entry they would all be told to whoever asks about one foe. They share a record
  of their own in the encyclopedia, "How the great foes fight".
- **They close.** Once the foe has fallen, its counsel is gone. The two on a kind of foe stay.
- **What they leave out.** Numbers, names of attacks, what a foe is weak to by the game's reckoning, and the second
  half of a fight that the game keeps for itself. The great ones near the end have no entry: nobody who can be asked
  would know, or the answer would tell too much.
- **The shackle is at level 1,** so that the wandering merchant doesn't hold it by rumour: he would soon be selling
  one.

## Checked

- Every fact in the wiki's page of its foe, read on 2026-12-28 (`docs/authoring/lore/customs/counsel.md`).
- 7 test talks with 12 questions. In one the warden is gone already: the counsel on him is gone too.
- 21,255 picks before and after. The first draft changed 94, on 12 questions, some for the worse: "against" the
  general was also found by "Why did Malenia come against Radahn?", and the words "library" and "storm" in the new
  texts moved the lines of three other talks. Reworded, 44 differ, on 6 questions: two about the golden knight, which
  now bring the counsel too, and four that lose or change a line that had nothing to do with them.
- Lint, encyclopedia check and the check of misread words: nothing new.
- The two of level 1 and the part: read by the Engine session on 2026-12-28 from what it knows of the game, no wiki
  opened. All three hold.

## After the second reading (2026-12-28)

The second reader saw that the wolf's counsel closed only at the queen's fall, so that somebody who had beaten the
wolf was still told that it lets nobody go on. The catalogue held the wolf's own fall already, and those of the beast
of Castle Morne and of the commander in the swamp: all three had been overlooked. They close at the foe's own fall
now, and still at the later step as before.

The library's lines were then searched for the catalogue's other foes. One more line spoke of a foe as if it were always
there: the knight at the far end of the Lakeside Crystal Cave (`boss.crystal_knight`). It has a
second wording for afterwards.

Twenty lines on caves, mines, tombs and ruins name a last guardian whose fall has no number in the catalogue. They
stay as they are until Quarry has one: what somebody has heard of a cave may well be out of date, so this is a flaw,
not a fault.

Two test talks (`b206-fallen-*`); no pick of the 21,255 differs, for none of their states has these foes fallen.

Later, 2026-12-28: Quarry had the numbers of 19 of the twenty; the twentieth has no fall at all. See B208.
