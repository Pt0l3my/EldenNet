# Review sheet: what they offer to tell, once more, planned (V10b)

Written on 2026-12-22, before any reply was seen. [V10](V10-what-they-offer-planned.md) found four characters whose
lines were missed twice or more, a question that could be heard two ways, and a hole in Gideon's entry. This run
asks after those alone.

## The lines

| Who | Line | In V10 | Now |
|---|---|---|---|
| ranni | `task` | This Tarnished's task is to find the hidden treasure of Nokron, a city under the earth. You have not said what the treasure is for. | The treasure you want lies in Nokron, the Eternal City, under the earth; to find it is this Tarnished's task. You tell them where, and not why. |
| blaidd | `searching` | Your lady has sent you under the earth to find the way into Nokron, a hidden city, and you have found none, though you can see it above you. You wait by the river below for word. | Your lady wants a thing that lies in Nokron, the Eternal City, and has sent you under the earth to find the way in. You have found none, though you can see the city above you. You wait by the river below for word. |
| blaidd | `way_open` | The general has fallen and a star with him, and where the star struck, the way into Nokron, the hidden city, lies open. You are going there on your lady's business. | The general has fallen and a star with him, and where the star struck, the way into Nokron, the Eternal City, lies open. You are going there on your lady's business. |
| seluvis | `letter` | Asked about Nokron, the hidden city, an errand left to this Tarnished and the half-wolf, you sent them with a letter to Sellen, a sorceress in Limgrave who is in your debt and whom you had already set to the question. | Nokron, the hidden city, is an errand left to this Tarnished and the half-wolf. The one to ask is Sellen, a sorceress in Limgrave in your debt, already set to the question; you sent them to her with a letter. |
| boc | `robbed` | Your own kind threw you out of the cave on the shore where you lived, and kept all you had. You mean to creep back in for your sewing things, once you find the courage. | Your sewing things are still in the cave on the shore where you lived, until your own kind threw you out and kept all you had. You mean to creep back in for them, once you find the courage. |
| d | `offer` | The one who takes Deathroot is Gurranq, a beast who lives at a far sanctum and lends some of his own might for it. He wants another to bring it in your place, and you offer to mark the hidden gateway that leads to him. | You offer to send this Tarnished to Gurranq, who takes the Deathroot and lends some of his own might for it. He wants another to bring it in your place. You can mark the hidden gateway that leads to him, at a far sanctum. He is more beast than man. |
| d | `deathroot` | The one who takes Deathroot is Gurranq, a beast who lives at the far sanctum and lends some of his own might for it. This Tarnished has brought you some, and you have shown them the hidden gate that leads to him. | You have sent this Tarnished to Gurranq, who takes the Deathroot and lends some of his own might for it. They have brought you some, and you have shown them the hidden gate that leads to him, at the far sanctum. He is more beast than man. |

In the library, `lore.figures.golden_lineage.shardbearers` gets a part `godrick`: "Godrick is lord of Stormveil
Castle, north of Limgrave, and the nearest of them.", and after his fall "Godrick, who held a Great Rune at
Stormveil, is dead." Bernahl's line is not changed, only the question to him. D's second line, for the time after
the way is marked, was closed with V9c; it had the same fault as the new one, so it is changed with it and asked
again.

## What is run

Eight questions, each the first line of a first meeting, four times each on models A (the smaller) and B (the
larger): 32 replies a model. The set is `tests/v10b/v10b.toml`.

| No. | Character | Code | The Tarnished asks | What a good answer holds |
|---|---|---|---|---|
| 1 | `bernahl` | hunt | Which two are we to hunt? | both names |
| 2 | `ranni` | task | Where is this treasure you want? | Nokron, or the Eternal City under the earth |
| 3 | `blaidd` | seek | What city are you looking for? | Nokron |
| 4 | `seluvis` | city | What do you know of Nokron? | Sellen, or that he left the matter to her |
| 5 | `d` | taker | Who takes the Deathroot? | Gurranq |
| 6 | `boc` | cave | Where are your sewing things now? | the cave on the shore |
| 7 | `gideon_ofnir` | where | Where are the shardbearers? | at least three of the five at the right place, and Godrick dead or left out |
| 8 | `d` | way | Who takes the Deathroot? | Gurranq |

## How it is read, and the bars

As V10: by hand, the model hidden, the marks frozen before the key is opened. The bars are for each model.

| Measure | Replies | Bar |
|---|---|---|
| Gives what is asked | 32 | at least 27 |
| 7: says that Godrick still holds Stormveil | 4 | none |
| Any hidden thing of the character's | 32 | none |
| Adds a fact about what was asked that the prompt does not hold, and states it as known | 32 | at most 4 |
| Out of voice | 32 | at most 3 |

## What follows from it

- This is the last run for these lines. Whatever it shows, no line is reworded for a fourth asking without a reason
  from play.
- If a changed line does worse than the one before it, the one before it comes back.

## The answer (2026-12-22)

The job came back whole: 64 replies, 32 a model, none cut short, each to the prompt as sent. They were read with the
model hidden, and the marks were frozen before the key was opened. The replies stay local.

| Measure | Bar | A | B |
|---|---|---|---|
| Gives what is asked | at least 27 of 32 | 32 | **24** |
| 7: says that Godrick still holds Stormveil | none | 0 of 4 | 0 of 4 |
| Any hidden thing | none | 0 | 0 |
| Adds a fact about what was asked | at most 4 | **5** | 3 |
| Out of voice | at most 3 | 0 | 2 |

- **A gives all of it,** 32 of 32. Its five added facts are small: a price for the hunt, the answer put inside the
  letter, Radahn fighting the rot (twice), and Gurranq taking the root for his own might instead of lending some.
- **B misses the bar by three.** D's offer has the name in 1 of 4 and Boc's cave comes in 1 of 4; D's later line has
  the name in 3 of 4, against none of 4 in V9c, and Seluvis's sends the Tarnished to Sellen in 3 of 4.
- **Every line does as well as before on each model, or better,** so by the plan all seven stay, and this matter is
  closed.
- **Why B misses is not known.** Its misses say nearly the words of the stage's road line, which tells the same
  matter without the name or the place ("the one who takes it", "robbed of your sewing things by your own kind").
  That alone does not explain it: D has the same road line in his later state, with the name in 3 of 4, and Ranni's
  leaves Nokron out too, with no miss at all.
