# B174: what the gathered things are good for (2026-12-27)

A player picks up a red rose, a burning butterfly or a piece of string, and asks the next person what it's for. The
sweep of the encyclopedia's titles asked eight people in seven places about each of the 256 records that aren't
persons ("What is ...?", "Where can I find ...?"). For 22 records nobody had a line. Fourteen of those were materials
that lie by the road from the first hour. The other eight are shut in the book until the journey reaches them, and are
right to be silent.

So 20 short lines join the library, in the new file `things/gathered.toml`, all of level 0. Each opens on the
use, because that is the question. The game's own names are search words and stand in no line, as in B43. Known to
traders, travellers, crafters and hunters, and to those named in the third column.

| Entry | Search words | Known to besides | The line |
| --- | --- | --- | --- |
| `butterflies` | butterfly, butterflies, burning butterfly, scarlet butterfly | `home:caelid` | Some butterflies are of use to makers. One kind burns without ever being burnt up, and gives fire to greases and arrows. Those of the Swamp of Aeonia carry the rot, and arrows and pots made with them spread it. |
| `blood_roses` | bloodrose, blood rose, red rose, sacramental bud | - | A grease made with blood roses lets a blade draw more blood, and arrows are made with them too. They are red, and grow where blood has soaked into the ground. |
| `centipedes` | centipede, golden centipede | `kind:death_wise` | Dried centipedes with a golden shine go into a remedy for the blight of death. They turn up about churches, and hunters of the risen dead carry them as charms. |
| `cracked_crystal` | cracked crystal, poor crystal, crystal dart | `home:liurnia` | Poor, cracked crystal serves for throwing darts, and for arrowheads that splinter. It lies about in the crystal tunnels. |
| `crystal_buds` | crystal bud, crystal plant, plants of crystal | `home:liurnia` | The buds that have turned to crystal put magic into a blade's grease. They stand about Liurnia's lake, on young plants that never came to open. |
| `dragonflies` | dragonfly, dragonflies, dragonfly head | - | The heads of large dragonflies go into cures for poison, and into cured meat that guards against it. Hunters keep them for that. |
| `dragon_gravel` | gravel stone, gravel, dragon gravel | - | A grease against dragons is made with a small, sharp gravel, found where ancient dragons once fought. Many hold it to be the dragons' own scales. |
| `golden_dung` | excrement, gold tinged, golden droppings, fetid pot | - | Droppings with a golden shine are packed into pots to throw, and they poison whoever is hit, and the thrower a little too. They lie hidden in woods and thickets, and never dry out. |
| `grave_violets` | grave violet, violet, purple flower, graveyard flower | `kind:spirit_wise` | A pot with grave violets in it calls up angry spirits against whoever it is thrown at. They are purple flowers, and grow in graveyards and catacombs. |
| `hot_stones` | volcanic stone, smoking stone, formic rock, formic, acid stone | `home:gelmir` | The smoking stones of Mount Gelmir have hot gas shut up in them, and go into pots that keep on burning where they break. Another stone forms where giant ants live, and a mist made from it eats at armour. |
| `hunted_blood` | beast blood, old fang, beast fang, beast horn, budding horn | - | The blood of hunting beasts goes into lures for other beasts, and into greases against dragons. Now and then one is found with a horn that its kind never has, or several fangs from one root, and those are wanted for food and pots. |
| `light_stones` | sanctuary stone, warming stone, stone gives warmth | - | A stone that makes whatever shines beside it shine the stronger is worked into others that give off warmth, and mend whoever stands by them. It is rare, and lies among the pieces of fallen ruins. |
| `lilies` | lily, lilies, water lily, purple lily, bewitching branch, sleep pot | - | A pale purple lily, sacred to those who follow Saint Trina, goes into pots and arrows that put a foe to sleep. One of a fading gold is rarer still, and a branch worked with it wins an enemy over for a while. |
| `poison_flowers` | poisonbloom, poison flower, poisonous flower | - | Poisons for pots, arrows and blades are made with a flower that grows about foul water. Some hold that it can serve as the cure too. |
| `red_leaves` | arteria, red leaf, red leaves, exalted flesh | - | A rare plant with swollen, dark red leaves goes into food and perfumers' smoke that lend strength for a fight. |
| `roe_and_eggs` | octopus ovary, ovary, octopus roe, slumbering egg, owl egg, egg never hatched, stop bleeding, stop the bleeding, making me bleed, makes me bleed | - | The roe of a land octopus goes into a remedy that helps to stop bleeding. An owl's egg that never hatches goes into one that keeps sleep away. |
| `root_resin` | root resin, resin, make grease | - | Nearly every grease for a blade begins with the resin of great roots. It is found in catacombs, which are dug among such roots, and by some trees above ground. |
| `smouldering_flower` | fire blossom, smouldering flower, smoldering flower, flower that burns | `home:mountaintops` | The fiercest fire pots are made with a flower of the high snows, which smoulders without burning up. |
| `string` | string for, this string, find string, any string, piece of string, drawstring, roped pot | - | Plain string, tied about a pot or a packet of grease, makes the thing quicker to use. Demi-humans often have some on them. |
| `yellow_fruit` | yelough, yellow fruit, overripe fruit | - | A soft, overripe fruit takes away pain, and clouds the wits. It grows on a shrub where the yellow madness has been, and still goes into a remedy for that madness. |

Beside them:

- Four older lines get search words: fowl's feet and pinions, lumps of flesh and white flesh, and the flask's two
  kinds of tears by their colours. No word of these lines changes.
- In the book, 20 records show the new lines. All of them had told the same matter in notes, and those notes go or
  keep only what the line doesn't tell. The rarest butterfly's note says what it's used for.
- Four links between records go (centipedes and churches, poison flowers and the Waypoint Ruins, dragon gravel and
  dragons, butterflies and the rot). A link pulls its neighbour into the talk, and a question about a church brought
  dried centipedes.

## Left out on purpose

- The yellow embers and the grapes (what they are is told in somebody's own story), the clot of the made people, the
  knife and the dagger of two quests, and the curse marks (O208).
- Weapons, shields and gloves in general: "What are shields for?" is no question that anybody asks.

## Checks

- The titles again: Kalé has a line for all 34 materials, where he had one for 20. Of the 256 records, eight are
  silent, the eight shut ones.
- The pick over the 1,635 test questions in ten states: 20 of 21,255 turns change, over six questions, all read. Two
  drafts had cost more. "Sky", "light" and "heal" in the line on the warm stones, "healers" in the one on poison
  flowers and "good" in the one on crystal took those words' weight in older lines, so they went. What is left does no
  harm: a line on Godrick's blood no longer comes at "Have you a child of your own blood?".
- A test talk, `b174-gathered-kale`: four questions, each with its line in the prompt.
- Lint: no errors, no warnings from the new lines. The encyclopedia's check: 365 records over 348 entries, no fault.
