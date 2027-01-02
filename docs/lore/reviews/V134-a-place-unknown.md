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
