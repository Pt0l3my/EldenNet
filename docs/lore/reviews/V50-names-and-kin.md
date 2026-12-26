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
