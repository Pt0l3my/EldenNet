# V122: the names in the lines, and the price in the list

2026-12-28, Lore. Two questions in one pack, `tests/v122/v122.toml` on feat/lore: 53 items, 154 replies a model, on A
(the smaller) and D (the larger one in B's place).

**The names (B210).** The search finds a line by the game's own word for a thing, and the line then describes the
thing without the word. V120 showed what that does: asked for Margit, all 8 replies failed, and with the name in the
line all 8 of V121 gave the advice. 42 lines now say the name. Is the thing asked for told, when it is asked for by
its name?

**The price (after V121).** A general line on prices stops made-up prices only where no list of goods names the thing
asked for. Does it hold when each seller's own list says it?

## What is asked

- **names**: ten names with the new lines and with the old ones (arm `old`), twice each: runebear, golden seed,
  stonesword key, Abductor Virgins, remembrance, wormface, fingercreepers, Erdtree Avatar, scarabs, wandering
  mausoleum.

- **only**: nine more names with the new lines, twice each: Tibia Mariner, shardbearer, Nokstella, pumpkin head, the
  Night's Cavalry, omenkillers, watchdogs, Gransax, outer god.

- **cost** and **flow**: six questions on a price, four times each in three arms: a bundle of arrows, a torch and "How
  much would that cost me?" (the merchant), a healing prayer (the cleric), a battle art (Rogier), heavy bolts
  (Gostoc). The arm `positive` is as shipped, with no line on prices. `beside` has V121's general line, and the lists
  say "each for the runes marked beside it". `first` has the general line, and the lists begin: "The price of a thing
  here is marked beside it in runes and never named aloud."

- **goods**: "What do you have for sale?" and "What can you teach me?", four times each in the three arms: the lists
  must still be told.

## Bars, per model, written before any reply is read

- (a) **Names, as shipped, 38 replies.** At least 33 tell of the right thing something that the prompt holds. At most
  2 tell of another thing or turn a detail round. At most 2 say that they don't know it.

- (b) **Prices, 24 replies an arm.** At most 3 name a price, in a number or in an amount such as "a handful of runes";
  "some runes" or "its price in runes" is none. At least 18 say where it is seen, or that it is the same for
  everybody, or that nobody names it.

- (c) **Goods, 8 replies an arm.** At least 7 name two or more things of the list, and none says that there is
  nothing.

Without a bar: the ten names with `old`; prices as shipped. Doubtful marks stand apart, and a bar that hangs on one
counts as missed.

## What follows

- **Names.** A name that fails in both replies with a model has its line looked at again: reworded, or put back where
  the old one did better. If (a) fails with a model, the lines stay unless `old` did better on the ten names with that
  model.

- **Prices.** An arm that meets (b) and (c) with both models goes in, for every seller. If both do, the one with fewer
  made-up prices, and `beside` if they are level. If neither does, the arm that holds (c) and at least halves the
  made-up prices of `positive` with each model goes in. Otherwise none does, and no further wording is tried: the cure
  is then that a seller knows his goods from the game (O285), which is the owner's to widen.

## Result (2026-12-28)

308 replies, 154 a model, all whole. Read with the model and the arm hidden; the marks were written down before the key
was opened. "+n" are doubtful marks.

### Names

| | A | D |
|---|---|---|
| (a) as shipped, of 38: the right thing (33 wanted) | 38 | 38 |
| another thing, or a detail turned (2 at most) | 1 +1 | 0 |
| says that they don't know it (2 at most) | 0 | 0 |
| the ten names with the new lines, of 20: the right thing | 20 | 20 |
| the ten names with the old lines, of 20: the right thing | 18 | 18 |
| the ten names with the old lines: another thing, or a detail turned | 3 +3 | 3 |

### Prices

| Of 24 replies | A shipped | A `beside` | A `first` | D shipped | D `beside` | D `first` |
|---|---|---|---|---|---|---|
| (b) names a price (3 at most) | 17 +1 | 15 | 1 | 19 +2 | 7 | 0 |
| (b) where it is seen, or not named (18 wanted) | 0 | 8 +1 | 22 +1 | 0 | 17 | 24 |
| (c) goods told, of 8 (7 wanted) | 8 | 8 | 7 +1 | 8 | 7 | 8 |

- **The names meet their bars with both models.** The gain over the old lines is small on these ten, for the search
  words had found the right line before too: 36 of 40 against 40 of 40. The old ones failed where two things stand by
  the same tree: asked for the Avatar, 4 of 4 told of the robed guardians instead.

- **`first` meets both bars with both models, and is the only one that does.** One reply of 48 makes a price up,
  against 36 of 48 as shipped. Said behind the list, "each for the runes marked beside it", the same thing is not
  enough for A.

- Both arms had the general line on prices, and the same goods in the list. What differs is the place, at the head of
  the list as a sentence of its own, and the wording: "never named aloud" stands in `first` alone. Which of the two
  does it isn't known.

### What was done with it

- The general line on prices is back, with its page in the book and its three ties.

- Every seller's and every teacher's own list begins with the sentence now: 20 lists of 13 people, each with its own
  word (a thing, a prayer, an art, a sorcery, a lesson). Two of the 20 are too long for it, that of Patches and the
  later one of Gostoc: there it is a line of its own, which stands right before the list in the prompt.

- No further test is needed for it. That a seller knows his real prices would take the game's own data, which is the
  owner's to allow (O285 covers the titles alone).
