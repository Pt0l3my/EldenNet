# B183: by the names that players know (2026-12-27)

B182 has a character say that they know nothing of a name nobody holds. "Nobody" meant our own library, though, and the
game names a good deal that the library doesn't. So the rule was held against the game's own lists: every weapon, piece
of armour, talisman, spell, foe, person, tool and resting place that the wiki lists on 19 pages, 3,553 names in all.

## What it found

| | Before | Now |
| --- | --- | --- |
| Names of the 3,553 that would be denied | 1,074 | 163 |
| Resting places of 180 among them | 48 | 0 |
| Resting places that bring no line to any of eight speakers | 30 | 12 |
| Foes, of 207 asked for by name, that bring no line to any of them | 27 | 9 |

The 163 left are names of the land beyond this game, which stay unknown on purpose, and headings of the wiki's pages.

## What was done

- **Words.** The `everyday` list has a second part: 633 words that the game's own things, foes and places are named
  with. They say nothing and bring nothing. They only keep the rule from calling a real name new.
- **A title after a comma** ("Rykard, Lord of Blasphemy") belongs to the one named before it, and is no second name. It
  must begin with a capital or "the", and somebody asked for after the comma is still found.
- **Search words** on 28 lines that told of a thing already, but not by the name that players know it by.
- **Seven new lines**, for what no line told of.

What it doesn't touch: an invented name is found as often as before (348 of 567), and none of the 2,277 lines held
against the rule is taken otherwise.

## The new lines

| Line | Text | Who knows it |
| --- | --- | --- |
| `peoples.soldiery.hound_knights` | Bloodhound knights go on all fours like the beast they are named for, and leap in with a great curved blade. None has been heard to speak. No one tracks as they do, and each answers to a single lord. | kind:hunter, kind:warrior, kind:soldier, kind:noble~rumour, kind:learned~rumour, kind:traveller~rumour, kind:tarnished~rumour |
| `peoples.sorcerers.starcallers` | Where a star has come down, starcallers dig for the heavy stones it leaves. They are poor folk in black robes, who chose that name for themselves, and they fling rocks at whoever comes near. | kind:sorcery, kind:learned~rumour, kind:traveller~rumour, home:weeping_peninsula~rumour, home:altus~rumour |
| `beasts.vermin.slugs` | Fat pale slugs cling to walls and pipes in damp, foul places, and spit slime at whoever comes near. It sticks, and whoever it hits can hardly run. | kind:folk, kind:lowly, kind:traveller |
| `beasts.shore_and_marsh.shallows#slime` | Heaps of flesh and bone creep about on beaches and in old tombs, and thrust out spikes of bone at whoever comes near. They are slow. Fire hurts them more than a blade does. | home:liurnia, kind:lowly, kind:wild, kind:folk~rumour |
| `beasts.grazers.herds#hares` | Springhares leap about in the woods of Limgrave and the south-west of Liurnia, and run from everybody. Hunters take them for their meat and their thin bones. | kind:folk, kind:wild |
| `history.shattering.malenias_march#cleanrot` | The Cleanrot Knights, with wings on their helms, were Malenia's own. They marched with her and nobody beat them, though they knew that her rot would have them all in time. | kind:learned, kind:warrior~rumour, kind:soldier~rumour, home:caelid~rumour |
| `customs.war.arenas#wardens` | Some who fought in the great arenas were cast out of them, and keep watch in old tombs now. Folk call them grave wardens. They swing great hammers on chains. | kind:warrior, kind:folk~rumour, kind:learned~rumour |

## For the second reader

- `hound_knights` leaves out the one who is held in the south of Limgrave, and whom he betrayed.
- `cleanrot` calls the rot "her rot". That Malenia carries it is told freely in `malenia` as well.
- `wardens` joins the arenas to the tombs. The page on them has them put out of the arena; why isn't known, and the line
  doesn't say.
- The names of two foes who are somebody else under another name got no search word, since it would give them away.

## Checked

- 21,255 picks, before and after: 150 differ, on 38 questions. Nearly all are one filler line for another, at the lowest
  score. Two misfires went away, one of them about the hands at the manor.
- The 12 resting places that still bring nothing lie in lands these speakers can't know of, or have no line of ours to
  go to. Nine questions on foes bring nothing: two each on the great star-born foe and the beastmen of the falling
  city, and one each on five more. The city's beastmen have a line, and none of the eight speakers is one who would
  know it.
- V97's pack comes out the same to the byte.
- Lint: 361 entries, no error and no warning over the 14 fixture states; over the test talks' 286 states no error and
  the 50 warnings known before. The encyclopedia: 375 records, no fault. All 132 parts of the test suite pass.
- Goldens: 98 unlock files and the book gain the new lines, and lose none.

## Second reading (2026-12-27)

By the Engine session (K1253), against what the game shows and what the speakers could know: nothing to change.

## Later (2026-12-27)

V99, second round: `hound_knights` and `starcallers` are reworded, since replies told the knights as beasts and had the
starcallers throw the stones they dig for. The sheet of V99 has the new words.
