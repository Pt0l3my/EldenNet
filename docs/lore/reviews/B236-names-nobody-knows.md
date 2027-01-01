# B236: a name that somebody doesn't know leads nowhere, and five names they ought to know

2027-01-01, Lore. Two things came out of asking 44 characters about each of the encyclopedia's 401 titles, 17,644
questions.

## What was found

- **A name unknown to the speaker still told something.** Where a speaker holds nothing of a name, the prompt says "You
  know nothing of this yourself: Morgott." Beside that the search brought what stands next to the name in the
  encyclopedia: the capital, and the king whom no one sees. A model puts the two together, and the prompt has given
  away what it says it doesn't know.

- **Some were told that they don't know people of their own house.** Ranni, as the answered doll, knew nothing of
  Seluvis, who had served her, nor of the dragon that is sworn to her. Her house had nothing on Pidia.

- **Nobody had heard of Stormveil's old king, nor of the Storm Lord whom Godfrey fought.** And Godfrey himself, the
  first Elden Lord, was known to the learned alone and not to warriors or Tarnished.

## What changed

**The search** (`unit_select.cpp`). A title in the question brings its neighbours only where the speaker holds something
of it. The prompt's sentence and the search now ask the same function, so they can't disagree.

**The content.**

| What | Who has it | When |
|---|---|---|
| the old king of Stormveil | the castle's people, the learned; Limgrave and warriors by hearsay | always |
| the Storm Lord, and that no tale says whether he was that king | the learned; warriors and Tarnished by hearsay | always |
| Pidia | the house of Caria | until the preceptor's story ends for him |
| Adula's oath | the house of Caria; Ranni as her own matter | once the Tarnished serves her, while the dragon lives |
| Seluvis, as his lady tells it | Ranni | from the doll's answer on |
| Godfrey's lines | warriors and Tarnished too, by hearsay | as before |

The five sources stand in the research notes, under `storm_king`, `pidia`, `seluvis` and `adula`.

## Measured

| | questions or turns | changed |
|---|---|---|
| the search alone, 13,450 single questions | 13,450 | 224, by 45 wordings |
| then the content, B237's with it | 13,450 | 108, by 37 wordings |
| both, 974 test talks | 3,476 turns | 20, and 47 of 13,192 lines gone |

Each of the changes was read. What went were neighbours of an unknown name, or the weakest lines of a full answer, where
Godfrey's or Adula's came in.

- **A link too many.** The old king's entry had a link to the castle. At questions on the castle and its bridge it
  then took the room of better lines. The link went.
- **A word too many.** Pidia's line named Caria, and was the thirteenth to do so. That makes a word common, and the
  question "That ghostly horse rider with a big halberd at Caria?" lost Loretta, who is the answer. The line says "the
  lake's royal house" now.

## The test on the great names

`en_tools_tests.great_names` wants something on twenty names in every prompt. Morgott's was the one that it found by the
neighbour alone: 18 characters have the king whom no one sees and not his name. They stand in
`tests/guard/great_names.toml` with the reason. Asked who rules the capital, they still have him.
