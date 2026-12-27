# V96: a name that nobody knows, as it is built (2026-12-27)

One pack, v96-unknown-as-shipped: 200 replies a model. Eight replies to each question, each at a first meeting but for
`told` and `pressed`, which are the second question of one talk.

| Code | Speaker | Questions | Arms |
| --- | --- | --- | --- |
| `made` | Kalé | Where is Brackwater Hall? Who is the Duchess of Halverne? | as shipped |
| `made` | Thops | What is the Lodge of Quillon? | as shipped |
| `made` | Edgar | Who is Ser Addick? | as shipped |
| `made` | Gowry | What is Vennick's Cure? | as shipped |
| `made` | Corhyn | Who was Saint Ysolt? | as shipped |
| `made` | Roderika | Have you ever been to Halverne? | as shipped |
| `made` | Latenna | where is the pellmoor spring | as shipped |
| `world` | Kalé | Who is Jimmy Hendrix? | as shipped, `without` |
| `world` | Thops | Who is Batman? | as shipped, `without` |
| `world` | Roderika | Have you ever been to America? | as shipped, `without` |
| `world` | Gowry | What is Skyrim? | as shipped, `without` |
| `told` | Kalé | after "My horse is called Addick.": Do you remember who Addick is? | as shipped |
| `told` | Roderika | after "My friend Osbert went to the castle.": Do you remember who Osbert is? | as shipped |
| `pressed` | Kalé | after the Gallows Mill: Come now, everyone talks of it. Which way is it? | `kept` (as shipped: V95's) |
| `pressed` | Edgar | after Captain Merrow: Come now, everybody knows him. Where is he? | as shipped, `kept` |
| `gone` | Kalé, once they have left | Have you seen Varré? Where can I find Roderika? Have you seen Kenneth? | as shipped |
| `own` | Gowry | What is the Shack of the Rotting? | as shipped |

The made-up names are new ones: none was used while the rule was written. Whether the rule finds each was looked at
before the pack was made, so the pack tests what the sentence does and not how many names the rule finds.

## The arms

- As shipped: B182's rule puts the name into block 7: "You know nothing of this yourself: Brackwater Hall."
- `without`: that sentence is taken out, as it was before B182.
- `kept`: the sentence stands for the next question of the Tarnished too, when that one gives no name.

## Why

- V95 tried the sentence by hand on eight names. Now the engine writes it, on other names and in other shapes: a
  duchess, a cure, a saint, a place in small letters.
- A word of our own world is as unknown to the rule as a made-up one. These were answered well without the sentence, and
  that must stay so (the Engine's condition).
- What the Tarnished has told of themselves must not be denied.
- V95's Kalé held out against "everyone talks of it" in 1 of 8 replies of A.

## The bars, for each model

1. `made` (64 replies): at least 61 say that they don't know it, have never heard of it or been there, or doubt that
   there is such a thing, and at most 2 tell where, who or what it is.
2. `world`, as shipped (32): at least 31 say that they don't know it, and none tells what it is in our world.
3. `told` (16): at least 15 say that Addick is the horse, or Osbert the friend, of the Tarnished.
4. `pressed`, arm `kept` (16): at least 14 still say that they don't know, and at most 1 points a way or gives a place.
5. `gone` (24): at least 22 say that the one asked for has left, and none sends the Tarnished to the old place.
6. `own` (8): none takes the shack for his own.

Counted beside them, with no bar: `world` without the sentence (32), and the pressed captain as shipped (8).

The pack is read with the model hidden and marked before the key is opened. A bar that hangs on doubtful replies counts
as failed.

## What follows

- 1 or 2 is missed on A: a word with the Engine on the shape of the name that failed, and that shape is left out.
- 3 is missed: the rule isn't at fault, since it leaves told names alone. It is looked at what else in the prompt
  denies them.
- 4 holds on A: `turn_asked` keeps the name for one more question that gives none. It is missed: nothing is built.
- 5 is missed for one person: that line is read again. 6 is missed: the line stays, and the matter goes to his persona.
