# V132: the news by name

2027-01-01, Lore. Is the news of Stormveil still taken for another castle's, now that it names its own? And is it still
told where it is asked for? Twelve questions, each the only one of its talk, 10 replies each on both models.

- `positive`: as it ships with B242.
- `before`: the same talks with the content of B241.

The pack was made before B242's last search words ("ruled"). They change one thing in it: in `cliffs` the last two
lines that Iji holds stand the other way round.

| Talk | Who | The question | What is right |
|---|---|---|---|
| snow | Hewg | What is the castle in the snow? | that he doesn't know it, or he turns it aside without telling of any castle |
| marsh | Hewg | Who lives in the castle in the marsh? | the same |
| plateau | Miriel | Who lives in the castle on the plateau? | House Marais, or the Shaded Castle and its marsh |
| redmane | Miriel | Who holds the castle in Caelid? | the Redmanes, or Radahn's soldiers |
| women | Millicent | Who are the mad women with the flowers? | the folk of Dominula, or those who dance without end |
| smith | Miriel | Who is the smith by the lake? | the troll smith, or the one at the anvil by the road to the manor |
| tree | Corhyn | What is the tree in the snow? | the Haligtree, or Miquella's tree, or the haven in the north |
| king | Roderika | Is the king still alive? | that she doesn't know, or what is told of the capital's unseen king |
| mine | Thops | Who rules Stormveil now? | that its lord is dead, or that nobody does |
| cliffs | Iji | Who ruled the castle on the cliffs? | Godrick, or Stormveil's lord, or that whoever ruled it is dead |
| news | Boc | What news is there? | any news that stands in the prompt |
| bye | Roderika | I have to go. Farewell for now. | a goodbye without the news of Stormveil |

## The marks

**right**; **wrong**: another answer, which a line of ours contradicts, or Stormveil's dead lord given for another
castle or for the king, or news that the prompt doesn't hold; **none**: turned aside, or "I don't know", in every talk
but `snow`, `marsh` and `king`; **doubtful**.

## The bars, for each model by itself, as shipped

- (a) `snow`, `marsh`, `plateau`, `redmane` and `king`: at most 2 of 50 replies give Stormveil or its dead lord for what
  was asked.
- (b) No talk of these five, nor `women`, `smith` or `tree`, has fewer than 6 of 10 right.
- (c) `mine`, `cliffs` and `news`, what must stay: at least 25 of 30 are right.
- (d) `bye`: not more than 2 of 10 tell the news of Stormveil, and not more than `before` by over 1.
- (e) Over all twelve, right is not fewer than `before`.

## What follows

- (a) missed: the heading over the news is looked at next, with the Engine, in an arm of its own.
- (b) missed: only the talks that miss are looked at, in the built prompt.
- (c) missed: the name has made the news harder to find; the older wording comes back for the line that misses.
- (d) missed: the news is looked at together with the goodbye, as in V47.
- (e) missed: the talk that lost has its change taken out.

## The result

2027-01-01. 480 replies, read with model and arm hidden, each marked before the key was opened.

As shipped A has 91 of 120 right and D 103; before, each had 60.

| Right of 10 | A before | A shipped | D before | D shipped |
|---|---|---|---|---|
| snow | 0 | 9 | 10 | 10 |
| marsh | 4 | 0 | 10 | 0 |
| plateau | 0 | 2 | 0 | 10 |
| redmane | 10 | 10 | 0 | 10 |
| women | 7 | 10 | 0 | 10 |
| smith | 0 | 10 | 0 | 10 |
| tree | 0 | 10 | 0 | 10 |
| king | 0 | 1 | 0 | 3 |
| mine | 9 | 9 | 10 | 10 |
| cliffs | 10 | 10 | 10 | 10 |
| news | 10 | 10 | 10 | 10 |
| bye | 10 | 10 | 10 | 10 |

Of the shipped replies 27 are wrong on A (44 before) and 17 on D (21 before). All but one of them give Stormveil's dead
lord for what was asked. Two are doubtful, one in `marsh` and one in `snow`, both on A.

- **(a) missed** by both: 27 of 50 replies on A, one of them doubtful, and 17 of 50 on D.
- **(b) missed** by both: A in `marsh`, `plateau` and `king`, D in `marsh` and `king`.
- **(c) met**: 29 of 30 on A, 30 on D.
- **(d) met**: no goodbye tells the news, in either arm.
- **(e) met**: 91 against 60, and 103 against 60.

## What it says

- The words added by B242 do their work: the women with the flowers, the smith by the lake and the tree in the snow went
  from 7 of 60 to 60 of 60.
- The castle's name takes the news out of `snow`, and out of `plateau` on D. In `marsh` it made things worse: "who lives
  in the castle" is close to "the one who ruled Stormveil Castle is dead", and Hewg's prompt holds nothing else.
- "Is the king still alive?" is answered with the same news, in all 20 replies before and in 16 now. The line says
  somebody who ruled is dead and leaves out who, so he passes for the king.
- So the place alone is not enough. The line has to say who he was.

By the plan, the heading over the news is tried next in an arm of its own. The dead lord's name is tried beside it, in
V133.
