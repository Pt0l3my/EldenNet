# B182: a name that nobody knows, and one who is there no longer (2026-12-27)

Built from V95's result, by the Engine's yes.

## The rule

Asked for a place, a person or a thing that nothing of our content holds, the speaker's block 7 says "You know nothing
of this yourself: the Gallows Mill." The sentence is the one that has stood there since V18 for the encyclopedia's
subjects; now a name that is in no record gets it too. No shared prompt has changed.

`name_asked` (speech/name_asked.cpp) finds the name in the Tarnished's newest line:

- after what asks for a name ("who is", "where is", "do you know", "tell me about" and others), or by a capital within a
  question. In small letters only after some of these, and never after "what is";
- when no word of it, or not the whole of it, stands in what the content holds: every text and record, the search words,
  and a list of everyday words, `everyday` in aliases.toml.

## What it leaves out

The Engine's five conditions, each with a test of its own:

| Condition | How |
| --- | --- |
| A name one or two letters off one that we hold | It is held against all the names, as single words and as a whole, with accents and capitals folded. |
| What the Tarnished has told | A name that stands in an earlier line of the talk or in a memory shown is left out. One that they only asked for, and that the speaker only denied, still counts as unknown. |
| Characters the player has written, and everybody within hearing | They are given with the line and left out. |
| Words of our world | They get the sentence as a made-up name does. V96 looks at the replies with it and without it. |
| When unsure | It is left out: a name made only of everyday words ("the Hollow Lantern", "the Capital City"), an everyday ending in small letters, a line in another language, "my" anything. |

## Measured

| Lines | Number | Taken for unknown |
| --- | --- | --- |
| Questions and talk that we hold | 2,277 | 6, all of them names that we made up; 2 more made-up ones are left out |
| The same in small letters, and in capitals | 2 × 2,277 | 1 each, a made-up name |
| The 195 names with one or two letters wrong | 1,560 | 14, each with two letters wrong ("Geuryll") |
| The encyclopedia's 372 titles, as they are, misspelled or turned round | 2,232 | none |
| The same titles written as one word | 744 | 223 ("RadahnandMalenia") |
| Things described with capitals ("the Magic School") | 64 | none |
| 63 invented names, each in 9 questions | 567 | 348 |

- Of the 63 invented names, 43 are found with their capitals in at least one of 6 questions and 30 in small letters in
  at least one of 3. The others are made of everyday words, or lie within two letters of a name of ours ("Mirabel").
- It takes 0.01 ms for a line of ordinary talk and up to 1.3 ms for the longest names.

## One who is there no longer

A version of a line may hold `left = true`, beside a `named`. Once the Tarnished has said the name, such a line ends
with "Yura is there no longer." where the others end with "That is Yura." 16 versions have it, all in `as_found`. The
loader refuses it where no `named` stands.

## Gowry's neighbour

"The Shack of the Rotting is a hut where nobody lives, far to the west of Sellia, just past the border with Limgrave and
south of the main road. Rotting dead shuffle about it, and one keeps to a corner inside." It says what V94's wording
said, in another order.

## Later (2026-12-27, B183)

Held against the game's own lists, the rule as it stands above would have denied 1,074 of 3,553 real names, since our
library doesn't hold them. The `everyday` list has the words of those names now, and a title after a comma belongs to
the one named before it. The measures above came out the same with both.

## Later (2026-12-27, V114)

The ending for one who has left is "That was Yura, who is there no longer." now. With "Yura is there no longer." the
smaller model took the one asked for and the one described for two people in 5 of 56 replies, 4 of them at one question.
