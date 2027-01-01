# B232: a bare "Why?"

2027-01-01, Lore. The search of the library was last tried on whole talks in B79, on ten of them. Since then every check
has put single questions to it. So 72 talks of five to seven turns were written, two batches of 24 to look at and a
third before the mend was tried, and put through the search turn by turn, all but the first with the characters'
answers.

## What was wrong

Of 353 turns after a talk's first, 124 found nothing at all, most of them for five reasons.

1. **A bare question lost the subject.** "Why?", "Against whom?", "Since when?" and "For how long?" hold no word that
   points back, such as "it" or "he", and after a turn or two nothing said what they were about.
2. **What somebody had told of themselves went at once.** Their own notes show for a line that says "you". Asked "Who
   put that chain on you?", Hewg had four of them, and for the "Why?" after it none.
3. **A land just named was forgotten for the words of the one at hand.** After "What do you know of Caelid?", "Who
   rules it?" brought the general line on the Elden Lord and not who rules Caelid. After a word on Stormveil, "Is the
   gate guarded?" brought Limgrave's roads.
4. **"He" kept everything.** After a word on prices, "Who is he?" still brought the runes.
5. **"Es" was cut off any word.** "Runs" counted as "runes", so "Who runs it?" was told of money. The same rule made
   "wares" a form of "war", "notes" of "not" and "rides" of "rid": of the content's and the questions' words it joined
   56 pairs that only it joined, and none of them belongs together but "hid" and "hides".

## What changed

- **The search** (`unit_select.cpp`): a question of small words alone, or with a word of the speaker's own last line
  in it ("I tear." "Tear what?"), keeps the lines of the turn before, as "it" has done since B79. Where a line has
  several sentences, its last question is read. "And you?" and "Who is he?" are no such questions: "you" and the words
  that point at somebody never count as the speaker's own.
- A question that asks on keeps the speaker's own notes of the turn before as well, as long as it names nothing. What
  is no question keeps none.
- "He" and "she" keep only lines that speak of somebody, by a word for a person or by a person's name.
- A land that the talk has named counts as at hand: its places answer to "the gate", "who rules" and the like.
- Manners of speaking are taken out of the speaker's own last line too: Rya's "a thing of mine" had found a mine.
- **The plural** (`word_forms.cpp`): "es" is cut only after h, o, s, x and z.
- **Words:** "Who gave the order?" no longer finds the Golden Order; "another way in" in Liurnia finds the academy's
  gates and not Stormveil's; "who's in charge" holds for "there" as for "here"; "since the war", "the battle", "the
  younger", "headmaster", "go after" and "who next" find their lines; "hunting" alone no longer finds the boars.
- **Shabriri** knows the ruined town he stands by, and the fire on the peak. He had no line on either. Tied to all the
  land's lines, he lost those on the flame of frenzy when asked only for his name, so he has these two alone.
- At the headland "these creatures" are the castle's servants.

## Measured

| | talks | later turns | found nothing before | now |
|---|---|---|---|---|
| two batches to look at | 48 | 243 | 85 | 32 |
| a batch written before the mend was tried | 24 | 110 | 39 | 14 |
| a last one, written when the mend was done | 12 | 49 | 17 | 6 |

- **Harm:** over the four usual sets of single questions, 151 turns in 24 questions of 21,740 changed, 30 in 6 of 7,588,
  64 in 11 of 20,429 and 66 in 9 of 5,862. All of them were read: most are the boars that no longer come at "hunt". In
  the test talks 79 of 3,476 later turns changed.
- **Time:** the 974 test talks took 27.8 to 33.6 seconds before and 28.1 to 31.2 after, three runs each by turns.
- **Found while writing V127:** "Between whom?" counted as naming something, and "Were you an orphan?" found none of a
  character's own notes. Both are mended, with a few words of their kind.

## Mended after Engine Support's reading

Engine Support read the code and found what these talks could not show. A word counted as small where the speaker's last
line held it, and nearly every line says "you": after "He was here with you." both "How are you?" and "Who is he?" were
bare questions and kept everything from the turn before. The answers in my batches had three words as a rule, and 19
of 283 a "you", so the fault stayed hidden.

- "You" and its forms, and the words that point, no longer count that way.
- The figures in the table above stand as they were, counted again on the mended code.
- **Counted once more with full answers,** each speaker giving the text of their best line and a closing "That is all I
  can tell you of it, and of him.": the mend changes 24 of 3,476 later turns, 74 lines gone and 10 new. Kalé's whole
  stock no longer comes at "How long have you been here?". In the test talks as written it changes one turn.
- V127's prompts are the same to the letter with the mended code.

## Looked at and left

- "Stolen?" or "Friendly?", one word of its own: it may open a new subject as well.
- A subject that began four turns back and was not spoken of since.
- Jerren's own note answers for the festival. Gideon gives his list of whom to seek only once a Great Rune is won, as in
  the game.

Test case in `test_pick.cpp`; eight test talks, `b232-asks-on-*`.

Whether a model answers better for it is V127's question ([V127-short-questions.md](V127-short-questions.md)).
