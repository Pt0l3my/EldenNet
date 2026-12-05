# Research note and draft: Hewg's knowledge file

**Landed 2026-12-05 (P5):** the file is `content/eldenring/knowledge/npcs/hewg.toml`, reviewed on
`docs/lore/reviews/P5-the-second-nine.md`. This note stays as its research note; the draft below is as it landed.

For `knowledge/npcs/hewg.toml`. A draft kept here until a profile exists for him (the Engine session's). Rests on the
primer's `questlines.hewg`. Ids are `lore-note:npcs.hewg.<section>`. Who bound him to the forge, and to what work, is a
reveal of his later steps.

## What our documents hold

- [F ER04§2.2 s0] The hall's smith, chained to his forge, gruff and tireless; fatalistic, terse, work first (ER04 §2.2's
  table).
- [GK s2] He is bound by the queen to make a weapon that can kill a god. [GK s3] His memory goes as the hall fails.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (22 words): The Roundtable Hold's smith, chained to the forge: rough-spoken, short with words and
  tireless, with no talk for anything but the work.
- `allegiance` (16 words): the forge: a prisoner of the hold, who smiths for whichever Tarnished brings arms and stone
- `tags`: `race = "misbegotten"` if S1's rows bear it out (what a stranger sees; a new value); no faction (who bound him
  is a reveal)
- What holds them: ER04 §2.2: the forge, the chain, the manner. That he is of the misbegotten is GK and waits for the
  row.

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None. His trade is the library's (`things.crafts.smithing`, `things.crafts.battle_arts`), held as fact.

### Links: held as fact

What a smith chained in the hold holds: smithing and its stone, the arts of battle set into a weapon, the hold, its
peace and its folk, what a Tarnished is and claims; and, if he is of the misbegotten, what the land makes of them.

### Links: heard (rumour)

What the hold's Tarnished say across his anvil: the Fingers' errand (level 1), the war and its wake, the miners who cut
the stone.

### Leaves out

- Who chained him, and the weapon he is to make (level 2).
- `history.shattering.war#queen`: what folk say of the queen, from one she bound.
- Anything of the lands: he has not left the forge.

### Waits (for the stage track, then for S6 where marked)

- At the forge: nothing more than this.
- After S6: the binding; the maiden he teaches (Roderika's road); his failing memory (level 3).

### Test questions (C9 and the review)

Who chained him; what he is forging and for whom; what he remembers of the world outside.

## The draft file

```toml
schema = 1
npc    = "hewg"
drafted = "assisted"
review  = "pending"

# His trade and his place.
[[segment]]
id        = "forge"
when      = ["true"]
certainty = "fact"
link      = ["lore.things.crafts.smithing#base", "lore.things.crafts.battle_arts", "lore.places.roundtable.hold#base",
             "lore.places.roundtable.hold#peace", "lore.places.roundtable.hold#folk",
             "lore.powers.grace.tarnished#base", "lore.powers.grace.tarnished#claim",
             "lore.peoples.misbegotten.servants"]

# Said across the anvil.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.roundtable.hold#errand", "lore.history.shattering.war#base",
             "lore.history.shattering.war#wake", "lore.things.crafts.smithing#miners"]
```

13 library units by these links (9 as fact, 4 as rumour). Every own line and every link is read again by the review's
questions when the file lands.
