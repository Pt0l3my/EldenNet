# Research note: figures / dragons

For `knowledge/lore/figures/dragons.toml` (B172). Six dragons whose name the Tarnished reads on a health bar or hears
in talk, and whom no line answered. A line says where the dragon is met, what one sees, and its name. Ids are
`lore-note:figures.dragons.<section>`.

The names come from the wiki's titles of the foes, which are what the game's health bars show. That folk of the land
call them so is our own reading (LIKELY): a foe that has kept a road for years has a name there.

### ekzykes: where it is met, and its name
- **Held to be so:**
  - [WIKI s0] Beside the highway in the south of Caelid lies a dragon that is rotting alive. It still rises at whoever
    comes near. Its name is Ekzykes.
- **Rests on:** the wiki on Decaying Ekzykes (its place in Caelid, that it is infected with the rot and dying); its own
  profile.
- **Who would know it, and from when:** `home:caelid`, `kind:hunter~rumour`, `kind:warrior~rumour`,
  `kind:traveller~rumour`, `kind:trader~rumour`; from the start.
- **Versions:** a second one, of level 1, once `flag('boss.ekzykes')` holds: it is seen there no more. Neither who
  felled it nor that anyone did (B84).
- **Leaves out:** what gave it the rot, and that a new one of its kind may be met elsewhere.

### greyll: where it is met, and its name
- **Held to be so:**
  - [WIKI s0] On the long bridge of the Dragonbarrow, on the way to the Bestial Sanctum, a grey dragon falls on whoever
    crosses. Its name is Greyll.
- **Rests on:** the wiki on Flying Dragon Greyll: on the great bridge on the way to the Bestial Sanctum, never far from
  it.
- **Who would know it, and from when:** `home:dragonbarrow`, `home:caelid~rumour`, `kind:hunter~rumour`,
  `kind:warrior~rumour`; from the start.
- **Versions:** a second one, of level 1, once `flag('boss.greyll')` holds: it is seen there no more. Neither who
  felled it nor that anyone did (B84).
- **Leaves out:** whose brood it is of (`dragonbarrow.heights#mother` tells that of them all).

### smarag: where it is met, and its name
- **Held to be so:**
  - [WIKI s0] In the shallows by the academy's rock, in Liurnia, a dragon lies asleep, its back grown over with blue
    crystal. Its name is Smarag.
- **Rests on:** the wiki on Glintstone Dragon Smarag: its place in Liurnia, and the formations of magic stone it has
  for scales.
- **Who would know it, and from when:** `home:liurnia`, `kind:hunter~rumour`, `kind:warrior~rumour`,
  `kind:traveller~rumour`, `kind:trader~rumour`; from the start.
- **Versions:** a second one, of level 0, once `flag('boss.islet_dragon')` holds: it is seen there no more. Neither who
  felled it nor that anyone did (B84).
- **Leaves out:** that a key to the academy is said to lie by it (LIKELY: `liurnia.academy_ways#key_where` tells of the
  key, and of a dragon asleep there), and what made it eat the stone.

### adula: where it is met, and its name
- **Held to be so:**
  - [WIKI s0] About the three towers behind Caria Manor a crystal dragon has long hunted, and its breath is cold. Its
    name is Adula.
- **Rests on:** the wiki on Glintstone Dragon Adula: at the Three Sisters, and at the Cathedral of Manus Celes after
  that.
- **Who would know it, and from when:** `home:liurnia`, `kind:hunter~rumour`, `kind:warrior~rumour`; from the start.
- **Versions:** a second one, of level 3, once `flag('boss.adula')` holds (B176): it is seen there no more. It is met
  in two places, and the first fight doesn't end it, so that number is the second fight's alone.
- **Leaves out:** whom it is sworn to, where it flies after the first fight, and what it guards there: that is
  another's story, of a later level.

- [C wiki] https://eldenring.wiki.fextralife.com/Glintstone+Dragon+Adula (read 2027-01-01): it preyed on sorcerers,
  was beaten by Ranni and swore itself to her. Part `sworn` (B236) is for her own house, once the Tarnished serves her
  and while the dragon lives.

### makar: where it is met, and its name
- **Held to be so:**
  - [WIKI s0] At the top of the Ruin-Strewn Precipice, across the old way up to the Altus Plateau, lies a great
    crawling wyrm with fire dripping from its jaws. Its name is Makar.
- **Rests on:** the wiki on Magma Wyrm Makar: guards the Ruin-Strewn Precipice.
- **Who would know it, and from when:** `home:liurnia`, `home:altus`, `kind:hunter~rumour`, `kind:warrior~rumour`,
  `kind:traveller~rumour`, `kind:trader~rumour`; from the start.
- **Versions:** a second one, of level 1, once `flag('boss.cliff_wyrm')` holds: it is seen there no more. Neither who
  felled it nor that anyone did (B84).
- **Leaves out:** that it was once human, and for what it was changed: only the learned on dragon communion would tell
  that, and of the kind, not of this one.

### lansseax: where it is met, and its name
- **Held to be so:**
  - [WIKI s0] On the roads of the Altus Plateau a four-winged dragon of the old kind comes down on travellers, with red
    lightning for a blade. Her name is Lansseax.
- **Rests on:** the wiki on Ancient Dragon Lansseax: comes down on the Altus Plateau, once by the coffin and again by
  the road to the capital.
- **Who would know it, and from when:** `home:altus`, `home:leyndell~rumour`, `home:gelmir~rumour`,
  `kind:hunter~rumour`, `kind:warrior~rumour`, `kind:traveller~rumour`, `kind:trader~rumour`, `kind:guided~rumour`;
  from the start.
- **Versions:** a second one, of level 1, once `flag('boss.lansseax')` or `flag('boss.lansseax_road')` holds (either of
  its two meeting places, B176): it is seen there no more. Neither who felled it nor that anyone did (B84).
- **Leaves out:** whose sister she is said to be, and the priestess's shape she took: nobody on the road knows.
