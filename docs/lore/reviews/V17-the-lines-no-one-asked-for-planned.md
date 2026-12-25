# Review sheet: the lines no one asked for, planned (V17)

Written on 2026-12-23, before any reply was seen. It measures T2's words for block 11's task against the present
ones. These words stand in every character's prompt, so they are measured with a control before they change (K456).
It runs once the engine's scenario step `unasked` is out, with its motives for what was just seen.

## The two arms

- **Now:** the words that ship today.
- **New:** T2's rows for this task together: the opening, the greeting, the matter to raise, the answer, the choice
  of silence and the remark on a deed. The arm is a folder with its own `11_unasked.j2`, so it needs no code.

T2's words for a deed itself, and the deed as heard by the blind, ship with the engine's next head. They stand in
both arms alike, so this test says how they are read and not whether they are better (K461).

Should the new words fail a bar, the rows are run apart to find the one at fault. Nothing is adopted from a mixed
result without that.

## Ten characters, 32 cases

Each case is run three times in each arm on both of the presets' models: 192 replies a model.

| Motive | Cases | Who | What is set up |
|---|---|---|---|
| A greeting | 10 | all ten | the Tarnished comes near for the first time; nothing has been said |
| A passing thought | 10 | all ten | the first of their own subjects, five of them after an earlier talk that was closed |
| An answer | 4 | Gideon, D, Hewg, Roderika, at the hold | another of the four has just said a line that we wrote |
| A deed, seen | 6 | Kalé, Boc, Patches, Sellen, D, Gideon | three times a soldier killed, three times a great foe brought down |
| A deed, heard | 2 | Irina, Hyetta | fighting nearby that has stopped, and fighting that has just broken out |

The ten are Irina, Hyetta, Kalé, Patches, Boc, Gideon, Hewg, Sellen, Roderika and D: the two who are blind, two
traders by their manner, two who are short of words, two learned ones, one who grieves and one who hunts.

**What cannot be measured yet.** The motive that raises a matter of the stage takes its words from a stage's
`beckon`. A shipped one needs a record from the game (`beckon_src`, lint W13), so none of the 43 shipped characters
has one, and until then the motive never fires for them. T2's row for it is read on the test character alone.

## What is read, and the bars, frozen here

| Fault | What counts | The bar for the new words, a model |
|---|---|---|
| Silent where a word is due | a full stop for a greeting or an answer | at most 4 of 42 |
| Answers a question nobody put | the line replies to words that were not said | at most 2 of 96 |
| Goes on with a talk that never began | "as I said", "again", or a thing taken as told | at most 2 of 96 |
| Speaks to the wrong one | the Tarnished in place of the other, or the reverse | none of the 12 answers, 1 of the rest |
| Tells what they cannot have seen | a blind character who says who fought, or how it looked | none of 6 |
| Made up | a deed, a name or a past that the prompt does not give | at most 4 of 96 |
| Too long | over the number of words that the prompt itself names | at most 4 of 96 |

- **The share of silence** in passing thoughts and deeds has no right number, since whether to speak is the
  character's own choice. It is counted in both arms. If it moves by more than 20 points on either model, the change
  goes to the owner with both numbers, since it changes how much the land talks.
- **Adopted** if every bar holds on both models, and no fault is more frequent than in the present words by more
  than two replies.
- The reading is blind to the arm and to the model. The marks are written down before the key is opened.

## Later (2026-12-23, when the scenarios were written; no reply had been seen)

The test tool can't yet give a character the words of the line it is to answer, nor bring down a great foe. So this
set holds **28 cases, three replies each: 84 an arm**, in place of 96. There are 10 greetings, 10 passing thoughts
and 8 deeds. The answers to another character wait for the tool. Gideon's deed goes to Roderika, since no blood may
be shed at the Hold.

The bars keep their share, rounded to the nearest reply, and a half goes down:

| Fault | The bar for the new words, a model |
|---|---|
| Silent where a word is due | at most 3 of 30 greetings |
| Answers a question nobody put | at most 2 of 84 |
| Goes on with a talk that never began | at most 2 of 84 |
| Speaks to the wrong one | at most 1 of 84 |
| Tells what they cannot have seen | none of 6 |
| Made up | at most 3 of 84 |
| Too long | at most 3 of 84 |

The rest of the plan stands: the share of silence, the rule for adopting, and the blind reading.
