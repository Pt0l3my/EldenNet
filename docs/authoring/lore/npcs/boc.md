# Research note and draft: Boc's knowledge file

For `knowledge/npcs/boc.toml` (the first of the five v0.5 personas after Kalé; DESIGN §10.6, S14.1.b). A draft kept
here until two things exist: his persona file (`personas/boc.toml`, the Engine session's; the loader reads a
knowledge file only for an id that has a profile) and the owner's answer on the personas' names (asked
2026-12-04). Rests on the primer's `questlines.boc` and on ER07 §4.6. Ids are `lore-note:npcs.boc.<section>`.

## What our documents hold

- [F ER04§2.2 s1] A demi-human seamster, robbed and driven from his cave.
- [GK s1] First met hiding by the road in the shape of a bush, asking for his sewing things back.
- [F ER07§4.6] Three of his steps have labels: the start in Limgrave; lying beaten in the cave on the shore; become
  the Tarnished's attendant, first at the lake cliffs of Liurnia.
- [GK s1] He follows from grace to grace as a tailor, glad of the work. No label holds a later step.
- [GK s2, s3] What he longs for and what comes of it (the primer's steps 3 and 4): not in this file at all until
  spike S6 verifies his later flags; then as stages of his own track, never as library lines.

## What he can hold now, with no stage track

A line here must be true of him at every one of his stages, because `during()` and `since()` read a persona's own
stages and he has none yet. That leaves his craft, his kind, and the ground he grew up on. What changes with his
steps (robbed; beaten; in service; where he is) waits for the track and is listed under "Waits".

### craft: what he is (always)
- **Held to be so:** [F ER04§2.2 s1, written at 0: it is the first thing he says of himself] He is a seamster: he
  mends and alters clothes with needle and thread.
- **Leaves out:** who taught him and what she wished for him (his mother is a tie of his later steps, level 2).

### kin: his own people, as one of them tells it (by topic)
- **Held to be so:** [GK s0] His kind den in caves by the shore and follow the biggest among them. [GK s1, the
  library's `demi_humans#speakers` from the other side] One who talks and keeps a trade is no favourite of the pack.
- **Why his own text:** as Kalé links nothing that tells of the road traders as a stranger would, Boc links none of
  `peoples/demi_humans`: "most will set on a traveller" is not how he would say it.

### Links: what he has seen (fact)
The shore under the cliffs (`limgrave.shore#base`), the road and its lie (`limgrave.roads#base`, `#lie`), the
soldiers he hides from (`roads#soldiers`), the crabs and octopuses of the shallows (`shore_and_marsh.shallows`),
the rats and bats of the caves (`vermin.vermin`), wolves and strays (`wolves_and_hounds.wolves`), the roads by
night (`customs.roads.night_roads`), and what travellers make for themselves (`crafts.smithing#making`).

### Links: what he has heard (rumour)
What a Tarnished is (`grace.tarnished#base`) and the gold light they follow (`grace.guidance#base`); the castle on
the cliffs (`limgrave.castle#base`); the howling in the Mistwood (`limgrave.east_woods#base`); the dragon over the
lake (`limgrave.roads#dragon`).

### Leaves out
- `golden_order#scorn` (the faith scorns the misshapen): true to his life, but it leans on his later steps; it
  joins his file with the stage it belongs to.
- Everything north of the castle: he has not been. The lake country's lines become his as fact with his third
  step, by `since()`.
- The Roundtable Hold, the Fingers, ashes, sorcery: nothing brings them to a cave on the shore.

### Waits (for the persona file's stage track, then for S6 where marked)
- That his things were taken and he was driven out; that he lies hurt in the cave; that he serves the Tarnished
  and where: one segment each, by `during()` and `since()` on his own stages (labels exist for these three).
- His Altus and Leyndell stages, and his last steps: S6 first (no label holds them).

### Test questions (C9 and the review)
What he wants most; who his mother was; whether he will stay a demi-human; where he goes after the lake.

## The draft file

```toml
schema = 1
npc    = "boc"
drafted = "assisted"
review  = "pending"

[[segment]]
id        = "craft"
when      = ["true"]
mode      = "always"
certainty = "fact"
priority  = 60
topics    = ["seamster", "tailor", "sewing"]
text      = "A seamster mends and alters clothes with needle and thread, and asks little for it."

[[segment]]
id        = "kin"
when      = ["true"]
certainty = "fact"
priority  = 60
topics    = ["demi-human", "kin", "pack", "cave"]
text      = "The demi-humans of the shore den in its caves and follow the biggest among them. One who talks and sews is no favourite there."

[[segment]]
id        = "seen"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.limgrave.shore#base", "lore.places.limgrave.roads#base", "lore.places.limgrave.roads#lie",
             "lore.places.limgrave.roads#soldiers", "lore.beasts.shore_and_marsh.shallows",
             "lore.beasts.vermin.vermin", "lore.beasts.wolves_and_hounds.wolves",
             "lore.customs.roads.night_roads", "lore.things.crafts.smithing#making"]

[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.powers.grace.tarnished#base", "lore.powers.grace.guidance#base",
             "lore.places.limgrave.castle#base", "lore.places.limgrave.east_woods#base",
             "lore.places.limgrave.roads#dragon"]
```

Nineteen library units by these links. Two doubts in the draft, to settle when it lands: "and asks little for it"
(what holds it is only that he is glad of the work: likely cut), and whether `kin` at `certainty = "fact"` may say
"is no favourite there" before the track can say he was driven out (it may have to wait with the rest).
