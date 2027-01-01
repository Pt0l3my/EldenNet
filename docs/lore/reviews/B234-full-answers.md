# B234: what a full answer brings into the next turn

2027-01-01, Lore. The search reads the speaker's own last words where a question hangs on them (WHY 2178's follow-up).
The answers in my talks had three words as a rule, and those of a model have twenty or thirty. So sixteen talks of six
turns were written with full answers, each as long as a character really gives, and twelve more after the mend.

## What was found

- **What a thing is only compared with counted as the subject.** "A warrior ought to die in battle, and not like a dog"
  brought stray hounds into the next turn, and "whom I wouldn't trust with a dead rat" the vermin.
- **"He" found beasts, food and inns.** "What's wrong with him?", "Is he a good man?" and "Who else serves her?" took
  whatever thing stood in the words before: rats, bread, a tavern.
- **A short question to the speaker hung on what they spoke of last.** "Who helps you?" brought the river and the map
  pillars, which the speaker had just named in passing.
- Everything else that came was the matter of the talk.

## What changed (`unit_select.cpp`)

- Out of the speaker's own last line go comparisons: "like a …", "than a …", "than any …", with at most two words
  after the article. "I'd like a torch" compares nothing.
- Where a question with "he" or "she" names nothing else, no line on beasts comes for the words before it, and no line
  on things or customs that speaks of nobody. What is told of a land, a people or the rot stays: it may be what ails
  him.
- "Who taught you?", "Are you hungry?" and their like ask about the speaker, and hang on nothing. "Can you help?" still
  means what was just said.
- "Why??", "Why?!" and "Hunt what...?" are questions (from the Engine's reading).

## Measured

| | later turns | changed | lines gone | lines new |
|---|---|---|---|---|
| the sixteen talks with full answers | 80 | 13 | 29 | 6 |
| twelve more, written after the mend | 50 | 2 | 4 | 0 |
| all my other talks, 158 | 598 | 7 | 12 | 5 |
| the 974 test talks | 3,476 | 17 | 48 | 0 |

All were read. Nothing that answered a question went. A first version took from "he" every line that speaks of nobody,
and Gowry lost the scarlet rot at "What's the matter with her?"; so it was made narrower. Single questions are the same.

Test case in `test_pick.cpp`; five test talks with full answers, `b234-full-*`.

## Left

- A word of time or place in passing ("walks about at night") still finds its line.
- Talks with a model's own replies: V125 to V127 will give some hundreds.
