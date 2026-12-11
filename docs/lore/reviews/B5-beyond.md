# Review sheet: the lands beyond and the beasts of the first roads, as block 7 shows them (B5)

For the owner's review, field by field (PL12; proposal 0006 §9.2), as the sheets before it. B5 is general ground at
spoiler 0 and 1, which needs no check in game: what the grassland says of the two countries next to it, by people
who have not been there, and three kinds of beast. Places are named as the map names them (O191).

What is here, all on `feat/lore`, each `drafted = "assisted"` and `review = "pending"`:

- five library entries (`content/eldenring/knowledge/lore/`), 13 units, from the research notes in
  `docs/authoring/lore/` (`places/liurnia.md`, `places/caelid.md`, `beasts/wolves_and_hounds.md`, `beasts/bears.md`,
  `beasts/dragons.md`);
- Kalé's knowledge file, shown whole, with two new segments: `far_talk` (the first lines of Liurnia and Caelid, as
  rumour) and `back_way`;
- the topic aliases: four new tables (the last four below);
- the public lexicon gains three region names: Stormveil, Liurnia, Caelid.

Two things to know when judging it:

1. **`back_way` is the first line that depends on what a character remembers of the Tarnished** (proposal 0008,
   the memory conditions). To a stranger Kalé says only that the road north runs through the castle. From the
   second meeting on, if the talk touches it, he also knows the cliff path that passes the castle by. With memory
   off, or after "Forget this NPC", he meets a stranger again. Say if a second meeting is too soon or too late.
2. **Kalé is nearly full.** A character's file may link at most 64 lines of the library, and he now links 57. So
   he takes only the first lines of the two regions, and the beasts are linked by nobody yet: they wait for
   characters who would speak of them (hunters, soldiers, the folk of the woods). From here on, new entries will
   mostly go to other characters, not to him.

One unit is at spoiler 1: the eating of dragons' hearts, which waits for the first Great Rune.

What the entries leave out on purpose: everything inside Liurnia beyond its academy's shut gates; what loosed the
rot in Caelid and whom its red soldiers serve; the one who howls in the Mistwood; where dragon hearts are eaten.

B4's six entries are still waiting too, on their own sheet (`docs/lore/reviews/B4-neighbours.md`); they are not
repeated here. To answer: "all fine", or the unit's reference with the change wanted.

## The owner's answer (2026-12-04)

> The docs look okay to me.

Read as: every unit and Kalé's two new segments are accepted as written, and the second meeting stays as the
moment for `back_way`, since no change was asked. The five entries and Kalé's knowledge file record it as
`review = "B5-beyond"`, which is this sheet.

The answer was given on 2026-12-04 to the three sheets together (B4's, B5's and N1's), which were the ones
waiting. With it every shipped entry and both NPC files are reviewed, and `lint --knowledge --release` passes on
the shipped content again (KN10).

## beasts/bears.toml

- `lore.beasts.bears.bears` (spoiler 0)
  > Bears keep to the deep woods; a grown one can kill a horse with a blow.
  Found by: bear, deep woods.
- `lore.beasts.bears.bears#great` (spoiler 0)
  > A few bears grow to a monstrous size, and nothing else in the woods will face one.
  Found by: great bear, monstrous bear, giant bear.

## beasts/dragons.toml

- `lore.beasts.dragons.dragons` (spoiler 0)
  > Dragons still live in the land, and each keeps a hunting ground of its own.
  Found by: dragon, hunting ground.
- `lore.beasts.dragons.dragons#hearts` (spoiler 1, once the Tarnished holds a Great Rune)
  > Some warriors eat a dragon's heart to take its power, and are said to lose their own shape for it in the end.
  Found by: dragon heart, heart-eater.

## beasts/wolves_and_hounds.toml

- `lore.beasts.wolves_and_hounds.wolves` (spoiler 0)
  > Wolves hunt in packs across the open country, and will run down a lone traveller.
  Found by: wolf, wolf pack.
- `lore.beasts.wolves_and_hounds.wolves#strays` (spoiler 0)
  > Stray hounds, lean and half mad, are as dangerous as wolves and less wary of people.
  Found by: hound, stray, dog.

## places/caelid.toml

- `lore.places.caelid.rot_country` (spoiler 0)
  > East beyond the Mistwood lies Caelid, where the sky is red and the land has rotted.
  Found by: caelid, red sky, rot.
- `lore.places.caelid.rot_country#beasts` (spoiler 0)
  > What lives in Caelid is swollen and savage: the dogs, the crows, the things in the swamp.
  Found by: swollen, crows, swamp.
- `lore.places.caelid.rot_country#fire` (spoiler 0)
  > Soldiers in red hold the roads of Caelid, and burn the rot back with fire.
  Found by: red soldiers, soldiers in red, burn.

## places/liurnia.toml

- `lore.places.liurnia.lake_country` (spoiler 0)
  > North beyond Stormveil Castle lies Liurnia, a drowned lake country of mist and fallen towers.
  Found by: liurnia, lake country, beyond the castle.
- `lore.places.liurnia.lake_country#academy` (spoiler 0)
  > An academy of sorcerers stands on a rock in the middle of Liurnia's lake, and its gates are shut.
  Found by: academy, sorcerer, sorcery.
- `lore.places.liurnia.lake_country#road` (spoiler 0)
  > The only road into Liurnia runs through Stormveil Castle.
  Found by: road north, into liurnia, through the castle.
- `lore.places.liurnia.lake_country#cliff_path` (spoiler 0)
  > A broken path under the cliffs of Stormveil lets a traveller on foot pass the castle by.
  Found by: cliff path, pass the castle, around the castle, another way.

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
  `peoples.soldiery.hosts`, `peoples.commoners.folk`, `peoples.nobles.wandering`, `history.shattering.war#base`,
  `history.shattering.war#wake`.
- `road_talk` (when the talk touches it, as rumour)
  Gives: `places.limgrave.east_woods`, `places.limgrave.castle#lord`, `places.limgrave.castle#warden`,
  `places.limgrave.roads#dragon`, `powers.grace.tarnished#hunters`, `places.limgrave.river`,
  `places.limgrave.shore`, `places.stormhill.tower`, `peoples.demi_humans.packs`,
  `places.weeping_peninsula.headland`, `peoples.misbegotten.servants`, `history.shattering.war#linger`,
  `history.shattering.war#queen`.
- `far_talk` (when the talk touches it, as rumour)
  Gives: `places.liurnia.lake_country#base`, `places.liurnia.lake_country#academy`,
  `places.liurnia.lake_country#road`, `places.caelid.rot_country#base`.
- `back_way` (when the talk touches it, as fact, only from the second meeting on)
  Gives: `places.liurnia.lake_country#cliff_path`.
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
- stormveil → castle
- mistwood → woods
- elleh → church
- stormhill → hill
- stormgate → gate
- agheel → lake
- murkwater → river
- bridge of sacrifice → long bridge
- divine tower → tower
- raya lucaria, school of sorcery, mages → academy
- scarlet rot, rotted, rotting → rot
- dogs, mutt → hound
- shortcut, side path, way around → cliff path
