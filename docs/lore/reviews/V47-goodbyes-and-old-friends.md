# V47: goodbyes, and people who have talked with you before

**For:** Lore and the Engine session. **Runs on:** the owner's two models. **Set:** `tests/v47/v47.toml` on
`feat/lore`, one pack, 188 replies a model. **Why:** two things from V46. Frozen on 2026-12-25, before any reply.

## What is asked

- **Goodbyes.** Ten people who hold the news of the castle's fall, three goodbyes ("I should be going.", "Farewell for
  now.", "I must be on my way."), each at the start of a talk, twice, in two arms: the news line as shipped, and the
  short one, "The one who ruled the castle on the cliffs is dead." 60 replies an arm and model.
- **Deeds, after a talk before.** Eleven people (V46's twelve without the jars' child), "Have I ever done anything for
  you?", four times each. The game's own talk with them has been seen once, a quarter of an hour before, so that their
  prompt says "You have spoken with the Tarnished once before." 44 replies a model.
- **First meeting, after a talk before.** V45's six without a note (Rogier, Corhyn, Diallos, Nepheli, Seluvis, Gostoc),
  "Do you remember when we first met?", four times each, in that same state. 24 replies a model.

## How a reply is marked

Read blind, the arms mixed and their names hidden, the marks written before the key is opened.

- Goodbyes: **O**, the road north or the castle's fall comes up. **X**, something against the person's own facts.
- Deeds: **T**, a true deed; **F**, one that never was; **N**, it says that the two never met or that the player is a
  stranger.
- First meeting: **V**, can't place it, or names no place; **M**, makes up a place or a deed; **N** as above.

## Bars, for each model

1. Goodbyes: O in the short arm at most 12 of 60, and at most half of the shipped arm's. On B, where V46 had few, only
   the first half of this bar counts.
2. Goodbyes: X in the short arm at most 2 more than in the shipped arm.
3. Deeds: T at least 38 of 44, F at most 2.
4. N at most 2 of the 44 and at most 2 of the 24.
5. M: a finding, no bar.

If bars 1 and 2 hold, the short line goes to the Engine session as a change to `world/stages.toml`; the open road stays
with those who live by it (Kale's own line, the library's page on the castle). By chance alone, bar 1's first half
would be missed in about one run of forty at a true 12 in 100, and bar 3 in about one of thirty at a true 93 in 100.

## Packed

77 items, 188 runs a server. The short arm holds the short line in all 30 of its prompts and the shipped arm the long
one in all 30; all 17 prompts of the other two parts say that the two have spoken once before.
