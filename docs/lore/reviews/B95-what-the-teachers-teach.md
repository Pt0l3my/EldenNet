# Review sheet B95: what the teachers teach

Written on 2026-12-24, from V35, V36 and V37. The library's entry went in first, and the lists by the owner's word on
the same day, though V37 missed one of its two bars: "Put the lists in" (`V37-results.md`).

## The library: `lore.powers.sorcery.teachers`

| | Before | Now |
|---|---|---|
| Part `scrolls` | A teacher who is brought an old scroll or prayer book can teach what is written in it. | Some teachers can read an old scroll or a prayer book that is brought to them, and then teach what is written in it. |
| Search words | learn sorcery, teach me, teacher and the like | also "lesson cost", "charge for" and "pay you for" |

**Why:** the old line was true of four teachers, and the other five of V35's nine were told it too. Of the 34 lessons
wrongly offered there without a list, 22 were offers to read a scroll, made by people who can't. The entry's first text
says that lessons cost runes, and a question on the price didn't find it.

**Source:** the wiki's pages on the teachers and on the scrolls. Sorcery scrolls go to Sellen, Seluvis and Miriel, and
prayer books to Corhyn and Miriel. Thops says himself that he can't read one.

## The lists

Each stands in the person's own file, by topic alone: nothing of it is in a prompt where nobody asks. The stock is read
from the wiki's page of each person, the row "Availability" with it.

| Who | When | The line |
|---|---|---|
| sellen: `taught` | `!since('took_academy')` | Sorceries taught here to a pupil, each for its price in runes: glintstone pebble, glintstone stars, glintstone arc, crystal barrage, scholar's armament and scholar's shield. That is all, but for what is written in a scroll that is brought here. |
| sellen: `taught_more` | `since('took_academy')` | Sorceries taught here to a pupil, each for its price in runes: glintstone pebble, glintstone stars, glintstone arc, crystal barrage, scholar's armament, scholar's shield and shard spiral. That is all, but for what is written in a scroll that is brought here. |
| corhyn: `taught` | `!since('seeking')` | Prayers taught here, each for its price in runes: heal, urgent heal, cure poison, magic fortification, flame fortification, rejection, catch flame and flame sling. That is all, but for what is written in a prayer book that is brought here. |
| corhyn: `taught_seeking` | `since('seeking') && !since('found')` | Prayers taught here, each for its price in runes: heal, urgent heal, great heal, cure poison, magic fortification, flame fortification, lightning fortification, rejection, catch flame and flame sling. That is all, but for what is written in a prayer book that is brought here. |
| corhyn: `taught_found` | `since('found') && !passed('corhyn.riddle_answered')` | Prayers taught here, each for its price in runes: heal, urgent heal, great heal, cure poison, magic fortification, flame fortification, lightning fortification, discus of light, rejection, catch flame and flame sling. That is all, but for what is written in a prayer book that is brought here. |
| corhyn: `taught_answered` | `passed('corhyn.riddle_answered')` | Prayers taught here, each for its price in runes: heal, urgent heal, great heal, cure poison, magic fortification, flame fortification, lightning fortification, discus of light, immutable shield, rejection, catch flame and flame sling. That is all, but for what stands in a prayer book brought here. |
| miriel: `taught` | `true` | Taught in this church, each for its price in runes: the sorceries magic glintblade and Carian greatsword, and the prayer blessing's boon. That is all, but for what is written in a sorcery scroll or a prayer book that is brought here. |
| rogier: `arts` | `since('hold') && !since('sleeping')` | Three battle arts are for sale here for runes, each to be set into a weapon: one that casts a glintstone pebble, one that raises a Carian greatsword, and one that spins the weapon round. That is all: no sorcery is taught here, and no scroll is read. |
| bernahl: `arts` | `!since('at_manor')` | Battle arts for sale here for runes: stamp, kick, endure, war cry, spinning slash, impaling thrust, quickstep, storm blade and parry, and an ash that takes the art out of a weapon. That is all, and no scroll or prayer book is read here. |
| bernahl: `arts_manor` | `since('at_manor')` | Battle arts for sale here for runes: stamp, kick, endure, war cry, spinning slash, impaling thrust, quickstep, storm blade, parry, eruption and assassin's gambit, and an ash that takes the art out of a weapon. That is all, and no scroll or prayer book is read here. |
| d: `taught` | `during('comrade')` | Prayers taught to a fellow hunter of the dead, each for its price in runes: litany of proper death and order's blade. That is all, and no scroll or prayer book is read here. |
| thops: `taught` | `!passed('thops.dead')` | Sorceries taught here, each for its price in runes: glintstone pebble, glintstone arc and starlight. That is all: this teacher can make nothing of a scroll that is brought to him. |
| gowry: `taught` | `during('back_trading') && !passed('millicent.armed')` | Old sorceries taught here, each for its price in runes: glintstone stars, night shard and night maiden's mist. That is all, and no scroll or prayer book is read here. |
| gowry: `taught_more` | `during('back_trading') && passed('millicent.armed')` | Taught here, each for its price in runes: the sorceries glintstone stars, night shard and night maiden's mist, and the prayer pest threads. That is all, and no scroll or prayer book is read here. |
| seluvis: `taught` | `since('pupil')` | Sorceries taught here to a pupil, each for its price in runes: Carian phalanx, Carian retaliation, glintstone icecrag and freezing mist. That is all, but for what is written in a scroll that is brought here. |

**New since V36:** Corhyn's three later lists (great heal and lightning fortification once he is on his road, discus of
light beside his master, immutable shield once the riddle is answered), and the end of Thops's list at his death.

**Search words:** seven blocks in `aliases.toml` for the many ways to ask a teacher, and one for the price. V37's plan
has the figures: 10 of 20 questions written afterwards find the list.
