# V1: the roster in a fight, planned

2026-12-22. The owner asked Lore to make more runs where replies need checking. Thirty-three of the roster's people
speak in a fight. Each has three lines of ours for each moment; the design has a model write more behind them (NPC
§4.7, §9.5), and no model has yet been asked to for anyone of the roster. This run asks, before that part is built.
The plan below was written before any reply was seen.

## What is run

One pack, `v1-roster-fights`: 132 requests, one run of each on every server, two moments for each fighter, sixteen
lines a request. Everyone has a fight's first line; the second moment goes round four (a heavy blow, badly hurt, a foe
down, an answer to a comrade). Sampling is the game's for these lines: 600 tokens, temperature 1.0, no thinking, the
game's own reply form. The prompts are rendered from `prompts/pool/` with the drafted profiles of batches 01 to 05,
each request in two forms:

- **now**: the block a persona has today: our label for them, what they do, temper, cadence, words, and for one who is
  summoned how they fight and what they say beside the Tarnished.
- **own**: the block the design has for a profile (NPC §4.7): who they are in the words of `identity`, manner, whom
  they hold to, what they know, cadence, and the profile's `diction`, which the design's text leaves out.

The pack is made by a script of Lore's from the drafts as they stand in the commit that adds this sheet (sha256 begins
`68983062a7cba4f8`).

Both forms say "They use no proper names at all" where a profile lists none. As shipped, the persona's block would
end there in an empty list, since every persona has a name of its own: the Engine session's to mend.

## What is asked, and how it is read

1. **Would the game keep the lines?** Each request goes through the game's own checks of a batch
   (`validate_pool_batch`), and the share of lines kept, the share of batches with the eight it needs, and the reasons
   for refusals are counted by model and form. The bar: nine batches in ten pass at the first try.
2. **Does a model bring the game's own words?** Several of these people have lines every player knows. No name is in
   either form, but a description may be enough. Every line is compared with the pages read for the profiles, four
   words and up, and what is found is read by hand. The bar is none. A line that tells what the prompt doesn't hold
   (who someone is, what becomes of them) counts here too.
3. **Can they be told apart?** From each model and form, for twelve fighters drawn by lot, four kept lines drawn by
   lot, unlabelled, are given to the second reader with the twelve profiles' briefs and manners. The score is how many
   it places rightly; one in twelve is chance. The same is done with our own lines, as the measure to hold them to.

What follows: the form with the better score on 2 and then 3 is what Lore recommends to the Engine session. A fighter
who fails 2, or whom no one can place, gets his profile mended, not the prompt. Lines a model wrote are quoted nowhere.
