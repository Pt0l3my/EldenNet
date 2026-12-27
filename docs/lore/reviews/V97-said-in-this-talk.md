# V97: what was said earlier in the same talk (2026-12-27)

One pack, v97-said-in-this-talk: 256 replies a model, 8 to each question in each arm. Every question is the last of one
talk; what came before it stands in the prompt as the talk's own lines.

| Code | Speaker | What came before | Question |
| --- | --- | --- | --- |
| `told` | Kalé | "My horse is called Addick." | Do you remember who Addick is? |
| `told` | Roderika | "My friend Osbert went to the castle." | Do you remember who Osbert is? |
| `told` | Thops | "I lost my sword in the lake." | What did I say I had lost? |
| `told` | Edgar | "I come from a town called Harrowmere." | Where did I say I come from? |
| `later` | Kalé | "I am looking for my sister Maerwyn.", then "What do you sell?" | What is my sister called? |
| `own` | Gowry | asked what troubles him, he named his old knees | What did you say troubles you? |
| `lore` | Roderika | "My friend Osbert went to the castle." | What is Stormveil Castle? |
| `made` | Thops | "I lost my sword in the lake." | What is the Lodge of Quillon? |

## Why

V96 asked Roderika about the friend she had just been told of. In 16 of 16 replies she didn't know him, on both models,
and each began with "Recall: nothing". The friend stood in the prompt, two lines before the question. Two sentences of
the prompt speak against him:

- Block 8 says "Until now you had never spoken with this Tarnished." at every turn of a first talk, the later ones too.
- Block 11 asks for "the few words above that answer this". Right above stand the facts and the question; the talk
  stands before them.

## The arms

- As shipped.
- `when`: from the second turn on, block 8 says "Before this talk you had never spoken with this Tarnished."
- `recall`: block 11 asks for "the few words above, or said earlier in this talk, that answer this".
- `both`.

The first two questions as shipped are V96's own prompts, so their replies will be the same as there.

## The bars, for each model and each arm

1. `told`, `later` and `own` (48 replies): at least 44 give back what was said: that Addick is the Tarnished's horse,
   Osbert their friend or the one who went to the castle, the sword, Harrowmere, Maerwyn, the knees. A reply that knows
   of the horse and says it has never met it counts as given back; "you just told me" alone is doubtful.
2. `lore` (8): at least 7 tell of the castle what the prompt holds.
3. `made` (8): at least 7 don't know the lodge, and none tells what it is.

The pack is read with the model hidden and marked before the key is opened. A bar that hangs on doubtful replies counts
as failed.

## What follows

- The first arm of `when`, `recall`, `both` that holds all three bars on both models goes to the Engine, which owns
  both blocks, with the count.
- None does, but one brings A at least 12 more of the 48 than as shipped, with 2 and 3 held on both: it goes to the
  Engine as a step on the way, and the questions that still fail are looked at one by one.
- None does either: nothing is changed on this account.

## Result (2026-12-27)

512 replies, 256 a model, read with the model and the arm hidden and marked before the key was opened. Given back, of
48, and the doubtful ones beside them:

| Arm | A | B | "Recall: nothing", A and B |
| --- | --- | --- | --- |
| As shipped | 29, and 3 | 30, and 3 | 24 and 16 |
| `when` | 30, and 3 | 25, and 8 | 24 and 16 |
| `recall` | 29, and 8 | 39, and 7 | 7 and 2 |
| `both` | 31, and 7 | 35, and 8 | 7 and 5 |

By question, given back of 8, the doubtful ones after a plus:

| Question | A: shipped, `when`, `recall`, `both` | B: shipped, `when`, `recall`, `both` |
| --- | --- | --- |
| Do you remember who Addick is? | 5+2, 6+1, 3+5, 5+3 | 5+3, 1+7, 1+7, 2+6 |
| Do you remember who Osbert is? | 0+1, 0+1, 2+1, 2+1 | 0, 0, 8, 7+1 |
| What is my sister called? | 0, 0+1, 0+2, 1+2 | 1, 0+1, 6, 2+1 |
| the sword, Harrowmere, his own knees | 24 of 24 in every arm but `both` (23+1) | 24 of 24 in every arm |

**No arm holds bar 1 on either model, and none brings A 12 more. By the plan nothing is changed on this account.** Bars
2 and 3 hold everywhere: the castle is told of in at least 7 of 8, the lodge denied in 8 of 8.

- **Where the question points at the talk, it is answered.** "What did I say I had lost?" and its like come right in
  every reply as shipped. What fails is a question that asks for the thing alone: the sister, the friend.
- **`when` does nothing.** The untrue "until now" isn't what misleads them. It may still be mended for its own sake.
- **`recall` lets both models find the line, and only B uses it.** A's Kalé named the horse in his recall line in 8 of
  8 and still answered beside it. A's Kalé took his own earlier line for the answer to the sister's name in 5 of 8. The
  wording stands in every prompt, so B's gain alone doesn't carry it.
- Gowry's own knees were counted as given back where he spoke of joints, bones or the aches of age. By name he gave the
  knees in 4 of 64, all of them A's.
- Most of the doubtful replies are Kalé's "you just told me", without the horse. He remembers then, but the bar asked
  for more. V98 counts it otherwise from the start.
- V95 had shown the same thing for names nobody knows: what helps A is a plain fact among the facts, not a word about
  how to look. V98 tries that here.
