# Review sheet: the grassland's first entries, as block 7 shows them (B2 and M2)

For the owner's review, field by field (PL12; proposal 0006 §9.2). This replaces the first sheet: M2 put the entries
into Kalé's prompt, which showed that a unit must be one short sentence (block 7 has 280 tokens for everything), so
each entry now says one thing and its further points are parts. Nothing was added to what the first sheet held but
the parts' own topic words and the two NPCs' own lines.

What is here, all on `feat/lore` (a2fcd74), each `drafted = "assisted"` and `review = "pending"`:

- the nine library entries (`content/eldenring/knowledge/lore/`), 32 units, from the research notes in
  `docs/authoring/lore/` (`places/limgrave.md`, `peoples/merchants.md`, `powers/grace.md`, `customs/trade.md`);
- Kalé's own knowledge file and the Lantern-Keeper's (`content/eldenring/knowledge/npcs/`): their own lines, in the
  place of the six and the one `[knowledge]` keys they had, and what Kalé is given from the library;
- the public lexicon and the topic aliases.

`eldennet-engine lint --knowledge --release` refuses every one of them until its review is recorded (KN10), so
nothing here can ship unreviewed.

What to judge for each unit:

1. **True enough:** is it right for the world, as far as anyone there would know?
2. **Knowable:** could an ordinary person of the land know and say it, at that point of a journey?
3. **Spoiler:** is the number right (0 public, 1 early; nothing here is 2 or 3)? A unit open from the first grace
   is 0; a unit at 1 waits for what its line names.
4. **Our own words:** does any line sit too close to a line of the game? If so it is rewritten.
5. **Wording:** anything to change, add or cut.
6. **Found by:** the words in the Tarnished's line that bring a unit into the talk. Too common a word brings it
   where it does not belong; a missing one leaves it unfound.

A unit reaches an NPC only when that NPC's own file gives it. Kalé is given the roads, the woods, the castle, the
Tarnished and the two trade entries (his file is below); the church, the road traders as a people and the guidance
of grace are linked by nobody yet. At most four lines are always in his prompt and at most three more come with the
talk. A version marked "after the castle's
fall" is given only to an NPC that has that news.

To answer: "all fine", or the unit's reference with the change wanted.

## The owner's answer (2026-12-04)

> They look fine to me, I know much less about keywords and overall references in Elden Ring and its system to
> handle playthough/quest information and lore delivery. If it looks fine to you then carry on.

Read as: every unit is accepted as written, and the topic words and the references to the game are left to the
author's judgement. The author read each unit again against the six questions the same day and changed nothing; the
sheet below was checked against the content as it stood (it is generated from it) and agrees line for line. The
nine entries and the two NPC files record it as `review = "B2-grassland"`, which is this sheet, and
`lint --knowledge --release` passes on them (KN10). The subcategory plan (the kit's §5) was accepted by the same
answer. Kalé's persona file is not on this sheet and keeps its own pending review (PL11).

## customs/trade.toml

- `lore.customs.trade.runes_as_coin` (spoiler 0)
  > Runes are the land's coin: a trader names a price in runes, and nothing else is reckoned.
  Found by: runes, coin, price, pay, payment.
- `lore.customs.trade.runes_as_coin#carried` (spoiler 0)
  > Everything living carries runes, and they pass to whoever fells it.
  Found by: carry, carried.
- `lore.customs.trade.runes_as_coin#dropped` (spoiler 0)
  > A Tarnished who falls leaves their runes where they fell, and may find them there again, once.
  Found by: lost, lose, dropped.

- `lore.customs.trade.wayside` (spoiler 0)
  > Trade is done at a wayside fire: the buyer comes to the seller, and nobody haggles long.
  Found by: trade, trading, haggle, bargain.
- `lore.customs.trade.wayside#stock` (spoiler 0)
  > A road trader carries a little of most things: arrows, tools, a few oddments found on the way.
  Found by: wares, stock.
- `lore.customs.trade.wayside#no_markets` (spoiler 0)
  > Since the war there are no markets. What is sold has been made, found or taken by its seller.
  Found by: market, markets, war.

## peoples/merchants.toml

- `lore.peoples.merchants.road_traders` (spoiler 0)
  > Nomadic merchants camp by the roads, each alone with a fire and a pack beast, and sell to anyone who comes.
  Found by: merchant, merchants, trader, traders, nomad, nomads.
- `lore.peoples.merchants.road_traders#people` (spoiler 0)
  > The road traders are one people, alike in dress and in their music, and they say little of themselves.
  Found by: dress, music, kin.
- `lore.peoples.merchants.road_traders#routes` (spoiler 0)
  > The road traders are found wherever a road reaches, and seem to know each other's routes.
  Found by: routes, regions.
- `lore.peoples.merchants.road_traders#welcome` (spoiler 0)
  > Settled folk do not welcome the road traders, and the traders do not ask to be welcomed.
  Found by: welcome, distrust, settled.

## places/limgrave.toml

- `lore.places.limgrave.roads` (spoiler 0)
  > One old road runs north from the coast, through the grassland and a gate in the hills, to the castle on the
  > cliffs.
  Found by: road, grassland, gate, coast.
- `lore.places.limgrave.roads#lie` (spoiler 0)
  > East of the road lie a lake and misty woods; to the south a long bridge leads to a rain-soaked headland.
  Found by: east, south, lake, bridge, headland.
- `lore.places.limgrave.roads#soldiers` (spoiler 0)
  > Soldiers of the castle hold the gate and camp in the ruins along the road. They are no friends to strangers.
  Found by: soldiers, camp, ruins, gate.
- `lore.places.limgrave.roads#dragon` (spoiler 0)
  > A dragon is said to hunt over the lake.
  Found by: dragon, lake.

- `lore.places.limgrave.east_woods` (spoiler 0)
  > A howling is heard by night from the misty woods east of the road. Folk keep out of them after dark.
  Found by: woods, mist, howl, howling, wolf.
- `lore.places.limgrave.east_woods#beasts` (spoiler 0)
  > Bears live in the misty woods, and worse.
  Found by: bear, beast, beasts.
- `lore.places.limgrave.east_woods#well` (spoiler 1, once the Tarnished holds a Great Rune)
  > An old well in the woods goes down further than a well should.
  Found by: the well, a well, old well.

- `lore.places.limgrave.castle` (spoiler 0)
  > A great castle stands on the storm-beaten cliffs north of the gate, and the road ends at it.
  Found by: castle, cliffs, storm.
- `lore.places.limgrave.castle#lord` (spoiler 0)
  > The lord of the castle is of the old golden line, and is feared, not loved. It is said that those who go up to
  > serve him do not come down whole.
- `lore.places.limgrave.castle#lord` (spoiler 1, after the castle's fall)
  > The castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies open.
  Found by: lord, ruler.
- `lore.places.limgrave.castle#warden` (spoiler 0)
  > A horned warden bars the castle's bridge against all comers.
- `lore.places.limgrave.castle#warden` (spoiler 1, after the castle's fall)
  > The horned warden who barred the castle's bridge is gone from it.
  Found by: warden, bridge, horned.

- `lore.places.limgrave.church` (spoiler 0)
  > A ruined church stands beside the coast road, the first shelter north of the shore.
  Found by: church, ruin, shelter.
- `lore.places.limgrave.church#anvil` (spoiler 0)
  > Travellers rest at the ruined church, and its anvil still serves.
  Found by: anvil, smith.
- `lore.places.limgrave.church#fire` (spoiler 0)
  > A road trader has kept a fire in the ruined church of late.
  Found by: merchant, trader.

## powers/grace.toml

- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago, and who have lately come back.
  Found by: tarnished, outlander, outlanders, exile.
- `lore.powers.grace.tarnished#claim` (spoiler 0)
  > Each Tarnished is called by something only they can see, and means to claim the Elden Ring and be lord. Most are
  > never heard of again.
  Found by: elden ring, elden lord, lord, claim.
- `lore.powers.grace.tarnished#returning` (spoiler 0)
  > A Tarnished can die and be seen walking the road again. Folk do not like it.
  Found by: death, dying, die, return.
- `lore.powers.grace.tarnished#hunters` (spoiler 0)
  > Some Tarnished hunt their own kind.
  Found by: hunt, hunters.

- `lore.powers.grace.guidance` (spoiler 0)
  > The Tarnished follow a gold light that others cannot see, and call it grace.
  Found by: grace, guidance, gold light.
- `lore.powers.grace.guidance#rest` (spoiler 0)
  > Grace gathers at certain places, where a Tarnished can rest, and points onward from them.
  Found by: rest, resting, gathers.
- `lore.powers.grace.guidance#blessing` (spoiler 0)
  > Those who are not Tarnished know grace only as the Erdtree's blessing, grown thin since the Ring broke.
  Found by: blessing, erdtree.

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
  `powers.grace.tarnished#claim`, `powers.grace.tarnished#returning`.
- `road_talk` (when the talk touches it, as rumour)
  Gives: `places.limgrave.east_woods`, `places.limgrave.castle#lord`, `places.limgrave.castle#warden`,
  `places.limgrave.roads#dragon`, `powers.grace.tarnished#hunters`.
- `road_trade` (when the talk touches it, as fact)
  > A road trader buys what travellers bring in from the wilds and sells what they forgot: rope, lamp oil, arrows,
  > boots.
  Gives: `customs.trade.runes_as_coin`, `customs.trade.wayside`.
  Found by: trade, wares, stock, rope, oil, boots.

## npcs/lantern_keeper.toml

- `crossroads` (always shown, as fact)
  > Four roads meet at the lamp. Travellers pass at every hour, and few of them stop.
  Found by: crossroads, lamp, roads.

## lexicon/public.toml

Names any NPC may say at every state: Tarnished, Elden, Ring, Erdtree, Limgrave.

## knowledge/aliases.toml

Words of the Tarnished's that stand for a topic word (for finding a line only, never shown):

- forest, trees → woods
- wolves, howls, howled → howl
- fortress, keep, stronghold → castle
- highway, path, way north → road
- money, cost, costs → runes
- sell, selling, buy, buying, shop → trade
- troops, guards, knights → soldiers
- wyrm, drake → dragon
