# Review sheet: the land's ways and works (B8)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B8 is general ground at spoiler 0 and 1, which needs no check in game: how the land travels, prays, punishes and
makes, and three things every traveller meets (the trolls, the wild herds, the rot's name).

What is here, all on `feat/lore`:

- seven library entries (`content/eldenring/knowledge/lore/`), 18 units, from the research notes in
  `docs/authoring/lore/` (`peoples/giants.md`, `powers/rot.md`, `customs/law.md`, `things/crafts.md`,
  `customs/roads.md`, `customs/faith.md`, `beasts/grazers.md`), each `review = "B8-ways-and-works"`, which is this
  sheet. Forty-six entries in all now;
- three new alias tables (at the end);
- Kalé links fifteen of the eighteen (114 of the 128 a file may link), so his file was read again as a whole and
  carries this sheet's name too;
- two new subcategories beside the kit's first plan: `customs/law` and `beasts/grazers`. `things` has its first file.

## The review (2026-12-04): Lore's

Each unit was read by the review's question (proposal 0006 §9.2): could a person of the land, at this state, know it
and say it? Then each of Kalé's new links by the same question asked of him, and at what certainty.

- **No one is named.** "Evergaol" is the map's own word for the stone rings, part of each one's name there (O191); it
  stands in the entry's lexicon. "Two of the queen's children" is as far as the rot's coming goes, in the words the
  Shattering's entry already uses.
- **Two units are at spoiler 1** and wait for the first Great Rune: how the rot came on Caelid, and whose side the
  trolls took in the giants' war. Nothing is above spoiler 1. Kalé links neither.
- **Six lines were reworded during the review, each because it said more than anything holds.** Wild trolls had
  "slipped their chains" (now: "serve no one"); an Evergaol stood "on a lonely height" (not all do: "in a lonely
  place") and "few come back out" of one (now only that whoever steps in faces the prisoner alone); the herds ran wild
  "now that few are left to herd or hunt them" (now: "no one herds them"); the churches were roofless "since the war"
  (now: "in ruins"); a cellar held "something of the old household" (now: "not all of them have been emptied"). The
  same fault as B7's singing bats, caught before the push this time.
- **Search words kept off common ones.** "game" and "charge" (a trader is asked what he charges) were dropped from the
  herds; "mine" from the tunnels; the night roads are found by "by night", "at night" and "after dark", never by
  "night" alone.
- **Left out on purpose** (each note's "Leaves out" has the list): who is held in any gaol and who built them; whom
  the black riders serve; the names and grades of smithing stones and every other item name of the game's; the statues
  in the churches and whose likeness they are; who led the war on the giants and what was left of them; what the rot
  is, where it lies deepest and who serves it.
- **No doubt for the owner.** No first use of a character's name, nothing of spoiler 2 or more, no disputed lore
  stated as fact, no rule bent, no change of format or cap.

One more line changed after the review, on the Engine session's question: `lore.customs.faith.churches#priests`
said "Few priests are left. The churches stand empty, and those who still pray do it alone." The count and the claim
about how folk pray were ours and held by nothing, and "stand empty" sat oddly with a trader who camps in one. It now
says only what is seen. The research note records the check (`customs/faith.md`, Later).

## What Kalé takes of it

Fifteen lines. As fact, what a man of the road meets: the herds, the trolls (not their war), the roads by night with
the black riders and the cellars, the churches and their missing priests, smithing and what travellers make. As
rumour: the rot as a sickness (not how it came) and the stone gaols. Not the diggers of the tunnels, which he has no
cause to know. His new segment `road_ways` and the links added to `road_beasts`, `far_talk` and `wonders` rank at or
below the segments holding the local lines (the kit, §4 step 5), so the Church of Elleh's own line still comes before
the churches in general, and the Stormgate's giant before trolls in general.

**No item of C11 or C14 moves**: both job packs are byte-identical to the K2 batch's. The three pilot prompt goldens
are unchanged. The unlock golden gains his fifteen lines at each state and loses none.

- `road_beasts` (fact): `lore.beasts.grazers.herds`, `lore.beasts.grazers.herds#wary`, `lore.peoples.giants.trolls`,
  `lore.peoples.giants.trolls#wild`.
- `road_ways` (fact): `lore.customs.roads.night_roads`, `lore.customs.roads.night_roads#riders`,
  `lore.customs.roads.night_roads#cellars`, `lore.customs.faith.churches`, `lore.customs.faith.churches#priests`,
  `lore.things.crafts.smithing`, `lore.things.crafts.smithing#making`.
- `far_talk` (rumour): `lore.powers.rot.scarlet_rot`, `lore.powers.rot.scarlet_rot#sick`.
- `wonders` (rumour): `lore.customs.law.gaols`, `lore.customs.law.gaols#prisoner`.

## beasts/grazers.toml

- `lore.beasts.grazers.herds` (spoiler 0)
  > Sheep, deer and boar run wild over the open country, and no one herds them.
  Found by: sheep, deer, boar, herd.
- `lore.beasts.grazers.herds#wary` (spoiler 0)
  > The herds scatter at the sound of a rider, but a boar will turn and charge.
  Found by: hunting, hunt, charging boar.

## customs/faith.toml

- `lore.customs.faith.churches` (spoiler 0)
  > Churches of the Erdtree's faith stand along the roads in every province, most of them in ruins.
  Found by: church, chapel, ruined church.
- `lore.customs.faith.churches#priests` (spoiler 0)
  > Most churches have no priest now, and stand open to whoever passes.
  Found by: priest, clergy, preacher.

## customs/law.toml

- `lore.customs.law.gaols` (spoiler 0)
  > An Evergaol is a ring of old stone in a lonely place: a prison without walls, whose prisoner is held there without
  > end.
  Found by: evergaol, gaol, stone ring, prison.
- `lore.customs.law.gaols#prisoner` (spoiler 0)
  > Whoever steps into an Evergaol's ring is drawn inside, to face its prisoner alone.
  Found by: prisoner, step into the ring, held without end.

## customs/roads.toml

- `lore.customs.roads.night_roads` (spoiler 0)
  > Few travel the roads by night: worse things are abroad then than by day.
  Found by: by night, after dark, at night.
- `lore.customs.roads.night_roads#riders` (spoiler 0)
  > Riders in black armour hold certain roads and bridges after dark, and are gone by morning.
  Found by: black rider, night rider, black knight, horseman.
- `lore.customs.roads.night_roads#cellars` (spoiler 0)
  > Many a roadside ruin has a cellar under the rubble, and not all of them have been emptied.
  Found by: cellar, ruins, rubble.

## peoples/giants.toml

- `lore.peoples.giants.trolls` (spoiler 0)
  > Trolls are the lesser kin of the giants: vast and slow, kept in chains by the hosts and yoked to their great
  > carriages.
  Found by: giant, troll.
- `lore.peoples.giants.trolls#wild` (spoiler 0)
  > Trolls that serve no one wander the hills and the high country, and are best seen from far off.
  Found by: wild troll, hill giant, masterless giant.
- `lore.peoples.giants.trolls#side` (spoiler 1, once the Tarnished holds a Great Rune)
  > The giants of the mountains were destroyed in an old war. The trolls took the Erdtree's side in it, and have
  > served its hosts since.
  Found by: giants' war, war of the giants, mountain giants.

## powers/rot.toml

- `lore.powers.rot.scarlet_rot` (spoiler 0)
  > The scarlet rot is a sickness that takes land, beast and people alike. What it takes swells and reddens, and does
  > not heal.
  Found by: scarlet rot, rot, blight.
- `lore.powers.rot.scarlet_rot#sick` (spoiler 0)
  > Those the rot touches sicken by degrees. Fire holds it back for a while; nothing is known to end it.
  Found by: rotting, infected, cure for rot.
- `lore.powers.rot.scarlet_rot#coming` (spoiler 1, once the Tarnished holds a Great Rune)
  > The rot came on Caelid in one battle between two of the queen's children, and has spread ever since.
  Found by: rot began, battle in caelid, how caelid fell.

## things/crafts.toml

- `lore.things.crafts.smithing` (spoiler 0)
  > Arms are made stronger with stone cut in the old mine tunnels, worked into the metal by a smith at an anvil.
  Found by: smithing, forge, strengthen weapon, whetstone.
- `lore.things.crafts.smithing#miners` (spoiler 0)
  > Diggers still work the mine tunnels, grown as hard as the stone they cut, and they turn their picks on strangers.
  Found by: miner, digger, tunnel, mine tunnel.
- `lore.things.crafts.smithing#making` (spoiler 0)
  > Travellers make what they need from what the land gives: herbs, bone, feathers. Old recipe books teach how.
  Found by: crafting, recipe, cookbook.

## knowledge/aliases.toml

Three new tables (for finding a line only, never shown):

- jail → gaol
- blacksmith, smithy → smith
- plague, pestilence → rot
