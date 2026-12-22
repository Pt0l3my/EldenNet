# Library batch B28: landmarks, and the festival while it is on

Drafted 2026-12-22 by Lore; the second reading is still to come. Two things showed the need. Reading whole prompts
of the festival's three fighters showed that the library speaks of the festival only once it is past. A comparison
of the library with the wiki's list of places (fetched the same day) showed that it covers every country and every
great place, and few of the smaller landmarks, among them some where a person the player talks to stands.

## The landmarks

Each is a part of an entry that stands already, so it keeps that entry's criteria and its place rule: known as fact
on its own ground, as rumour next door, and to nobody else. Nobody's prompt grows by it: a part is drawn only when
the talk turns to it. The words are ours; the facts are the wiki's pages on each place, read 2026-12-22.

| Unit | Level | Text |
|---|---|---|
| `places.limgrave.roads#burnt_ruins` | 0 | "The Dragon-Burnt Ruins stand in the middle of Agheel Lake: houses once, until a dragon's fire." |
| `places.limgrave.east_woods#church` | 0 | "The Third Church of Marika lies in ruins at the eastern edge of the Mistwood, with the queen's statue still standing in it." |
| `places.stormhill.hill#warmaster` | 0 | "The Warmaster's Shack stands high on Stormhill, east of the castle, and the arts of war have been taught there." |
| `places.weeping_peninsula.headland#pilgrimage` | 0 | "The Church of Pilgrimage stands broken on a cliff at the north end of the Weeping Peninsula." |
| `places.weeping_peninsula.headland#ailing` | 1 | "North of Castle Morne lies the Ailing Village, and its people have the yellow madness in their eyes." |
| `places.liurnia.shallows#irith` | 1 | "The Church of Irith stands at the south end of the lake country, under the cliffs behind Stormveil Castle." |
| `places.liurnia.shallows#rose` | 1 | "The Rose Church is a ruin on an isle in the south-west of Liurnia's lake, overgrown with roses as red as blood." |
| `places.liurnia.shallows#boilprawn` | 1 | "The Boilprawn Shack stands in the south of Liurnia's lake, and has its name from what is cooked there." |
| `places.liurnia.highways#belfries` | 1 | "The Four Belfries stand on a hill west of Liurnia's lake. Each has a gate under its bell that leads somewhere far off." |
| `places.liurnia.highways#frenzy_tower` | 1 | "South of the Grand Lift of Dectus a tower burns with yellow fire, and whoever stays in its sight is taken by the madness." |
| `places.caelid.highway#church` | 1 | "The Smoldering Church stands in the north-west of Caelid, where the road comes in from Limgrave." |
| `places.caelid.highway#fort` | 1 | "Fort Gael stands in the west of Caelid, by the border of Limgrave, and the Redmanes hold it." |
| `places.caelid.swamp#sages` | 1 | "In the north-west of the Swamp of Aeonia lies the Street of Sages, where learned folk lived before the rot came." |
| `places.dragonbarrow.heights#fort` | 1 | "Fort Faroth stands in Dragonbarrow. No garrison is left there, only its dead." |
| `places.altus.plateau#dominula` | 1 | "Dominula is a windmill village in the north of the Altus Plateau. Its people dance and laugh without end, and strangers are not safe there." |
| `places.gelmir.mountain#fort` | 1 | "Fort Laiedd stands on the western edge of Mount Gelmir. Fire monks laid siege to it, and they hold it now." |
| `places.gelmir.mountain#hermits` | 1 | "Hermit Village stands ruined on Mount Gelmir, south-east of its peak, and demi-humans live there now." |
| `places.mountaintops.snows#zamor` | 2 | "The road onto the Mountaintops passes the ruins of Zamor, an old town whose knights still walk its streets." |

Two lines that stand already gain their place's name, as the map gives it (O191), so that a player who asks by name
is answered: `places.mountaintops.snows#castle` ("Castle Sol stands in the far north of the Mountaintops; great
chains serve that country as bridges.") and `places.mountaintops.hidden_field#town` ("In the north of the
Consecrated Snowfield stands Ordina, an empty town, set there to bar the way beyond it.").

## The festival while it is on

`places.caelid.redmane_castle#festival` (level 2) gains a first version, before the one that tells of it as past:

- "Fighters from every road are gathering at Redmane Castle for a festival of arms, to give Radahn his last battle."
- Opens on `flag('story.festival_on') && reached('caelid')`: the festival under way, and the Tarnished once in that
  country. (First drafted on the herald's flag, which has no id yet; the second reading found the festival's own in
  the catalogue.) Once the general has fallen the second version takes its place, whatever the flag then says.
- Held as fact in Caelid; in Dragonbarrow, among warriors and among those who wander far, as rumour. The three
  fighters who stand in the festival's courtyard know it by two lines of their own while it is on, so their profiles
  keep this one back. Alexander and Blaidd, whose own stages bring them there, get a plain tie for those stages.
- It waits for the festival's test state, which comes with run V2's scenarios: until then the lint rightly warns
  that no state ever reads it. The landmarks do not wait.

## Weighed, and not written

- Caves, catacombs, tunnels, gaols, hero's graves and the lesser trees: some fifty. Nobody in the game speaks of
  them, and an answer would only repeat what the map says.
- The seat of the last rite for the lake's princess, and what lies under the capital's sewers: both belong to one
  road's end, and their characters hold them.
- The shack under the cliff where a woman rests beside her wolf: it is her own hiding place, and no one else knows
  of it.
- The gaol-like ruin with a sealed cellar on the road to the manor, the drowned ruins in the south of the lake, the
  empty watch-towers: nothing to tell but where they stand.
- What the chests, seals and gates in these places do: that is for the player to find.
