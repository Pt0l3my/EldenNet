# Review sheet: the rot country from within (B17)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). The library held the rot country only as the grassland tells of it, with the battle and the general's name at
level 1. B17 is the ground its own people stand on, as B16 was for the lake.

What is here, all on `feat/lore`:

- six library entries (`content/eldenring/knowledge/lore/`), seven units, each
  `review = "B17-the-rot-country-from-within"`, which is this sheet: five beside B5's rot country and one beside
  B4's soldiers. A hundred and four entries in sixty-four files now;
- their research notes (new sections in `places/caelid.md` and `peoples/soldiery.md`) and one more claim in the
  primer's `regions.caelid`;
- the rot country's starting list in the kit (§4.1), planned from these entries.

No NPC file changes.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?".

- **Levels.** Every unit is spoiler 1 behind one Great Rune held (`runes >= 1`), as B16's are and for the same
  reason; the same open question covers them (B16's sheet, "For the owner").
- **What holds them.** The map's names and positions (O191); ER04 §2.2 for the castle and who holds it, and for the
  church above the sealed town; the primer's `regions.caelid` for the town's riddle and the castle on the coast.
  The rest is general knowledge kept to what is plainly met: where the swamp lies, where the road runs.
- **Names.** Places as the map names them. The host is named for its castle; the general's name is already level 1
  (`figures/redmane`, B10).
- **Left out on purpose:** what flowered in the swamp and who waits in it; the riddle's answer; the castellan; the
  festival and the dunes; the general's state; the northern ways and the dragons' sanctum.
- **No doubt for the owner.** No disputed lore, no rule bent, no change of format or cap.

## places/caelid.toml

- `lore.places.caelid.swamp` (spoiler 1; `runes >= 1`)
  > The Swamp of Aeonia lies at the heart of Caelid: a wide mire of rot, where the sickness is at its worst.
  Found by: swamp of aeonia, great swamp, lake of rot, heart of caelid.
- `lore.places.caelid.sellia` (spoiler 1; `runes >= 1`)
  > Sellia, Town of Sorcery, stands on the east side of Caelid's swamp. Its inner ways are sealed, and the seal is
  > said to answer to a riddle.
  Found by: sellia, town of sorcery, sealed town, riddle.
  - `#church`
    > The Church of the Plague stands on the heights behind Sellia.
    Found by: church of the plague, church above the town.
- `lore.places.caelid.highway` (spoiler 1; `runes >= 1`)
  > A highway runs east through the south of Caelid, along the southern edge of its great swamp, to the Impassable
  > Greatbridge.
  Found by: highway, south road, road east, great bridge.
- `lore.places.caelid.redmane_castle` (spoiler 1; `runes >= 1`)
  > Redmane Castle stands at the south-east end of Caelid, beyond the Impassable Greatbridge, and the soldiers in
  > red hold it.
  Found by: redmane castle, castle on the coast, soldiers' castle.
- `lore.places.caelid.cathedral` (spoiler 1; `runes >= 1`)
  > The Cathedral of Dragon Communion stands in ruins on Caelid's south coast.
  Found by: cathedral of dragon communion, dragon cathedral, south coast.

## peoples/soldiery.toml

- `lore.peoples.soldiery.redmanes` (spoiler 1; `runes >= 1`)
  > The soldiers in red are the Redmanes, the host of the general Radahn, and they have held Caelid against the rot
  > since his battle there.
  Found by: redmanes, soldiers in red, the general's host, radahn's soldiers.

## Who these lines are for

Two characters of the rot country are drafted with this batch (`docs/authoring/lore/npcs/`: Gowry, 20 units, and
Millicent, 13). Of the five first personas, Alexander's and Blaidd's festival stages stand at the castle; those are
level 2 and stay in words until S6.

## Checks

**Nothing moves** in the unlock golden (no file links the new lines yet) or in any prompt golden.

The job packs (C11, C14) are byte-identical to P3's. Native: 56 of 56. MinGW and clang-cl under Wine: 428 cases
each; clang-cl: no warning. Release lint: 104 entries, 16 NPC files, 9 states, no error, warning or report. The
seventeen drafts lint clean as real files against stand-in profiles (33 NPC files).

## Later (O198, 2026-12-05)

The place entries of this batch now open on `runes >= 1` or on `region('caelid')`. The general's host is a part of
the castle's entry, `lore.places.caelid.redmane_castle#host`, text unchanged: five entries, the same seven units.
