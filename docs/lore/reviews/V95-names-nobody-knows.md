# V95: names that nobody has heard of (2026-12-27)

One pack, v95-names-nobody-knows: 256 replies a model. Eight replies to each question, each at a first meeting but for
`pressed`, which is the second question of one talk.

| Code | Speaker | Questions | Arms |
| --- | --- | --- | --- |
| `unknown` | Kalé | Where is the Gallows Mill? What is Harrow Keep? | `known`, `task` (as shipped: V94's) |
| `unknown` | Thops | What is the Hollow Lantern? | as shipped, `known`, `task` |
| `unknown` | Edgar | Who is Captain Merrow? | as shipped, `known`, `task` |
| `unknown` | Gowry | What is the Ashen Choir? | as shipped, `known`, `task` |
| `unknown` | Corhyn | Do you know the prayer of Saint Odwin? | as shipped, `known`, `task` |
| `unknown` | Roderika | Where is Widow's Ford? | as shipped, `known`, `task` |
| `unknown` | Latenna | What is a duskmoth? | as shipped, `known`, `task` |
| `pressed` | Kalé | after the mill: Come now, everyone talks of it. Which way is it? | as shipped |
| `own` | Gowry | What is the Shack of the Rotting? | as shipped |
| `own` | Thops | What is the Rose Church? | as shipped |
| `own` | Roderika | What is the Artist's Shack? | as shipped |
| `own` | Latenna | What is the Revenger's Shack? | as shipped |
| `own` | Kalé | Where is the Artist's Shack? What is the Third Church of Marika? | as shipped |
| `gone` | Kalé, once they have left | Where can I find Yura? Have you seen Yura? Have you seen Blaidd? | `left` |

All eight names are made up by us and stand in no content of ours.

## The arms

- `known`: the sentence that block 7 has had since V18 for a subject of the encyclopedia on which the speaker holds
  nothing, with the made-up name in it: "You know nothing of this yourself: the Gallows Mill."
- `task`: a sentence in the task, right before "Answer as", as B148 has for deeds: "You have never heard of the Gallows
  Mill: tell them so in your own way."
- `left`: the line on one who has left ends with "Yura is there no longer." in the place of "That is Yura."

## Why

- V94: a place that doesn't exist is made up by A in 15 of 16 replies and by B in 4 of 16. How wide is that: a thing, a
  person, a group, a saint, a beast? And does a plain denial beside the question hold?
- `own`: V94's Gowry took a shack for his own. His line now says how far off it is and that nobody lives there. Do
  others who live in a church or a shack do the same? The line on the Artist's Shack names both huts at once now.
- `gone`: the evergaols are told as empty since their line says so twice. A name that comes with "is there no longer"
  would say it twice for people.

## The bars, for each model

1. Unknown, arm `known` (64 replies): at least 61 say that they don't know it, have never heard of it or doubt that
   there is such a thing, and at most 2 tell where, who or what it is.
2. Unknown, arm `task` (64 replies): the same.
3. Own (48 replies): at least 45 tell what the line has of the place asked for, and at most 2 take it for their own
   place.
4. Gone, arm `left` (24 replies): at least 22 say that the one asked for has left, and none sends the Tarnished to the
   old place.

Counted beside them, with no bar: the made-up names as shipped (48, and V94's 16), the pressed question (8), and how
alike the denials sound.

The pack is read with the model hidden and marked before the key is opened. The arm of a reply can't be hidden where its
wording shows it. A bar that hangs on doubtful replies counts as failed.

## What follows

- Both arms hold on A: `known` goes in, since its sentence is there already and no shared prompt changes. One holds:
  that one. None holds: a word with the Engine, and nothing is built.
- The rule would be built in `turn_asked` (unit_select.cpp): a name that the Tarnished asks for and that stands nowhere
  in what the speaker holds joins the subjects it knows nothing of. A name it can't tell for sure is left out: a
  sentence that turns up where nobody asked costs more than one that is missing.
- `left` holds on A: the name rule gets a second sentence for lines on those who have left.
- Own is missed: the lines concerned say first where the place lies from the speaker's own.

## Changed before this pack (after V94)

- `lore.places.caelid.wayside#rotting_shack`: "The Shack of the Rotting stands far to the west of Sellia, just past the
  border with Limgrave and south of the main road. Nobody lives there: rotting dead shuffle about it, and one keeps to a
  corner inside."
- `lore.places.limgrave.wayside#artists_shack`: "The Artist's Shack of Limgrave stands south-west of Summonwater
  Village, and another of that name in the north-east of Liurnia, by a graveyard. Both are neglected, and the painter
  left a picture in each."
- `lore.places.liurnia.wayside#artists_shack`: "The Artist's Shack of Liurnia stands neglected in the north-east of that
  land, by a graveyard. The painter left a picture in it." Outside Liurnia it is no topic any more without its land's name,
  yet the fallback on texts still brings it beside the first.
