# Review sheet: the lake country from within (B16)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). Until now the library held the lake country only as the grassland tells of it, and two lines of its north. B16
is the ground its own people stand on: what a character met by the lake holds as plain fact, and what the five
first personas come to hold when their stages bring them there.

What is here, all on `feat/lore`:

- ten library entries (`content/eldenring/knowledge/lore/`), sixteen units, each
  `review = "B16-the-lake-country-from-within"`, which is this sheet: five beside B5's lake country, one beside
  B11's academy, one beside B13's keys, one beside B7's shallows, one beside B4's soldiers, and one in a new file,
  `history/age_of_the_tree.toml`. Ninety-eight entries in sixty-four files now;
- their research notes (new sections in `places/liurnia.md`, `places/raya_lucaria.md`, `things/keys_and_tokens.md`,
  `beasts/shore_and_marsh.md`, `peoples/soldiery.md`; a new note, `history/age_of_the_tree.md`), and the claims the
  primer lacked, in `regions.liurnia` and `regions.raya_lucaria`;
- the lake country's starting list in the kit (§4.1), planned from these entries.

No NPC file changes: no character of the lake has a profile yet, and a reviewed file is not changed in passing.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?".

- **Levels.** Every unit is spoiler 1 behind one Great Rune held (`runes >= 1`): the lake country's own ground is
  level 1 by the levels' definition, and the library has no other criterion for it today. That leaves it shut for
  a Tarnished who came round the castle with no Great Rune and stands in the lake; the question is with the Engine
  session for a number (see "For the owner").
- **What holds them.** The map's names and positions (O191); ER04 §2.2 for the church's pastor, his absolution and
  the wedding he tells of, and for a scholar by the lake who wants a key; the primer's history for the old war. The
  rest is general knowledge kept to what is plainly met by anyone who walks there: the shallow water, the drowned
  towns, the roads, the soldiers, the lobsters, the bridges and their sealed gates.
- **Names.** Places as the map names them, in the entries' `lexicon`. The champion of the old war is not named: his
  is the held-back name of the queen's second consort (WHY§945). The key is not called by the game's name for it,
  which stands among the search words only.
- **Hearsay told as hearsay.** Where a key lies ("is said to lie", and a dragon beside it) is worded as the dragon
  over the grassland's lake is: a file links it as rumour.
- **Left out on purpose:** why the land sank; what befell the village under the cliffs and who hides there; the mad
  village and the ravine of the north-east; the sealed tower in the lake; the belfries and the towers of the west;
  what the pastor is; a second key; the academy's knights by name; the manor's guard and whose seat it is; what
  became of the marriage, and the children.
- **No doubt for the owner in the texts.** No disputed lore, no rule bent, no change of format or cap.

## For the owner: one design question, with the Engine session for its number

How a region's own level-1 ground opens for a Tarnished standing in that region without the progress its criterion
asks for. Lore recommends letting a `places` entry name its own region as one more criterion (`region('liurnia')`),
so the line opens while the talk is there; the texts do not change either way.

## places/liurnia.toml

- `lore.places.liurnia.shallows` (spoiler 1; `runes >= 1`)
  > Liurnia's lake is shallow enough to wade or ride across almost anywhere, and whole towns lie drowned in it.
  Found by: lake, shallows, wading, drowned town, crossing the lake.
  - `#gate_town`
    > Academy Gate Town lies half under water at the foot of the academy's rock.
    Found by: academy gate town, gate town, town under the academy.
  - `#descent`
    > From the cliffs behind Stormveil Castle a path winds down to the south shore of Liurnia's lake.
    Found by: way down to the lake, cliffs behind the castle, south shore.
- `lore.places.liurnia.highways` (spoiler 1; `runes >= 1`)
  > A highway follows the east shore of Liurnia's lake north from the cliffs behind Stormveil Castle.
  Found by: highway, east shore, road north, bellum highway, road to the manor.
  - `#bellum`
    > The Bellum Highway climbs from the north-east of Liurnia's lake to the Grand Lift of Dectus.
    Found by: bellum highway, road to the lift, north-east.
  - `#west`
    > West of Liurnia's lake the land rises to high ground, and the road to Caria Manor climbs from the lake's
    > north-west shore.
    Found by: west shore, road to the manor, north-west.
- `lore.places.liurnia.church_of_vows` (spoiler 1; `runes >= 1`)
  > The Church of Vows stands on the heights east of Liurnia's lake, and its pastor gives absolution to one who has
  > wronged another.
  Found by: church of vows, absolution, atonement, pastor.
  - `#wedding`
    > The queen of the lake country and a champion of the Golden Order were wed at the Church of Vows.
    Found by: wedding, vows, queen's marriage.
- `lore.places.liurnia.albinauric_village` (spoiler 1; `runes >= 1`)
  > The Village of the Albinaurics lies under the cliffs at the south-west end of Liurnia's lake.
  Found by: village of the albinaurics, albinauric village, village under the cliffs.
- `lore.places.liurnia.jarburg` (spoiler 1; `runes >= 1`)
  > Jarburg is a village of living jars, tucked under the cliffs on the east side of Liurnia.
  Found by: jarburg, village of jars, jar village.

## places/raya_lucaria.toml

- `lore.places.raya_lucaria.approaches` (spoiler 1; `runes >= 1`)
  > Bridges reach the academy's rock from the south and from the east, and each ends at a sealed gate.
  Found by: bridge to the academy, south gate, east gate, way into the academy.

## things/keys_and_tokens.toml

- `lore.things.keys_and_tokens.academy_key` (spoiler 1; `runes >= 1`)
  > The academy's key is a piece of glintstone that answers to the seal on its gates.
  Found by: academy key, glintstone key, key to the academy, seal on the gates.
  - `#where`
    > A key to the academy is said to lie on an islet west of the academy's rock, where a dragon sleeps.
    Found by: where a key lies, islet, sleeping dragon.

## beasts/shore_and_marsh.toml

- `lore.beasts.shore_and_marsh.lobsters` (spoiler 1; `runes >= 1`)
  > Great lobsters hunt in Liurnia's shallows, and can strike a traveller from far off with a jet of water.
  Found by: lobster, great lobster, jet of water, lake beasts.

## peoples/soldiery.toml

- `lore.peoples.soldiery.lake_garrisons` (spoiler 1; `runes >= 1`)
  > Soldiers in the academy's colours still hold the lake country's highway, its camps and its drowned towns, and
  > take every traveller for an enemy.
  Found by: academy's soldiers, soldiers of the lake, camps on the highway, garrison.

## history/age_of_the_tree.toml

- `lore.history.age_of_the_tree.lake_wars` (spoiler 1; `runes >= 1`)
  > Long ago a champion of the Golden Order made war on the royal house of the lake country, then made peace and wed
  > its queen.
  Found by: war on the lake country, old war, golden order's champion, royal house of the lake.

## Who these lines are for

The lake's own characters when their profiles come. Six of the eight the primer names as met there are drafted
with this batch (`docs/authoring/lore/npcs/`: Thops, Miriel, Iji, Hyetta, Rya, Boggart; PLAN part 41); the other two
are first met at level 2 and wait for S6. Of the drafted second nine,
Sellen takes the academy's approaches and what its key is as fact, and Gideon Ofnir the old war
(`docs/authoring/lore/npcs/`). Of the five first personas, the stage segments (S14.1.c) take the lake's ground
where a stage stands in it: Boc, Patches and Varré each have one.

## Checks

**Nothing moves** in the unlock golden (no file links the new lines yet) or in any prompt golden.

The job packs (C11, C14) are byte-identical to P3's. Native: 56 of 56. MinGW and clang-cl under Wine: 428 cases
each; clang-cl: no warning. Release lint: 98 entries, 16 NPC files, 9 states, no error, warning or report. The
fifteen drafts (the second nine and the lake's six) lint clean as real files against stand-in profiles (31 NPC
files).

## Later (O198, 2026-12-05)

The owner answered the question above: "go with b". The place entries of this batch now open on `runes >= 1` or on
`region('liurnia')`. So that they open in the same way, four of its units were filed with the place they are seen
from, texts unchanged: the lobsters are `lore.places.liurnia.shallows#lobsters`, the soldiers
`lore.places.liurnia.highways#soldiers`, and the academy's approaches and key are one entry,
`lore.places.liurnia.academy_ways` (`#key`, `#key_where`). Seven entries of this batch remain, with the same sixteen
units; a hundred entries in sixty-four files. The old war stays behind progress alone.
