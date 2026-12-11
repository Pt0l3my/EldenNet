# Review sheet: the lands further on (B11)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B11 is places beyond the lake country's southern shore, told as a traveller would tell them: where each lies, what
is seen from outside, and what its way in asks.

What is here, all on `feat/lore`:

- eight library entries (`content/eldenring/knowledge/lore/places/`), 12 units, from the research notes in
  `docs/authoring/lore/places/` (`raya_lucaria.md`, `altus.md`, `leyndell.md`, `gelmir.md`, `dragonbarrow.md`,
  `underground.md`, and two new sections of `liurnia.md`), each `review = "B11-the-lands-further-on"`, which is this
  sheet. Sixty-seven entries in all now;
- no character's file: **nobody links these lines yet**, so nothing a character says changes with this batch. Kalé
  stands at 121 of 128; these are for the characters who travel there.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?". For a place
the answer is the map (its names and where things lie, O191) or what any traveller sees or meets there.

- **Names.** Every place is named as the map names it, each name in its entry's own lexicon: none joins the public
  lexicon, which holds only what anyone would say in the first hour. "Mount Gelmir" writes out what the map shortens.
  "Dragonbarrow" leaves off the dragon's name the map puts before it.
- **Levels.** The academy's name and its sealed gates are spoiler 0. The other seven entries are spoiler 1 and wait
  for the first Great Rune. Nothing is above 1.
- **Not the game's names for things.** The academy's key and the lift's medallion are spoken of plainly, never by
  the game's name for the item; "glintstone key" is a search word only.
- **One claim of our own primer was struck out.** It gave Dragonbarrow "a walled town on a bridge". Nothing we hold
  bears that out, so it was not written, and the primer's line is corrected.
- **Left out on purpose** (each note has the list): who keeps the capital and who sits in the academy; whose war
  burnt the mountain and the house on it; whose seat the manor is (general knowledge only); where the key and the
  medallion's halves lie; what the sky under the land is and who built by the rivers.
- **No doubt for the owner.** No character is named, nothing of spoiler 2 or more, no disputed lore stated as fact,
  no rule bent, no change of format or cap.

**Nothing moves.** No file links these, so the unlock golden is unchanged, both job packs (C11, C14) are
byte-identical to B10's, and no prompt golden changes.

## places/raya_lucaria.toml

- `lore.places.raya_lucaria.academy` (spoiler 0)
  > The academy on Liurnia's lake is named Raya Lucaria. Its gates are sealed, and open only to one who carries the
  > academy's key.
  Found by: raya lucaria, academy gate, sealed gates, glintstone key.

## places/liurnia.toml (two new entries)

- `lore.places.liurnia.manor` (spoiler 1, one Great Rune held)
  > Caria Manor stands on the heights in the north-west of Liurnia.
  Found by: caria manor, carian manor, manor in the north.
- `lore.places.liurnia.lift` (spoiler 1, one Great Rune held)
  > At the northern end of Liurnia the Grand Lift of Dectus goes up to the Altus Plateau. It moves only for one who
  > brings both halves of its medallion.
  Found by: grand lift, great lift, dectus, medallion.

## places/altus.toml

- `lore.places.altus.plateau` (spoiler 1, one Great Rune held)
  > The Altus Plateau lies above Liurnia's northern cliffs: golden country close under the Erdtree, with windmill
  > villages and old battlefields.
  Found by: altus, plateau, windmill.
- `lore.places.altus.plateau#ways` (spoiler 1)
  > Besides the lift, a hard way climbs to the Altus Plateau through old mine workings in the cliffs north of
  > Liurnia's lake.
  Found by: way up, precipice, mine in the cliff.

## places/leyndell.toml

- `lore.places.leyndell.capital` (spoiler 1, one Great Rune held)
  > Leyndell, the royal capital, stands on the Altus Plateau at the foot of the Erdtree, behind two rings of walls.
  Found by: leyndell, royal capital, the capital.
- `lore.places.leyndell.capital#dragon` (spoiler 1)
  > A great dead dragon, grey as stone, lies across Leyndell's roofs.
  Found by: stone dragon, dead dragon.

## places/gelmir.toml

- `lore.places.gelmir.mountain` (spoiler 1, one Great Rune held)
  > Mount Gelmir is a burnt mountain west of the Altus Plateau, its slopes strewn with the wreck of a war.
  Found by: gelmir, burnt mountain, volcano.
- `lore.places.gelmir.mountain#fire` (spoiler 1)
  > Molten rock runs down Mount Gelmir's sides.
  Found by: molten rock, lava.

## places/dragonbarrow.toml

- `lore.places.dragonbarrow.heights` (spoiler 1, one Great Rune held)
  > Dragonbarrow is the high country in the north of Caelid, where dragons gather.
  Found by: dragonbarrow, dragon country.

## places/underground.toml

- `lore.places.underground.rivers` (spoiler 1, one Great Rune held)
  > Two rivers, the Siofra and the Ainsel, run deep under the land, and old wells go down to them.
  Found by: siofra, ainsel, underground river, river under the land.
- `lore.places.underground.rivers#sky` (spoiler 1)
  > By the rivers under the land there seems to be a night sky overhead, with stars in it.
  Found by: stars underground, false sky, sky below.
