# Review sheet: the Tarnished's own ground and the small beasts of the first roads (B7)

For the owner's review, field by field (PL12; proposal 0006 §9.2), as the sheets before it. B7 is general ground at
spoiler 0 and 1, which needs no check in game. It has two halves: what is said of where Tarnished gather and of
those among them who hunt their own kind, with the ashes they call on; and the small beasts a traveller meets in
the first hours (crabs, octopuses, rats, bats, eagles, the castle's war-hawks).

What is here, all on `feat/lore`, each `drafted = "assisted"` and `review = "pending"`:

- six library entries (`content/eldenring/knowledge/lore/`), 14 units, from the research notes in
  `docs/authoring/lore/` (`places/roundtable.md`, `peoples/recusants.md`, `powers/spirits.md`,
  `beasts/shore_and_marsh.md`, `beasts/vermin.md`, `beasts/birds.md`);
- one new alias table (at the end);
- no character's file: **nobody links these lines yet**, so nothing a character says changes with this batch. Kalé
  stands at 61 of the 64 library lines a character may link, and that limit is a question now on its way to you
  through the Engine session. These entries wait for the characters who would speak of them.

Three things to know when judging it:

1. **No one is named.** The Roundtable Hold and the Volcano Manor are named as the map names them (O191); nobody
   in either is.
2. **Four units are at spoiler 1** and wait for the first Great Rune: what the Two Fingers ask at the Hold, the
   recusants (both lines), and the spirit tuner's craft. At the start, the hunters of Tarnished are only the
   rumour the grassland's batch already holds ("Some Tarnished hunt their own kind").
3. **The Hold's later changes are not here.** What becomes of it late in the journey is spoiler 2 and above, and
   waits for the in-game check of flags.

What the entries leave out on purpose: where the Hold stands and who rules it; that its peace is ever broken; who
is lord of the Manor and why its guests hunt; who gives the bell; who becomes a spirit tuner.

To answer: "all fine", or the unit's reference with the change wanted.

## The review (2026-12-04): Lore's, as the owner delegated

While this sheet waited, the owner wrote:

> don't need to ask me about approving descriptions, my input is needed for doubts and complex decisions

So this sheet was not answered by the owner. Lore read each of its fourteen units again by the review's question
(0006 §9.2: could a person of the land, at this state, know and say it?), found no doubt among them (no one is
named, nothing is above spoiler 1, and nothing here is disputed lore), and recorded the six entries as
`review = "B7-tarnished-ground"`, which is this sheet. From here on a sheet is each batch's record, not a request:
the owner is asked only about doubts and complex decisions (the kit, §4 step 7).

One line changed after that review, on the Engine session's question (it could not place singing bats in the game):
`lore.beasts.vermin.vermin#bats` said "The oldest of them sing"; that they are the oldest was ours and held by
nothing, so it now says only what is heard. The research note records the check (`beasts/vermin.md`, Later).

## beasts/birds.toml

- `lore.beasts.birds.birds` (spoiler 0)
  > Eagles nest on the sea cliffs and the high crags, and will stoop on a traveller caught on open ground.
  Found by: eagle, bird, crag.
- `lore.beasts.birds.birds#warhawks` (spoiler 0)
  > The castle's soldiers fly war-hawks with blades bound to their talons.
  Found by: war-hawk, hawk, falconer.

## beasts/shore_and_marsh.toml

- `lore.beasts.shore_and_marsh.shallows` (spoiler 0)
  > Great crabs lie under the mud of lakes and shallows, and seize whoever wades past.
  Found by: crab, shallows, wading.
- `lore.beasts.shore_and_marsh.shallows#octopus` (spoiler 0)
  > Fat land octopuses lie on the beaches and in sea caves, slow until something comes near.
  Found by: octopus, beach, sea cave.

## beasts/vermin.toml

- `lore.beasts.vermin.vermin` (spoiler 0)
  > Rats as big as dogs run in packs in caves, cellars and catacombs.
  Found by: rat, vermin, cellar.
- `lore.beasts.vermin.vermin#bats` (spoiler 0)
  > Great bats hang in ruins and caves and hunt by night. Some are heard singing after dark, in something like a
  > woman's voice.
  Found by: bat, singing, night song.

## peoples/recusants.toml

- `lore.peoples.recusants.hunters_of_kin` (spoiler 1, once the Tarnished holds a Great Rune)
  > Recusants are Tarnished who have turned on their own kind and hunt them, sworn to the Volcano Manor.
  Found by: recusant, volcano manor, hunt tarnished.
- `lore.peoples.recusants.hunters_of_kin#letters` (spoiler 1)
  > A recusant is sent after a quarry by letter, and is rewarded when it is done.
  Found by: manor's letter, quarry, bounty.

## places/roundtable.toml

- `lore.places.roundtable.hold` (spoiler 0)
  > Tarnished still on the road gather at the Roundtable Hold. No road leads there: grace brings them.
  Found by: roundtable, the hold, tarnished gather.
- `lore.places.roundtable.hold#peace` (spoiler 0)
  > No blood may be shed in the Roundtable Hold, and rivals sit at one table there.
  Found by: no fighting, truce, bloodshed.
- `lore.places.roundtable.hold#folk` (spoiler 0)
  > Some at the Roundtable Hold guide, some trade or smith, and some have given up the road.
  Found by: smith, hold's folk, given up.
- `lore.places.roundtable.hold#errand` (spoiler 1, once the Tarnished holds a Great Rune)
  > The Two Fingers of the Roundtable Hold receive only a Tarnished who holds a Great Rune, and send them after the
  > rest.
  Found by: audience, fingers' errand, hunt the shardbearers.

## powers/spirits.toml

- `lore.powers.spirits.ashes` (spoiler 0)
  > The ashes of the dead can be called up to fight beside a Tarnished who carries the right bell.
  Found by: ashes, spirit ashes, summon, spirit bell.
- `lore.powers.spirits.ashes#tuner` (spoiler 1, once the Tarnished holds a Great Rune)
  > A spirit tuner can strengthen such ashes. The craft is rare.
  Found by: spirit tuner, tuning, strengthen ashes.

## knowledge/aliases.toml

One new table (for finding a line only, never shown):

- falcon → hawk
