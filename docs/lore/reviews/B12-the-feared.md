# Review sheet: the feared, and the castle within (B12)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B12 is the last general ground at spoiler 0 and 1 that our notes held unwritten: four kinds a traveller learns to
fear, and Stormveil Castle from within its gate.

What is here, all on `feat/lore`:

- five library entries (`content/eldenring/knowledge/lore/`), 8 units, from the research notes in
  `docs/authoring/lore/` (`peoples/clergy.md`, `peoples/invaders.md`, `powers/frenzy.md`, `places/stormveil.md`), each
  `review = "B12-the-feared"`, which is this sheet. Seventy-two entries in all now;
- Kalé's file, reviewed again as a whole: one new unit, 122 of 128.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?". The primer's
lines for this ground are all general knowledge, which is no source by itself, so every line keeps to what a
traveller sees.

- **Levels.** The castle within and its gate are spoiler 0. The other six units are spoiler 1 and wait for the first
  Great Rune. Nothing is above 1.
- **No one is named,** and no file is named for a hidden loyalty: the Tarnished who hunt their own as red phantoms
  are under `peoples/invaders`, for what their quarry sees, since whom they serve is level 2.
- **"Bloody fingers"** is their own name for themselves, as "recusant" is another's; it is written without
  capitals, as a kind.
- **Left out for want of a source:** what the monks guard, and that they may not use it; that the perfumers were
  healers once; that the mad are pitied; whose castle it was before.
- **Held back:** the fire of the giants. Its one line points at the journey's turn.
- **No doubt for the owner.** Nothing of spoiler 2 or more, no disputed lore stated as fact, no rule bent, no change
  of format or cap.

## Kalé's file, reviewed as a whole

One new unit, in `road_talk` beside the other talk of the castle, as rumour: how the main gate is held and the side
way round it. It is what a traveller turned back from the gate would tell a trader on the road below.

**Nothing moves** in the job packs (C11, C14: byte-identical to B11's). The unlock golden gains his one line at each
state and loses none. No prompt golden changes.

## peoples/clergy.toml

- `lore.peoples.clergy.fire_monks` (spoiler 1, one Great Rune held)
  > Monks in red cowls wield flame, and keep to camps and forts of their own in the wilds.
  Found by: fire monk, monks, red cowl.
- `lore.peoples.clergy.perfumers` (spoiler 1, one Great Rune held)
  > Perfumers carry cases of bottles, and what they scatter from them burns or poisons. They are met on the Altus
  > Plateau and about the capital.
  Found by: perfumer, perfume, case of bottles.

## peoples/invaders.toml

- `lore.peoples.invaders.bloody_fingers` (spoiler 1, one Great Rune held)
  > Bloody fingers are Tarnished who cross into another's path as red phantoms, to kill them.
  Found by: bloody finger, red phantom, invader.
- `lore.peoples.invaders.bloody_fingers#hunters` (spoiler 1)
  > There are those who hunt the bloody fingers in turn.
  Found by: hunter of bloody fingers, hunts the invaders.

## powers/frenzy.toml

- `lore.powers.frenzy.yellow_madness` (spoiler 1, one Great Rune held)
  > In a few places the folk have gone mad, with a yellow flame burning in their eyes, and their gaze passes the
  > madness on.
  Found by: madness, yellow flame, yellow eyes, frenzy.

## places/stormveil.toml

- `lore.places.stormveil.within` (spoiler 0)
  > Within its gate, Stormveil Castle climbs the cliff in walls, towers and wind-scoured walks, and its garrison
  > holds them.
  Found by: inside the castle, within stormveil, into the castle.
- `lore.places.stormveil.within#gate` (spoiler 0)
  > The main gate of Stormveil Castle is covered by great bolt-throwers, and a broken side way goes round it along
  > the cliff.
  Found by: main gate, side way, way in.
- `lore.places.stormveil.within#stitched` (spoiler 1, one Great Rune held)
  > Things stitched together out of many arms and legs walk Stormveil's halls.
  Found by: many arms, stitched, grafted.
