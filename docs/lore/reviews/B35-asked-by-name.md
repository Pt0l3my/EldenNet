# Review sheet: asked by name (B35)

Written on 2026-12-22. The library calls many things by plain words of its own ("riders in black armour", "boatmen
of bone"). A player asks by the game's words (the Night's Cavalry, a Tibia Mariner). The question put here: does a
question by the game's word find the line that answers it?

## What was asked

- **Every place on the wiki's list of the base game** (fetched the same day), except caves, catacombs, tunnels,
  gaols and lesser trees, which B28 left out on purpose.
- **Some 170 words of the story:** powers, peoples, great names, creatures and arts.
- Each was matched against the topics and the stand-in words as the engine does it. Sixty-one of the story's words
  found nothing; for about half of them a line stood ready under another word.

## Six lines give their places their names

| Unit | Level | Text now |
|---|---|---|
| `places.stormhill.hill#shack` | 0 | The Stormhill Shack stands by the road a little way past the Stormgate, and travellers shelter there from the gale. |
| `places.altus.plateau#ways` | 1 | Besides the lift, a hard way climbs to the Altus Plateau: the Ruin-Strewn Precipice, by old mine workings in the cliffs north of Liurnia's lake. |
| `places.leyndell.capital#below` | 2 | Beneath Leyndell run old sewers, the Subterranean Shunning-Grounds, and omens are met in them. |
| `places.mountaintops.snows#way` | 2 | The road to the Mountaintops of the Giants leaves Leyndell eastward through the Forbidden Lands, and climbs by the Grand Lift of Rold. |
| `places.mountaintops.snows#forge` | 2 | On Flame Peak, high on the Mountaintops, stands the Forge of the Giants, where the last of the giants kept the flame. |
| `places.mountaintops.snows#lake` | 2 | A great lake on the Mountaintops lies frozen from shore to shore, and the First Church of Marika stands at its edge. |

`snows#zamor` and `hidden_field` spoke of "the great lift", and now call it the Grand Lift of Rold. Before this, a
question about that lift found the other one's line alone, the Grand Lift of Dectus. Criteria, levels and audiences
are as they were. The names are the map's (O191).

**Two names stay out of the texts, by their notes.** The second city under the earth, since the first well already
counts as the underground reached; and the palace of blood, whose name holds its lord's. A question that names
either still finds its line.

## The game's words, for finding only

A topic is never shown and opens nothing: it only chooses among the lines a character may hold already. A late name
still goes to a line of its own level, so that no list of topics tells it early.

| Unit | Words added |
|---|---|
| `powers.frenzy.yellow_madness` | frenzied flame, flame of frenzy |
| `peoples.ancients.night_folk` | nox, eternal city, eternal cities |
| `peoples.ancients.night_folk#lord` | silver tear, mimic tear |
| `peoples.ancients.night_folk#dragonkin` | dragonkin |
| `customs.roads.night_roads#riders` | night's cavalry |
| `beasts.the_dead.risen#boatmen` | tibia mariner, mariner |
| `places.limgrave.summonwater#boatman` | tibia mariner, mariner |
| `beasts.spirit_beasts.spirits#steed` | torrent, spectral steed |
| `beasts.bears.bears#great` | runebear |
| `peoples.clergy.godskins` | godskin, blackflame |
| `peoples.clergy.godskins#queen` | gloam-eyed queen, maliketh |
| `peoples.clergy.fire_monks#turned` | blackflame monk |
| `places.underground.rivers#ancestors` | ancestral, ancestral follower |
| `powers.sorcery.first_masters` | primeval current, primeval sorcerer, azur, lusat |
| `places.leyndell.capital#dragon` | gransax |
| `places.limgrave.castle#warden` | margit, fell omen |
| `peoples.giants.trolls#god` | fell god, outer god |
| `powers.rot.scarlet_rot#sealed` | outer god |
| `powers.blood.mother` | outer god |
| `history.age_of_the_tree.lake_wars` | radagon, liurnian war |
| `places.liurnia.church_of_vows#wedding` | radagon |
| `powers.fingers.two_fingers#chosen` | empyrean |
| `powers.dragons.ancient#lord` | placidusax |
| `powers.dragons.ancient#cult` | lansseax |
| `beasts.birds.birds#warhawks` | stormhawk |
| `customs.oaths.signs` | summoning |
| `customs.war.arenas#rite` | gladiator, duelist |
| `customs.burial.rites#old_rites` | deathbird, death bird, death rite bird |

Weighed and dropped: "Kaiden" (sellswords on horseback, and the line speaks of knights without a lord), and
"cavalry" by itself.

## Still without a line

- **Names of single foes** (Loretta, Niall, O'Neil, Elemer, Astel, Fortissax and others). What their notes leave out
  stays out; the great foes have their own file.
- **Creatures nobody in the land speaks of:** golems, gargoyles, the great hands, the iron maidens, the hanged dead.
- **Saint Trina and her sleep, the homelands over the sea, the serpent of the manor.** The last is a secret of the
  house. The first two could be entries, if a run shows that they are asked about.

## Checks

Lint 0/0, 164 entries; all 63 programs and the five parts of the tool tests pass. Twenty-five questions through the
engine on the scripted model: twenty-one of the twenty-three that expected a line had it, and the other two were put
to people who are not meant to hold it (one asked again of a sorcerer had it; the palace of blood is for those who
hunt the bloody fingers). Five cases are added to the pick's fixtures, so that a lost word shows as a diff. No model
has been asked.

**For the second reader:** the six texts and the two changed ones, and whether any added word sits beside a line it
does not fit.
