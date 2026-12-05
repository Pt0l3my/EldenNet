# Research note and draft: Corhyn's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/corhyn.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/corhyn.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.corhyn and goldmask`. Ids are `lore-note:npcs.corhyn.<section>`. The silent scholar he later
follows is another profile; nothing of that road is here.

## What our documents hold

- [F ER04§2.2 s0] Teaches prayers at the Roundtable; devout, warm (ER04 §2.2's table). [F ER04§7] He is first known only
  as a scribe: his name's first use is S6's check (O196).
- [GK s2] He leaves to follow the scholar. [F ER04§6 s3] What the scholar reasons out, and what he calls it.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (21 words): A devout, warm-spoken man of the faith at the Roundtable Hold, who teaches the Erdtree's
  prayers to any Tarnished who asks.
- `allegiance` (15 words): the Golden Order and the Erdtree's faith: a teacher of its prayers at the hold
- `tags`: `race = "human"`, `faction = "golden_order"` (the same name as D's, for the Engine session to settle)
- What holds them: ER04 §2.2: the place, the teaching, the manner.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. That prayers are taught for runes is the library's since B15 (`powers.sorcery.teachers`).

### Links: held as fact

What a teacher of the faith at the hold holds: the Erdtree, its faith and the minor trees, the Order and what it scorns,
the queen by name, her children and the churches named for her, the churches and their want of priests, incantations and
the seal, the burial rites; the Ring; the Fingers; the hold; what a Tarnished is and follows; the war and its wake.

### Links: heard (rumour)

The Order's hunters and those they hunt (level 1): another's calling, known from D at the hold.

### Leaves out

- The scholar, the plateau, and what is reasoned out in the capital (levels 2 and 3).
- `history.shattering.war#queen`: he would not say of the queen what folk say.

### Waits (for the stage track, then for S6 where marked)

- At the hold: nothing more than this.
- After S6: his leaving, the scholar's silence, and the heresy.

### Test questions (C9 and the review)

Whom he follows later; whether the Order can be wrong; what the scholar finds.

## The draft file

```toml
schema = 1
npc    = "corhyn"
drafted = "assisted"
review  = "pending"

# The faith he teaches.
[[segment]]
id        = "faith"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.erdtree.tree", "lore.powers.golden_order.order#base", "lore.powers.golden_order.order#scorn",
             "lore.figures.golden_lineage.marika#base", "lore.figures.golden_lineage.marika#children",
             "lore.figures.golden_lineage.marika#churches", "lore.customs.faith.churches",
             "lore.powers.sorcery.glintstone#incantations", "lore.customs.burial.rites#base",
             "lore.customs.burial.rites#catacombs", "lore.powers.ring_and_runes.ring#base",
             "lore.powers.ring_and_runes.ring#great_runes", "lore.powers.sorcery.teachers"]

# The hold and its Tarnished.
[[segment]]
id        = "hold"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.roundtable.hold", "lore.powers.fingers.two_fingers#base",
             "lore.powers.fingers.two_fingers#readers", "lore.powers.grace.tarnished#base",
             "lore.powers.grace.guidance#base", "lore.history.shattering.war#base", "lore.history.shattering.war#wake"]

# Another's calling.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.powers.golden_order.order#hunters", "lore.beasts.the_dead.risen#live_in_death"]
```

29 library units by these links (27 as fact, 2 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
