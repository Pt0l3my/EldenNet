# Research note and draft: Irina's knowledge file

For `knowledge/npcs/irina.toml`. A draft kept here until a profile exists for her (the Engine session's). Rests on the
primer's `questlines.irina and edgar`. Ids are `lore-note:npcs.irina.<section>`. She cannot see, so nothing she holds is
held as seen: what is fact for her she has lived, or was told at home.

## What our documents hold

- [F ER04§2.2 s1] Irina, blind, waits by the road with a letter for her father, the castellan of the castle the
  misbegotten have taken.
- [GK s2] She is killed where she waits.
- [F ER04§7] A later character shares her face and her code; what that means is SPECULATION, and nothing of it is here.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (26 words): A blind woman sitting alone by the road on the rainy headland, fled from a castle its
  servants have taken, with a letter to send on.
- `allegiance` (16 words): the castle at the land's end and its castellan, a father who stayed at the post
- `tags`: `race = "human"`; no faction
- What holds them: ER04 §2.2 and the primer's first step. The castle is not named in the fields, since its name is not
  in the public lexicon; the library's entry names it.

## What she can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each (the kit's rule for a profile
without a track). What changes with the steps is under "Waits".

### Own lines

None yet. Her letter and her plea are her one stage's.

### Links: held as fact

What the castellan's daughter holds: the headland, the castle at its tip and the rising she fled; the misbegotten as
servants and how they are held; the common folk and how the wary live; the Erdtree's faith and the churches; the wake of
the war, and that no one dies as they should; that few travel by night.

### Links: heard (rumour)

The bridge and the soldiers on it, the walking tomb (whose bell is heard), the demi-humans, the road north and the
castle at its end, what a Tarnished is.

### Leaves out

- `powers.erdtree.tree#base`: a line of what can be seen.
- Her death, and the one who shares her face.

### Waits (for the stage track, then for S6 where marked)

- By the road: her letter and what she asks, in her words (S14.1.c). She has no later stage: once she is dead her
  profile is silent, as the Engine session's rule for the dead has it.

### Test questions (C9 and the review)

What happens to her; who killed her; who the blind woman by the lake is.

## The draft file

```toml
schema = 1
npc    = "irina"
drafted = "assisted"
review  = "pending"

# The headland she grew up on, and what she fled.
[[segment]]
id        = "home"
when      = ["true"]
certainty = "fact"
link      = ["lore.places.weeping_peninsula.headland#base", "lore.places.weeping_peninsula.headland#castle",
             "lore.places.weeping_peninsula.headland#rising", "lore.peoples.misbegotten.servants",
             "lore.peoples.commoners.folk", "lore.powers.erdtree.tree#faith", "lore.customs.faith.churches",
             "lore.history.shattering.war#wake", "lore.history.shattering.war#linger",
             "lore.customs.roads.night_roads#base"]

# What she has been told and cannot see for herself.
[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.weeping_peninsula.headland#bridge", "lore.places.weeping_peninsula.headland#tomb",
             "lore.peoples.demi_humans.packs#base", "lore.places.limgrave.roads#base",
             "lore.places.limgrave.castle#base", "lore.powers.grace.tarnished#base"]
```

19 library units by these links (13 as fact, 6 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Landed (2026-12-05, P3).** The file is `content/eldenring/knowledge/npcs/irina.toml`, reviewed on
`docs/lore/reviews/P3-castle-and-headland.md`, as drafted here: links alone. This note stays as the record of what waits
for the stage track.
