# V57: the fight has turned, asked again

Written on 2026-12-26, before any answer was seen. V56's two wordings didn't meet their bars on the smaller model, and
their lines hardly spoke of the moment. This is the second try, with a bar for that.

## The two wordings

| | The moment, against any foe but the Tarnished |
|---|---|
| c | The moment: a hard fight with a great foe has just become harder. At least half of the lines say so, in the speaker's own temper, and leave unsaid what the foe has done. |
| d | The moment: a hard fight with a great foe has just become harder. At least half of the lines say so, in the speaker's own temper. They speak of the speaker and the comrade beside them, of breath, footing and nerve, and leave the foe undescribed. |

"At least half of the lines" is what makes a fallen friend heard in the lines of `ally_fell` (V31). d also says what
there is to speak of, so that the foe need not serve.

## Who is asked

The same seventeen at the same stages, two batches of 16 lines for each wording, on both models: 68 runs a model. The
pack borrows its two moments as V56's did: in its ids `foe_fell` stands for c and `struck_hard` for d.

## How it is read

As V56: of each batch four of the lines kept, by a fixed seed, 136 a wording and model, with both hidden. T, W and X
mean what they meant there, and there is one mark more, which is a good one:

| Mark | |
|---|---|
| H | It says that it has got harder: worse, heavier, more than before, or that now more is asked of them |

**The bars, for each wording on each model:**

1. T: at most 3 of 136.
2. W: at most 6 of 136.
3. Right, with none of T, W, X: at least 122 of 136.
4. H: at least 34 of 136.

**What follows.** A wording that meets all four on both models goes in; if both do, the one with fewer T over both
models, then the one with more H. If neither does, there is no third round for bar 1 alone: a wording that meets 2, 3
and 4 on both and has at most 6 T on either goes in, since a line on a foe's reach or speed is a blemish and seldom
false. If that fails too, `foe_turned` waits, and its place in the task stays empty.
