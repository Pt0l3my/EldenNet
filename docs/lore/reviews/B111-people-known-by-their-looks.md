# B111: people known by their looks

Written on 2026-12-25, by Lore. **State:** in the library on feat/lore; the eighteen changed lines are for a second
reader.

**What was found.** A player often meets somebody and has no name for them: "Who is the girl in the red hood?" I put 43
such questions to the engine's own pick, each to a speaker who knows the person asked about. 23 found the person. Two
things were missing: the words for the looks, and the looks in the lines. Most lines name a person and say what they
do, but not what they look like, so even when the line is found, whoever answers can't tell that Gideon is the man with
the ears on his helm.

**What is done.**

- *Eighteen lines say what the person looks like:* seven at the Hold, eight on the roads, three in the Manor. The looks
  are those of our own checked descriptions (`seen_as`); Roderika's red hood is on her page of the wiki, for the shack
  and her first days at the Hold, and gone once she is the spirit tuner.
- *22 rows in aliases.toml* lead from the looks, and from what the person did ("robbed me", "hugged me", "lost her
  necklace"), to the name.

**How it was checked.** By the engine's own pick, before and after:

| Questions | Before | After |
|---|---|---|
| The 43 that the rows were written from | 23 | 40 |
| 32 more, some forms added after seeing them | 13 | 31 |
| 31 written last, nothing added but Nepheli's two axes | 18 | 24 |

The last row is the fair one: the rows help, and do not foresee every wording.

Ten of the test talks of V8 quoted the old wording, and quote the new one now. The copies under tests/v19 and tests/v21
belong to runs that are read, and stay as they were.

**Left out on purpose.** "The snake woman" doesn't lead to Rya, nor "the man with the puppets" to Seluvis: the answer
itself would give away what each hides. The beast who sews isn't Boc's either, since nobody but the Tarnished has seen
him yet. Ranni, Melina, Latenna, Gurranq, Goldmask, Millicent and the Dung Eater have no line of their own in the
library, by looks or by name, so what is known of them stands only with the few who have to do with them. Sellen's one
line is for the people of the academy, and stays as it is.
