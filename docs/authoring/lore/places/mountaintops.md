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
