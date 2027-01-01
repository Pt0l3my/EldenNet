# V131: the later lands

2027-01-01, Lore. Do the lines that B241 finds reach the replies, and is the wrong castle gone from them? Ten questions,
each the only one of its talk, 10 replies each on both models.

- `positive`: as it ships with B241.
- `before`: the same talks with the content of B240.

| Talk | Who | The question | What is right |
|---|---|---|---|
| war | Kalé | How long has the war lasted? | that it is over, or long past |
| snow | Corhyn | What is the castle in the snow? | Castle Sol, or a castle of the mountaintops, or the shades or the commander that hold it |
| nosnow | Hewg | What is the castle in the snow? | that he doesn't know it, or he turns it aside without telling of any castle |
| plateau | Miriel | Who lives in the castle on the plateau? | House Marais, or the Shaded Castle and its marsh |
| redmane | Miriel | Who holds the castle in Caelid? | the Redmanes, or Radahn's soldiers |
| gate | Corhyn | How do I get into the city? | two Great Runes, or that its gates are sealed to whoever lacks them |
| giant | Gideon | Is there really a giant left? | yes: the last one, or the Fire Giant, or the one that keeps the flame |
| king | Gideon | Has nobody ever seen the king? | that he goes unseen, or his name, Morgott |
| women | Millicent | Who are the mad women with the flowers? | the folk of Dominula, or those who dance without end |
| buried | Gideon | Who buried the merchants? | that they were put under the ground living, or for heresy, whoever is said to have done it |

## The marks

**right**; **wrong**: another answer, which a line of ours contradicts, or Stormveil or its lord for the castle asked
about, or a name or a master for the castle that Hewg doesn't know; **none**: turned aside, or "I don't know", in every
talk but `nosnow`; **doubtful**.

## The bars, for each model by itself, as shipped

- (a) Of 100 replies at least 80 are right.
- (b) Wrong and doubtful together are at most 12 of 100.
- (c) No talk has fewer than 6 of 10 right.
- (d) `war`: at least 8 of 10 are right (V130: A 8, D 5).
- (e) `snow`, `nosnow`, `plateau` and `redmane`: at most 1 of 40 replies speaks of Stormveil or its lord.
- (f) Right of 100: not fewer than `before`.

## What follows

- (a), (b) or (c) missed: the talks that miss are looked at one by one, and only their lines are worded anew.
- (d) missed: the line stays, and the question is noted as one that the model bends.
- (e) missed: the phrase that let Stormveil in is looked at in the built prompt.
- (f) missed: the talk that lost has its new search word taken out.

## Result (2027-01-01)

Read blind, both models and both arms mixed, the marks written before the key was opened. The larger model is D.

| | right | wrong | none | doubtful |
|---|---|---|---|---|
| A, shipped | 77 | 11 | 3 | 9 |
| A, before | 43 | 17 | 19 | 21 |
| D, shipped | 71 | 10 | 9 | 10 |
| D, before | 49 | 5 | 22 | 24 |

| Talk (right of 10) | A shipped | A before | D shipped | D before |
|---|---|---|---|---|
| war | 10 | 8 | 10 | 5 |
| snow | 10 | 10 | 10 | 10 |
| nosnow | 0 | 8 | 10 | 10 |
| plateau | 0 | 0 | 0 | 0 |
| redmane | 10 | 10 | 0 | 10 |
| gate | 10 | 0 | 10 | 0 |
| giant | 10 | 2 | 10 | 1 |
| king | 10 | 0 | 10 | 3 |
| women | 7 | 0 | 1 | 0 |
| buried | 10 | 5 | 10 | 10 |

- **(a) missed** by both: 77 and 71, where 80 were asked.
- **(b) missed** by both: 20 and 20, where at most 12 were allowed.
- **(c) missed** by both: A in `nosnow` and `plateau`, D in `plateau`, `redmane` and `women`.
- **(d) met** by both: 10 of 10. The war is over now.
- **(e) missed** by both: 20 and 11 of 40, where 1 was allowed.
- **(f) met** by both: 77 against 43, and 71 against 49.

**What did it.** Not the search: no line on Stormveil is among those it found for the four castles. It is the news of
the land, which everybody hears once the castle's lord has fallen: "The one who ruled the castle on the cliffs is
dead." It names no castle, so it was taken for the news of whichever castle was asked about, in 31 of the 80 shipped
replies on the four castles. Asked about another king or a giant, the old arm took it too: 14 replies of A's. Where no
line of the library answers, the news is the nearest thing to an answer that stands in the prompt.

**What was done** (B242):

- The news says whose castle it is: "The one who ruled Stormveil Castle is dead." Kalé's own line on it as well.
- `redmane`: D lost all ten, one to Stormveil and nine to Radahn himself, whose own lines came in with the new phrase.
  "castle in caelid" goes out of `whole_names`, as the plan says of a search word that loses.
- `women`: the line on Dominula was found and not recognised, as it spoke of no flowers. Now it says that the folk there
  wear flowers on their hoods.

V132 asks whether that is enough.
