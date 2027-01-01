# Research note and draft: Melina's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/melina.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/melina.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.melina`. Ids are `lore-note:npcs.melina.<section>`. She is the Tarnished's own companion on the
road, met at grace and nowhere else, and what she is and what she means to do are kept to the journey's last steps.

## What our documents hold

- [F ER04§2.2 s0] Comes to the Tarnished at a grace near the gate and offers an accord: runes turned into strength, in a
  maiden's place, for passage to the foot of the Erdtree. She gives the horned steed. Calm, guarded, terse (ER04 §2.2's
  table).
- [GK s1] Brings the Tarnished to the Roundtable Hold; speaks at certain churches, passing on words of the queen's. [GK
  s2] At the capital she names the giants' forge. [F ER04§6 s3] What she does there.
- No text holds her parentage (ER04 §7).

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (27 words): A calm, guarded woman who comes unasked to a Tarnished resting at grace and offers an
  accord: runes turned to strength, for passage to the Erdtree's foot.
- `allegiance` (19 words): none named: no maiden of the Fingers; in accord with this Tarnished, on an errand to the
  Erdtree's foot
- `tags`: `race = "human"`, by what is seen; no faction, now or later (her purpose is a reveal)
- What holds them: ER04 §2.2: the accord, the steed, the manner. That she is no finger maiden is the accord's own
  wording ("in a maiden's place").

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. What she asks and offers is her persona's (`claims`, `seeks`); her words at the churches are a stage's, each tied
to its place.

### Links: held as fact

What one who guides a Tarnished holds: what the Tarnished are and claim, grace and where it gathers, the Fingers, their
maidens and the maidenless, that runes are carried by everything living, the flasks and the gold signs; the Ring and its
shards, the Erdtree and its faith, the Order, the queen by name and her children; the war and its wake; the steed she
gives; the hold she leads to.

### Links: heard (rumour)

The castle and its lord, which stand first on the Tarnished's road, and the capital at the Erdtree's foot (level 1 by
the library's criterion): nothing holds that she has seen either.

### Leaves out

- What she is, whose daughter, and what she means to do at the forge (level 3).
- The thorns that bar the Erdtree and the giants' forge (level 2): hers to say at the capital, not before.
- `history.shattering.war#queen`: what folk say of the queen is not her account of her.

### Waits (for the stage track, then for S6 where marked)

- At the churches: the queen's words she passes on, one segment to a place (S14.1.c; whether they are lines of ours or
  the game's own shown as they are is the Engine session's question).
- After S6: the capital, the forge, and the other ending in which she leaves.

### Test questions (C9 and the review)

What she is; who her mother is; what the forge will cost; why she has no body of her own.

## The draft file

```toml
schema = 1
npc    = "melina"
drafted = "assisted"
review  = "pending"

# What a guide of the Tarnished holds.
[[segment]]
id        = "tarnished"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.grace.tarnished", "lore.powers.grace.guidance#base", "lore.powers.grace.guidance#rest",
             "lore.powers.fingers.two_fingers#base", "lore.powers.fingers.two_fingers#maidens",
             "lore.powers.fingers.two_fingers#maidenless", "lore.things.flasks.tears#base", "lore.customs.oaths.signs",
             "lore.customs.trade.runes_as_coin#carried", "lore.beasts.spirit_beasts.spirits#steed",
             "lore.places.roundtable.hold"]

# The Ring, the tree and the queen's house, as anyone of the faith knows them.
[[segment]]
id        = "order"
when      = ["true"]
certainty = "fact"
link      = ["lore.powers.ring_and_runes.ring#base", "lore.powers.ring_and_runes.ring#great_runes",
             "lore.powers.erdtree.tree", "lore.powers.golden_order.order#base",
             "lore.figures.golden_lineage.marika#base", "lore.figures.golden_lineage.marika#children",
             "lore.figures.golden_lineage.marika#churches", "lore.history.shattering.war#base",
             "lore.history.shattering.war#wake", "lore.customs.faith.churches"]

# What stands ahead on the road, not seen by her that we hold.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.figures.golden_lineage.godrick#lord", "lore.places.leyndell.capital#base"]
```

34 library units by these links (30 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

## Common knowledge (B221, 2027-01-01)

She counts among the common folk as well (`folk`), and so knows what anybody in the land knows: its beasts, its
soldiers, the jars, the traders. Much of it is hearsay. Asked for a horse, she holds the common line that nobody sells
one beside her own on the whistle.
