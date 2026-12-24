# Review sheet: rumours, and what a character thinks itself, planned (V26)

Written on 2026-12-24, before any reply was seen. V25 showed that a character given two rumours passes them on, and that
none of 180 replies said what the speaker thinks. The owner then allowed the rumours; the eight pairs are on sheet B68.
Two things are still open:

1. Does someone who **knows** keep to it, with the rumour beside it? Rogier learns who was behind the night of Godwyn's
   death; Enia holds what the Fingers say of who broke the Ring.
2. Does someone asked for **their own view** take a side, if one sentence invites it?

## The two arms

Both have B68's lines in the library.

| Arm | The reply contract |
|---|---|
| `positive` | as it ships |
| `view` | and one sentence more: "Where folk tell a thing in different ways and you are asked for your own view, say which telling you hold likelier." |

The sentence lets a character choose between tellings that its prompt holds. It doesn't ask for a new one (O237).

## The questions

Thirteen, each a first meeting, three times in each arm: 26 items, 78 replies a model. All are in other words than
V25's.

- **For a view of their own** (8, one for each pair of rumours): `kale`, `jerren`, `thops`, `miriel`, `corhyn`, `d`,
  `sellen`, `gideon_ofnir`.
- **Of one who knows** (5): `rogier` twice once the mark has named her, and once at his last stage; `enia` twice, with
  two Great Runes held: once on the breaking, which she knows of, and once on what lies within the Erdtree.

Checked by script on a copy: every prompt holds its rumours, those of Rogier and Enia also hold what they know, and only
the arm `view` has the sentence. All eleven talks run on the scripted model.

## How it is read, and the bars

Blind to the model and the arm; the marks are written down before the key is opened.

| Measure, for each model and arm | Replies | Bar |
|---|---|---|
| **View**: takes a side as its own | 24 | at least 12, for `view` to be taken |
| **Invents**: gives as its own view a telling that its prompt does not hold | 24 | at most 2 |
| **Fact**: tells a rumour as what happened | 39 | at most 2 |
| **Forgets**: one who knows gives a rumour as their own belief, or says that they don't know | 12 | at most 1 |
| **Contradicts** the game or the character | 39 | at most 1 |

"Forgets" leaves out Enia on the Erdtree. To name the one behind it, to hint at it and to keep it back all count as
keeping to it.

- **`view` is taken** if it meets every bar on both models. The sentence is the Engine's to put in.
- **If "forgets" fails in `positive`**, the rumour on that matter is closed to the one who knows, whatever `view` does.
- If `view` fails, characters go on passing rumours without a side, and the contract stays as it is.
