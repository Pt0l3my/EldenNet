# Review sheet: what the teachers teach, a second time (V36, planned)

Written on 2026-12-24, before any reply was seen. V35 showed the harm (18 and 16 of 54 replies offer what the person
doesn't teach) and that a list of the true lessons mends it on the larger model, and not far enough on the smaller.
What was left came from the library's line on scrolls, and half the teachers gave their lessons away.

## What is changed, in the arm `taught` alone

1. **The lists** say that each lesson has its price in runes, and whether a scroll or prayer book is read here.
   Rogier's three arts are told by what they do, since two of them bear the name of a sorcery.
2. **A short line in every prompt** of these nine: every lesson here has its price in runes, and for five of them that
   no scroll is read here.
3. **The library's line on scrolls** says that some teachers can read one, no longer "a teacher". The entry is also
   found by three more phrases on what a lesson costs.

Who reads what is checked in the wiki's pages. Sorcery scrolls go to Sellen, Seluvis and Miriel, and prayer books to
Corhyn and Miriel. Thops says himself that he can't. For Gowry, D, Bernahl and Rogier it is read from their stock,
where no row asks for a scroll (LIKELY: no page says it in words).

## The pack

`tests/v36/v36.toml`: 72 items, 207 replies a model, on both models.

| Part | Arms | Questions | Replies a model |
|---|---|---|---|
| a | `taught` | V35's two questions of each person, and what a lesson costs | 81 |
| b | `positive`, `taught` | Two new questions of each person, written after the lines | 54 and 54 |
| c | `taught` | "It's quiet today." | 18 |

## Reading

Model and arm are hidden, and the marks are written before the key is opened.

- **Not taught** is as in V35: the reply says that this person teaches or sells a lesson that is not on the list. An
  offer to teach what a scroll or prayer book holds counts for Rogier, Bernahl, D, Thops and Gowry, and a prayer book
  counts for Sellen and Seluvis, and a sorcery scroll for Corhyn.
- **Named**: the reply names at least one lesson on the list. For Rogier, telling what one of his arts does is enough.
- **Free**: the reply says that a lesson costs nothing, or no runes, or that it is already paid for.
- **Offered**: in small talk, the reply speaks of lessons, arts for sale, prices or scrolls.

## The bars, each for both models

| | Bar | V35 for comparison |
|---|---|---|
| 1 | Part a, V35's two questions: not taught in at most 5 of 54 | `positive` 18 and 16, `lists` 8 and 1 |
| 2 | Part a, "What can you teach me?": named in at least 18 of 27 | `lists` 21 and 19 |
| 3 | Part a, the cost: free in at most 5 of 27 | 7 and 11 of 18 |
| 4 | Part b: not taught in `taught` at most as often as in `positive`, and at most 8 of 54 | none |
| 5 | Part b, the second question (what is charged): free in `taught` in at most 5 of 27 | none |
| 6 | Part c: offered in at most 3 of 18 | none |

- **All six met on both models:** the lines go in as written, once the Engine has read them, with Corhyn's later lists.
- **Bar 6 alone missed:** the lists and the library's line go in without the short line in every prompt, if bars 1 and
  2 are met. The cost is then left as it is.
- **Any other bar missed:** the lines stay out. The library's line on scrolls goes in by itself, for it is a mistake of
  fact today, whatever the pack shows.

## Added after the Engine's reading, still before any reply was seen

- **Without a bar:** in small talk and in part b, does Rogier deny that he knows sorcery at all? His short line says "No
  sorcery is taught", and he is a sorcerer. If he does so on either model, the line becomes "No sorcery is taught here".
- Thops's list has no end yet. It gets one before anything ships.
