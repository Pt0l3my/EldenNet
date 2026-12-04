# Review sheet: the first meetings' ground, as block 7 shows it (B3)

For the owner's review, field by field (PL12; proposal 0006 §9.2), as the grassland's sheet was. B3 is the ground
the other five personas are first met on, written before their own files exist: the hill road past the gate, the
river gorge and the shore of the grassland, demi-humans, living jars, and the Two Fingers with their maidens.

What is here, all on `feat/lore`, each `drafted = "assisted"` and `review = "pending"`:

- seven library entries (`content/eldenring/knowledge/lore/`), 23 units, from the research notes in
  `docs/authoring/lore/` (`places/stormhill.md`, `places/limgrave.md`'s two new sections, `peoples/demi_humans.md`,
  `peoples/jars.md`, `powers/fingers.md`);
- Kalé's knowledge file, pending again because it links some of them: the hill road as fact (he trades off it), and
  the river, the shore, the tower and the demi-humans as rumour. His own lines are unchanged. The living jars and
  the Two Fingers are linked by nobody yet: they wait for the personas who would speak of them;
- the topic aliases: six new tables (the last six below), and one changed: "wolves" now stands for "wolf", which
  finds both the woods' howl and the hill's packs, and no longer for "howl".

`eldennet-engine lint --knowledge --release` refuses each of them until its review is recorded (KN10). The
grassland's nine entries and the Lantern-Keeper's file keep the review of 2026-12-04 and are not repeated here.

What to judge for each unit is as before: true enough; knowable by an ordinary person at that point of a journey;
the spoiler number (0 public, 1 early; the two units at 1 wait for the first Great Rune, as the grassland's well
does); our own words, with no line close to a line of the game; wording; and the words that find it.

What the entries leave out on purpose, each for a later batch or for a character's own file: who shelters in the
shack; what the carriages carry; who robs travellers by the river and who was robbed on the shore; the hidden
village of the jars; the hold where Tarnished gather and the hunt it sets them; and every later truth about the
Fingers.

To answer: "all fine", or the unit's reference with the change wanted.

## The owner's answer (2026-12-04)

> First meeting dox looks good to me, but I take it this is n example of handling with selected content, since
> there will be many more creatures and places.

Read as: every unit and Kalé's new links are accepted as written. The seven entries and Kalé's knowledge file record
it as `review = "B3-first-meetings"`, which is this sheet, and `lint --knowledge --release` passes on the shipped
content again (KN10). On the second half: yes. These two batches are the method on a small, chosen ground, not the
library's extent; the kit's §5 plans about a hundred subcategory files, and each is written, checked and reviewed
the same way, batch by batch with the characters who link it.

## peoples/demi_humans.toml

- `lore.peoples.demi_humans.packs` (spoiler 0)
  > Demi-humans are small, tailed folk who live in packs in caves and woods. Most will set on a traveller.
  Found by: demi-human, tailed folk.
- `lore.peoples.demi_humans.packs#chiefs` (spoiler 0)
  > A demi-human pack follows its biggest: a chief, or in some places a tall queen.
  Found by: chief, pack leader, tall queen.
- `lore.peoples.demi_humans.packs#dark` (spoiler 0)
  > Demi-humans keep to their dens by day and are bolder after dark.
  Found by: den, after dark, by day.
- `lore.peoples.demi_humans.packs#speakers` (spoiler 0)
  > A few demi-humans learn speech and a trade, and are mocked for it by their own kind and by men alike.
  Found by: speech, tailor, seamster.

## peoples/jars.toml

- `lore.peoples.jars.living_jars` (spoiler 0)
  > Living jars are great clay vessels that walk and fight, and some of them talk.
  Found by: living jar, jar, clay.
- `lore.peoples.jars.living_jars#warriors` (spoiler 0)
  > Living jars seek out battle, and honour great warriors.
  Found by: warrior jar, champion, great warriors.
- `lore.peoples.jars.living_jars#filled` (spoiler 1, once the Tarnished holds a Great Rune)
  > A living jar is filled with the remains of fallen warriors, and holds itself the stronger for each.
  Found by: filled, remains, innards.
- `lore.peoples.jars.living_jars#poachers` (spoiler 1, once the Tarnished holds a Great Rune)
  > Poachers break living jars for what is inside them.
  Found by: poacher, smash, jar hunter.

## places/limgrave.toml

- `lore.places.limgrave.river` (spoiler 0)
  > A shallow river runs out of the lake in a gorge, between rock walls with caves in them.
  Found by: river, gorge.
- `lore.places.limgrave.river#waylaid` (spoiler 0)
  > Travellers have been waylaid in a cave on the river, and come out the lighter for it.
  Found by: river cave, robber, robbed, waylaid.

- `lore.places.limgrave.shore` (spoiler 0)
  > West of the road the land ends in cliffs, with a wet shore below them and caves that the tide reaches.
  Found by: shore, beach, tide.
- `lore.places.limgrave.shore#dens` (spoiler 0)
  > Demi-humans den in the shore caves and come up towards the road at dusk.
  Found by: shore cave, demi-human, dusk.

## places/stormhill.toml

- `lore.places.stormhill.hill` (spoiler 0)
  > North of the gate the road climbs through bare, windy hill country to the castle on the cliffs.
  Found by: hill, hill road, gale, wind.
- `lore.places.stormhill.hill#shack` (spoiler 0)
  > A shack stands by the hill road a little way past the gate, and travellers shelter there from the gale.
  Found by: shack, hut.
- `lore.places.stormhill.hill#wolves` (spoiler 0)
  > Wolves come down on the hill road in packs when the wind is up.
  Found by: wolf, wolf pack.
- `lore.places.stormhill.hill#giant` (spoiler 0)
  > A giant keeps watch above the gate with the soldiers, and comes down on those who force it.
  Found by: giant, gate.
- `lore.places.stormhill.hill#carriages` (spoiler 0)
  > Great carriages are hauled along the hill road by chained giants, under guard.
  Found by: carriage, wagon, chained.

- `lore.places.stormhill.tower` (spoiler 0)
  > A great tower stands apart, east of the castle, at the far end of a long bridge that is broken in the middle.
  Found by: tower, broken bridge.
- `lore.places.stormhill.tower#reach` (spoiler 0)
  > No one on the road can say how the tower beyond the broken bridge is reached.
  Found by: crossing, way across.

## powers/fingers.toml

- `lore.powers.fingers.two_fingers` (spoiler 0)
  > The Two Fingers speak for the Greater Will, and the faithful among the Tarnished take their guidance from them.
  Found by: two fingers, fingers, greater will.
- `lore.powers.fingers.two_fingers#readers` (spoiler 0)
  > Finger readers, old women met in lonely places, tell a traveller what the Fingers say.
  Found by: finger reader, reader, crone.
- `lore.powers.fingers.two_fingers#maidens` (spoiler 0)
  > A finger maiden serves the Two Fingers and guides one Tarnished, turning the runes they bring into strength.
  Found by: maiden, finger maiden.
- `lore.powers.fingers.two_fingers#maidenless` (spoiler 0)
  > A Tarnished with no maiden is counted unlucky, and is mocked for it.
  Found by: maidenless, no maiden, without a maiden.

## npcs/kale.toml

- `trade` (always shown, as fact)
  > A lone trader lives by knowing which roads are watched, which are washed out, and who pays.
  Found by: trade, trader, merchant.
- `tarnished` (always shown, as fact)
  Gives: `powers.grace.tarnished#base`.
- `roads` (always shown, as fact)
  Gives: `places.limgrave.roads#base`.
- `castle_road` (when the talk touches it, as fact)
  Gives: `places.limgrave.roads#lie`, `places.limgrave.roads#soldiers`, `places.limgrave.castle#base`,
  `powers.grace.tarnished#claim`, `powers.grace.tarnished#returning`, `places.stormhill.hill`.
- `road_talk` (when the talk touches it, as rumour)
  Gives: `places.limgrave.east_woods`, `places.limgrave.castle#lord`, `places.limgrave.castle#warden`,
  `places.limgrave.roads#dragon`, `powers.grace.tarnished#hunters`, `places.limgrave.river`,
  `places.limgrave.shore`, `places.stormhill.tower`, `peoples.demi_humans.packs`.
- `road_trade` (when the talk touches it, as fact)
  > A road trader buys what travellers bring in from the wilds and sells what they forgot: rope, lamp oil, arrows,
  > boots.
  Gives: `customs.trade.runes_as_coin`, `customs.trade.wayside`.
  Found by: trade, wares, stock, rope, oil, boots.

## knowledge/aliases.toml

Words of the Tarnished's that stand for a topic word (for finding a line only, never shown):

- forest, trees → woods
- howls, howled → howl
- wolves → wolf
- fortress, keep, stronghold → castle
- highway, path, way north → road
- money, cost, costs → runes
- sell, selling, buy, buying, shop → trade
- troops, guards, knights → soldiers
- wyrm, drake → dragon
- troll, ogre → giant
- ravine, gully, canyon → gorge
- pot, urn → jar
- cart, coach → carriage
- demihuman, demi human → demi-human
- seashore, sands → shore
