# B138: "Who is his mother?"

Lore, 2026-12-26. A change to the pick (`unit_select.cpp`), in the Engine's file with its leave (K1007.4). No text and
no list changes.

## What was wrong

B79 keeps a subject in the talk once the player goes on with "he" or "it". It doesn't help the second question to find
its own line. A search word such as "radahn's mother" or "broke the elden ring" pairs a name with a matter, and
counted only when both stood in one line. About 350 of the library's 2,668 search words are of that kind.

So "Who is Radahn's mother?" brought the line on the queen's children, and "Who is Radahn?" followed by "Who is his
mother?" did not. V67 shows what a missing line costs: 3 and 8 right answers of 80.

## The rule

The newest line is read once more, with the name it points at in the place of the pointing word: "who is radahn's
mother". Only a search word that reaches over the name into the rest of the line counts, as if the line had named it.
The bare name counts as it did, so nothing else about the person rises.

Whom it points at:

- "He" and "she" mean a person and "it" never does. "They" means a person or something named in the plural. The book's
  pages say which is which; a name without a page may be either.
- What the line itself names before it points comes first, then what the Tarnished's line before names.
- If that line named nobody, the same pointing word goes on about the one named before it. Another word ("Who is his
  mother?", then "Where is she?") means someone whom the speaker has named since.
- **Where two could be meant, nobody is.** The pick is then as it was.

## Measured

The pairs were written before any line was looked at. Each second question was put twice, once pointing and once with
the name in it, to twelve people. Counted: where the full question finds a line of its own, does the pointing one find
it too?

| | Before | After |
|---|---|---|
| 48 pairs, on which the rule was made | 47 of 89 | 89 of 89 |
| 40 fresh pairs on other subjects | 84 of 110 | 101 of 110 |

The nine still missing are one line on a Tarnished's first steps, at "Why did they come back?". It wouldn't answer
that question.

**Harm:** each of the 220 pointing questions of our test talks, asked after ten subjects, of two people. Of 4,400
turns 6 change. Four are "Did her husband keep a secret?" after two queens, and bring the lines on their husbands. Two
change only the order of their lines. Single lines get the same picks as before, 2,946 of 2,946.

**Time:** a single line costs what it did. A line that points at a name costs about 0.2 ms more, on about 3.

`test_pick.cpp` holds the rule in a case of its own. No golden changes.

## Someone's mother, and whom "she" means then

The Engine's second reading (K1011) found a case where the rule guessed after all. "Who is Radahn's mother?" names one
person, and he isn't the one whom "Where is she?" asks after. The first version took him.

Now a line that asks after somebody by what they are to another ("Radahn's mother", "the mother of Radahn", "his old
teacher") is read for whom it means:

- The word that fits the kin means that person, once the speaker has said who they are. "She" after "his mother" is
  the mother.
- The word that doesn't fit means the one whose kin was asked for. "He" after "Radahn's mother" is still Radahn. This
  goes a step beyond the Engine's proposal.
- "Lord", "teacher", "child" and the like fit both words, and mean the person whom the speaker has named.
- Has the speaker named nobody, or several, nothing is guessed. The same goes for "Who did Radahn fight?" once the
  answer names somebody: either could be meant.

Twenty-four short talks with invented names were written down with their right answers before the code, and stand in
`test_pick.cpp`. Four rows were mended after the first run: they, or the check, had been put wrongly, and the rule was
not changed for them. Fourteen talks on real people, also written beforehand, for six persons:

| | First version | Now |
|---|---|---|
| Finds what the full question finds | 32 of 49 | 49 of 49 |

The figures above stay as they are: 89 of 89, 101 of 110, and no change in the 2,200 two-line talks that were asked
again. V68's prompts are the same to the letter.

## What it doesn't do

"There" isn't read: "How do I get there?" finds what the place's own lines give, as before. Nor does the rule help
where the subject is only described ("those little men"), since that is no name.

The models haven't been asked yet. V68 does that.
