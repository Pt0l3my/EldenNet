# Review sheet: B2, the grassland's first entries

For the owner's review, field by field (PL12; proposal 0006 §9.2). The nine entries are on `feat/lore` (a2cea91),
under `content/eldenring/knowledge/lore/`, each `drafted = "assisted"` and `review = "pending"`. Their research notes
are in `docs/authoring/lore/` (`places/limgrave.md`, `peoples/merchants.md`, `powers/grace.md`, `customs/trade.md`).

What to judge for each unit:

1. **True enough:** is it right for the world, as far as anyone there would know?
2. **Knowable:** could an ordinary person of the land know and say it, at that point of a journey?
3. **Spoiler:** is the number right (0 public, 1 early; nothing here is 2 or 3)?
4. **Our own words:** does any line sit too close to a line of the game? If so it is rewritten.
5. **Wording:** anything to change, add or cut.

A unit opens for an NPC only when that NPC's own file links it; none does yet (M2 links Kalé's first). A version
marked "after the castle's fall" is given only to an NPC that has that news.

To answer: "all fine", or the unit's reference with the change wanted.

## customs/trade.toml

- `lore.customs.trade.runes_as_coin` (spoiler 0)
  > Runes are the land's coin. Everything living carries some, and they pass to whoever fells it. A trader names a
  > price in runes, and nothing else is reckoned.
- `lore.customs.trade.runes_as_coin#dropped` (spoiler 0)
  > A Tarnished who falls leaves their runes where they fell, and may find them there again, once.

- `lore.customs.trade.wayside` (spoiler 0)
  > Trade is done at a wayside fire: the buyer comes to the seller, and nobody haggles long. A road trader carries a
  > little of most things: arrows, tools, a few oddments found on the way.
- `lore.customs.trade.wayside#no_markets` (spoiler 1)
  > Since the war there are no markets. What is sold has been made, found or taken by its seller.

## peoples/merchants.toml

- `lore.peoples.merchants.road_traders` (spoiler 0)
  > Nomadic merchants camp by the roads, each alone with a fire and a pack beast, and sell to anyone who comes. They
  > are one people, alike in dress and in their music, and they say little of themselves.
- `lore.peoples.merchants.road_traders#routes` (spoiler 1)
  > The road traders are found wherever a road reaches, and seem to know each other's routes.
- `lore.peoples.merchants.road_traders#welcome` (spoiler 1)
  > Settled folk do not welcome the road traders, and the traders do not ask to be welcomed.

## places/limgrave.toml

- `lore.places.limgrave.roads` (spoiler 0)
  > One old road runs north from the coast through the grassland, up to a gate in the hills and on to the castle on
  > the cliffs. East of it lie a lake and misty woods; to the south a long bridge leads to a rain-soaked headland.
- `lore.places.limgrave.roads#soldiers` (spoiler 1)
  > Soldiers of the castle hold the gate and camp in the ruins along the road. They are no friends to strangers.
- `lore.places.limgrave.roads#dragon` (spoiler 0)
  > A dragon is said to hunt over the lake.

- `lore.places.limgrave.east_woods` (spoiler 1)
  > A howling is heard by night from the misty woods east of the road. Folk keep out of them after dark: bears live
  > there, and worse.
- `lore.places.limgrave.east_woods#well` (spoiler 1)
  > An old well in the woods goes down further than a well should.

- `lore.places.limgrave.castle` (spoiler 0)
  > A great castle stands on the storm-beaten cliffs north of the gate, and the road ends at it.
- `lore.places.limgrave.castle#lord` (spoiler 1)
  > Its lord is of the old golden line, and is feared, not loved. It is said that those who go up to serve him do not
  > come down whole.
- `lore.places.limgrave.castle#lord` (spoiler 1, after the castle's fall)
  > The castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies open.
- `lore.places.limgrave.castle#warden` (spoiler 1)
  > A horned warden bars the castle's bridge against all comers.
- `lore.places.limgrave.castle#warden` (spoiler 1, after the castle's fall)
  > The horned warden who barred the castle's bridge is gone from it.

- `lore.places.limgrave.church` (spoiler 0)
  > A ruined church stands beside the coast road, the first shelter north of the shore. Travellers rest there, and its
  > anvil still serves.
- `lore.places.limgrave.church#fire` (spoiler 0)
  > A road trader has kept a fire in the ruined church of late.

## powers/grace.toml

- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago. Lately they have come back, called by
  > something only they can see, each meaning to claim the Elden Ring and be lord. Most are never heard of again.
- `lore.powers.grace.tarnished#returning` (spoiler 0)
  > A Tarnished can die and be seen walking the road again. Folk do not like it.
- `lore.powers.grace.tarnished#hunters` (spoiler 1)
  > Some Tarnished hunt their own kind.

- `lore.powers.grace.guidance` (spoiler 0)
  > The Tarnished follow a gold light that others cannot see, and call it grace. It gathers at certain places, where a
  > Tarnished can rest, and points onward from them.
- `lore.powers.grace.guidance#blessing` (spoiler 1)
  > Those who are not Tarnished know grace only as the Erdtree's blessing, grown thin since the Ring broke.

## Points I would look at first

- `lore.places.limgrave.castle#warden`: the warden is said to be horned. That is what anyone sees on the bridge; who
  he is stays out (spoiler 3).
- `lore.places.limgrave.castle#lord`: "do not come down whole" hints at what the lord does without telling it.
- `lore.customs.trade.runes_as_coin#dropped`: a rule of play told as a custom of the land. It may be better left
  to the Tarnished's own knowledge than given to every trader.
- `lore.powers.grace.guidance#blessing`: that grace has grown thin since the Ring broke is our own reading, held as
  general knowledge in the note.
- `lore.places.limgrave.church#fire`: names no one, and is worded to stay true if the trader is gone.
