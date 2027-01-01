# Research note: places / limgrave

For `knowledge/lore/places/limgrave.toml` (B2, the grassland). Rests on the primer's `regions.limgrave`,
`regions.stormhill`, `regions.stormveil` and `history.stalemate`. Everything here is spoiler 0 or 1. Ids are
`lore-note:places.limgrave.<section>`. Kalé's present keys `kb.limgrave.roads`, `kb.limgrave.east_woods_howl` and
`kb.limgrave.castle_on_the_cliffs` become links to the first three sections.

### roads: the roads of the grassland
- **Held to be so:**
  - [GK s0] One old road runs north from the coast through the grassland to a gate, and on up to the castle.
  - [GK s0] A ruined church stands beside it near the coast, where travellers rest.
  - [GK s0] East of the road lie a lake and misty woods; south, a long bridge to a rainy headland.
  - [GK s1] Soldiers hold the gate and camp in the ruins by the road; they are no friends to Tarnished.
  - [GK s0] A dragon is said to hunt over the lake.
- **Who would know it, and from when:** anyone of Limgrave and anyone who travels its road, from the start.
- **Versions:** [GK s1] after the castle's lord falls, the soldiers at the gate have no one to answer to (a later
  version, on `castle_fallen`; how they behave then is to be seen in game before it is written).
- **Leaves out:** who rules the castle beyond "its lord"; what lies under the church or the lake.
- **Test questions:** what is beyond the castle; who the lord of the castle is and what he does.
- **Lexicon:** none (the entry names no place by a proper noun; "the grassland", "the gate", "the castle").
- **Later (B28, 2026-12-22):** [W] The Dragon-Burnt Ruins stand in the middle of Agheel Lake: houses once, until a
  dragon's fire.
- **Later (B172, 2026-12-27):** the line on the dragon, `roads#dragon`, is found by its name and by "the dragon at the
  lake" in every land. The plain words "dragon" and "lake" find it in Limgrave only, for other lands have their own.

### east_woods: the misty woods and the howl
- **Held to be so:**
  - [F ER07§5 s1] A howling is heard from the woods east of the road, by night. Kalé tells of it.
  - [GK s1] Folk keep out of the woods after dark; bears and worse live there.
  - [GK s1] An old well in the woods goes down further than a well should.
- **Who would know it, and from when:** folk of Limgrave and road traders, from the start, as rumour.
- **Versions:** none in B2. (What the howl was, once Blaidd has gone, is his road's news, not lore.)
- **Leaves out:** who howls and why (questlines: blaidd); what is at the bottom of the well.
- **Test questions:** who or what is howling; whether the howler serves someone.
- **Lexicon:** none.

### castle: the castle on the cliffs
- **Held to be so:**
  - [GK s0] A great castle stands on the storm-beaten cliffs north of the gate, and the road ends at it.
  - [GK s1] Its lord is of the old golden line and is feared, not loved. It is said that those who go up to
    serve him do not come down whole.
  - [GK s1] A horned warden bars its bridge against Tarnished.
- **Who would know it, and from when:** Limgrave's folk and travellers, from the start; the grafting only as rumour.
- **Versions:** on `castle_fallen` [GK s1]: the castle is masterless, and the road north lies open. An NPC is given
  this version only when it has the news (`world('castle_fallen')` reads as its own `knows`).
- **Leaves out:** the lord's name before the game shows it; who the warden is (s3); what lies beneath the castle.
- **Later (2026-12-23):** `castle#warden` says he is gone from the bridge as soon as his own fall is recorded
  (`boss.margit`), not only when the castle has fallen. Quarry found in the game's scripts that the fall of the
  capital's king records the warden's too, met or not. So the line says neither who beat him nor that anyone did.
- **Test questions:** who the warden really is; what the lord does with those who serve him, in detail.
- **Lexicon:** none in the first version; a later one may introduce the lord's name behind its own criterion.

### church: the ruined church by the road
- **Held to be so:**
  - [F ER04§2.2 s0] A merchant keeps a fire in the ruined church by the coast road.
    (Later, 2026-12-24, sheet B63: told by the trader's own entry, `figures.as_found.kale`, and no part here.)
  - [GK s0] It is the first shelter north of the shore, and its anvil still serves.
- **Who would know it, and from when:** anyone on the road, from the start.
- **Leaves out:** who else comes there by night (questlines: ranni, step 1).
- **Test questions:** whether anyone but the merchant has been seen there.
- **Lexicon:** none.

### river: the river gorge (B3)
- **Held to be so:**
  - [GK s0] A shallow river runs in a gorge out of the lake, between rock walls with caves in them.
  - [F ER04§2.2 s1; here as rumour, s0] Travellers have been waylaid in a cave on the river and come out the
    lighter for it. The entry says only that it happens, never who does it.
- **Who would know it, and from when:** folk of the grassland and road traders, from the start; the waylaying as
  rumour only.
- **Versions:** none. (Whether the cave is still a robber's is its robber's road, not lore: questlines: patches.)
- **Leaves out:** who the robber is, that he trades, and his trick with the chest (questlines: patches); the
  hunters who fight in the gully (questlines: yura).
- **Test questions:** who robs travellers by the river; what is in the cave.
- **Lexicon:** none.

### shore: the shore below the church (B3)
- **Held to be so:**
  - [GK s0] West of the road the land ends in cliffs, with a wet shore below them and caves that the tide reaches.
  - [GK s0] Demi-humans den in the shore caves and come up towards the road at dusk (peoples: demi_humans).
- **Who would know it, and from when:** folk of the grassland and anyone who camps near the church, from the start.
- **Versions:** none.
- **Leaves out:** what the shore cave leads to; whose things were taken into it (questlines: boc).
- **Test questions:** where the shore cave comes out; who was robbed there.
- **Lexicon:** none.

### summonwater: the drowned village in the north-east (B15)
- **Held to be so:**
  - [GK s0; F ER04§2.2: a hunter of the dead is met beside it and warns of what haunts it] Summonwater Village,
    in the north-east of Limgrave, lies in ruins under shallow water, and the dead rise there.
  - [GK s0] A boatman of bones is said to row among the ruins, sounding a horn that calls up the dead. (Told as
    hearsay: the line says "is said to", as the dragon's and the warden's do.)
- **Who would know it, and from when:** folk of the grassland and whoever has passed the village, from the start.
- **Versions:** none. (Whether the boatman still rows is a `boss()` state, a version for later if it is wanted.)
- **Leaves out:** what the boatman is and whom such boatmen serve (level 2, powers: death); what he leaves when
  he falls; the hunter met there (questlines: d).
- **Test questions:** what raises the dead there; who the hunter by the village is; what the boatman guards.
- **Lexicon:** Summonwater, Village (a map name: O191).

### N1 (2026-12-04): the map's names

- Since O191 the shipped texts name places as the map names them; the drafts above keep their first wording, as the
  record of how each line was reached. The file's texts and the sheet `docs/lore/reviews/N1-names.md` are the
  record of the wording now.
- **Lexicon:** the sites' names used, in each entry's own `lexicon`; a region's name in the public lexicon.
- A name is a name only: nothing the map or a caption says about a place is used.

### crater: where the star fell (B18)
- **Held to be so:**
  - [W s1, wiki/D §5 step 2] A star fell south of the Mistwood and left a great pit, marked on the map, with rubble
    hanging over it.
  - [W s2, wiki/D §5 step 2] The pit leads down to a city under the earth that could not be reached before.
- **Who would know it, and from when:** Whoever has the news of the star (`star_fallen`). The pit: the grassland as
  fact. What lies under it: hearsay to the grassland and the learned.
- **Versions:** none.
- **Leaves out:** the city's name and its people (level 3, with the older people's entry); what is hidden there; whose
  road it serves.
- **Later (B204):** the line on what lies below is found by the city's name too, once a player says it. The text doesn't
  name it still. "Where did the star fall?" finds the pit now.
- **Test questions:** what is at the bottom; who lived there.
- **Lexicon:** none new.

- **Later (2026-12-06, sheet A1, the late-state audit):** `castle`: the road runs up to its gate (it does not end
  there: the road north goes through). `castle#lord` at the castle's fall no longer calls it masterless (it can gain a
  new lord late). `castle#warden`: "has long barred", since the warden can fall and the lord live on.

- **Later (2026-12-22, library batch B27):** `fort_haight`, with a text from inside for its lord. The facts, their
  audience and the reading are in `docs/authoring/lore/batch-27.md`.

### third_church: the Third Church of Marika (B28)
- **Held to be so:**
  - [W] The Third Church of Marika lies in ruins at the eastern edge of the Mistwood, with the queen's statue still
    standing in it.
- **Who would know it, and from when:** the country it stands in, as fact; its neighbours as rumour; from the start.
- **Versions:** none.
- **Leaves out:** what is to be found there, and who is met there.

### sentinel_road: the road to the Church of Elleh (B37)
- **Held to be so:**
  - [W] A Tree Sentinel rides to and fro on the road to the Church of Elleh, seen on coming out.
- **Who would know it, and from when:** the country it stands in, as fact; its neighbours as rumour; from the start.
- **Versions:** none: no flag tells of his fall, so the line says "has long ridden".

### waypoint_ruins: the Waypoint Ruins (B37)
- **Held to be so:**
  - [W] Broken houses east of Agheel Lake, overrun with Miranda flowers.
- **Who would know it, and from when:** the country it stands in, as fact; its neighbours as rumour; from the start.
- **Versions:** none.
- **Leaves out:** that there is a cellar, who guards it and who teaches in it.

### south_gaol: the Forlorn Hound Evergaol (B37)
- **Held to be so:**
  - [W] The gaol in the far south of Limgrave.
- **Who would know it, and from when:** the country it stands in, as fact; its neighbours as rumour; from the start.
- **Versions:** none.
- **Leaves out:** who is held in it, and who is shut in it later.

- **Later (2026-12-23, library batch B37):** `sentinel_road#first_step`. [W] The lift out of the starting grounds
  comes up by the First Step, a little south of the Church of Elleh; Varré and the golden rider are there.

- **Later (2026-12-23, library batch B37):** `river#waylaid` and `shore#dens` name their caves as the map does
  (Murkwater Cave, the Coastal Cave).

### caves: caves, mines and lesser ruins by name (B154)
- **Held to be so:**
  - [WIKI s0] Wolves den in Groveside Cave, among the trees just north of the Church of Elleh. A beastman with a blade
    keeps the back of it.
  - [WIKI s0] The Limgrave Tunnels are a mine in the rock on the north side of Agheel Lake. Miners dig smithing stones
    there, and a troll holds the deepest chamber.
  - [WIKI s0] Highroad Cave opens low in the gorge at Limgrave's northern end. Wolves and great bats live in it, and a
    golem of stone guards the last chamber.
- **Rests on:** each place's own page: where it lies, what lives there and what waits at its end. The bosses' names are
  left out.
- **Who would know it, and from when:** the folk of the land as fact, everybody else as the region's own rule has it,
  from the start.
- **Second wordings (B208, 2026-12-28):** Once its keeper is beaten, the line on Groveside Cave, on the Limgrave
  Tunnels and on Highroad Cave says so (`boss.groveside_beastman`, `boss.limgrave_mine_troll`, `boss.highroad_golem`).
- **Leaves out:** the robbers' cave by the river and the shore's cave (told already), Mistwood's ruins, and the chests
  that carry one off.
- **Later (B159, 2026-12-26):** [WIKI s0] the page of the Limgrave Tunnels lists plain and somber smithing stones, and
  miners at work: both are told, with "still".
- **Later (B160, 2026-12-26):** "plain and somber" reads "both kinds of smithing stone" now; what is told is the same.

### tombs: tombs and stone gaols by name (B154)
- **Held to be so:**
  - [WIKI s0] The Stormfoot Catacombs open in the rocks north-west of the Church of Elleh. Imps creep along the walls,
    and a stone pillar breathes fire down the passage.
  - [WIKI s0] The Murkwater Catacombs lie up the river from Agheel Lake. Imps have the run of them, and a great warden
    of the graves waits in the last hall.
  - [WIKI s0] The Deathtouched Catacombs are on Stormhill, west of the bridge over the gorge. Skeletons walk there with
    sword and bow. One that falls gets up again, unless it is struck once more where it lies.
  - [WIKI s0] The Fringefolk Hero's Grave is by the old graveyard at the First Step, a little south of the Church of
    Elleh. An imp's seal shuts its door, and a great chariot rolls up and down its passages.
  - [WIKI s0] The Stormhill Evergaol is a ring of stone in the west of Stormhill. The one held in it is a knight of the
    old days, who served Godfrey, the first Elden Lord.
- **Rests on:** each place's own page: where it lies, what lives there and what waits at its end. The bosses' names are
  left out.
- **Who would know it, and from when:** the folk of the land as fact, everybody else as the region's own rule has it,
  from the start.
- **Versions (2026-12-27, B180):** the Stormhill Evergaol has a second wording once its captive has fallen
  (`boss.stormhill_prisoner`): the knight is in it no more, and it is empty.
- **Second wordings (B208, 2026-12-28):** Once the warden of the graves is beaten (`boss.murkwater_warden`), the line
  on the Murkwater Catacombs says so.

### traders: where the land's traders are (B165)
- **Held to be so:**
  - [WIKI s0] One camps on the shore, south-east of the Coastal Cave's mouth.
  - [WIKI s0] One camps beside the road between the Mistwood Ruins and Fort Haight.
  - [WIKI s0] One camps by the road just east of the Saintsbridge.
- **Rests on:** each trader's own page on the wiki: where they sit. All of them stay where they are.
- **Leaves out:** the one in the Church of Elleh, who has a line of his own (figures.as_found.kale).
- **Who would know it, and from when:** those of the land and the trading folk; travellers and the learned as hearsay.
  From the start. It holds on Stormhill too, where people have it as hearsay.

### burnt_ruins: burnt ruins
- **Held to be so:**
  - [WIKI] The Dragon-Burnt Ruins stand in the middle of Agheel Lake: houses once, until a dragon's fire.
- **Rests on:** the wiki on the Dragon-Burnt Ruins; read again on 2026-12-27.
- **Who would know it:** as the region has it. The sheet is B28.

### wayside: places that the map names (B180)
- **Held to be so:**
  - [WIKI s0] In Limgrave, south-west of Summonwater Village, the old Artist's Shack stands neglected. The painter left
    a picture in it.
    *2026-12-27, after V94:* the line names both huts of that name, this one first, since the two lines were run into
    one.
  - [WIKI s0] The Siofra River Well is in the Mistwood, a little north of the lesser Erdtree. A lift in it goes far
    down.
  - [WIKI s0] The Chapel of Anticipation stands broken on a crag of its own, south of Liurnia. No road goes there.
- **Rests on:** each place's own page on the wiki: where it lies and what lives there. Read on 2026-12-27.
- **Leaves out:** The painter's name for the shack and its picture's title. The well's line doesn't say that it reaches
  the river: the learned have that from another line (underground.rivers). Who stands by the well for a while (Blaidd).
  What waits in the chapel, and that every Tarnished begins there.
- **Who would know it, and from when:** the folk of the land as fact, others as the region's own rule has it, from the
  start. Of the chapel nobody knows more than hearsay, since no road goes there.

### way_out: the ways out of Limgrave (B192)

- **Held to be so:**
  - [WIKI s0] The main road runs east from Summonwater Village, in the north-east, to the Smoldering Church at the
    border of Caelid.
  - The road north through Stormveil and the bridge to the peninsula: as in the notes above.
- **Leaves out:** the way round the castle by the cliff, which is a find, and every sending gate.
- **Who would know it, and from when:** anyone of Limgrave; road folk. From the start.
- **Lexicon:** Limgrave, Stormveil Castle, Liurnia, Caelid, Weeping Peninsula.

### talk: what is talked of there (B196)

- **Held to be so:**
  - [OWN] the lord up at Stormveil, those who go up to serve him and do not come down whole; after his fall, his death
    and the open road. Every fact stands in the notes above or in the notes of its own land; that people talk of it is
    ours.
  - After the burning of the Erdtree, that alone (level 2).
- **Leaves out:** anything new: no event, no name, no rumour that the library does not hold.
- **Who would know it, and from when:** whoever lives there (Limgrave, Stormhill and the castle); others by hearsay.
  From the start.

### animals: what lives there (B197)

- **Held to be so:**
  - [WIKI: sheep, deer, wolves, bears, springhares; Limgrave] Sheep, deer and springhares graze there, wolves hunt in
    packs, and bears live in the Mistwood.
- **Leaves out:** goats, owls, eagles, tortoises, and the boars, which charge but are mostly left alone.
- **Who would know it, and from when:** whoever lives there or passes through, from the start.
