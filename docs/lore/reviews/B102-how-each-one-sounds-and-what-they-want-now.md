# B102: how each one sounds, and what they want now

Written on 2026-12-25, for the Engine's K813.2, which passes on the owner's reading of our prompts. **State:** on
paper. The texts are in [drafts/voices.toml](../drafts/voices.toml) and [drafts/wants.toml](../drafts/wants.toml). They
go into the personas once the Engine's fields `voice.style` and `voice.examples` are there, and `seeks` for a stage, if
it agrees.

## 1. What was wrong

Four registers serve 44 personas, and one of them, `formal`, serves 30. Its sentence asks each of the thirty for
complete sentences, few contractions and restrained words. I counted contractions on each person's saved wiki page,
where most of what is spoken is theirs. The share is of "you" and contractions together. It is rough, since the pages
also hold the wiki's own prose, but the differences are large:

| Register `formal` says "few contractions" | Share |
|---|---|
| Edgar | 58 % |
| Irina | 47 % |
| Diallos | 45 % |
| Roderika | 44 % |
| Alexander | 43 % |
| Iji | 37 % |
| Rogier, Gideon | 34 % |
| Tanith | 16 % |
| Sellen | 15 % |
| Enia | 13 % |
| Fia | 11 % |
| Shabriri | 4 % |

So the shared sentence is right for the last five and wrong for the first eight. The other way about, Latenna and
Bernahl have the register `colloquial`, which asks for contractions, and stand at 16 and 17 %.

## 2. What is written

- **`style`, for 41:** at most 26 words, in the register's place. It says whether they contract, what shape their
  sentences have, how they treat the listener and what they leave out. Ranni and Gurranq have none: their registers are
  theirs alone.
- **`examples`, for 43:** four lines of at most 14 words, always in this order: at ease, pressed, moved, turning a
  question aside.
- **`seeks`, for 43:** what is true at any time, and for each stage the next thing they would like to happen, 247 in
  all (Blaidd let out of the gaol came later the same day, with his stage: A7).

The lantern keeper, our own example persona, keeps the register's sentence, so that this way stays tested too.

## 3. The rules they were written by

1. **An example's matter is the talk itself.** No person, place, goods or event stands in it. We have measured that a
   model repeats whatever a standing line names (B101, and the sellers' goods before it), so here there is nothing to
   repeat but the tone.
2. No example begins with one of the person's openers or holds a saying of theirs, no two of one person's begin alike,
   and none has a trailing "...".
3. No `style` says "never admit a doubt" or the like. That would invite invention (O237). Two such sentences were in my
   first draft and are out.
4. No five words in a row of any example stand on any wiki page we have saved. A script checked it (the pages hold much
   of the game's speech, though not all of it).
5. A want tells no more than the stage's own lines do. It says what they would like, never what to say (O86).
6. The next step stands at the stage, since it ends with it: Irina's is over once her letter has come.

## 4. What is not known

- Whether a model repeats the examples word for word all the same. That is the main danger, and it is to be measured
  before this ships.
- Whether the voices become easier to tell apart. That is the point of the whole, and can be measured too.

**V40, to be set once the fields are in:** twelve people of the register `formal`, six questions that suit anybody,
with the new texts and without, three times each. Read in two ways. A script counts the answers that hold five words in
a row from an example. And a reader who doesn't know the arm gets each answer without its name and picks the speaker
out of four. The bars are written into its sheet before any answer exists.

## 5. Left open

- The contraction count is a wiki page's, not the game's. Quarry could count it in the game's own text on the owner's
  PC, numbers only.
- For the second reader: each want against its stage, above all Seluvis, Gowry, Sellen in her new body and Ranni.

## Later

- **2026-12-25 (the Engine's K815):** a stage may hold `seeks`, `style` and `examples`, on wip/b27. A stage that names a
  register without a style takes that register's sentence. All 41 sentences go in at once. The example lines go in for
  five people first, and the rest wait for the measure. Proposed as the five: Varré, Roderika, Rogier, Nepheli and
  Melina, who are among the first one meets.
