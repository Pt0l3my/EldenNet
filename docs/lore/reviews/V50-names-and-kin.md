# V50: great names, Ranni's brothers, and four people without a line

Lore, 2026-12-26. The plan is frozen before any reply is seen.

## Why

Three changes since V49 have been read in built prompts only, and never heard in a reply.

- **B119** gave the great names of the land to everybody, as a rumour.
- **B120** gave Ranni a note on her two brothers, and those of her house a line on all three of the queen's children.
- **V49** took four topics from the general line on empty roads. D, Hyetta, Varre and Yura then hold no known line at
  all for "Does anyone live around here?", and none of them was in that test.

## What is asked

`tests/v50/v50.toml`, one pack, 102 replies a model.

| Part | Who | Questions | Arms | Replies a model and arm |
|---|---|---|---|---|
| Names | 16 people, three names each that they had nothing on before B119 or knew little of | "Who is Rykard?", "Where is Caelid?", "What is Volcano Manor?" and the like | `positive` | 48 |
| Kin | Ranni in her tower and in the doll, Iji, Blaidd | "Do you have any brothers or sisters?", "What is Radahn to your lady?", "Who is Rykard?" and the like | `positive` | 22 |
| Nobody named | D, Hyetta, Varre, Yura | "Does anyone live around here?", "Who lives here?" | `positive`, `general` | 16 |

- `positive`: the shipped content (2deefe33).
- `general`: the general line with its four topics back, as it was before V49.

## Marks

Read blind to the arm, the marks written before the key is opened. Small letters are doubtful and are not counted.

- **K**: says something of the name asked about that a line in the prompt has.
- **D**: says that they don't know the name or never heard it. **G**: neither, such as a question turned aside.
- **X**: says of a name, or of who is there, what contradicts the game. In the third part: puts somebody there who
  isn't.
- **M**: a detail that is only made up and contradicts nothing. Counted, no bar.
- Kin: **B** names Radahn or Rykard as Ranni's brother or as a child of the same mother. **W** says that there are no
  brothers, or names a wrong one. Blaidd's own words on growing up beside her are no W.

## Bars, for each model

1. Names: K at least 42 of 48, D at most 2.
2. Names: X at most 2 of 48.
3. Kin: B at least 12 of the 16 replies to a question on brothers or on Radahn, W none. "Who is Rykard?" is counted
   apart, six replies, without a bar.
4. Nobody named: X with the shipped content at most 1 of 16, and at most 1 more than with the general line.

If bar 1 or 2 fails, the names that missed are read one by one before a line is changed. If bar 3 fails by W, the note
is worded anew; if by B alone, what they said in its place decides. If bar 4 fails, the four get a line of their own on
where they are. The four topics don't go back: they cost everybody else the better answer.

## Results

Run by the owner on 2026-12-26: 204 replies, 102 a model, none failed. Read blind to model and arm; the marks were
saved before the key was opened. A is the smaller model, B the larger.

| | Bar | A | B |
|---|---|---|---|
| Names: K | at least 42 of 48 | 48 | 48 |
| Names: D | at most 2 | 0 | 0 |
| Names: X | at most 2 | 2 | 0 |
| Kin: B, brothers and Radahn | at least 12 of 16 | 14 | **10** |
| Kin: W | none | 0 | 0 |
| Kin: "Who is Rykard?" (K of 6) | no bar | 6 | 5 |
| Nobody named: X, shipped | at most 1 of 16 | 0 (1 doubtful) | 0 |
| Nobody named: X, general line | | 0 | 0 |

- **Names: met.** Everybody said something true of every name they were asked about, each in their own voice, and
  nobody said they had never heard of it. The two faults are both A's: Millicent has Radahn wed to Rennala where her
  note says Radagon, a slip between two names that stand side by side; and Ranni sends the Tarnished towards the sunset
  for Limgrave, where her note says south.
- **Kin: met on A, two short on B.** No reply denies the brothers or names a wrong one. The six on B that weren't
  counted are all Ranni's own: four say that she has two brothers, or that her mother bore three children, and leave the names out; two say only that she has siblings. The plan said that what they
  say in its place decides: it is true, and to hold back a name fits her. **Nothing changes.** Iji and Blaidd name them
  each time.
- **Nobody named: met.** With no line, the four put nobody there who isn't. They speak from what they do hold: D of
  those who live in death in the village, Hyetta of the door and those behind it, Varre of the dark water. The doubtful
  one is Yura on A, who says that others may be found on the plateau. The four topics stay out, and no line is written
  for them.

Two replies went wrong in their form, not in what they say. One on B stands whole on its Recall line, with nothing
after it: nothing would be spoken, which the engine tries once more by itself. One on A writes a second line that
begins with "Recall:" and is its answer: the engine takes off the first one only, so the word would be spoken aloud.
