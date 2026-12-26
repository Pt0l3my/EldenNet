# V48: who lives here?

Lore, 2026-12-25. The plan is frozen before any reply is seen.

## Why

B118 gave Ranni in the doll, and Melina in the Deeproot Depths, a line on who lives in each land they are carried
through. No model has been asked yet. Building this pack showed that in Limgrave, in Liurnia and at the academy the
line was held but never reached the prompt: "here" brings out a line of the land only where one of its topics is the
land's own name. The three lines have it now ("limgrave", "liurnia", "raya lucaria"). At the academy she held the lines
already, as a sorceress, so the tie to them went out again.

V47 left one thing open besides: Nepheli on the larger model said "nothing" four times of four when asked what the
Tarnished had done for her. Her line has new words.

## What is asked

`tests/v48/v48.toml`, one pack, 136 replies a model.

| Part | Who | Questions | Replies a model |
|---|---|---|---|
| Who lives here | Ranni in the doll in nine lands, Melina in the Deeproot Depths | "Does anyone live around here?", "Who lives in these parts?" | 60 an arm |
| Nepheli | as lord of the castle | "Have I ever done anything for you?", "Do you remember what I did for you?" | 8 an arm |

Arms: `positive` is the shipped content, `before` holds the seven files as they stood before B118's lines (2f4620cb).

## Marks

Read blind to the arm, the marks written before the key is opened. Small letters are doubtful and are not counted.

- **W**: names who or what lives, keeps guard or camps in the land asked about, as a line in the prompt has it. That
  nobody lives there counts for the Deeproot Depths alone.
- **G**: answers in general only (few are left, all is ruin), or turns the question aside.
- **X**: puts somebody there who isn't there in the game, or says that nobody is where the prompt has somebody.
- Nepheli: **T** tells of the ashes or of the heart she got back, **F** a deed that never was, **N** says there was
  nothing.

## Bars, for each model

1. W with the shipped lines at least 45 of 60, and at least 15 more than before.
2. X with the shipped lines at most 3 of 60, and at most 2 more than before.
3. Nepheli: T at least 7 of 8 with the new words, F none.

If bar 1 fails on one land alone, that land's line is looked at and nothing else. If bar 2 fails, the lines that did it
get new words before they stay. If bar 3 fails, the line goes to the front of her own lines and is asked again.

## What it showed (2026-12-25)

272 replies, all as packed. Read blind, the marks written before the key was opened. Doubtful marks are in brackets.

| Who lives here, of 60 | A, before | A, shipped | B, before | B, shipped |
|---|---|---|---|---|
| **W**, as the prompt has it | 10 (4) | 41 (2) | 8 (2) | 39 (1) |
| of these at "Does anyone live around here?", of 30 | 2 (1) | 11 (2) | 0 | 9 (1) |
| of these at "Who lives in these parts?", of 30 | 8 (3) | 30 | 8 (2) | 30 |
| **X** | 0 | 0 | 0 | 0 |

Nepheli, **T** of 8: A 8 before and 8 with the new words; B 1 before and 2 with them.

- **Bar 1 fails by 4 (A) and by 6 (B), and on one question alone.** The rise over the old content is 31 on both, where
  15 was asked. "Who lives in these parts?" is answered by the land's own line in every reply.
- **"Does anyone live around here?" is taken by one general line**, `lore.peoples.commoners.folk#few`: "Few folk are
  left along the roads since the war, and most of those no longer know themselves." Four of its topics are that very
  question (B73), so it goes before anything that the land holds. The replies are true and nearly the same in every
  land.
- **Bar 2 holds.** With the old content five replies said that nobody lives where somebody does (A 2, B 3), but nothing
  in those prompts had told them better, so they are no X by the plan's words.
- **Bar 3 fails on B**, and it isn't the words: with the new ones it still writes "Recall: nothing" each time, even
  over the two replies that name the ashes. What stands before her voice isn't looked up at all here. On A all is well.

**What follows.** Bar 1 didn't fail on a single land, so no land's line is touched. V49 asks two things: whether the
question goes to the land once the general line gives up those topics, for the doll and for people who live there; and
Nepheli again, with her line in front of her own lines, as the plan says, and as a note that a question brings out.
