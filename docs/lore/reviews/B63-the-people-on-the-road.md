# Review sheet: the people on the road (B63)

Thirteen lines, drafted on 2026-12-24 by Lore. Read by the Engine session
as second reader on the same day (K611): all thirteen accepted as they stand, and two of them, on Nepheli and on
Rogier, shut to Godrick, who would have acted on them. The notes behind them stand in
`docs/authoring/lore/figures/as_found.md`.

## The gap

A player who has just met somebody asks the next one about them: "I met a man in a white mask. Who is he?" 35 such
questions were put to nine characters, before anything was written. **Three found a line:** two the one on a trader's
fire in the Church of Elleh, one the pastor of the Church of Vows. Eleven people had a line on how a stranger finds
them (sheet B42), and nineteen of the 43 in the game had no entry of their own in the library. "Have you met anyone
else out here?" found nothing.

## The lines

All are of level 0 and say what has been so or has been seen, so they stay true once the person has moved on. None
gives a name, since who tells it need not know it.

| Entry | Heard by | Text | Leaves out |
|---|---|---|---|
| `as_found.varre` | `home:limgrave`, `kind:trader`, `kind:traveller~rumour` | A courteous man in a white mask has been seen where newcomers first come up into Limgrave, greeting each one and offering counsel. | whom he serves, his own name for a maidenless one, and where he goes |
| `as_found.kale` | `home:limgrave`, `kind:trader`, `kind:traveller`, `home:stormhill~rumour` | A road trader has long kept shop by a fire in the ruined Church of Elleh, beside Limgrave's coast road, and sells plain goods to whoever stops there. | what his people suffered, and whom he sends to the Mistwood |
| `as_found.yura` | `home:limgrave`, `kind:trader`, `kind:traveller~rumour`, `kind:hunter~rumour` | A warrior of a far country has been seen camping under a ruined road by Agheel Lake. He was hunting Tarnished who kill their own kind, and warned travellers of the dragon there. | whom above all he hunts, and how it ends |
| `as_found.boc` | `home:limgrave`, `kind:trader~rumour`, `kind:traveller~rumour` | A small voice has been heard calling from the brush by the road near Agheel Lake, with nobody there to be seen. | who it is, and what he lost |
| `as_found.irina` | `home:limgrave~rumour`, `kind:trader~rumour` | A blind young woman has been seen sitting by the road in the rain, just over the long bridge to the Weeping Peninsula. | whose daughter she is, the letter, and her end |
| `as_found.alexander` | `home:stormhill`, `kind:trader`, `home:limgrave~rumour`, `kind:traveller~rumour` | A huge living jar has been seen stuck fast in the ground in the north of Stormhill, calling to passers-by for help. | his name, where he was going, and what becomes of him |
| `as_found.nepheli` | `home:stormveil`, `home:stormhill~rumour` | A warrior woman with a pair of axes has been seen inside Stormveil Castle, set on bringing down its lord. | her name, whose ward she is, and what she comes to |
| `as_found.rogier` | `home:stormveil` | A sorcerer in a pointed hat has been seen resting in Stormveil Castle's chapel, easy in his manner and ready to trade. | his name, what he looks for, and his wound |
| `as_found.thops` | `home:liurnia`, `kind:sorcery~rumour` | A poor scholar has long sat in the ruined Church of Irith, near the lake's south shore, asking travellers for a spare key to his academy. | his name, his study, and his end |
| `as_found.miriel` | `home:liurnia`, `kind:sorcery`, `kind:faithful~rumour`, `kind:learned~rumour` | The pastor of the Church of Vows is a great tortoise in a mitre, who teaches sorceries and prayers alike. | the wedding, which the pastor tells |
| `as_found.boggart` | `home:liurnia` | A rough man, his face shut in an iron mask, has long boiled shellfish in the Boilprawn Shack, out in Liurnia's shallows, and has met strangers with a challenge. | the necklace, the gaol, and his end |
| `as_found.gowry` | `home:caelid`, `kind:sorcery~rumour` | An old man with the look of a sage has long lived alone in a shack near Sellia, and has asked travellers for help with a sick girl. | her name, what he is, and what he wants with her |
| `as_found.hyetta` | `home:liurnia` | A blind young woman has been met by the cliffs at the south of Liurnia's lake, asking travellers for a certain fruit to guide her to a far light. | what the fruit is, what the light is, and whose face she has |

## One older line goes

`places.limgrave.church#fire` ("A road trader has kept a fire in the Church of Elleh of late", sheets B2 and N1) is
taken out. It said the same as the new line, with "of late" beside "has long", and Kalé himself held it as news of a
stranger. The new line has `about`, so it never comes to him.

## Rules kept

- **Hyetta's line waits.** She stands in Liurnia only once Irina's letter has been taken, so her line asks for that
  step and for Liurnia reached. It is the only one with a condition.
- **Irina's line doesn't reach her father.** It is heard in Limgrave and by traders, as rumour. Edgar fears for her,
  and the player brings him the news.
- **Gowry's line doesn't reach Millicent.** She is the sick girl he asks help for. Her tie to the line is shut (`when
  = ["false"]`), as for others who know a person better.
- **No line on** Melina, Ranni, Latenna, the Beast Clergyman, the prisoner of the Hold, D's brother, Shabriri and
  Millicent: each is met in secret, in a hidden place or by an event of the player's own. **None on Sellen either:**
  she hides from the academy in a cellar. **None yet on Edgar:** nobody but his daughter lives where he would be
  spoken of.

## Search words, and the place

Five general phrases stand on the people met in the open, the nine older lines among them: "who else is out", "who
else lives", "met anyone", "seen anyone", "people around here". "Anyone else" alone was tried and dropped: "Does
anyone else know about this?" brought nine people. "Who else" alone was in the first draft and went the same day: at
the Roundtable Hold, "Who else is here?" brought Rogier, D and Gideon nine strangers from far away, in the place of
the people beside them. Those words belong to the lines on places with company (the Hold, the manor, the festival).

**The places with company, asked again.** "Is anyone else here?", "Who are these people?" and "Who are the others?"
found nothing at the Hold, the manor or the festival. Their sixteen lines and the Hold's own now answer to those words
too; only those who are there hold them.

Each line has its region among its `subjects`. The pick gives a point more to what is about the region the two stand
in, so Kalé tells of the people of Limgrave and Stormhill first. Nothing of the kind shows in a test scene, since a
scene has no place; it was read with the pick's own tool, which has.

**No links to the places.** They were tried and dropped: a line beside another one is brought along with it. "Why were
the Tarnished sent away?" then brought Varré, and "Why did Radagon leave Rennala?" the pastor, each in the place of a
line that belonged there. For the same reason the encyclopedia's link between Varré and "The Tarnished" goes, on both
pages: that word is said in every other line.

## What it brings

| Questions | Before | Now |
|---|---|---|
| The first set, 35, on which the search words were chosen | 3 | 35 |
| A fresh set, 24, put once before any word was added for it | 2 | 11 |
| The fresh set again, after eight plain words were added ("supplies", "wizard", "in the mask" and the like) | 2 | 15 |
| 16 everyday questions to two characters that should bring none ("Do you trust me?") | 0 | 0 |

So in new words, somewhat less than half are found, as in sheets B57 and B61. The last figure of the fresh set only
says how well a known question is mended.
