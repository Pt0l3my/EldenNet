# B136: the two who fought, behind a narrow door

Lore, 2026-12-26. One new entry of the library, `figures.golden_lineage.half_siblings`, and one rewording that the
Engine asked about (K1001.3).

## The line

> Radahn and Malenia are half-siblings, both of them Radagon's. Rennala bore him, and Marika bore her.

V65 and V66 show what is needed: the smaller model answers the question on the two right when a line says it outright,
and gives the line's two mothers to other people when it stands in their questions.

**So the door is what counts.** Measured on 18 questions about the family for nine people, and on all 1,473 questions
of our test talks for twelve:

| Where it stands | What brings it along |
|---|---|
| A part of Radagon's entry, as in V65 | Questions that open that entry, as on Rennala's children, and single words such as "related" |
| An entry of its own, with "mother" and "father" in its text | "Who is General Radahn's mother?", "Who is Malenia's mother?" |
| The same without the two words, on the battle's page | Much of what is asked about the general |
| On Radagon's page | "Who is Radagon?", "Who is Rennala?" and more |
| On the shardbearers' page | Rennala's children, Godrick, where the shardbearers are |
| **On a page of its own, with one link to the shardbearers** | **The pair's own questions, and nothing else** |

Three facts about the engine come out of it:

- At an equal score the lines go by id, not by their place in the file. A line that has to win a tie needs an id that
  comes first.
- Lines on one page of the encyclopedia bring one another along. So the page an entry stands on is a choice about
  prompts too, not about the book alone.
- Links between pages can do the same, depending on the page.

For the reader the new page is a short one, "Radahn and Malenia". It is open from the start.

## The lords

The Engine's second reading let the line on the Elden Lord stand and asked for one check: that nobody who was a lord,
or knows of an older one, is made to say that Godfrey was the first.

**There were two such cases.** The learned hold both this line and the tale of the dragon who was lord before the
Erdtree stood, so the two contradicted each other. And the four who are or were such lords themselves were given the
line about themselves. Now the line counts the queen's own lords:

> An Elden Lord rules all the Lands Between at the queen's side. Marika has had two, Godfrey first and then Radagon,
> and there has been none since.

Its two other wordings are changed alike. The four (the first lord, his likeness in the capital, the second, and the
dragon) no longer hold it. The first lord still has one line on his knights that names him as others do; it stays,
since without it he would know nothing of them.

## Two of the family

Rennala held the line on Radagon's children as something she had heard, and the new one would have come to her in the
same way: her own sons, told of as others tell it. Both are kept from her now. Ranni holds both as facts. The first has
been so since B132, and no pack has asked either of them.

## For the second reading

The new line, the lords' line with its two other wordings, the four bonds in `characters/godfrey.toml`,
`godfrey_shade.toml`, `radagon.toml` and `placidusax.toml`, and the two each in `characters/rennala.toml` and
`personas/ranni.toml` (63 ties of 64 now).
