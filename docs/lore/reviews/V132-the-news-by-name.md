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
