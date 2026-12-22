# Library batch B28: landmarks, and the festival while it is on

Drafted 2026-12-22 by Lore, second-read the same day (batch 47), mended below. Two things showed the need. Reading
whole prompts of the festival's three fighters showed that the library speaks of the festival only once it is past.
A comparison of the library with the wiki's list of places (fetched the same day) showed that it covers every
country and every great place, and few of the smaller landmarks, among them some where a person the player talks to
stands. The facts are the wiki's pages on each place; the words are ours.

## The landmarks

Most are parts of an entry that stands already. A part keeps its entry's audience, and its criteria unless the
table's level says more: the Ailing Village opens on one Great Rune held, Zamor on two and the Mountaintops reached,
as the lines beside it do. A part is drawn only when the talk turns to it, so nobody's prompt grows by it.

| Unit | Level | Text |
|---|---|---|
| `places.stormhill.hill#warmaster` | 0 | "The Warmaster's Shack stands on Stormhill, east of the castle, and is known as a place to learn the arts of war." |
| `places.weeping_peninsula.headland#pilgrimage` | 0 | "On the cliffs at the north end of the Weeping Peninsula stands the Church of Pilgrimage, open to the rain." |
| `places.weeping_peninsula.headland#ailing` | 1 | "North of Castle Morne lies the Ailing Village, and its people have the yellow madness in their eyes." |
| `places.liurnia.shallows#irith` | 1 | "The Church of Irith stands at the south end of the lake country, not far from the cliffs behind Stormveil Castle." |
| `places.liurnia.shallows#rose` | 1 | "The Rose Church is a ruin on an isle in the south-west of Liurnia's lake, overgrown with roses as red as blood." |
| `places.liurnia.shallows#boilprawn` | 1 | "The Boilprawn Shack stands out in the shallows in the south of Liurnia's lake, and is known for its prawns." |
| `places.liurnia.highways#belfries` | 1 | "The Four Belfries stand on a hill west of Liurnia's lake, and there are gates among them that lead somewhere far off." |
| `places.liurnia.highways#study_hall` | 1 | "The Carian Study Hall stands on the heights east of Liurnia's lake. Beyond it, over a long bridge, rises the Divine Tower of Liurnia." |
| `places.caelid.highway#church` | 1 | "The Smoldering Church stands in the north-west of Caelid, close to the border of Limgrave." |
| `places.caelid.highway#fort` | 1 | "Fort Gael stands in the west of Caelid, by the border of Limgrave, and the Redmanes hold it." |
| `places.caelid.swamp#sages` | 1 | "The Street of Sages Ruins lie in the north-west of the Swamp of Aeonia. No sages are left there, and poison blooms among the stones." |
| `places.dragonbarrow.heights#fort` | 1 | "Fort Faroth stands in Dragonbarrow. No garrison is left there, only its dead." |
| `places.dragonbarrow.heights#tower` | 1 | "The Divine Tower of Caelid stands in Dragonbarrow, grown over with great roots, and no road leads up into it." |
| `places.altus.plateau#dominula` | 1 | "Dominula is a windmill village in the north of the Altus Plateau, where the folk dance without end. Strangers are warned away." |
| `places.altus.plateau#second_church` | 1 | "The Second Church of Marika stands in the Altus Plateau, a little way off the road that runs north." |
| `places.leyndell.capital#towers` | 1 | "Two Divine Towers stand outside Leyndell, one to the west of its walls and one far to the east." |
| `places.mountaintops.snows#zamor` | 2 | "From the great lift the way onto the Mountaintops leads through Zamor, an old town in ruins, and its knights hold it yet." |

Five are entries of their own. Four, because the entries they would have joined name a person or a boss as their
subject, and a part takes that over (the second reading's third point). The burnt ruins, because the road's entry
answers any talk of the road, and at the landing its new part took the place of the riders by night in the pilot's
prompt. The tower's must be kept from Hyetta, whose road goes there. `about` cannot do that, since it stands on
figures alone, so she gets a closed tie to it in her own file.

| Unit | Level | Text |
|---|---|---|
| `places.limgrave.burnt_ruins` | 0 | "The Dragon-Burnt Ruins stand in the middle of Agheel Lake: houses once, until a dragon's fire." |
| `places.limgrave.third_church` | 0 | "The Third Church of Marika lies in ruins at the eastern edge of the Mistwood, with the queen's statue still standing in it." |
| `places.gelmir.fort_laiedd` | 1 | "Fire monks took Fort Laiedd, on the western edge of Mount Gelmir, and hold it still." |
| `places.gelmir.hermit_village` | 1 | "Hermit Village stands south-east under the peak of Mount Gelmir. The hermits are gone, and demi-humans have moved in." |
| `places.liurnia.frenzy_tower` | 1 | "South of the Grand Lift of Dectus stands the Frenzy-Flaming Tower. A yellow fire burned on it, and took the wits of whoever stayed in its sight." |
| `…frenzy_tower#village` | 1 | "Near the tower lies the Frenzied Flame Village, and not one of its people is in their right mind." |
| `…frenzy_tower#church` | 1 | "The Church of Inhibition is a ruin on the hilltop north of the Frenzied Flame Village." |

Two lines that stand already gain their place's name, as the map gives it (O191), so that a player who asks by name
is answered: `places.mountaintops.snows#castle` ("Castle Sol stands in the north of the Mountaintops; great chains
serve that country as bridges.") and `places.mountaintops.hidden_field#town` ("In the north of the Consecrated
Snowfield stands Ordina, an empty town, set there to bar the way beyond it.").

## The festival while it is on

`places.caelid.redmane_castle#festival` (level 2) gains a first version, before the one that tells of it as past:

- "Fighters from every road are gathering at Redmane Castle for a festival of arms, to give Radahn his last battle."
- Opens on `flag('story.festival_on') && reached('caelid') && !boss('radahn')`: the festival under way, the
  Tarnished once in that country, the general not beaten. The past version waits for the news of his fall, which
  does not reach everyone; the first must not outlast the fight for them.
- Held as fact in Caelid; in Dragonbarrow and Limgrave, among warriors and among those who wander far, as rumour.
  The past version has the same audience from now on: warriors everywhere talk of it, which is meant.
- The three fighters who stand in the festival's courtyard know it by two lines of their own while it is on, so
  their profiles keep this one back. Alexander and Blaidd, whose own stages bring them there, get a plain tie for
  those stages (the Engine session agreed, K343). Jerren, its herald, has it in his own stage's words, so his tie is
  closed until the stage after the festival. (A later `when` alone kept nothing back, since he lives in that
  country.)
- It waits for the festival's test state, which comes with run V2's scenarios: until then the lint rightly warns
  that no state ever reads it. The landmarks do not wait.

## Weighed, and not written

- Caves, catacombs, tunnels, gaols, hero's graves and the lesser trees: some fifty. Nobody in the game speaks of
  them, and an answer would only repeat what the map says.
- The seat of the last rite for the lake's princess, and what lies under the capital's sewers: both belong to one
  road's end, and their characters hold them.
- The shack under the cliff where a woman rests beside her wolf, and the old sage's hut outside Sellia: each is
  somebody's own place, and that somebody tells of it.
- The Purified Ruins, Bellum Church, the Laskyar, Kingsrealm, Stargazers' and Writheblood ruins, Stormcaller Church
  and the watch-towers: nothing to tell but where they stand.
- The lone tower in the sea: no one in the land can say how it is reached, and the page has nothing else.
- What the chests, seals and gates in these places do: that is for the player to find.

## The second reading (batch 47)

Five musts and eleven lesser points, all taken but two. Changed: the Four Belfries (only three have a gate); the
prawns (true after the cook has moved on); the Third Church, the two places on Mount Gelmir and the frenzy's tower
as entries of their own; the festival closed at the general's fall; four lines that followed their page's first
sentence too closely. Added at the reader's word: the divine towers but one, the Frenzied Flame Village, the Church
of Inhibition, the Second Church of Marika.

Not taken: an `inside` for Bernahl and for Boggart. The two lines now say what holds for them as for anyone, in
words that do not speak of them. To confirm in play: whether the tower's fire ever comes back once it is out; the
line speaks of it as past either way.
