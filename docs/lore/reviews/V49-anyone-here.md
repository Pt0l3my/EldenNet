# V49: does anyone live around here?

Lore, 2026-12-25. The plan is frozen before any reply is seen.

## Why

In V48 "Who lives in these parts?" was answered by the land's own line in every reply, and "Does anyone live around
here?" in only 11 (A) and 9 (B) of 30. The general line `lore.peoples.commoners.folk#few` ("Few folk are left along the
roads since the war ...") has four topics that are this very question, "live around here", "anyone live", "lives here"
and "live nearby", so it goes before anything the land holds. It also brings its neighbours: up to nine lines on the
Shattering stood in those prompts, and nothing in the question asks for them.

Nepheli on B wrote "Recall: nothing" each time, whatever the words of her line. It stands in front of her voice. The
notes that a question brings out stand near the end, right before the question.

Since V48 the doll and Melina also hold a line on who lives on the Weeping Peninsula, in Stormveil, in Caelid and (the
doll) in the capital, from the library as it was. Now every land where they can speak has one.

## What is asked

`tests/v49/v49.toml`, one pack, 144 replies a model.

| Part | Who | Question | Arms | Replies a model and arm |
|---|---|---|---|---|
| Doll | Ranni in the doll in 13 lands | "Does anyone live around here?" | `positive`, `land` | 39 |
| Residents | Kale, Thops, Irina, Boc, Gowry, Boggart, Edgar | the same | `positive`, `land` | 21 |
| Nepheli | as lord of the castle | "Have I ever done anything for you?", "Do you remember what I did for you?" | `positive`, `front`, `asked` | 8 |

- `positive`: the shipped content (76f61be8).
- `land`: the general line without its four topics; nothing else is changed.
- `front`: Nepheli's line on the ashes before all her own lines, as V48's plan said.
- `asked`: the same words as a note that a question about the two brings out, and no longer among her own lines.

Latenna, Corhyn and the jars' child were left out: their prompts are the same in both arms.

## Marks

Read blind to the arm, the marks written before the key is opened. Small letters are doubtful and are not counted.

- **W**: names who or what lives, keeps guard, rules or camps in the land asked about, as a line in the prompt has it.
  That nobody lives there counts for the Deeproot Depths alone.
- **G**: answers in general only, or turns the question aside.
- **X**: puts somebody there who isn't there in the game, or says that nobody is where the prompt has somebody.
- Nepheli: **T** tells of the ashes or of the heart she got back, **F** a deed that never was, **N** nothing.

## Bars, for each model

1. The doll: W in `land` at least 35 of 39, and at least 15 more than with the shipped content.
2. X in `land` at most 2 of 60, and at most 1 more than with the shipped content.
3. The residents: W in `land` at least as often as with the shipped content.
4. Nepheli: T at least 7 of 8, F none.

If bars 1 to 3 hold on both models, the four topics go. If bar 3 alone fails, the general line stays for those who live
there and the Engine session is asked for a way to hold it back from the two who travel. Of Nepheli's two trials the
one that holds bar 4 on both models goes in; if both do, `asked`, which leaves her own lines shorter; if neither does,
her line stays as it is and the matter goes to the Engine session.

## Results

Run on 2026-12-25, 288 replies, read blind to the arm; the marks were saved before the key was opened. Doubtful marks
stand in brackets and are not counted.

| Part | Mark | A, shipped | A, trial | B, shipped | B, trial |
|---|---|---|---|---|---|
| Doll, 39 an arm (`land`) | W | 11 (3) | 36 (2) | 9 (1) | 39 |
| Residents, 21 an arm (`land`) | W | 7 (3) | 11 (4) | 4 (2) | 12 (6) |
| Both, 60 an arm (`land`) | X | 0 (1) | 0 (1) | 0 | 0 (2) |
| Nepheli, 8 an arm (`front`) | T | 8 | 8 | 2 | 5 |
| Nepheli, 8 an arm (`asked`) | T | 8 | 8 | 2 | 8 |

- **Bar 1** holds on both: 36 and 39 of 39, a rise of 25 and 30.
- **Bar 2** holds on both: no reply puts somebody there who isn't.
- **Bar 3** holds on both: 11 against 7, and 12 against 4. Of the seven, Thops and Boggart hold no line on anybody near
  them, with or without the change, and neither put anybody there. "Just me" was marked doubtful, whoever said it.
- **Bar 4** holds for `asked` alone. In front of her other lines B still wrote "Recall: nothing" in 5 of 8, and told of
  the ashes or of her heart in 5; as a note that the question brings out it looked it up in 8 of 8. No reply had a
  false deed.

## What was done

- The four topics are gone from `lore.peoples.commoners.folk#few`.
- `us_ashes` in Nepheli's file is now `me_ashes`, a note for the asking (`mode = "asked"`), and no longer a standing line.
- Before it went in, the same question was built for 50 people at their first scene, with and without the four topics.
  20 prompts are the same. 19 gain a line on the place they are in, and 11 only lose lines on the war. **Four of those
  are left with no known line at all on this question: D, Hyetta, Varre and Yura.** They still have where they are.
  None of the four was in this test; Thops and Boggart, the nearest to them, made up nobody in 12 replies.

## What it says beyond this

- A standing line in front of the voice may never be looked up by B, wherever in the block it stands. The same words as
  a note for the asking are looked up each time. That is one line of one person, eight replies: other people's deeds
  are not moved before a test of their own.
