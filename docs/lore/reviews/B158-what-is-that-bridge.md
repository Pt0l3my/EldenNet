# B158: "What is that bridge over there?" (2026-12-26)

One rule in the pick (`unit_select.cpp`, the Engine's file, with its leave: K1124), beside B140's and under the same
two conditions.

## What was wrong

B140 made "that castle" the castle at hand wherever a place of the land answers to the word. Where none does, the first
lands' places still came from anywhere: asked of a bridge in sight, people held Stormveil's bridge and its warden;
asked of a church, the Church of Elleh.

## The rule

- A common word that the newest line points at finds no place of another land, whether or not this land has one for it.
- Pointing is "that castle", "those old ruins", "what castle is that?", "is that a church?", "the bridge up ahead", "a
  church near here".
- Not so where the line has a name for the thing, where it says that the thing was spoken of ("that castle you told me
  of"), or in "I heard that soldiers hold it".
- B140's conditions hold: once the talk names a place of another land, that is meant; and where the land isn't known
  for certain, nothing changes.

My claim to the Engine said that a word which the talk already holds would be let through as well. It isn't: "What is
that castle?" is often followed by "Who lives in that castle?", and the second question would have brought the far one
back.

## Sights across a border

As the Engine asked, what can be seen from the next land counts as at hand by the places' own fields, with no exception
in the rule: Stormveil Castle from Stormhill, the Divine Tower from Limgrave, the Bridge of Sacrifice from the Weeping
Peninsula, Caelid from the Dragonbarrow. On the plateau "city" and "mountain" find the lines that speak of the
capital's walls and of Mount Gelmir. "Is there a smith nearby?" still finds the Hold's.

## Measured

66 everyday sights, asked in twelve lands of one who travels along. In one of the twelve the test state doesn't say for
certain where she is, and nothing changes there. The other eleven:

| Of 726 questions | Before | After |
|---|---:|---:|
| Only a place of another land comes | 160 | 4 |
| A place of the land at hand comes | 20 | 20 |

The four left are neighbours: two times Caelid from the Dragonbarrow, the Volcano Manor from Mount Gelmir, and the
Consecrated Snowfield's way from the snowfield itself.

**Harm**, with B157 and the border sights in it: of 20,622 test turns with ten sets of people in their places, 241
change, over 55 questions. I read the changes question by question. Nearly all are questions put to somebody in the
wrong place ("What are you looking for in this castle?", asked at the lake), and they lose Stormveil's lines. Roderika
gains the castle's lines at "What is this place?", after her shack's own; Kalé loses the Stormhill Shack at "this
shack".

**Time:** 5.0 ms a question before and after, over 369 test questions; 6.0 and 6.1 ms where every question points.

## Checked

B140's test case holds the rule, with nine ways of pointing, both conditions and the exceptions. Two of its older
checks asked for the opposite ("that castle" finds the far one in a third land) and now ask "Who holds the castle?".

## Not known yet

What people say when no place comes up at all. A made-up name would be worse than the wrong castle (K1124). V82 asks.
