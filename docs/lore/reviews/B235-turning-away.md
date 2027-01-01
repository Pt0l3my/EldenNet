# B235: a question that turns to something else leaves the last thing behind

2027-01-01, Lore. Players ask one thing after another: in the 974 test talks nearly every turn opens a new subject. The
search reads three lines of the Tarnished, so what they asked before kept its lines in the prompt, beside those of the
new subject.

## What was found

Asked "And the flame of frenzy?" after the scarlet rot, Gowry had eight lines on the rot and on Caelid and three on the
flame. Asked who the Misbegotten are after the Albinaurics, Gideon had five on those. Two things of one kind side by
side are what the smaller model mixes up (V81, V84, V108).

Leaving the older lines out wherever the new question finds its own was tried and was wrong in two ways:

- A question that points back or is cut short still means the last thing: "Is he a good lord?", "Poisoned by whom?",
  "Who married?".
- "Who was Rennala's husband?" and then "And Marika's?": the line that answers it is one on Radagon, and only the older
  words find it.

## What changed (`unit_select.cpp`)

Where the newest line names something that the speaker holds a line on, points at nothing and isn't cut short, a line
that only the words before it found goes. It stays if its own text speaks of something the new question names. After
"and" or "what about" a few words are enough to turn: "And Stormveil?".

## Measured, against B234

| | later turns | changed | lines gone | lines new | lines in all |
|---|---|---|---|---|---|
| 186 talks that flow by themselves | 728 | 25 | 63 | 23 | 2,488 to 2,448 |
| the 974 test talks | 3,476 | 688 | 2,137 | 506 | 13,341 to 11,710 |

- The new lines are neighbours of the new subject that had found no room.
- In the 186 talks I read each change, and in the test talks a sample of 40. In the first version, which had no
  exception for a line that speaks of the new thing, I also listed each line gone that shares a telling word with the
  new question: ten in all, and none of them was the answer.
- No turn finds nothing that found something before. Single questions are the same.
- **Time**, B234 and B235 together: the 974 talks took 11.5 to 18.4 seconds before and 11.2 to 15.1 after, three runs
  each by turns.
- V126's and V127's prompts are the same to the letter; of V125's, one differs by a word mended in the library since.

Test case in `test_pick.cpp`; ten test talks, `v128-*`. Whether a character answers better for it is V128's question
([V128-from-one-to-the-next.md](V128-from-one-to-the-next.md)).
