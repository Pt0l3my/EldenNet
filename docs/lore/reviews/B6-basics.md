# Review sheet: what everyone knows, as block 7 shows it (B6)

For the owner's review, field by field (PL12; proposal 0006 §9.2), as the sheets before it. B6 is the ground under
every conversation: the answers to a newcomer's first questions. What is that tree? What is the Elden Ring? What do
folk believe? Why do the dead walk? It is general ground at spoiler 0 and 1, which needs no check in game.

What is here, all on `feat/lore`, each `drafted = "assisted"` and `review = "pending"`:

- six library entries (`content/eldenring/knowledge/lore/`), 18 units, from the research notes in
  `docs/authoring/lore/` (`powers/erdtree.md`, `powers/ring_and_runes.md`, `powers/golden_order.md`,
  `powers/sorcery.md`, `customs/burial.md`, `beasts/the_dead.md`);
- Kalé's knowledge file, shown whole, with one new segment: `old_order`, the first line of the tree, the Ring, its
  shards and the faith, as fact. He links 61 of the 64 lines a character may. The other fourteen units are linked
  by nobody yet: they wait for the characters who would speak of them;
- the topic aliases: four new tables (at the end);
- the public lexicon gains five words, for two names anyone in the land would say from the first hour: the Golden
  Order, and Great Rune (Golden, Order, Great, Rune, Runes).

Three things to know when judging it:

1. **No one is named.** The queen is "the queen", as in the Shattering's entry, and the holders of the Great Runes
   are "the queen's children". Their names belong to later entries, with the characters who would say them.
2. **Four units are at spoiler 1** and wait for the first Great Rune: the capital's sealed gates, the faith's
   hunters, the older rites of death, and the name the faith gives the risen dead.
3. **Some lines are written a level lower than the primer holds them**, by the method of the batches before: a
   general thing that names no one and is seen or said from the first hour is spoiler 0. Here that is the Minor
   Erdtrees, the Great Runes as a name, the faith's scorn of the horned, incantations, and the burial rites.

What the entries leave out on purpose: how the Erdtree is entered and what that costs; who holds which Great Rune
and how a rune is woken; why the dead do not rest; what the faith did with death; who leads the risen dead or the
hunt; what the academy's masters became.

To answer: "all fine", or the unit's reference with the change wanted.

## The owner's answer (2026-12-04)

Told that this sheet was the one thing waiting on them:

> yea that's fine, carry on

Read as: every unit and Kalé's new segment are accepted as written. The six entries and Kalé's knowledge file
record it as `review = "B6-basics"`, which is this sheet, and `lint --knowledge --release` passes on the shipped
content again (KN10). The answer was short, and the owner was told how it was read.

## beasts/the_dead.toml

- `lore.beasts.the_dead.risen` (spoiler 0)
  > In graveyards and catacombs the bones of the dead get up and fight, and get up again unless struck down as they
  > stir.
  Found by: skeleton, walking dead, undead.
- `lore.beasts.the_dead.risen#shades` (spoiler 0)
  > Pale shades linger where people died, murmuring. They answer no one and harm no one.
  Found by: ghost, pale shade, phantom.
- `lore.beasts.the_dead.risen#live_in_death` (spoiler 1, once the Tarnished holds a Great Rune)
  > The risen dead and those who tend them are called those who live in death, and the faith hunts them.
  Found by: live in death, deathless, risen dead.

## customs/burial.toml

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
- `lore.customs.burial.rites#old_rites` (spoiler 1, once the Tarnished holds a Great Rune)
  > Older rites of death are kept at the land's edges, with pale flame and bird-headed keepers of graves.
  Found by: old rites, pale flame, grave keeper.

## powers/erdtree.toml

- `lore.powers.erdtree.tree` (spoiler 0)
  > The Erdtree, the great golden tree, stands over the far capital and can be seen from nearly every road.
  Found by: erdtree, golden tree, great tree.
- `lore.powers.erdtree.tree#faith` (spoiler 0)
  > The Erdtree is the land's faith: folk pray towards it, and its blessing was once on everything born here.
  Found by: worship, pray, prayer.
- `lore.powers.erdtree.tree#minor` (spoiler 0)
  > Minor Erdtrees stand in the provinces, small beside the great one, and each has a guardian.
  Found by: minor erdtree, lesser tree, small tree.

## powers/golden_order.toml

- `lore.powers.golden_order.order` (spoiler 0)
  > The Golden Order is the faith and law of the Erdtree, and ruled the whole land before the Shattering.
  Found by: golden order, the order, faith.
- `lore.powers.golden_order.order#scorn` (spoiler 0)
  > The Golden Order scorns those born horned or misshapen, and what it scorns it hides away or drives out.
  Found by: horned, horns, misshapen, outcast.
- `lore.powers.golden_order.order#hunters` (spoiler 1, once the Tarnished holds a Great Rune)
  > Hunters of the Golden Order go after those who live in death, whom it holds to be a stain.
  Found by: hunter of the dead, order's hunters, stain.

## powers/ring_and_runes.toml

- `lore.powers.ring_and_runes.ring` (spoiler 0)
  > The Elden Ring is the order of the world, and the queen was its bearer. It lies shattered.
  Found by: elden ring, world's order, broken ring.
- `lore.powers.ring_and_runes.ring#great_runes` (spoiler 0)
  > The great shards of the Elden Ring are called Great Runes, and each is held by one of the queen's children.
  Found by: great rune, shard, shardbearer.
- `lore.powers.ring_and_runes.ring#capital` (spoiler 1, once the Tarnished holds a Great Rune)
  > The capital's gates are sealed against anyone who does not hold two Great Runes.
  Found by: capital, two runes, capital's gate.

## powers/sorcery.toml

- `lore.powers.sorcery.glintstone` (spoiler 0)
  > Sorcery is the study of glintstone, a blue stone said to come from the stars. Its school is the Academy of Raya
  > Lucaria.
  Found by: sorcery, sorcerer, glintstone.
- `lore.powers.sorcery.glintstone#incantations` (spoiler 0)
  > Incantations are the faiths' art, worked through a sacred seal as sorcery is worked through a staff.
  Found by: incantation, sacred seal, miracle.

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
- `old_order` (when the talk touches it, as fact)
  Gives: `powers.erdtree.tree#base`, `powers.ring_and_runes.ring#base`, `powers.ring_and_runes.ring#great_runes`,
  `powers.golden_order.order#base`.
- `back_way` (when the talk touches it, as fact, only from the second meeting on)
  Gives: `places.liurnia.lake_country#cliff_path`.
- `road_trade` (when the talk touches it, as fact)
  > A road trader buys what travellers bring in from the wilds and sells what they forgot: rope, lamp oil, arrows,
  > boots.
  Gives: `customs.trade.runes_as_coin`, `customs.trade.wayside`.
  Found by: trade, wares, stock, rope, oil, boots.

## knowledge/aliases.toml

Words of the Tarnished's that stand for a topic word (for finding a line only, never shown). The four new
tables:

- spell, magic, wizard → sorcery
- demigod → shardbearer
- religion, creed → faith
- cemetery, burying, bury → burial
