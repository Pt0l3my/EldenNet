# Research note: places / mountaintops

For `knowledge/lore/places/mountaintops.toml` (B22, B25). The far north-east, as a place. Ids are
`lore-note:places.mountaintops.<section>`. Rests on the primer's `regions.mountaintops` and on the wiki check of
2026-12-06 (`primer/wiki/D-lore-and-world.md` §5 step 4 and §6; `primer/wiki/E-leftovers.md` for the last giant).
The giants' war is `peoples/giants`'.

### snows: the giants' old country, the way to it, and the forge (B22)
- **Held to be so:**
  - [W s1, wiki/D §6 "Mountaintops of the Giants"; the map's name] The snowbound north-east corner of the land, the
    giants' old country.
  - [W s2, wiki/D §5 step 4, §6] It is reached from the capital, east through forbidden lands and up a second great
    lift.
  - [W s2, wiki/D §6; wiki/E, the giants] On its highest peak is the giants' forge; the last of the giants is there,
    bound to tend its flame.
- **Who would know it, and from when:** The country itself: its own people as fact, the learned as hearsay, once the
  journey is under way or standing there. The way: the capital as fact, the learned and the guided as hearsay; two
  Great Runes and the capital reached (O207: the road leaves the capital). The forge: the mountaintops as fact, the
  learned as hearsay; two Great Runes and the mountaintops reached. The entry is `places.mountaintops.snows`, its
  parts `#way` and `#forge`.
- **Versions:** none. The forge's line is told as past ("kept the flame"), so it holds once the giant has fallen.
  Since the second reading it says the place only: who set him there is `giants.trolls#bound`, at level 3.
- **Leaves out:** that the way east is barred until the capital's king falls, and the token given then (level 2 of
  another line's telling: the tree barred); what the flame is wanted for and its price (level 3); who bound the
  giant; the frozen lake, the castle in the north and the hidden snowfield (a later batch).
- **Test questions:** what the forge's flame can do; who set the giant to keep it.
- **Lexicon:** Mountaintops, Giants (the map's name); Leyndell.
- **Later (B28, 2026-12-22):** [W] From the great lift the way onto the Mountaintops leads through Zamor, an old
  town in ruins, and its knights hold it yet.

### north: the frozen lake and the castle (B25)
- **Held to be so:**
  - [W s2, wiki/D §6 "Mountaintops of the Giants"] A frozen lake, with a church of Marika at its shore; a castle in
    the far north; great chains that serve as bridges.
  - [W, the page on the banished knights] The knights who hold the castle are spectral. They vanish, stand somewhere
    else at once, and move about in that way (B145).
- **Who would know it, and from when:** As `#forge`: the mountaintops as fact, the learned as hearsay; two Great
  Runes and the mountaintops reached. Parts of `mountaintops.snows`: `#lake`, `#castle`.
- **Versions:** none: the blizzard over the lake lifts with its dragon's death, so neither is told.
- **Leaves out:** the castle's commander and what he guards; the dragon; the ruins of the giants' old foes
  (`peoples/giants` has the knights).
- **Lexicon:** Mountaintops, Marika.

### hidden_field: the hidden snowfield and its town (B25)
- **Held to be so:**
  - [W s3, wiki/D §6] A hidden snowfield on the low ground west of the Mountaintops. The same great lift reaches
    it, raised with a second, secret token in place of the first.
  - [W s3, wiki/D §6] In its north stands an empty town whose seal bars the way beyond.
- **Who would know it, and from when:** Its own people as fact, the learned as hearsay. Level 3: the capital's king
  fallen and the snowfield reached (O207). The entry is `places.mountaintops.hidden_field`, its part `#town`.
- **Versions:** none: the town stays empty, and "sealed against the way beyond" is told of the town, not of the
  seal's state.
- **Later (B231, 2027-01-01):** [W, the page on Latenna] The second medallion has two halves too, as the first lift's
  has, and the name of the Haligtree. So its two names are read whole, and aren't taken for the first.
- **Second wordings (B208, 2026-12-28):** Once what is at the bottom of the Yelough Anix Tunnel is beaten
  (`boss.astel_dark`), the line says so.
- **Second wordings (B208, later on 2026-12-28):** the Consecrated Snowfield Catacombs too, once the warden of the
  graves is beaten (`boss.snowfield_tomb_warden`; Quarry, message 97).
- **Leaves out:** where the token's halves are and who keeps them; how the seal is broken and what hunts there;
  where the way beyond leads (the tree's own lines); the gate of light to the palace of blood.
- **Test questions:** how to reach it; what lies past the town.
- **Lexicon:** Consecrated, Snowfield, Mountaintops (the map's names).
- **Where it stands:** in this file, since the same lift reaches it, and a test fixture already holds the file name
  the region's own key would give (`places/snowfield.toml`). Rests on `primer/wiki/D-lore-and-world.md` §6, "The
  Consecrated Snowfield".

- **Later (2026-12-22, sheet B35, asked by name):** `snows#way`, `#forge` and `#lake` name the Forbidden Lands, the
  Grand Lift of Rold, Flame Peak, the Forge of the Giants and the First Church of Marika; `snows#zamor` and
  `hidden_field` call the lift by its name.

### caves: caves, mines and lesser ruins by name (B154)
- **Held to be so:**
  - [WIKI s0] The Spiritcaller's Cave is on the shore of the frozen lake on the Mountaintops, behind an imp's seal.
    Snails in it call up shades to fight for them.
  - [WIKI s0] The Giants' Mountaintop Catacombs are north of Zamor, below a bridge where fire monks keep watch.
    Something foul that grew from the Erdtree's roots lies in the last hall.
  - [WIKI s0] The Giant-Conquering Hero's Grave is high on a plateau of the Mountaintops. Fire monks walk its passages,
    an imp's seal bars part of it, and a warrior of Zamor guards the tomb.
  - [WIKI s0] The Lord Contender's Evergaol stands on the shore of the frozen lake on the Mountaintops. A Tarnished is
    held in it who once came close to being Elden Lord.
- **Rests on:** each place's own page: where it lies, what lives there and what waits at its end. The bosses' names are
  left out.
- **Who would know it, and from when:** the mountains' own people; the learned as rumour, from the start.
- **Second wordings (B208, 2026-12-28):** Once its keeper is beaten, the line on the Giants' Mountaintop Catacombs and
  on the Giant-Conquering Hero's Grave says so (`boss.giants_tomb_rot`, `boss.giant_queller`).
- **Leaves out:** what the snails call up at the end, and who is held in the gaol by name (his own entry says it).
- **Later (B159, 2026-12-26):** the miners of the Yelough Anix Tunnel "still" dig, as at the other mines (V81).
- **Later (B160, 2026-12-26):** [WIKI s3] the page of the Yelough Anix Tunnel lists both kinds of smithing stone, and
  the line says so.

**B154 (2026-12-26), three parts of `hidden_field`,** behind the same door as the field itself and for the same people.
Each place's own page:

- [WIKI s3] The Cave of the Forlorn is in the ravine south of the snowfield's lesser Erdtree, behind an imp's seal.
  Misbegotten live in it, and one of them carries a great holy sword.
- [WIKI s3] The Yelough Anix Tunnel is a mine in the cliff below the Yelough Anix Ruins. Miners dig smithing stones
  there beside lords with skin like stone, and something that came from between the stars is at the bottom.
- [WIKI s3] The Consecrated Snowfield Catacombs are in the cliffs on the snowfield's east side. A great warden of the
  graves walks there, eaten with rot.

The derelict in the south is left out: it is the end of Latenna's road.
- **Second wordings (B176, 2026-12-27):** `contender`, of level 2, once `flag('boss.vyke')` holds. Whoever was there is
  told of as gone. Neither who did it nor that anyone did is said.

**B218 (2027-01-01), two more parts of `hidden_field`,** behind the same door. From the wiki's page on the snowfield:

- [WIKI s3] `animals`: wolves, bears, deer and great crabs live there.
- [WIKI s3] `peril`: archers on great wolves, who shoot from far off; by night two Night's Cavalry beside a carriage.
  The line says "riders in black" and doesn't name the archers' people, since Latenna is one of them.
- **Who would know it:** as the field itself. Latenna set out from there and has both by a tie.

### traders: where the land's traders are (B165)
- **Held to be so:**
  - [WIKI s0] A hermit who trades has a fire under the bridge south of the Stargazers' Ruins.
- **Rests on:** each trader's own page on the wiki: where they sit. All of them stay where they are.
- **Who would know it, and from when:** those of the land and the trading folk; travellers and the learned as hearsay.
  From the start.

### wayside: places that the map names (B180)
- **Held to be so:**
  - [WIKI s0] The Church of Repose stands in the south of the Mountaintops, beyond the Guardians' Garrison, across a
    gorge that a great chain spans.
  - [WIKI s0] The Shack of the Lofty stands in the north of the Mountaintops, below the cliffs beyond Stargazers'
    Ruins. Misbegotten and great bats are about it.
- **Rests on:** each place's own page on the wiki: where it lies and what lives there. Read on 2026-12-27.
- **Leaves out:** The invader at the church's door, and whose clothes lie in the shack.
- **Who would know it, and from when:** the few of the mountaintops; the learned as hearsay. From the start.

### wayside_snowfield: places that the map names (B180)
- **Held to be so:**
  - [WIKI s3] Albinauric Rise is a tower in the east of the Consecrated Snowfield, with two fighting imps in stone
    before its door.
  - [WIKI s3] The Apostate Derelict, an old church, stands in the far north-west of the Consecrated Snowfield, past a
    walking tomb that is dangerous to come near.
- **Rests on:** each place's own page on the wiki: where it lies and what lives there. Read on 2026-12-27.
- **Leaves out:** who waits for a friend at the derelict, and the great woman there. That is told by the one whose road
  leads there.
- **Who would know it, and from when:** as the snowfield itself (hidden_field): not before the Tarnished has stood
  there, since the land is hidden. Those of the land, and the learned as hearsay.

### animals: what lives there (B197)

- **Held to be so:**
  - [WIKI: the Mountaintops of the Giants] Wolves, great dogs and great crows live there (LIKELY: the land's page
    alone names them).
- **Leaves out:** the lobsters of the frozen lake; the snowfield, which has animals of its own.
- **Who would know it, and from when:** whoever lives there or passes through, from the start.
