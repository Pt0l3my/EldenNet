# Review sheet: the general ground Kalé takes once a file may link 128 lines (K2)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). It lists every line Kalé newly links, so that anyone can read what he may now say and at what certainty.

**Why now.** A character's file could link at most 64 lines of the library, and Kalé stood at 61, so B7's entries and
much of the earlier ground waited unlinked. The owner was told that the limit would be raised from 64 to 128 unless
they said otherwise (O192's recommended answer), and answered "carry on". With that room Kalé takes the general ground
that fits a trader of the first roads: 38 lines, which brings him to 99 of 128.

What changed, all on `feat/lore`:

- `content/eldenring/knowledge/npcs/kale.toml`: three new segments (`road_beasts`, `tarnished_talk`, `wonders`) and
  new links in three older ones (`castle_road`, `far_talk`, `old_order`); `review = "K2-kale-general"`, which is this
  sheet. The file is reviewed as a whole, so its older lines were read again with the new.
- No library text changed. One unit's search words did (below, "One search word").
- The limit itself: `kLinkedUnitsMax` is 128, with its test.

## The review (2026-12-04): Lore's

Each line was read by the review's question (proposal 0006 §9.2): could this man, at this state and in this place,
know it and say it, and at this certainty? Kalé is a road trader camped in a ruined church by the coast road: he has
walked the first roads, he is not Tarnished, and he is no preacher. So:

- **What he has met on the road is fact; what Tarnished or travellers tell him is rumour.** The beasts, the walking
  dead, the church and its anvil, how the faith buries its dead and how folk pray are things a man of the road sees or
  was raised with. The Roundtable Hold, the Fingers and their maidens, the gold light itself, the ashes, the
  recusants, sorcery, the lesser trees, dragons and the living jars he has only heard of.
- **One line moved during the review.** "The Tarnished follow a gold light that others cannot see" was first set as
  fact; he cannot see it, so he holds it as rumour, and holds as fact only how those who are not Tarnished know grace
  (the Erdtree's blessing, grown thin).
- **Two lines are at spoiler 1** and wait for the first Great Rune by their own entries' criteria: that some eat a
  dragon's heart, and that there are recusants. Nothing is above spoiler 1, and no one is named.
- **Left out on purpose:** the church's third line (a trader keeps a fire there: that is him, as a stranger would tell
  it) and all of the road traders' entry, as before; the faith's scorn and its hunters, and with them "those who live
  in death"; the Fingers' errand at the Hold and how a recusant is sent; what fills a living jar and who breaks them;
  the older rites of death; the capital's sealed gates; the spirit tuner; that a Tarnished without a maiden is mocked.
  Those wait for characters nearer to them.
- **No doubt for the owner.** No first use of a character's name, nothing of spoiler 2 or more, no disputed lore, no
  rule bent.

## Two things found while checking

**A part answers to its entry's topics too.** On "What's become of the great tree?" the new rumour of the lesser trees
took the place of the Erdtree's own first line in two of the recall set's items (`c14-kale-f04`, `c14-kale-e01`),
because the new segment ranked above B6's at an equal score. The new segments of general ground now rank at or below
the segments that hold the local line or the entry's first line (40 for `road_beasts`, beside `road_talk`; 30 for the
two of far rumour), and with that **no item of C11 or C14 moves** and the three pilot prompt goldens are unchanged.
The kit's §4 records the rule.

**One search word.** `lore.powers.grace.guidance#rest` was found by "rest", "resting" and "gathers". "Rest" is said of
other things all day ("the rest of the road"), and "gathers" also finds where Tarnished gather; nobody linked the unit
until now, so it had never shown. It is now found by "resting", "to rest", "can rest" and "site of grace". Its text
and its review (B2's) stand.

## The lines he newly links

### `castle_road`: what he has seen for himself (held as fact; the segment is older, two links are new)

- `lore.places.limgrave.church` (spoiler 0)
  > The Church of Elleh stands in ruins beside the coast road, the first shelter north of the shore.
  Found by: church, ruin, shelter.
- `lore.places.limgrave.church#anvil` (spoiler 0)
  > Travellers rest at the Church of Elleh, and its anvil still serves.
  Found by: anvil, smith.

### `road_beasts`: the beasts of the road, and the dead that walk (new segment; held as fact, priority 40)

- `lore.beasts.wolves_and_hounds.wolves` (spoiler 0)
  > Wolves hunt in packs across the open country, and will run down a lone traveller.
  Found by: wolf, wolf pack.
- `lore.beasts.wolves_and_hounds.wolves#strays` (spoiler 0)
  > Stray hounds, lean and half mad, are as dangerous as wolves and less wary of people.
  Found by: hound, stray, dog.
- `lore.beasts.bears.bears` (spoiler 0)
  > Bears keep to the deep woods; a grown one can kill a horse with a blow.
  Found by: bear, deep woods.
- `lore.beasts.bears.bears#great` (spoiler 0)
  > A few bears grow to a monstrous size, and nothing else in the woods will face one.
  Found by: great bear, monstrous bear, giant bear.
- `lore.beasts.birds.birds` (spoiler 0)
  > Eagles nest on the sea cliffs and the high crags, and will stoop on a traveller caught on open ground.
  Found by: eagle, bird, crag.
- `lore.beasts.birds.birds#warhawks` (spoiler 0)
  > The castle's soldiers fly war-hawks with blades bound to their talons.
  Found by: war-hawk, hawk, falconer.
- `lore.beasts.shore_and_marsh.shallows` (spoiler 0)
  > Great crabs lie under the mud of lakes and shallows, and seize whoever wades past.
  Found by: crab, shallows, wading.
- `lore.beasts.shore_and_marsh.shallows#octopus` (spoiler 0)
  > Fat land octopuses lie on the beaches and in sea caves, slow until something comes near.
  Found by: octopus, beach, sea cave.
- `lore.beasts.vermin.vermin` (spoiler 0)
  > Rats as big as dogs run in packs in caves, cellars and catacombs.
  Found by: rat, vermin, cellar.
- `lore.beasts.vermin.vermin#bats` (spoiler 0)
  > Great bats hang in ruins and caves and hunt by night. Some are heard singing after dark, in something like a
  > woman's voice.
  Found by: bat, singing, night song.
- `lore.beasts.the_dead.risen` (spoiler 0)
  > In graveyards and catacombs the bones of the dead get up and fight, and get up again unless struck down as they
  > stir.
  Found by: skeleton, walking dead, undead.
- `lore.beasts.the_dead.risen#shades` (spoiler 0)
  > Pale shades linger where people died, murmuring. They answer no one and harm no one.
  Found by: ghost, pale shade, phantom.

### `far_talk`: the lands beyond (held as rumour; the segment is older, two links are new)

- `lore.places.caelid.rot_country#beasts` (spoiler 0)
  > What lives in Caelid is swollen and savage: the dogs, the crows, the things in the swamp.
  Found by: swollen, crows, swamp.
- `lore.places.caelid.rot_country#fire` (spoiler 0)
  > Soldiers in red hold the roads of Caelid, and burn the rot back with fire.
  Found by: red soldiers, soldiers in red, burn.

### `tarnished_talk`: what his Tarnished customers tell (new segment; held as rumour, priority 30)

- `lore.places.roundtable.hold` (spoiler 0)
  > Tarnished still on the road gather at the Roundtable Hold. No road leads there: grace brings them.
  Found by: roundtable, the hold, tarnished gather.
- `lore.places.roundtable.hold#peace` (spoiler 0)
  > No blood may be shed in the Roundtable Hold, and rivals sit at one table there.
  Found by: no fighting, truce, bloodshed.
- `lore.places.roundtable.hold#folk` (spoiler 0)
  > Some at the Roundtable Hold guide, some trade or smith, and some have given up the road.
  Found by: smith, hold's folk, given up.
- `lore.powers.fingers.two_fingers` (spoiler 0)
  > The Two Fingers speak for the Greater Will, and the faithful among the Tarnished take their guidance from them.
  Found by: two fingers, fingers, greater will.
- `lore.powers.fingers.two_fingers#readers` (spoiler 0)
  > Finger readers, old women met in lonely places, tell a traveller what the Fingers say.
  Found by: finger reader, reader, crone.
- `lore.powers.fingers.two_fingers#maidens` (spoiler 0)
  > A finger maiden serves the Two Fingers and guides one Tarnished, turning the runes they bring into strength.
  Found by: maiden, finger maiden.
- `lore.powers.grace.guidance` (spoiler 0)
  > The Tarnished follow a gold light that others cannot see, and call it grace.
  Found by: grace, guidance, gold light.
- `lore.powers.grace.guidance#rest` (spoiler 0)
  > Grace gathers at certain places, where a Tarnished can rest, and points onward from them.
  Found by: resting, to rest, can rest, site of grace.
- `lore.powers.spirits.ashes` (spoiler 0)
  > The ashes of the dead can be called up to fight beside a Tarnished who carries the right bell.
  Found by: ashes, spirit ashes, summon, spirit bell.
- `lore.peoples.recusants.hunters_of_kin` (spoiler 1, once the Tarnished holds a Great Rune)
  > Recusants are Tarnished who have turned on their own kind and hunt them, sworn to the Volcano Manor.
  Found by: recusant, volcano manor, hunt tarnished.

### `wonders`: what travellers speak of (new segment; held as rumour, priority 30)

- `lore.powers.sorcery.glintstone` (spoiler 0)
  > Sorcery is the study of glintstone, a blue stone said to come from the stars. Its school is the Academy of Raya
  > Lucaria.
  Found by: sorcery, sorcerer, glintstone.
- `lore.powers.sorcery.glintstone#incantations` (spoiler 0)
  > Incantations are the faiths' art, worked through a sacred seal as sorcery is worked through a staff.
  Found by: incantation, sacred seal, miracle.
- `lore.powers.erdtree.tree#minor` (spoiler 0)
  > Minor Erdtrees stand in the provinces, small beside the great one, and each has a guardian.
  Found by: minor erdtree, lesser tree, small tree.
- `lore.beasts.dragons.dragons` (spoiler 0)
  > Dragons still live in the land, and each keeps a hunting ground of its own.
  Found by: dragon, hunting ground.
- `lore.beasts.dragons.dragons#hearts` (spoiler 1, once the Tarnished holds a Great Rune)
  > Some warriors eat a dragon's heart to take its power, and are said to lose their own shape for it in the end.
  Found by: dragon heart, heart-eater.
- `lore.peoples.jars.living_jars` (spoiler 0)
  > Living jars are great clay vessels that walk and fight, and some of them talk.
  Found by: living jar, jar, clay.
- `lore.peoples.jars.living_jars#warriors` (spoiler 0)
  > Living jars seek out battle, and honour great warriors.
  Found by: warrior jar, champion, great warriors.

### `old_order`: what everyone knows of the old order (held as fact; the segment is B6's, five links are new)

- `lore.powers.erdtree.tree#faith` (spoiler 0)
  > The Erdtree is the land's faith: folk pray towards it, and its blessing was once on everything born here.
  Found by: worship, pray, prayer.
- `lore.customs.burial.rites` (spoiler 0)
  > The dead of the faith are laid in catacombs dug down to the Erdtree's roots, so that they may return to it.
  Found by: burial, buried, funeral, graveyard.
- `lore.customs.burial.rites#catacombs` (spoiler 0)
  > Catacombs lie under the hills in every region. Stone guardians keep the deepest, and things walk there that should
  > lie still.
  Found by: catacomb, stone guardian.
- `lore.customs.burial.rites#unrest` (spoiler 0)
  > Since the Ring broke the dead find no rest: graves lie open, and few keep the rites.
  Found by: open graves, no rest, unburied.
- `lore.powers.grace.guidance#blessing` (spoiler 0)
  > Those who are not Tarnished know grace only as the Erdtree's blessing, grown thin since the Ring broke.
  Found by: blessing, erdtree.

## What was run

`lint --knowledge --release`: 39 entries, 2 NPC files, 9 states, no errors, warnings or reports. The unlock golden
gains his 38 lines at each state where they are open and loses none. The C11 and C14 job packs are byte-identical to
B7's. The native suite, the MinGW build under Wine and the clang-cl build are in the batch's report to the Engine
session.
