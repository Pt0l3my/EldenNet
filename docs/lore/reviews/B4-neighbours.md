# Review sheet: the grassland's neighbours, as block 7 shows them (B4)

For the owner's review, field by field (PL12; proposal 0006 §9.2), as the two sheets before it. B4 is general ground
at spoiler 0, which needs no check in game: the Weeping Peninsula, the Shattering as anyone tells it, and four
peoples a traveller meets on any road (soldiers, common folk, nobles, the misbegotten).

This is the sheet's second form. The first asked three questions, and the owner answered them the same day
(2026-12-04); the units below are as changed by those answers.

1. **Naming places.** "I see no issues naming places, that's not a secret and player can see them on map and hear
   from NPCs. It is part of Limgrave, but Limgrave is a large area, nothing wrong with naming subareas within a
   large one to be specific." So the peninsula and its castle are named, and the rule is in the authoring kit:
   places are named as the map names them. The entries of the two earlier sheets keep their reviewed wording for
   now ("the castle on the cliffs", "the misty woods"); nine aliases let a player's use of the map's names find
   them. Putting the names into those texts is a pass of its own, with its own short sheet.
2. **The castle's rising.** "As soon as the player arrives the rising event is ongoing so it makes sense, to
   consider it ongoing before the player arrives." So it is open from the start, at spoiler 0.
3. **The common folk, and the reason behind it all.** "We could consider the shattering and its aftermath the
   global reason [...] it is okay to consider a global issue in the context that affects everyone, but we should
   still allow the LLM to decide how that specific NPC lives through it, and how people generaly are affected in
   practice." So there is a new entry, `history/shattering`: what broke, and that everyone lives in its wake, in
   four general lines. It does not say who broke the Ring or why, why death went wrong, or anything about
   children. The common folk's line now names the Shattering. How one character lives through it stays that
   character's bio and the model's voice.

What is here, all on `feat/lore`, each `drafted = "assisted"` and `review = "pending"`:

- six library entries (`content/eldenring/knowledge/lore/`), 17 units, from the research notes in
  `docs/authoring/lore/`;
- Kalé's knowledge file, pending again because it links them: the Shattering, soldiers, common folk and nobles as
  fact, and the peninsula, the misbegotten, the lingering old and the queen's absence as rumour. His own lines are
  unchanged;
- the topic aliases: fourteen new tables (the last fourteen below);
- the public lexicon gains three words: Weeping, Peninsula, Shattering.

One line to look at in particular, because it came from our exchange and you have not seen it in place:
`lore.history.shattering.war#linger`, "Folk say no one dies as they should any more: the old wither and linger on."

`eldennet-engine lint --knowledge --release` refuses each of these until its review is recorded (KN10). To answer:
"all fine", or the unit's reference with the change wanted.

## The owner's answer (2026-12-04)

> The docs look okay to me.

Read as: every unit of this second form is accepted as written, `lore.history.shattering.war#linger` among them.
The six entries record it as `review = "B4-neighbours"`, which is this sheet. Kalé's file, which links them, was
shown whole on B5's sheet and carries that sheet's name.

The answer was given on 2026-12-04 to the three sheets together (B4's, B5's and N1's), which were the ones
waiting. With it every shipped entry and both NPC files are reviewed, and `lint --knowledge --release` passes on
the shipped content again (KN10).

## history/shattering.toml

- `lore.history.shattering.war` (spoiler 0)
  > Long ago the Elden Ring was shattered, and the queen's children went to war over its shards. None of them won.
  Found by: shattering, shards, great war.
- `lore.history.shattering.war#wake` (spoiler 0)
  > Everyone in the land lives in the wake of the Shattering: its order broke with the Ring, and has not been mended.
  Found by: aftermath, broken order, mended.
- `lore.history.shattering.war#linger` (spoiler 0)
  > Folk say no one dies as they should any more: the old wither and linger on.
  Found by: wither, linger, proper death, old age.
- `lore.history.shattering.war#queen` (spoiler 0)
  > Of the queen whose Ring it was, folk say only that she is gone.
  Found by: queen, the queen.

## peoples/commoners.toml

- `lore.peoples.commoners.folk` (spoiler 0)
  > Most ordinary folk lost their wits in the years since the Shattering: they wander, mourn or pray, and few can say
  > where they are going.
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
  > South of the long bridge lies the Weeping Peninsula, where it rains more days than not: a poor country of small
  > villages.
  Found by: weeping peninsula, peninsula, headland, rain.
- `lore.places.weeping_peninsula.headland#bridge` (spoiler 0)
  > The long bridge is the only road onto the Weeping Peninsula, and soldiers have been seen holding it.
  Found by: long bridge, road south.
- `lore.places.weeping_peninsula.headland#tomb` (spoiler 0)
  > A great tomb of stone walks the peninsula on legs of its own, tolling a bell, and headless knights keep near it.
  Found by: walking tomb, tomb, bell, headless.
- `lore.places.weeping_peninsula.headland#castle` (spoiler 0)
  > Castle Morne stands at the far tip of the Weeping Peninsula, where the land ends.
  Found by: castle morne, morne, southern castle.
- `lore.places.weeping_peninsula.headland#rising` (spoiler 0)
  > The misbegotten servants of Castle Morne have risen against their masters, and hold it.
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
  `peoples.soldiery.hosts`, `peoples.commoners.folk`, `peoples.nobles.wandering`, `history.shattering.war#base`,
  `history.shattering.war#wake`.
- `road_talk` (when the talk touches it, as rumour)
  Gives: `places.limgrave.east_woods`, `places.limgrave.castle#lord`, `places.limgrave.castle#warden`,
  `places.limgrave.roads#dragon`, `powers.grace.tarnished#hunters`, `places.limgrave.river`,
  `places.limgrave.shore`, `places.stormhill.tower`, `peoples.demi_humans.packs`,
  `places.weeping_peninsula.headland`, `peoples.misbegotten.servants`, `history.shattering.war#linger`,
  `history.shattering.war#queen`.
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
