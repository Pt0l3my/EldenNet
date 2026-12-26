# B155: a place's name is read whole (2026-12-26)

Pack V78 asked for caves, mines and tombs by their names. The smaller model (A) answered some of them with the wrong
line, because a name counted for every shorter search word inside it as well:

- "the Old Altus Tunnel" also found the Altus Tunnel, which lies elsewhere;
- "the Unsightly Catacombs" also found the general lines on catacombs. They stand as known, while the place itself is
  only heard of, and A told those instead.

## The rule

Where the Tarnished's newest line names a cave, a tunnel, a tomb, a gaol or a ruin whole, the words inside that name
count for nothing else, and neither do phrases that run into it ("the road" in "the Road's End Catacombs"). The other
parts of that place's entry don't come along, and the name describes nothing either in the search by description
(B142).

Which kinds of place these are stands in `aliases.toml` as `whole`. Without that list the search is as it was. It is
also as it was where:

- the speaker can't tell of the place: what is told of its kind is then still the best answer;
- the line speaks of such places at large as well ("Are there many tombs like the Unsightly Catacombs?"), which the
  Engine asked for (K1110);
- several lines answer to the same phrase ("the old ruins" are all the ruins of the lake).

## What it changes

| Questions | Turns | Changed | |
|---|---|---|---|
| Every named cave and tomb of B154, 2 questions each, 2 people | 216 | 152 | the place's own line alone in each; in the other 64 the speaker can't tell of the place |
| All test questions, 8 people at 4 states | 22,256 | 9 | 2 questions: the Waypoint Ruins and the Witchbane Ruins |

In the 9 turns the place's own line stays first. The general lines on cellars, on bats and on the church in Limgrave
give way to neighbours of the place.

The prompt of a turn that names such a place is shorter: in V79's 16 questions by 312 to 1,126 characters.

The search takes about 5.1 ms a question before and after, over 369 of the 1,473 questions, in five rounds on one core
of this machine. The middle values differ by 3%, the least values by nothing.

## What it doesn't do

Asked "What do they dig for in the Sellia Crystal Tunnel?", nobody is given the general line on miners any more, and
the tunnel's own line doesn't say. The person then has only what that line tells.

Castles, manors, forts and churches are not on the list. Their names and the words for them are said in turn in one
talk ("the castle", "Stormveil Castle"), and a trial with every kind of place moved 352 turns, not all for the better.

Pack V79 asks whether the replies are better for it.
