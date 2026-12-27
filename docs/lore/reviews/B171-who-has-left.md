# B171: who has left the place where anyone finds them (2026-12-27)

"Where can I find Blaidd?" was answered with the ruins in the Mistwood, however long ago he had gone from there. Test
pack V11b had shown what such a rumour does: with one person who had moved on, 5 of 8 replies sent the player to the
castle they had left, or named the wrong company. B77 mended that for the two in the castle and left the others alone
until one of them misled. Kalé finds the fourteen others who leave by name, too, so they get the same mend.

## What changes

Each has a second wording from their own step on. The first stands as it was. They say that the person has gone, and
not where to.

| Person | From this step on | Level | The second wording |
| --- | --- | --- | --- |
| `bernahl` | `bernahl.at_manor` | 2 | A veteran knight, beasts worked on his silver helm, long kept the Warmaster's Shack on Stormhill, and gave lessons there in the arts of battle. He has gone on since. |
| `kenneth` | `kenneth.at_fort` | 1 | A nobleman in a rich robe, of the house of Haight, called down to passers-by from a ruin in the east of Limgrave for a time. He has gone down from it since. |
| `patches` | `patches.lake` | 1 | A bald man with a spear and a shield used to rob those who came into Murkwater Cave. He has left it since. |
| `roderika` | `roderika.in_hold` | 1 | A young noblewoman in a red hood sat alone in the Stormhill Shack for a time, grieving for her companions. She has gone on since. |
| `blaidd` | `blaidd.sworn` | 2 | A tall warrior with the head of a wolf hunted a man for a time at the old ruins in the Mistwood. He has gone on since. |
| `jerren` | `jerren.at_the_body` | 2 | An old swordsman of the Redmanes, in a ragged pointed hood, long spoke for Redmane Castle to whoever reached it. He has gone from there since. |
| `rya` | `rya.on_plateau` or `rya.at_home` | 2 | A shy, kind girl stood alone out on Liurnia's lake for a time, asking passers-by for help. She has gone on since. |
| `varre` | `varre.audience` | 2 | A courteous man in a white mask used to greet newcomers where they first come up into Limgrave. He has not been there of late. |
| `yura` | `yura.near_academy` | 1 | A warrior of a far country camped for a time under a ruined road by Agheel Lake, and hunted Tarnished who kill their own kind. He has gone on since. |
| `boc` | `boc.collapsed` or `boc.things_back` or `boc.attendant` | 1 | A small voice used to call from the brush by the road near Agheel Lake. It has not been heard there of late. |
| `alexander` | `alexander.tunnel` or `alexander.festival` | 2 | A huge living jar was stuck fast in the ground in the north of Stormhill for a time. He is out of it, and has gone on since. |
| `thops` | `thops.dead` | 2 | A poor scholar long sat in the ruined Church of Irith, near the lake's south shore. He has not been there of late. |
| `boggart` | `boggart.at_moat` | 2 | A rough man, his face shut in an iron mask, long boiled shellfish in the Boilprawn Shack, out in Liurnia's shallows. He has gone on since. |
| `hyetta` | `hyetta.at_door` | 3 | A blind young woman was met here and there about Liurnia's lake for a time, asking travellers for a certain fruit. She has gone on since. |

Patches comes back to his cave in the end, so he has a third wording, of level 2, from `patches.ambush_again`,
`patches.last_shop` or `patches.begged_off` on: "A bald man with a spear and a shield is back in Murkwater Cave, it is
said, and keeps shop there."

A step that the game has not yet shown keeps the first wording, so nobody falls silent. Four of these people's pages in
the encyclopedia count as open in part now, since they hold a text that waits.

The levels are those of the steps, so ten lines come to the Engine for the second reading: those of level 2 and 3.

## Left alone

- Those who stay: the keeper of the gate, the traders, the smith on the road, the pastor, the lady of the manor, the
  sage and the preceptor.
- The blind woman by the bridge. No step tells of her end.

## Checked

- The scene `b171-left-kale`: once nine of them have gone, Kalé's prompt has the second wording for three asked by
  name, and nobody who has left at "Who else lives around here?".
- 1,635 questions, 21,255 turns in ten states with all those steps set, B170's lines against these with one search:
  seven turns differ, over four questions, and none of the four asks for any of these people. Five turns lost the line
  on the camp by the lake, which a word had brought into talk of somebody else.
- 132 of 132 tests and all 1,172 cases of the core pass. The states lint has 0 errors.
