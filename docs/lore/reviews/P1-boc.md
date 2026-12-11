# Review sheet: Boc's first knowledge file (P1)

A record, not a request: Lore reviewed this file itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). It is the first knowledge file of the five personas after Kalé (`content/eldenring/knowledge/npcs/boc.toml`,
`review = "P1-boc"`), written from the note `docs/authoring/lore/npcs/boc.md` once his persona file existed (the
Engine session's, an unbound draft: no row resolves him in game yet).

## What the file is

His persona has one stage so far, in the sea cave on the grassland's western shore. So the file holds only what is
true of him at every one of his steps: his craft (always), his own kind as one of them tells it, and eighteen lines of
the library, nine as fact and nine as rumour. Nothing in it is above spoiler 0, and no line names anyone (his name is
free to use by O196; no line here needed it).

## The review (2026-12-05): Lore's

Each line was read by the review's question (proposal 0006 §9.2): could he, in that cave and at this state, know it
and say it, and at this certainty? And each clause of his own two lines by "what holds this?".

- **His own lines.** "A seamster mends and alters clothes with needle and thread" is what he says of himself first
  (ER04 §2.2). The draft added "and asks little for it", which nothing holds: cut. Of his kin: that they den in the
  shore's caves and follow the biggest is the library's general knowledge, told from inside; that "one who talks and
  sews is no favourite there" rests on his persona's tie (his kind mocked him for his needle). It says nothing of his
  being robbed or driven out, which waits for his stage track.
- **Two links moved from fact to rumour.** The draft had the road and the soldiers who hold it as things he has seen.
  The library's lines name the gate and the castle and say where the soldiers camp; a demi-human who keeps to a cave
  under the cliffs and clear of the road holds that by hearsay.
- **Fact** is what shares the shore and the cave with him (the shore itself, crabs and octopuses, rats and bats), the
  plain dangers everyone in the land knows (wolves and strays; that few travel by night), and what a body makes for
  itself.
- **He links nothing that tells of demi-humans as a stranger would** (`peoples/demi_humans`, `shore#dens`): his
  people's account is his own, as the road traders' is Kalé's.
- **Left out on purpose:** the faith's scorn of the misshapen (true to his life, but it leans on his later steps);
  everything north of the castle (he has not been; the lake country becomes his by fact with his third step); the
  Hold, the Fingers, ashes, sorcery. And everything that changes with his steps: that his things were taken, that he
  lies hurt, that he serves the Tarnished and where. Those are one segment each on his stage track (S14.1.c), and his
  last steps wait for the check of flags in game (S14.1.d).
- **No doubt for the owner.** Nothing of spoiler 1 or more, no disputed lore, no rule bent.

## His own lines

- `craft` (fact, always)
  > A seamster mends and alters clothes with needle and thread.
  Found by: seamster, tailor, sewing.
- `kin` (fact, by topic)
  > The demi-humans of the shore den in its caves and follow the biggest among them. One who talks and sews is no
  > favourite there.
  Found by: demi-human, kin, pack.

## The lines he links

### `seen` (fact, priority 50)

- `lore.places.limgrave.shore` (spoiler 0)
  > West of the road the land ends in cliffs, with a wet shore below them and caves that the tide reaches.
- `lore.beasts.shore_and_marsh.shallows` (spoiler 0)
  > Great crabs lie under the mud of lakes and shallows, and seize whoever wades past.
- `lore.beasts.shore_and_marsh.shallows#octopus` (spoiler 0)
  > Fat land octopuses lie on the beaches and in sea caves, slow until something comes near.
- `lore.beasts.vermin.vermin` (spoiler 0)
  > Rats as big as dogs run in packs in caves, cellars and catacombs.
- `lore.beasts.vermin.vermin#bats` (spoiler 0)
  > Great bats hang in ruins and caves and hunt by night. Some are heard singing after dark, in something like a
  > woman's voice.
- `lore.beasts.wolves_and_hounds.wolves` (spoiler 0)
  > Wolves hunt in packs across the open country, and will run down a lone traveller.
- `lore.beasts.wolves_and_hounds.wolves#strays` (spoiler 0)
  > Stray hounds, lean and half mad, are as dangerous as wolves and less wary of people.
- `lore.customs.roads.night_roads` (spoiler 0)
  > Few travel the roads by night: worse things are abroad then than by day.
- `lore.things.crafts.smithing#making` (spoiler 0)
  > Travellers make what they need from what the land gives: herbs, bone, feathers. Old recipe books teach how.

### `heard` (rumour, priority 40)

- `lore.powers.grace.tarnished` (spoiler 0)
  > The Tarnished are outlanders whose forebears were sent away long ago, and who have lately come back.
- `lore.powers.grace.guidance` (spoiler 0)
  > The Tarnished follow a gold light that others cannot see, and call it grace.
- `lore.places.limgrave.roads` (spoiler 0)
  > One old road runs north from the coast, through the Stormgate, to Stormveil Castle on the cliffs.
- `lore.places.limgrave.roads#lie` (spoiler 0)
  > East of the road lie Agheel Lake and the Mistwood; south, the Bridge of Sacrifice leads to the Weeping Peninsula.
- `lore.places.limgrave.roads#soldiers` (spoiler 0)
  > Stormveil's soldiers hold the Stormgate and camp in the ruins by the road. They are no friends to strangers.
- `lore.places.limgrave.castle` (spoiler 0)
  > Stormveil Castle stands on the storm-beaten cliffs north of the Stormgate, and the road ends at it.
- `lore.places.limgrave.east_woods` (spoiler 0)
  > A howling is heard by night from the Mistwood, east of the road. Folk keep out of it after dark.
- `lore.places.limgrave.roads#dragon` (spoiler 0)
  > A dragon is said to hunt over Agheel Lake.
- `lore.customs.roads.night_roads#riders` (spoiler 0)
  > Riders in black armour hold certain roads and bridges after dark, and are gone by morning.

## What else changed with it

- `tests/scenarios/talk/pilot-overrides/identity/personas.toml` lists Boc as the shipped index does (unbound). That
  override index replaces the shipped one whole, so without him the test world left his knowledge file unread with a
  warning. No C11 or C14 item moves (both job packs are byte-identical to B9's) and no prompt golden changes. The
  unlock golden gains his columns and loses nothing.
- The release lint's one report (a profile with no knowledge file) is closed.
