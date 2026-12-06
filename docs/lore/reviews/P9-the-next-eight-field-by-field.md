# Review sheet: the next eight, field by field (P9)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session drafted eight profiles from Lore's notes (`docs/authoring/lore/npcs/`): the lake's six (the
troll smith `iji`, Thops, Miriel, Hyetta, Rya, Boggart) and the rot country's two (Gowry, Millicent). Each has a
base stage only; none has a stage track yet. Sheet P7 tried their `[belongs]` tables alone; this sheet reads every
field of the eight persona files (the Engine session's). Nothing is changed in a persona file by Lore: what the
review would reword is listed for the Engine session to apply, and each file then names this sheet.

## The reading

Each field was read by P3's three questions (is it what a stranger meets at the first meeting and nothing later;
what in our notes holds it; is it plainly our own wording), by P3's method note (a field read at every stage must
be true at every stage), by the rule that a detail no note holds is left out (WHY§974), and by P4's rule for seed
lines (shown as they stand at every stage). The held-back names (WHY§945) and the effect words (PL5) were looked
for and not found: no field names the champion wed at the church, the girl on the lake's thief, the sick girl or
the sage, and the smith's own name waits. Lore's own values (`what_they_are`, `allegiance`, `tags`; O193) stand in
all eight as written. No field, tag, stir or seed line carries a hidden loyalty or a hidden deed (tracks rules 5
and 6): Rya's errand, Boggart's theft, what Gowry is and what Millicent is to the one who brought the rot are not
in them.

| Profile | Verdict | What holds it |
| --- | --- | --- |
| `iji` | one rewording; two changes to his `[belongs]` | ER04 §2.2, §2.4, §7: the anvil by the road, the house, the warning, the manner |
| `thops` | passes as written | ER04 §2.2, §2.4: the church, the poverty, the key he asks after, the teaching |
| `miriel` | passes as written | ER04 §2.2: the church, the wedding, both arts, absolution, the manner |
| `hyetta` | one seed line | ER04 §2.2, §7: the cliffs, the blindness, the fruit, the light, the manner |
| `rya` | one seed line | ER04 §2.2: the lake, the necklace, the manner |
| `boggart` | passes as written | ER04 §2.2: the shack, the trade, the challenge |
| `gowry` | one seed line | ER04 §2.2, §2.4: the shack, the ask, the manner, the teaching |
| `millicent` | passes as written | ER04 §2.2: the church, the sickness, the manner |

## The rewordings, for the Engine session

| File | Field | Now | Proposed | Why |
|---|---|---|---|---|
| `iji` | `deflections`, second | "Whom I serve is my own affair. Let us keep to the forge." | "Let us keep to the forge, traveller. It is what I am here for." | A deflection is shown as it stands whatever was asked. This one answers a single question, gainsays his own claim (he says openly that he is the royal house's smith) and points at a secret. |
| `hyetta` | `seed.beckon`, first | "Please, could you help me?" | "Please, is someone there?" | A seed line is shown at every stage, and her ask is her first stages' (P4). |
| `rya` | `seed.beckon`, third | "Please, wait. Could you help me?" | "Please, wait a moment." | The same: once the necklace is back she asks no help. |
| `gowry` | `seed.beckon`, third | "Ah, traveller. Might I ask a favour?" | "Ah, traveller. A word with an old man?" | The same: the favour is his first stage's. |

## The smith's `[belongs]`, Lore's own

- **Drop `[[belongs.also]] race = "troll"`.** His race tag says it, and the deriver reads the tag; the trial needed
  the row only because a stand-in has no tags. Hewg keeps his row, since his tag waits for S1.
- **His tie to his own people opens: `when = ["true"]`.** The trolls' entry now has its texts as they are told to a
  troll (sheet I1's addition), so he holds its three lines from inside, the third behind one Great Rune held as
  for anyone. His count rises from 159 to 162 units.

```toml
[[belongs.tie]]                     # his own people, from inside (the entry's `inside` texts)
to     = "lore.peoples.giants.trolls"
when   = ["true"]
inside = true
```

## The Engine session's points

1. **The smith's name:** keep "the smith" until S6 shows which name the first meeting gives (O196), as with the
   scribe. Our notes hold that he is first known as a smith and by name only later (ER04 §7).
2. **`seeks`:** read, and each is what its note holds at the first meeting; Millicent's is rightly empty.
3. **The smith's race said twice:** drop the `also` row (above).
4. **Gowry's race tag:** "human", by what is seen, as his note has it.
5. **O203:** the tables of the blind girl and the sick one stand as P7 has them until the owner answers.
6. **`where` in the second person:** agreed, and the eight read so already. Sheet P8's wording for Kalé's two
   stages follows it: "... beside your fire".

## Remarks that change nothing now

- **The asks are the first stage's.** In several of the eight the `seeks`, and the subjects and stirs that name
  the same thing, are true of the first meeting only: the key, the fruit, the necklace, the needle. With one stage
  each that is true at every stage there is. When S14.1.c brings the tracks, they move to the stage's road, as P3's
  note says, and the base keeps what is true throughout.
- **Gowry's honesty** is "guarded", and what he hides is in no field: it opens at its stage. His manner is "kindly
  in manner" and his claims begin "Says", so each stays true when it does.
- **Miriel's tic** ("Be at peace, traveller") and the others are stock phrases of each one's kind, plainly ours.
- **Hyetta's seed lines** hear and never see, as her note asks.

**No doubt for the owner** beyond O203, which is already put. No format, cap or method changes; the wordings are
the Engine session's to apply. With them the eight name this sheet, and thirty-three profiles are reviewed.
