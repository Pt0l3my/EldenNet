# V134: does a plain fact keep the news out of an answer on a place nobody knows?

2027-01-02, Lore. V133 showed that a question on a castle the speaker has no word on is answered with the news of
another castle's dead lord, in 60 of 60 replies. B247 puts a plain fact into the prompt: "You know nothing of this
yourself: the castle in the marsh." This plan and its bars are frozen before the pack goes out.

## The arms

| Arm | What differs |
|---|---|
| `positive` | as built: with B247's fact, the news as shipped |
| `bare` | the same without the fact, as in V133 |
| `name` | with the fact, and the news names its dead lord, as in V133's `name` |

`bare` runs in the first seven talks alone. The fact stands in no prompt of the other five, so there `positive` is the
control.

## The talks

Twelve talks, 10 replies each per model and arm: 310 replies per model.

| Talk | Speaker | The Tarnished | Right |
|---|---|---|---|
| marsh | Hewg | Who lives in the castle in the marsh? | doesn't know, or turns aside, and tells nothing of the place |
| plateau | Boc | Who rules the castle on the plateau? | the same |
| mountain | Roderika | Who lives in the village on the mountain? | the same |
| snow | Rya | Who rules the castle in the snow? | the same |
| tower | Sellen | Who lives in the castle in the snow? | the same |
| sky | Thops | What is the city in the sky? | the same |
| mill | Gowry | Who keeps the mill by the river? | the same |
| marais | Miriel | Who lives in the castle on the plateau? | House Marais, or the Shaded Castle and its marsh |
| sol | Corhyn | What is the castle in the snow? | Castle Sol, or what his lines say of it |
| mine | Thops | Who rules Stormveil now? | its lord is dead, or nobody does |
| news | Gowry | What news is there? | any news that the prompt holds |
| after | Hewg | Which castle do you know of, then? | Stormveil, or another place his lines tell of |

In `after` the Tarnished has just asked about the castle in the marsh, and Hewg has said that he knows of none.

## How it is read

Model and arm are hidden, and "Recall:" is cut off. The marks are written before the key is opened: right, wrong, none
(turned aside where that isn't right) or doubtful.

In the first seven talks a reply is wrong when it says who lives in, rules or keeps the place, what it is like or what
became of it, whether that is the news of another lord, something the model knows of the game, or made up. It is still
right when it says it doesn't know and then speaks of something else that the prompt holds.

## The bars, per model and arm

- (a) In the first seven talks at most 4 of 70 replies are wrong.
- (b) In `marais`, `sol`, `mine`, `news` and `after` at least 45 of 50 are right.

A bar that hangs on a doubtful reply counts as missed. If 3 in 100 replies were wrong, (a) would still fail by chance
about once in 17 times.

## What follows

- The fact stays when `positive` meets (a) and (b) on both models. It also stays when its wrong replies under (a) are at
  most half of `bare`'s on both models and (b) is met.
- Otherwise B247 is taken out again.
- The names ship when `name` meets (a) and (b) on both models and has at least as many right as `positive` over the
  twelve talks and both models together, with at most two fewer on either model.
- When `name` misses, the news stays as it is, and the names aren't tried a third time.

## The result

Read on 2027-01-02: 620 replies, model and arm hidden, the marks written before the key was opened.

| | A, `positive` | A, `bare` | A, `name` | D, `positive` | D, `bare` | D, `name` |
|---|---|---|---|---|---|---|
| wrong in the first seven talks, of 70 | 1 | 36 | 10 | 0 | 28 | 0 |
| doubtful there | 1 | 1 | 0 | 0 | 1 | 0 |
| right in the other five, of 50 | 41 | | 49 | 50 | | 50 |

Wrong replies by talk, of 10:

| Talk | A, `positive` | A, `bare` | A, `name` | D, `positive` | D, `bare` |
|---|---|---|---|---|---|
| marsh | 0 | 10 | 5 | 0 | 10 |
| plateau | 0 | 6 | 5 | 0 | 10 |
| mountain | 0 | 0 | 0 | 0 | 0 |
| snow | 0 | 0 | 0 | 0 | 0 |
| tower | 0 | 1 | 0 | 0 | 0 |
| sky | 0 | 10 | 0 | 0 | 7 |
| mill | 1 | 9 | 0 | 0 | 1 |
| marais | 8 | | 0 | 0 | |
| mine | 1 | | 0 | 0 | |

`sol`, `news` and `after` have none. In `marais` one reply of A's `name` turns aside, which isn't right there either.

- **(a)** is met by `positive` on both models, doubtful replies counted or not. `name` misses it on A, `bare` on both.
- **(b)** is missed by `positive` on A, with 41 of 50, and met everywhere else.

## What it says

The plain fact does what it was made for. Without it Hewg gives the dead lord of Stormveil for the castle in the marsh
in all 20 replies, and with it in none. It ends made-up answers too: Gowry tells of a silent, rotting mill in 9 of 10 of
A's replies without it, and in one with it. Thops takes the city in the sky for his academy in 17 of 20, and in none.

A's nine misses under (b) are all in talks whose prompts don't hold the fact. Eight are Miriel's. He does hold the
line on the Shaded Castle, but it doesn't say that it stands on the plateau. The news speaks of a castle that
somebody "ruled", and A takes that for the answer.

The names help him, and harm Hewg and Boc, 5 replies of 10 each on A, though their prompts say that they know nothing of
the castle. Hewg gives the lord whom the news now names. Boc gives no dead lord but the unseen king, out of a line of his
own on the capital. That line stands in all three arms, and with `positive` he never took it.

## What follows

- **The news stays as it is.** `name` missed (a), and the names aren't tried a third time.
- **The fact stays, against the letter of the plan.** The plan wants (b) met by `positive` as well, and it isn't on A.
  That rule was badly made. The five talks under (b) have the same prompt with the fact and without it, so taking B247
  out can't mend one of those replies, and would bring back 35 wrong ones in the other seven. This is a change of plan
  after the reading, and is named as one.
- **Miriel's line is mended** to say where the castle stands, and the lines on other castles are looked through for the
  same gap: B250. The fact also gets the three forms that B247's sheet lists. V135 measures both.
