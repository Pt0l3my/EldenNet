# Review sheet: the grassland's neighbours, as block 7 shows them (B4)

For the owner's review, field by field (PL12; proposal 0006 §9.2), as the two sheets before it. B4 is general ground
at spoiler 0 and 1, which needs no check in game: the rainy headland south of the long bridge, and four peoples a
traveller meets on any road (soldiers, common folk, nobles, the misbegotten).

What is here, all on `feat/lore`, each `drafted = "assisted"` and `review = "pending"`:

- five library entries (`content/eldenring/knowledge/lore/`), 13 units, from the research notes in
  `docs/authoring/lore/` (`places/weeping_peninsula.md`, `peoples/soldiery.md`, `peoples/commoners.md`,
  `peoples/nobles.md`, `peoples/misbegotten.md`);
- Kalé's knowledge file, pending again because it links them: soldiers, common folk and nobles as fact (he sees
  them on his road), the headland and the misbegotten as rumour. His own lines are unchanged;
- the topic aliases: five new tables (the last five below).

`eldennet-engine lint --knowledge --release` refuses each of them until its review is recorded (KN10). What the two
earlier sheets hold keeps its review and is not repeated here, but Kalé's file is shown whole.

Three choices to judge, beyond the usual six questions for each unit:

1. **The headland is described and not named.** The design's documents hold no name for it that a text may use,
   and the public lexicon has none. If it should be named, say which name, and it joins the lexicon.
2. **The castle's rising waits for the first Great Rune** (spoiler 1), though the headland's own folk tell it in the
   first hour: it is the start of a road of its own (a father, a daughter, a letter), so the land's talk holds it
   back a little. Say if it should be open from the start instead.
3. **"Most ordinary folk lost their wits"** is told as plain fact, with no cause. The cause is left for later
   batches, at higher spoiler levels.

What the entries leave out on purpose: what the walking tomb holds and why its knights are headless; who waits by
the headland road and who keeps the castle; any lord's host or noble house by name; what the misbegotten are held
to be punished for.

To answer: "all fine", or the unit's reference with the change wanted.

## peoples/commoners.toml

- `lore.peoples.commoners.folk` (spoiler 0)
  > Most ordinary folk lost their wits in the years since the war: they wander, mourn or pray, and few can say where
  > they are going.
  Found by: common folk, commoners, villagers, mourners, pilgrims.
- `lore.peoples.commoners.folk#wary` (spoiler 0)
  > The few common folk who kept their wits live apart, and trust no one who walks the roads armed.
  Found by: wits, sane, witless.

## peoples/misbegotten.toml

- `lore.peoples.misbegotten.servants` (spoiler 0)
  > The misbegotten are beast-featured folk, born so, whom the land keeps as slaves and servants.
  Found by: misbegotten, beast-featured, slaves.
- `lore.peoples.misbegotten.servants#punishment` (spoiler 0)
  > The misbegotten are held to be a punishment made flesh, and are treated so.
  Found by: punishment, cursed, born so.

## peoples/nobles.toml

- `lore.peoples.nobles.wandering` (spoiler 0)
  > Nobles in faded finery walk the roads in slow files, as lost as the common folk.
  Found by: noble, finery, highborn.
- `lore.peoples.nobles.wandering#houses` (spoiler 0)
  > A few noble houses still keep a name and a claim to land. Most keep only the claim.
  Found by: noble house, houses, heir.

## peoples/soldiery.toml

- `lore.peoples.soldiery.hosts` (spoiler 0)
  > Each lord's soldiers still wear his colours and hold his ground, long after the war that set them there.
  Found by: soldiers, colours, host.
- `lore.peoples.soldiery.hosts#masterless` (spoiler 0)
  > Knights who lost their lords wander as swords for hire, or keep forgotten forts as their own.
  Found by: masterless, sword for hire, mercenary, fort.

## places/weeping_peninsula.toml

- `lore.places.weeping_peninsula.headland` (spoiler 0)
  > South of the long bridge lies a headland where it rains more days than not, a poor country of small villages.
  Found by: headland, peninsula, rain.
- `lore.places.weeping_peninsula.headland#bridge` (spoiler 0)
  > The long bridge is the only road onto the headland, and soldiers have been seen holding it.
  Found by: long bridge, road south.
- `lore.places.weeping_peninsula.headland#tomb` (spoiler 0)
  > A great tomb of stone walks the headland on legs of its own, tolling a bell, and headless knights keep near it.
  Found by: walking tomb, tomb, bell, headless.
- `lore.places.weeping_peninsula.headland#castle` (spoiler 0)
  > A castle stands at the headland's far tip, where the land ends.
  Found by: southern castle, castle in the south, far tip.
- `lore.places.weeping_peninsula.headland#rising` (spoiler 1, once the Tarnished holds a Great Rune)
  > The misbegotten servants of the southern castle have risen against their masters, and hold it.
  Found by: risen, uprising, servants.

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
  `powers.grace.tarnished#claim`, `powers.grace.tarnished#returning`, `places.stormhill.hill`,
  `peoples.soldiery.hosts`, `peoples.commoners.folk`, `peoples.nobles.wandering`.
- `road_talk` (when the talk touches it, as rumour)
  Gives: `places.limgrave.east_woods`, `places.limgrave.castle#lord`, `places.limgrave.castle#warden`,
  `places.limgrave.roads#dragon`, `powers.grace.tarnished#hunters`, `places.limgrave.river`,
  `places.limgrave.shore`, `places.stormhill.tower`, `peoples.demi_humans.packs`,
  `places.weeping_peninsula.headland`, `peoples.misbegotten.servants`.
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
- mausoleum, crypt → tomb
- peasants, townsfolk, ordinary folk → commoners
- nobility, aristocrat, lords and ladies → noble
- sellsword, hired sword → mercenary
- revolt, rebellion, rebelled → uprising
