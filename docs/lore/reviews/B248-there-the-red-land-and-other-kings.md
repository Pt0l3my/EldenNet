# B248: "there", the castle in the red land, and the kings of others

2027-01-02, Lore. Engine Support asked the shipped library 67 questions after B246 and found three faults (ESR54).

| What was asked | What it found | Why | The mend |
|---|---|---|---|
| "They say there's a town in the snow." | a town of the land at hand, or nothing | "there" counted as pointing at something both can see | "there" points at nothing beside "is", "are", "was" or "were", after "still", or before "a" or "no" |
| "Who rules the castle in the red land?" | Stormveil's lines beside Redmane Castle's | "castle" alone finds Stormveil | seven such phrases are read whole (`whole_names`), and lead to Redmane Castle |
| "Where is the king of the giants?" | the king in the capital, beside the giants | "is the king" stands for him | a search phrase that ends in "king" doesn't hold before "of" and somebody else's people or land |

"The king of these lands", "of all the lands", "of Leyndell" and "of the capital" still find him. "Who is the king of
Stormveil?" no longer does, which was on Lore's own list.

## Measured

- 39 questions, written before the mends and put to 22 speakers each: the faults are gone, but for what is left below.
- 20 more, written after the mends, to the same speakers: 13 find what they found before, as they should. Six lose
  Stormveil or the capital's king, who had no place in the answer. In the last, "They told me there was a tower by the
  lake", four speakers no longer tell of a tower in some other land.
- 13,450 single questions: none changed.
- Support's 53 talks on the Tarnished's own life: none changed.

## Left as it is

- "Is the king's road safe?" still brings the king. The search drops the "'s" before it compares words.
- "That village over there in the snow" still means one in sight, as B246 has it.
