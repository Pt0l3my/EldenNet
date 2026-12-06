# Review sheet: the second nine, field by field (P5)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session drafted nine profiles from Lore's notes (`docs/authoring/lore/npcs/`): Melina, the witch met at
the church by night (`ranni`), D, Sellen, Fia, Hewg, Enia, Gideon Ofnir and the scribe (`corhyn`). Each has a base
stage only; none has a stage track yet. This sheet reads every field of the nine persona files
(`content/eldenring/personas/`, the Engine session's) and reviews the nine knowledge files that land with it
(`content/eldenring/knowledge/npcs/`, Lore's). Nothing is changed in a persona file by Lore: what the review would
reword is listed for the Engine session to apply, and each file then names this sheet.

## The reading

Each field was read by P3's three questions (is it what a stranger meets at the first meeting and nothing later;
what in our notes holds it; is it plainly our own wording), by P3's method note (a field read at every stage must be
true at every stage), and by the rule that a detail no note holds is left out (WHY§974). The held-back names
(WHY§945) and the effect words (PL5) were looked for and not found. Lore's own values (`what_they_are`,
`allegiance`, `tags`; O193) stand in all nine as written.

| Profile | Verdict | What holds it |
| --- | --- | --- |
| `melina` | passes as written | ER04 §2.2: the accord, the steed, the manner |
| `ranni` | passes as written | ER04 §2.2: the church by night, the gift, the manner |
| `d` | passes as written | ER04 §2.2: the armour, the village, the calling, the manner |
| `sellen` | passes as written | ER04 §2.2: the cellar, the casting out, the teaching |
| `fia` | one rewording | ER04 §2.2: the hold, what she offers, the manner |
| `hewg` | passes as written | ER04 §2.2: the forge, the chain, the manner |
| `enia` | passes as written | ER04 §2.2: the Fingers' word, the trade |
| `gideon_ofnir` | one rewording | ER04 §2.2: the hold's leader, knowledge at a price in news |
| `corhyn` | passes as written | ER04 §2.2 and §7: the prayers, the manner, the name held back |

## The two rewordings, for the Engine session

1. **`fia`, `stirs`:** "talk of the dead" becomes "talk of the dying". Her stated calling is the dying. The dead,
   and those who do not stay dead, are her hidden cause, which opens once at its stage (tracks rule 6); a stir is
   read at every stage, and this one would warm her to that talk from the first meeting.
2. **`gideon_ofnir`, `seeks`:** drop the second, "See the Fingers' errand carried through". No note holds that he
   wants it, only that he leads the hold and gathers news; and it is not true of him at every stage (why he turns
   at the last is level 3). His `allegiance` already says what he tells a stranger.

## Remarks that change nothing

- **Melina's `at`.** Her base stage stands in Limgrave, though she is met at grace wherever the Tarnished rests,
  so her hearing of news is Limgrave's. It can follow the Tarnished's region once the core feeds it (PLAN part
  44's gap); her stage track is the place to say it.
- **The witch's sorcery.** Her subjects and stirs name sorcery. It is a witch's art and level 0 in the library, and
  her knowledge file links it; her house and its moon stay out until her stage.
- **Sellen and the moon.** Her file holds the moon's sorcery of the lake's royal house as rumour at level 1: it is
  her school's rival, not her own, and her note says so.
- **Enia.** That she speaks only to a Tarnished who bears a Great Rune (the Engine session's change after the
  draft) is true at every stage at which she can be met.

## The Engine session's three questions

- **The scribe's display name:** keep "the scribe" until S6 shows which name the first meeting gives (O196).
- **D, Fia and Enia:** no title. What ER04 §2.2's role column capitalises is each one's kind, as with Yura in P3.
- **The witch:** keep the title "Witch" with the name "Renna": the first meeting's display name is both, and O196
  splits them into title and name.

## The nine knowledge files: the review (2026-12-05), Lore's

Each is its note's draft, unchanged but for the review id, read once more against the profile it now sits beside.
All nine are links alone: no line of their own, no standing line, no news. What each leaves out, and what waits
for its stage track or for S6, is in its note.

| File | Units open at most | Of which rumour | Kept out, and why |
| --- | --- | --- | --- |
| `melina` | 34 | the castle and its lord, the capital | what folk say of the queen; the thorns and the forge (level 2) |
| `ranni` | 14 | none | her house, its queen, its manor and its moon (rule 6) |
| `d` | 30 | the castle and its lord; a burial rite | the first dead of the demigods (level 2 and more) |
| `sellen` | 25 | the castle and its lord, the roads, the moon's sorcery | the lake's queen: a link would point at what comes later |
| `fia` | 11 | none | those who live in death, and their hunters (rule 6) |
| `hewg` | 13 | the war and its wake, the errand, the miners | anything of the lands; what folk say of the queen |
| `enia` | 22 | the castle's lord | each demigod by name but the first; the Order's scorn |
| `gideon_ofnir` | 51 | the castle and its lord, the lake's queen, the red general | the made folk and their village (a hidden deed); held-back names |
| `corhyn` | 29 | the risen dead; a part of the Order's teaching | what folk say of the queen |

The goldens (`tests/knowledge/golden/unlock/<id>.txt`) were read at each of the ten fixture states: no unit of
spoiler 2 or more opens for any of the nine, and none of the units named in the last column appears.

## What moved, and the checks

- Nine new files under `knowledge/npcs/`, each `review = "P5-the-second-nine"`; nine new golden files; the
  sixteen earlier goldens are unchanged. The release lint reads "100 entries, 25 NPC files, 10 states: 0 errors, 0
  warnings, 0 reports", so its nine KN9 reports are gone.
- The C11 and C14 job packs are byte for byte P3's.
- The tests name the twenty-five files and hold the nine to "links alone" on this sheet.
