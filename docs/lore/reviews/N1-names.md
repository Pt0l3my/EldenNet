# Review sheet: the map's names in the grassland's and the hill's lines (N1)

For the owner's review (PL12; proposal 0006 §9.2). On 2026-12-04 the owner ruled that places are named as the game's
map names them, regions and subareas alike (O191). B4 and B5 were written that way; B2's and B3's lines were written
before it and described each place without its name. N1 puts the names into them, and changes nothing else: every
line says what it said, in the same place, under the same conditions.

What is here, on `feat/lore`:

- two library files, seven entries, 23 units reworded, each shown below as it was and as it is now. The seven
  entries are back to `review = "pending"`, because a reviewed text is never reworded without its reviewer
  (0006 §9.2). Three units of the two files did not change and are not shown; `lore.places.limgrave.shore` keeps
  its review;
- the names used: Stormveil Castle, the Stormgate, Stormhill, Agheel Lake, the Mistwood, the Bridge of Sacrifice,
  the Weeping Peninsula, the Church of Elleh, and the Divine Tower of Limgrave. Stormhill joins the public lexicon,
  as a region's name; the sites' names are in their entries' own lexicons;
- nothing else: the topics that find each line, the spoiler levels, the conditions, Kalé's and the Lantern-Keeper's
  own lines and their links are as they were. A player who asks after "the castle" or "the misty woods" still
  finds the same lines, through the same words and the aliases.

What the names are not: a name is a name only. What the map or a caption says about a place is still the game's
text, and none of it is here.

Two small things to know when judging it:

1. **A few lines were shortened as well as renamed**, so that Kalé's prompt still shows the same lines as before
   (its knowledge block has a cap, and the names are longer than the descriptions were). `roads` lost "through the
   grassland"; `roads#lie` says "south" for "to the south"; `tower#reach` no longer says "beyond the broken
   bridge", which the line before it already tells.
2. **Kalé's own news line still says "the castle on the cliffs"**: his own lines are his voice, not the library's,
   and are not part of this pass. Say if you want his lines named too.

B4's and B5's sheets are still waiting (`docs/lore/reviews/B4-neighbours.md`, `B5-beyond.md`); they are not repeated
here. To answer: "all fine", or the unit's reference with the change wanted.

## The owner's answer (2026-12-04)

> The docs look okay to me.

Read as: every renamed line is accepted as written, the three shortened ones among them. The seven entries
record it as `review = "N1-names"`, which is this sheet. On the second point, no change was asked: the characters'
own lines stay as they are ("the castle on the cliffs" in Kalé's news line), until the owner says otherwise.

The answer was given on 2026-12-04 to the three sheets together (B4's, B5's and N1's), which were the ones
waiting. With it every shipped entry and both NPC files are reviewed, and `lint --knowledge --release` passes on
the shipped content again (KN10).

## places/limgrave.toml

- `lore.places.limgrave.roads`
  - was: One old road runs north from the coast, through the grassland and a gate in the hills, to the castle on the
    cliffs.
  - now: One old road runs north from the coast, through the Stormgate, to Stormveil Castle on the cliffs.

- `lore.places.limgrave.roads#lie`
  - was: East of the road lie a lake and misty woods; to the south a long bridge leads to a rain-soaked headland.
  - now: East of the road lie Agheel Lake and the Mistwood; south, the Bridge of Sacrifice leads to the Weeping
    Peninsula.

- `lore.places.limgrave.roads#soldiers`
  - was: Soldiers of the castle hold the gate and camp in the ruins along the road. They are no friends to strangers.
  - now: Stormveil's soldiers hold the Stormgate and camp in the ruins by the road. They are no friends to strangers.

- `lore.places.limgrave.roads#dragon`
  - was: A dragon is said to hunt over the lake.
  - now: A dragon is said to hunt over Agheel Lake.

- `lore.places.limgrave.east_woods`
  - was: A howling is heard by night from the misty woods east of the road. Folk keep out of them after dark.
  - now: A howling is heard by night from the Mistwood, east of the road. Folk keep out of it after dark.

- `lore.places.limgrave.east_woods#beasts`
  - was: Bears live in the misty woods, and worse.
  - now: Bears live in the Mistwood, and worse.

- `lore.places.limgrave.east_woods#well`
  - was: An old well in the woods goes down further than a well should.
  - now: An old well in the Mistwood goes down further than a well should.

- `lore.places.limgrave.castle`
  - was: A great castle stands on the storm-beaten cliffs north of the gate, and the road ends at it.
  - now: Stormveil Castle stands on the storm-beaten cliffs north of the Stormgate, and the road ends at it.

- `lore.places.limgrave.castle#lord` (first)
  - was: The lord of the castle is of the old golden line, and is feared, not loved. It is said that those who go up to
    serve him do not come down whole.
  - now: The lord of Stormveil is of the old golden line, and is feared, not loved. It is said that those who go up to
    serve him do not come down whole.

- `lore.places.limgrave.castle#lord` (after the castle's fall)
  - was: The castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies open.
  - now: Stormveil Castle is masterless: its lord, of the old golden line, is dead, and the road north through it lies
    open.

- `lore.places.limgrave.castle#warden` (first)
  - was: A horned warden bars the castle's bridge against all comers.
  - now: A horned warden bars the bridge to Stormveil Castle against all comers.

- `lore.places.limgrave.castle#warden` (after the castle's fall)
  - was: The horned warden who barred the castle's bridge is gone from it.
  - now: The horned warden who barred the bridge to Stormveil Castle is gone from it.

- `lore.places.limgrave.church`
  - was: A ruined church stands beside the coast road, the first shelter north of the shore.
  - now: The Church of Elleh stands in ruins beside the coast road, the first shelter north of the shore.

- `lore.places.limgrave.church#anvil`
  - was: Travellers rest at the ruined church, and its anvil still serves.
  - now: Travellers rest at the Church of Elleh, and its anvil still serves.

- `lore.places.limgrave.church#fire`
  - was: A road trader has kept a fire in the ruined church of late.
  - now: A road trader has kept a fire in the Church of Elleh of late.

- `lore.places.limgrave.river`
  - was: A shallow river runs out of the lake in a gorge, between rock walls with caves in them.
  - now: A shallow river runs out of Agheel Lake in a gorge, between rock walls with caves in them.

## places/stormhill.toml

- `lore.places.stormhill.hill`
  - was: North of the gate the road climbs through bare, windy hill country to the castle on the cliffs.
  - now: North of the Stormgate the road climbs through Stormhill, bare and windy, to Stormveil Castle on the cliffs.

- `lore.places.stormhill.hill#shack`
  - was: A shack stands by the hill road a little way past the gate, and travellers shelter there from the gale.
  - now: A shack stands by the Stormhill road a little way past the Stormgate, and travellers shelter there from the
    gale.

- `lore.places.stormhill.hill#wolves`
  - was: Wolves come down on the hill road in packs when the wind is up.
  - now: Wolves come down on the Stormhill road in packs when the wind is up.

- `lore.places.stormhill.hill#giant`
  - was: A giant keeps watch above the gate with the soldiers, and comes down on those who force it.
  - now: A giant keeps watch above the Stormgate with the soldiers, and comes down on those who force it.

- `lore.places.stormhill.hill#carriages`
  - was: Great carriages are hauled along the hill road by chained giants, under guard.
  - now: Great carriages are hauled along the Stormhill road by chained giants, under guard.

- `lore.places.stormhill.tower`
  - was: A great tower stands apart, east of the castle, at the far end of a long bridge that is broken in the middle.
  - now: The Divine Tower of Limgrave stands apart, east of Stormveil Castle, at the far end of a long bridge that is
    broken in the middle.

- `lore.places.stormhill.tower#reach`
  - was: No one on the road can say how the tower beyond the broken bridge is reached.
  - now: No one on the road can say how the Divine Tower is reached.
