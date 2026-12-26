# What they say again and again (B101)

Written on 2026-12-25. **For:** the Engine session. **On:** `feat/lore` for the first part; the second is a proposal.

**Why.** The owner's evening with the playable build: the man in the white mask says "maidenless" in nearly every
answer (K806.4). Two causes were looked for: a standing line that invites it, and the sayings that each character has.

## 1. The masked man's line (done)

His counsel at the first steps ended with a sentence on his taking this one for maidenless, and on how it amuses him to
say so. It stood in his prompt on every turn, and his own answers in the history gave the word back to him.

The sentence is out of the standing block, and nothing replaces it there. The library has a line on Tarnished without a
maiden, which he holds: it comes when somebody speaks of the matter. And the game's own first talk makes the remark.

All standing lines were searched for the same kind of invitation ("say so", "always", "remind", "amuses"). Two more
have it, both the old sage's on his daughter, and in his 202 saved answers the matter is no refrain. They stay.

## 2. The sayings (proposed)

Block 4 gives each character's saying as "Sayings of your own, for now and then". A model can't count "now and then".
Over the saved answers of the test runs, 8,711 different ones, about five in six of them the first answer of a talk,
the saying stood in:

| Character | Answers | With the saying |
|---|---|---|
| Rogier | 364 | 90% |
| the jars' child | 56 | 88% |
| Gostoc | 196 | 87% |
| Roderika | 217 | 71% |
| Seluvis | 114 | 70% |
| Kenneth Haight | 175 | 59% |
| Thops | 274 | 58% |
| Yura | 301 | 58% |
| Boc | 168 | 55% |
| Sellen | 348 | 54% |
| Iji | 109 | 52% |
| Diallos | 136 | 43% |
| Corhyn | 282 | 42% |
| Fia | 92 | 39% |
| Irina | 257 | 33% |
| Gowry | 202 | 30% |
| eighteen more | | 0 to 27% |

So whoever opens a talk with Gostoc hears the same words nearly every time. The rule that a saying is spent once said
(WHY§388) works within a talk and can't help here: the next talk begins anew.

The openers are the same case: "You may open a reply with one of these" is taken up in 80 to 100% of the answers by 28
of the 36 characters who have any. Within a running talk the lint takes them out.

Rogier's saying is only "my friend", a way of speaking to somebody. It might better be his `address`.

**Proposal.** The engine counts, not the model:

1. The saying leaves block 4. When its turn comes it stands in block 11, as words for this one answer: *You may bring
   in a saying of your own here: "…".*
2. Its turn comes in one talk of three, picked by the seed, at the first, second or third answer. It never comes in two
   talks running.
3. The openers: given for the first answer in one talk of two, and otherwise left out.
4. The note that a saying has had its turn stays, since the history still shows it.

**What to measure.** The share of first answers with the saying, by character, on the same questions: below 25% for
each, and somebody who knows the characters tells them apart as well as before. The second needs a look by eye, since
the saying was one of the marks by which a voice is known.

This changes the prompt for all, so it is the Engine's to decide and to place among the prompt changes that are open.
