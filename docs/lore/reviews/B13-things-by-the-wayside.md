# Review sheet: things by the wayside (B13)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B13 is what a traveller meets on the road and what a Tarnished carries, told as it is seen, with two old powers
as they are met.

What is here, all on `feat/lore`:

- ten library entries (`content/eldenring/knowledge/lore/`), 11 units, from the research notes in
  `docs/authoring/lore/` (`things/wayside.md`, `things/flasks.md`, `things/keys_and_tokens.md`, `powers/dragons.md`,
  `powers/crucible.md`, and a new section of `beasts/vermin.md`), each `review = "B13-things-by-the-wayside"`, which
  is this sheet. Eighty-two entries in all now;
- a seventh primer note, `primer/things.md`, so that these lines rest on our own notes as every other line does;
- Kalé's file, reviewed again as a whole: three new units, 125 of 128.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?". Our research
documents hold none of this ground, so every claim is general knowledge, and each line keeps to what any traveller
plainly sees or meets: no maker, no cause, no purpose.

- **Levels.** Eight entries are spoiler 0. Dragon communion and the Crucible knights are spoiler 1 and wait for the
  first Great Rune. Nothing is above 1.
- **Not the game's names for things.** The flasks, the seed and the stone key are spoken of plainly; the game's
  names for them stand among the search words only. "Crucible" is the knights' own name and is in its entry's
  lexicon; no one else is named.
- **One line reworded in the review:** the snare chest's sentence lost a muddled "them" and "it".
- **Left out on purpose** (each note has the list): whose the walking tombs are and what they hold; who made the
  gates and the pillars; what the beetles carry; what too much of a dragon's power does; what the Crucible is.
- **No doubt for the owner.** Nothing of spoiler 2 or more, no disputed lore stated as fact, no rule bent, no change
  of format or cap.

## Kalé's file, reviewed as a whole

Three new units: the map pillars of the roads, as fact, with the ways of the road (`road_ways`); the gates of light
and the walking tombs, as rumour, with the other wonders travellers speak of (`wonders`). He has three places left.

**Nothing moves** in the job packs (C11, C14: byte-identical to B12's). The unlock golden gains his three lines at
each state and loses none. No prompt golden changes.

## things/wayside.toml

- `lore.things.wayside.map_pillars` (spoiler 0)
  > Stone pillars stand by the roads, and at the foot of each a map of the country round about can be had.
  Found by: map, map pillar, stone pillar.
- `lore.things.wayside.pointing_statues` (spoiler 0)
  > By some roads stands a stone figure with an arm raised, pointing the way to the nearest catacomb.
  Found by: pointing statue, stone figure, statue by the road.
- `lore.things.wayside.waygates` (spoiler 0)
  > Here and there a gate of pale light stands between old stones, and whoever steps through it comes out somewhere
  > far away.
  Found by: waygate, gate of light, sending gate, portal.
- `lore.things.wayside.trap_chests` (spoiler 0)
  > Some chests are snares: a mist comes out, and whoever lifted the lid wakes somewhere far off.
  Found by: trapped chest, chest trap, snare chest.
- `lore.things.wayside.walking_tombs` (spoiler 0)
  > Great stone tombs walk the land on legs of their own, tolling a bell as they go.
  Found by: walking tomb, walking mausoleum, mausoleum, tolling bell.

## things/flasks.toml

- `lore.things.flasks.tears` (spoiler 0)
  > A Tarnished carries flasks of red and blue tears, to close wounds and to restore spent strength, and resting at
  > grace refills them.
  Found by: flask, flask of tears, red tears, blue tears.
- `lore.things.flasks.tears#seeds` (spoiler 0)
  > A seed from one of the small golden saplings by the roads adds to the flasks a Tarnished can carry.
  Found by: golden sapling, sapling, golden seed.

## things/keys_and_tokens.toml

- `lore.things.keys_and_tokens.imp_seals` (spoiler 0)
  > Some doors are barred by a mist and a stone imp, and open only to a sword-shaped key of stone, which is spent in
  > the opening.
  Found by: imp statue, stone imp, stonesword key, sealed door, mist door.

## beasts/vermin.toml (one new entry)

- `lore.beasts.vermin.scarabs` (spoiler 0)
  > Beetles that roll a shining ball before them flee from travellers, and leave something of worth behind when
  > caught.
  Found by: scarab, dung beetle, beetle.

## powers/dragons.toml

- `lore.powers.dragons.communion` (spoiler 1, one Great Rune held)
  > At the churches of dragon communion, one who has slain a dragon eats its heart at the altar and takes something
  > of its power.
  Found by: dragon communion, dragon heart, eat the heart.

## powers/crucible.toml

- `lore.powers.crucible.knights` (spoiler 1, one Great Rune held)
  > Crucible knights go in old red-gold armour, and sprout a tail or wings as they fight.
  Found by: crucible, crucible knight, knight with a tail.
