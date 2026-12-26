# B162: whose soldiers are those? (2026-12-26)

Somebody who points at soldiers and asks whose they are should hear of the ones that stand there. In the Weeping
Peninsula and in Stormveil Castle people told of soldiers in general instead. "Whose soldiers are these?" missed them
in Liurnia and Caelid too, since the search words were "these soldiers" and "those soldiers".

## What changes

One new line, a part of `weeping_peninsula.landmarks`, spoiler 0:

> The soldiers at the long bridge to the Weeping Peninsula, and at the Tower of Return, are Godrick's, like those at the
> Stormgate.

The source is the wiki's pages on the bridge, the tower and Godrick's soldiers. Castle Morne's own men are left out of
it.

Search words: Stormveil Castle's own line gets "the soldiers", "these soldiers", "those soldiers", "whose soldiers",
"the guards" and "garrison". The lines on the soldiers of Liurnia, Caelid, Mount Gelmir and the Haligtree get "whose
soldiers". All of them count only while the two stand in that land.

## Checked

- Edgar and Irina find the new line by all of these: who those soldiers are, whose they are, what they do here, who
  holds the bridge. Gostoc finds the castle's.
- 1,494 questions, 20,916 turns in ten lands: 20 turns changed, in 15 questions. Fourteen of them ask about soldiers, a
  tower or the bridge. The other is one of Kalé's, where one line of several was exchanged. In the castle 12 of 5,976
  turns changed, in 3 questions, all on soldiers.
- A first try had "holds the bridge" as a topic. That took their own bridges from Liurnia and Caelid, so it is a word
  of the land now.
- Two scenes hold it: `b162-soldiers-edgar` and `b162-soldiers-gostoc`.

## Left as it is

- "Whose knights are those?" and "Whose camp is that?" still find the general lines in most lands.
- In the capital nobody has a line on its soldiers: hardly anybody who can speak stands there.
- Gurranq in Dragonbarrow hears of Caelid's soldiers, whose land is next to his.
