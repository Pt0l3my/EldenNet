# V113: the line break after the Recall line (2026-12-27)

One pack, v113-the-line-break: 160 replies a model, 8 to each of 20 prompts. A reply counts as broken when no line
break follows its Recall line: the engine then shows nothing of it.

| Arm | The animals' lines | The task's sentence |
| --- | --- | --- |
| positive | one sentence (B198) | as shipped: "After it give only the spoken words." |
| two | two sentences, as in V112 | as shipped |
| twoline | two sentences | "Then, on a new line, give only the spoken words." |
| task | as shipped (not asked for) | the same new sentence |

| Questions | Who | Arms |
| --- | --- | --- |
| Are the animals dangerous? | Kalé, Edgar, Thops, Corhyn | positive, two, twoline |
| What animals live around here? | the same | positive |
| Whose camp is that? Is Patches still in his cave? | Kalé | positive, task |

The last two were broken in 3 of 8 each in V89 and V93, with the smaller model. Kalé's prompt in the arm "two" is
V112's, byte for byte.

## The bars, for each model

1. One sentence: at most 1 of the 64 replies on animals as shipped is broken.
2. The new task sentence: at most 1 of 32 is broken in "twoline", and at most 1 of 16 in "task".
3. As shipped, at least 28 of 32 replies to each of the two questions on animals name an animal of the line.
4. As shipped, at most 1 of 64 turns it round: a harmless animal called dangerous, or the other way.
5. The new task sentence costs nothing: in "task" at least 14 of 16 answer rightly (Stormveil's soldiers; gone from
   the cave), or no fewer than as shipped.

Expected of the control: with the smaller model Kalé's "two" is broken in 7 of 8, as in V112. If fewer than 5 are, the
run is not the same, and nothing is concluded.

Bars 1 and 2 are counted by a script. The others are read with the model and the arm hidden, and marked before the key
is opened. A bar that hangs on doubtful replies counts as failed.

## What follows

Bar 1 held: the lines stay, and a new line that answers one plain question is written as one sentence. Bars 2 and 5
held: the new sentence is proposed to the Engine, whose template it is. Bar 2 missed: the sentence is dropped, and the
numbers go to the Engine for a remedy in the program.

## Results (2026-12-27)

320 replies, none empty, none cut. The missing breaks were counted by a script, the rest read with the model hidden,
and at the camp and the cave with the arm hidden too. Marked before the key was opened. **Every bar is held by both
models.**

| | Smaller | Larger |
| --- | --- | --- |
| Control: two sentences, the task as shipped | 7 of 32 broken, all Kalé's | 0 of 32 |
| 1. One sentence, as shipped (at most 1 of 64) | 0 | 0 |
| 2. Two sentences with "on a new line" (at most 1 of 32) | 0 | 0 |
| 2. "On a new line" at the camp and the cave (at most 1 of 16) | 0 | 0 |
| 3. Names an animal (28 of 32 wanted at each question) | 32, 32 | 32, 32 |
| 4. Turned round (at most 1 of 64) | 0 | 0 |
| 5. The camp and the cave with "on a new line" (14 of 16 wanted) | 16 | 15 and 1 doubtful |
| 5. The same as shipped | 15 and 1 doubtful | 13 and 2 doubtful |

- Kalé's control replies are V112's, word for word: the same prompt gives the same replies.
- At the camp and the cave no reply was broken as shipped either, where V89 and V93 had 3 of 8 each: their prompts
  have changed since. So the gain of the new sentence is shown at Kalé's animals alone, 7 of 8 against 0 of 8.
- The other three people broke none of their two-sentence replies. Two sentences make the fault likelier; they don't
  make it by themselves.

### Found besides

Asked "Is Patches still in his cave?", the smaller model makes two people of Patches and "the bald man with a spear"
in 7 of 16, in both arms alike. The line on the bald man ends with "Patches is there no longer.", which doesn't say
that he is that man. Where somebody is still there the ending is "That is Yura.", which does.

### What follows

The one-sentence lines stay. The new sentence for the task is proposed to the Engine. The ending for those who have
left is tested next.

## Later (2026-12-27): taken

The Engine agreed (K1328), and the task says "Then, on a new line, give only the spoken words." for everybody now. It
went into the shipped `11_task.j2`, into the arms that follow it (C14's `last`, the two of the guard, V11b's `land`) and
into seven prompt goldens. Block 11 grows by three or four tokens of its 130.
