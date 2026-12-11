# Review sheet: four on the grassland (P2)

A record, not a request: Lore reviewed these itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
P2 is two things for the four personas the Engine session drafted on 2026-12-05 (Alexander, Blaidd, Patches and
Varré; unbound drafts, each with one base stage on the grassland):

- **their persona files, read field by field** at the Engine session's request. Those files are the Engine
  session's, so nothing is changed there by Lore: what the review would reword is listed below for it to apply;
- **their first knowledge files** (`content/eldenring/knowledge/npcs/`, each `review = "P2-four-on-the-grassland"`,
  which is this sheet), written from the drafts in `docs/authoring/lore/npcs/` now that the persona files exist.

## The persona files (the Engine session's), field by field

Each field was read by three questions: is it what a stranger meets at the first meeting and nothing later; what in
our notes holds it; and is it plainly our own wording. O193's values (`what_they_are`, `allegiance`, `tags`) are
F1's, verbatim, in all seven personas. No field holds a hidden loyalty, a later stage or anything above spoiler 0
that the first meeting does not itself show. The four pass, with these rewordings proposed:

| File | Field | Now | Proposed | Why |
|---|---|---|---|---|
| alexander | `public.appearance` | "... scuffed and dented by many fights." | "... scuffed and chipped by many fights." | Clay chips; it does not dent. |
| alexander | `public.summary`, the stage's `where` | "met on the grassland's roads"; "on the grassland's roads" | "met on the grassland"; "on the grassland" | Our notes hold him stuck in the ground on the grassland, and no road. |
| blaidd | `private.claims` | "a knight out of his reach for now" | "a traitor out of his reach for now" | Our notes hold "a traitor shut in a gaol" (ER07 §5); nothing of ours calls the man a knight. |
| blaidd | `private.ties` | "an old acquaintance whose word he trusts" | "known to him, and one who may send a traveller his way" | The notes hold only that Kalé tells of the howl, and that Blaidd asks whether Kalé sent the traveller. |
| blaidd | `private.seeks`, second | "Find someone worth trusting" | "Find a capable hand for the hunt" | What the notes hold is that he wants help and thanks those who give it. |
| blaidd | `public.appearance` | "a grey wolf's head" | "a wolf's head" | Nothing of ours holds the colour. |
| patches | `voice.tics` | "No hard feelings, eh" | "A bargain's a bargain" | A stock phrase of exactly his kind of rogue. We hold no game text to check it against, so one that is plainly ours is safer. |

Notes that need no change:

- **Titles** (O196): "Iron Fist" and "White Mask" are names, kept apart from the names. Blaidd and Patches have none.
- **The base stages** say what is true whenever the character is met on the grassland. Alexander's first labelled
  step (stuck fast, calling for help) and Patches's (the ambush, then the shop) come with their stage tracks
  (S14.1.c); until then the base stage reads as the freed jar and the robber who also trades.
- **The three fields the Engine session trimmed for block 2** (Alexander's appearance, Varré's appearance and
  role) read well as trimmed; only "dented" is touched, above.
- **Once these are applied**, the four persona files' `review` can name this sheet.

## The four knowledge files: the review (2026-12-05), Lore's

Each line was read by the review's question (proposal 0006 §9.2): could this character, where it is met and at this
state, know it and say it, and at this certainty? Each draft was read again against its persona file.

- **Two own lines cut.** The drafts gave Alexander an always-line of his calling and Patches one of his trade. Each
  persona file now says the same thing in its claims and its stage, and the second was manner more than knowledge.
  So three of the four files are links alone, and none has an always-line.
- **One own line kept.** Alexander's `within`: what a warrior jar carries, told from inside, at spoiler 1 behind the
  first Great Rune, as the library's own line of it is. Its search words gained "inside you" and "inside the jar".
- **Fact and rumour.** Fact is what each has lived on the grassland or by trade; rumour is the castle and its lord,
  the lake country (but for Blaidd, who knows it) and what lies further off.
- **Kept out on purpose.** A line told of the character as others tell it: the howling in the Mistwood (Blaidd),
  the travellers waylaid on the river (Patches), the living jars as a stranger sees them (Alexander). A hidden
  loyalty's ground: the bloody fingers (Varré), the queen of the lake's academy (Blaidd). The snare chests
  (Patches: a trap he would not tell).
- **Levels.** Nothing above spoiler 1. What is spoiler 1 opens by the library's own criteria: the news of the
  castle's fall (its lord's line changes), and, for Alexander, the general of the east and the battle there once
  the Tarnished holds a Great Rune.
- **What waits.** Everything that changes with a character's steps, for the stage tracks (S14.1.c) and the check
  of flags in game (S14.1.d). One case to note: after the festival Alexander holds the general's death as rumour
  here, though he fought there; his track's festival step makes it fact.
- **No doubt for the owner.** Nothing of spoiler 2 or more, no disputed lore, no change of format or cap.

## What moved, and the checks

- The unlock golden gains the four characters' nine states each (36 sections); no line of Kalé's, Boc's or the
  Lantern-Keeper's changes.
- The job packs (C11, C14) are byte-identical to those written just before the four files were added.
- The release lint's four reports (a profile with no knowledge file) are gone: 85 entries, 7 NPC files, 9 states,
  no error, warning or report.
- The pilot's override index lists the four as unbound drafts, as it lists Boc, so that their files load in the
  test world.
- **A build fix this needed.** With seven NPC files the unlock golden passed 262,144 characters, where GCC stops
  counting a string's length at compile time; `cmake/embed_files.cmake` (the Engine session's) now writes each
  built-in file as a literal that carries its own length. One golden for every character will not scale to the
  roster; a golden per character is the next step, to be proposed.

## Alexander: `knowledge/npcs/alexander.toml`

### `within` (his own line; fact, by topic, spoiler 1, when `runes >= 1`)

> A warrior jar carries fallen warriors within it, and is the stronger for each.
Found by: inside a jar, inside the jar, inside you, what a jar holds, filled.

### `known` (fact, priority 50)

- `lore.customs.war.hosts_at_war` (spoiler 0)
  > The hosts hold their ground behind stakes and barricades, with great bolt-throwers on their gates and walls.
- `lore.customs.war.hosts_at_war#horns` (spoiler 0)
  > A camp's sentry sounds a horn at the sight of a stranger, and the whole camp answers.
- `lore.customs.war.hosts_at_war#fields` (spoiler 0)
  > Old battlefields lie as they were left, thick with swords standing in the ground.
- `lore.peoples.soldiery.hosts` (spoiler 0)
  > Each lord's soldiers still wear his colours and hold his ground, long after the war that set them there.
- `lore.peoples.soldiery.hosts#masterless` (spoiler 0)
  > Knights who lost their lords wander as swords for hire, or keep forgotten forts as their own.
- `lore.history.shattering.war` (spoiler 0)
  > Long ago the Elden Ring was shattered, and the queen's children went to war over its shards. None of them won.
- `lore.history.shattering.war#wake` (spoiler 0)
  > Everyone in the land lives in the wake of the Shattering: its order broke with the Ring, and has not been mended.
- `lore.peoples.giants.trolls` (spoiler 0)
  > Trolls are the lesser kin of the giants: vast and slow, kept in chains by the hosts and yoked to their great
  > carriages.
- `lore.peoples.giants.trolls#wild` (spoiler 0)
  > Trolls that serve no one wander the hills and the high country, and are best seen from far off.
- `lore.beasts.wolves_and_hounds.wolves` (spoiler 0)
  > Wolves hunt in packs across the open country, and will run down a lone traveller.
- `lore.beasts.wolves_and_hounds.wolves#strays` (spoiler 0)
  > Stray hounds, lean and half mad, are as dangerous as wolves and less wary of people.
- `lore.beasts.bears.bears` (spoiler 0)
  > Bears keep to the deep woods; a grown one can kill a horse with a blow.
- `lore.beasts.bears.bears#great` (spoiler 0)
  > A few bears grow to a monstrous size, and nothing else in the woods will face one.
- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago, and who have lately come back.
- `lore.places.stormhill.hill` (spoiler 0)
  > North of the Stormgate the road climbs through Stormhill, bare and windy, to Stormveil Castle on the cliffs.
- `lore.places.limgrave.roads` (spoiler 0)
  > One old road runs north from the coast, through the Stormgate, to Stormveil Castle on the cliffs.

### `heard` (rumour, priority 40)

- `lore.beasts.dragons.dragons` (spoiler 0)
  > Dragons still live in the land, and each keeps a hunting ground of its own.
- `lore.places.limgrave.roads#dragon` (spoiler 0)
  > A dragon is said to hunt over Agheel Lake.
- `lore.places.limgrave.castle` (spoiler 0)
  > Stormveil Castle stands on the storm-beaten cliffs north of the Stormgate, and the road ends at it.
- `lore.places.limgrave.castle#lord` (spoiler 1)
  > The lord of Stormveil is of the old golden line, and is feared, not loved. It is said that those who go up to
  > serve him do not come down whole.
  and, once the news of it is known:
  > Stormveil Castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies
  > open.
- `lore.places.caelid.rot_country` (spoiler 0)
  > East beyond the Mistwood lies Caelid, where the sky is red and the land has rotted.
- `lore.places.caelid.rot_country#beasts` (spoiler 0)
  > What lives in Caelid is swollen and savage: the dogs, the crows, the things in the swamp.
- `lore.places.caelid.rot_country#fire` (spoiler 0)
  > Soldiers in red hold the roads of Caelid, and burn the rot back with fire.
- `lore.powers.rot.scarlet_rot` (spoiler 0)
  > The scarlet rot is a sickness that takes land, beast and people alike. What it takes swells and reddens, and does
  > not heal.
- `lore.figures.golden_lineage.godrick#lord` (spoiler 1)
  > The lord of Stormveil Castle is named Godrick, and is counted among the demigods.
  and, once the news of it is known:
  > Godrick, the demigod who was lord of Stormveil Castle, is dead.
- `lore.figures.redmane.radahn#general` (spoiler 1)
  > Radahn is the general who is said to hold the stars still.
  and, once the news of it is known:
  > Radahn, the general who was said to hold the stars still, is dead.
- `lore.history.shattering.caelid_battle` (spoiler 1)
  > In the Shattering, Radahn and Malenia fought in Caelid. Neither won, and the scarlet rot came on the land from
  > her.

## Blaidd: `knowledge/npcs/blaidd.toml`

### `known` (fact, priority 50)

- `lore.places.limgrave.east_woods#beasts` (spoiler 0)
  > Bears live in the Mistwood, and worse.
- `lore.beasts.wolves_and_hounds.wolves` (spoiler 0)
  > Wolves hunt in packs across the open country, and will run down a lone traveller.
- `lore.beasts.wolves_and_hounds.wolves#strays` (spoiler 0)
  > Stray hounds, lean and half mad, are as dangerous as wolves and less wary of people.
- `lore.beasts.bears.bears` (spoiler 0)
  > Bears keep to the deep woods; a grown one can kill a horse with a blow.
- `lore.beasts.bears.bears#great` (spoiler 0)
  > A few bears grow to a monstrous size, and nothing else in the woods will face one.
- `lore.customs.law.gaols` (spoiler 0)
  > An Evergaol is a ring of old stone in a lonely place: a prison without walls, whose prisoner is held there without
  > end.
- `lore.customs.law.gaols#prisoner` (spoiler 0)
  > Whoever steps into an Evergaol's ring is drawn inside, to face its prisoner alone.
- `lore.customs.war.hosts_at_war` (spoiler 0)
  > The hosts hold their ground behind stakes and barricades, with great bolt-throwers on their gates and walls.
- `lore.customs.war.hosts_at_war#horns` (spoiler 0)
  > A camp's sentry sounds a horn at the sight of a stranger, and the whole camp answers.
- `lore.customs.war.hosts_at_war#fields` (spoiler 0)
  > Old battlefields lie as they were left, thick with swords standing in the ground.
- `lore.peoples.soldiery.hosts` (spoiler 0)
  > Each lord's soldiers still wear his colours and hold his ground, long after the war that set them there.
- `lore.peoples.soldiery.hosts#masterless` (spoiler 0)
  > Knights who lost their lords wander as swords for hire, or keep forgotten forts as their own.
- `lore.customs.roads.night_roads` (spoiler 0)
  > Few travel the roads by night: worse things are abroad then than by day.
- `lore.customs.roads.night_roads#riders` (spoiler 0)
  > Riders in black armour hold certain roads and bridges after dark, and are gone by morning.
- `lore.customs.roads.night_roads#cellars` (spoiler 0)
  > Many a roadside ruin has a cellar under the rubble, and not all of them have been emptied.
- `lore.history.shattering.war` (spoiler 0)
  > Long ago the Elden Ring was shattered, and the queen's children went to war over its shards. None of them won.
- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago, and who have lately come back.
- `lore.places.liurnia.lake_country` (spoiler 0)
  > North beyond Stormveil Castle lies Liurnia, a drowned lake country of mist and fallen towers.
- `lore.places.liurnia.lake_country#academy` (spoiler 0)
  > An academy of sorcerers stands on a rock in the middle of Liurnia's lake, and its gates are shut.
- `lore.places.liurnia.lake_country#road` (spoiler 0)
  > The only road into Liurnia runs through Stormveil Castle.
- `lore.powers.sorcery.glintstone` (spoiler 0)
  > Sorcery is the study of glintstone, a blue stone said to come from the stars. Its school is the Academy of Raya
  > Lucaria.
- `lore.powers.moon_and_stars.stars` (spoiler 0)
  > Sorcerers watch the stars, and hold that what is to come can be read there.
- `lore.places.raya_lucaria.academy` (spoiler 0)
  > The academy on Liurnia's lake is named Raya Lucaria. Its gates are sealed, and open only to one who carries the
  > academy's key.

### `heard` (rumour, priority 40)

- `lore.places.limgrave.castle` (spoiler 0)
  > Stormveil Castle stands on the storm-beaten cliffs north of the Stormgate, and the road ends at it.
- `lore.places.limgrave.castle#lord` (spoiler 1)
  > The lord of Stormveil is of the old golden line, and is feared, not loved. It is said that those who go up to
  > serve him do not come down whole.
  and, once the news of it is known:
  > Stormveil Castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies
  > open.
- `lore.places.limgrave.roads#dragon` (spoiler 0)
  > A dragon is said to hunt over Agheel Lake.
- `lore.places.caelid.rot_country` (spoiler 0)
  > East beyond the Mistwood lies Caelid, where the sky is red and the land has rotted.
- `lore.figures.golden_lineage.godrick#lord` (spoiler 1)
  > The lord of Stormveil Castle is named Godrick, and is counted among the demigods.
  and, once the news of it is known:
  > Godrick, the demigod who was lord of Stormveil Castle, is dead.

## Patches: `knowledge/npcs/patches.toml`

### `known` (fact, priority 50)

- `lore.customs.trade.runes_as_coin` (spoiler 0)
  > Runes are the land's coin: a trader names a price in runes, and nothing else is reckoned.
- `lore.customs.trade.runes_as_coin#carried` (spoiler 0)
  > Everything living carries runes, and they pass to whoever fells it.
- `lore.customs.trade.runes_as_coin#dropped` (spoiler 0)
  > A Tarnished who falls leaves their runes where they fell, and may find them there again, once.
- `lore.customs.trade.wayside` (spoiler 0)
  > Trade is done at a wayside fire: the buyer comes to the seller, and nobody haggles long.
- `lore.customs.trade.wayside#stock` (spoiler 0)
  > A road trader carries a little of most things: arrows, tools, a few oddments found on the way.
- `lore.customs.trade.wayside#no_markets` (spoiler 0)
  > Since the war there are no markets. What is sold has been made, found or taken by its seller.
- `lore.places.limgrave.river` (spoiler 0)
  > A shallow river runs out of Agheel Lake in a gorge, between rock walls with caves in them.
- `lore.places.limgrave.roads` (spoiler 0)
  > One old road runs north from the coast, through the Stormgate, to Stormveil Castle on the cliffs.
- `lore.places.limgrave.roads#lie` (spoiler 0)
  > East of the road lie Agheel Lake and the Mistwood; south, the Bridge of Sacrifice leads to the Weeping Peninsula.
- `lore.places.limgrave.roads#soldiers` (spoiler 0)
  > Stormveil's soldiers hold the Stormgate and camp in the ruins by the road. They are no friends to strangers.
- `lore.customs.roads.night_roads` (spoiler 0)
  > Few travel the roads by night: worse things are abroad then than by day.
- `lore.customs.roads.night_roads#riders` (spoiler 0)
  > Riders in black armour hold certain roads and bridges after dark, and are gone by morning.
- `lore.customs.roads.night_roads#cellars` (spoiler 0)
  > Many a roadside ruin has a cellar under the rubble, and not all of them have been emptied.
- `lore.beasts.vermin.vermin` (spoiler 0)
  > Rats as big as dogs run in packs in caves, cellars and catacombs.
- `lore.beasts.vermin.vermin#bats` (spoiler 0)
  > Great bats hang in ruins and caves and hunt by night. Some are heard singing after dark, in something like a
  > woman's voice.
- `lore.peoples.commoners.folk` (spoiler 0)
  > Most ordinary folk lost their wits in the years since the Shattering: they wander, mourn or pray, and few can say
  > where they are going.
- `lore.peoples.commoners.folk#wary` (spoiler 0)
  > The few common folk who kept their wits live apart, and trust no one who walks the roads armed.
- `lore.peoples.nobles.wandering` (spoiler 0)
  > Nobles in faded finery walk the roads in slow files, as lost as the common folk.
- `lore.peoples.nobles.wandering#houses` (spoiler 0)
  > A few noble houses still keep a name and a claim to land. Most keep only the claim.
- `lore.peoples.soldiery.hosts` (spoiler 0)
  > Each lord's soldiers still wear his colours and hold his ground, long after the war that set them there.
- `lore.peoples.soldiery.hosts#masterless` (spoiler 0)
  > Knights who lost their lords wander as swords for hire, or keep forgotten forts as their own.
- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago, and who have lately come back.
- `lore.things.crafts.smithing#making` (spoiler 0)
  > Travellers make what they need from what the land gives: herbs, bone, feathers. Old recipe books teach how.

### `heard` (rumour, priority 40)

- `lore.powers.grace.tarnished#hunters` (spoiler 0)
  > Some Tarnished hunt their own kind.
- `lore.places.limgrave.castle` (spoiler 0)
  > Stormveil Castle stands on the storm-beaten cliffs north of the Stormgate, and the road ends at it.
- `lore.places.limgrave.castle#lord` (spoiler 1)
  > The lord of Stormveil is of the old golden line, and is feared, not loved. It is said that those who go up to
  > serve him do not come down whole.
  and, once the news of it is known:
  > Stormveil Castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies
  > open.
- `lore.places.liurnia.lake_country` (spoiler 0)
  > North beyond Stormveil Castle lies Liurnia, a drowned lake country of mist and fallen towers.
- `lore.places.liurnia.lake_country#cliff_path` (spoiler 0)
  > A broken path under the cliffs of Stormveil lets a traveller on foot pass the castle by.
- `lore.powers.spirits.ashes` (spoiler 0)
  > The ashes of the dead can be called up to fight beside a Tarnished who carries the right bell.
- `lore.figures.golden_lineage.godrick#lord` (spoiler 1)
  > The lord of Stormveil Castle is named Godrick, and is counted among the demigods.
  and, once the news of it is known:
  > Godrick, the demigod who was lord of Stormveil Castle, is dead.
- `lore.places.stormveil.within#gate` (spoiler 0)
  > The main gate of Stormveil Castle is covered by great bolt-throwers, and a broken side way goes round it along the
  > cliff.

## Varré: `knowledge/npcs/varre.toml`

### `known` (fact, priority 50)

- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago, and who have lately come back.
- `lore.powers.grace.tarnished#claim` (spoiler 0)
  > Each Tarnished is called by something only they can see, and means to claim the Elden Ring and be lord. Most are
  > never heard of again.
- `lore.powers.grace.tarnished#returning` (spoiler 0)
  > A Tarnished can die and be seen walking the road again. Folk do not like it.
- `lore.powers.grace.tarnished#hunters` (spoiler 0)
  > Some Tarnished hunt their own kind.
- `lore.powers.grace.guidance` (spoiler 0)
  > The Tarnished follow a gold light that others cannot see, and call it grace.
- `lore.powers.grace.guidance#rest` (spoiler 0)
  > Grace gathers at certain places, where a Tarnished can rest, and points onward from them.
- `lore.powers.grace.guidance#blessing` (spoiler 0)
  > Those who are not Tarnished know grace only as the Erdtree's blessing, grown thin since the Ring broke.
- `lore.powers.fingers.two_fingers` (spoiler 0)
  > The Two Fingers speak for the Greater Will, and the faithful among the Tarnished take their guidance from them.
- `lore.powers.fingers.two_fingers#readers` (spoiler 0)
  > Finger readers, old women met in lonely places, tell a traveller what the Fingers say.
- `lore.powers.fingers.two_fingers#maidens` (spoiler 0)
  > A finger maiden serves the Two Fingers and guides one Tarnished, turning the runes they bring into strength.
- `lore.powers.fingers.two_fingers#maidenless` (spoiler 0)
  > A Tarnished with no maiden is counted unlucky, and is mocked for it.
- `lore.powers.ring_and_runes.ring` (spoiler 0)
  > The Elden Ring is the order of the world, and the queen was its bearer. It lies shattered.
- `lore.powers.ring_and_runes.ring#great_runes` (spoiler 0)
  > The great shards of the Elden Ring are called Great Runes, and each is held by one of the queen's children.
- `lore.powers.erdtree.tree` (spoiler 0)
  > The Erdtree, the great golden tree, stands over the far capital and can be seen from nearly every road.
- `lore.powers.golden_order.order` (spoiler 0)
  > The Golden Order is the faith and law of the Erdtree, and ruled the whole land before the Shattering.
- `lore.history.shattering.war` (spoiler 0)
  > Long ago the Elden Ring was shattered, and the queen's children went to war over its shards. None of them won.
- `lore.history.shattering.war#wake` (spoiler 0)
  > Everyone in the land lives in the wake of the Shattering: its order broke with the Ring, and has not been mended.
- `lore.history.shattering.war#linger` (spoiler 0)
  > Folk say no one dies as they should any more: the old wither and linger on.
- `lore.history.shattering.war#queen` (spoiler 0)
  > Of the queen whose Ring it was, folk say only that she is gone.
- `lore.places.roundtable.hold` (spoiler 0)
  > Tarnished still on the road gather at the Roundtable Hold. No road leads there: grace brings them.
- `lore.places.roundtable.hold#peace` (spoiler 0)
  > No blood may be shed in the Roundtable Hold, and rivals sit at one table there.
- `lore.places.roundtable.hold#folk` (spoiler 0)
  > Some at the Roundtable Hold guide, some trade or smith, and some have given up the road.
- `lore.places.roundtable.hold#errand` (spoiler 1)
  > The Two Fingers of the Roundtable Hold receive only a Tarnished who holds a Great Rune, and send them after the
  > rest.
- `lore.places.limgrave.roads` (spoiler 0)
  > One old road runs north from the coast, through the Stormgate, to Stormveil Castle on the cliffs.
- `lore.places.limgrave.castle` (spoiler 0)
  > Stormveil Castle stands on the storm-beaten cliffs north of the Stormgate, and the road ends at it.
- `lore.places.limgrave.castle#lord` (spoiler 1)
  > The lord of Stormveil is of the old golden line, and is feared, not loved. It is said that those who go up to
  > serve him do not come down whole.
  and, once the news of it is known:
  > Stormveil Castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies
  > open.
- `lore.figures.golden_lineage.godrick#lord` (spoiler 1)
  > The lord of Stormveil Castle is named Godrick, and is counted among the demigods.
  and, once the news of it is known:
  > Godrick, the demigod who was lord of Stormveil Castle, is dead.
- `lore.figures.golden_lineage.marika` (spoiler 0)
  > Marika is the name of the queen who bore the Elden Ring.
- `lore.figures.golden_lineage.marika#children` (spoiler 0)
  > Marika's children are called demigods.

### `heard` (rumour, priority 40)

- `lore.places.limgrave.roads#dragon` (spoiler 0)
  > A dragon is said to hunt over Agheel Lake.
- `lore.places.liurnia.lake_country` (spoiler 0)
  > North beyond Stormveil Castle lies Liurnia, a drowned lake country of mist and fallen towers.
- `lore.powers.spirits.ashes` (spoiler 0)
  > The ashes of the dead can be called up to fight beside a Tarnished who carries the right bell.

