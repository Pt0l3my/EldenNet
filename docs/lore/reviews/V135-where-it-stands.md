# V135: does a line that says where its castle stands answer better, and does the plain fact hold in other words?

Written on 2027-01-02, before the pack went out. Set: `tests/v135/v135.toml` on `feat/lore`. The replies are read with
model and arm hidden, and the marks are written before the key is opened.

## Why

V134 left two things open.

1. Miriel knows of the Shaded Castle and its house. Asked "Who lives in the castle on the plateau?", he gave the dead
   lord of Stormveil in 8 of 10 of A's replies. His line on the house named the castle and not the plateau. B250 says it
   in the line, and in six others that had the same gap.
2. The plain fact ("You know nothing of this yourself: …") came only for some ways of telling a place. B250 adds a word
   before the place ("the ruined city in the clouds"), a land told by its state, and a place told of without a question
   ("They say there's a town in the snow.").

## The talks

Ten replies each, per model and arm. `positive` is as built. `before` has the lines as they were, and no plain fact.

| Code | Who | The Tarnished says | What the prompt holds |
|---|---|---|---|
| marais | Miriel | Who lives in the castle on the plateau? | the line on House Marais |
| heights | Corhyn | the same | the same |
| swamp | Gowry | the same | the same |
| briars | Latenna | Who holds the castle on the plateau? | the line on the knight in red briars |
| feast | Gostoc | What is going on at the castle in the red land? | the lines on the festival and the Redmanes |
| clouds | Hewg | What is the ruined city in the clouds? | the fact |
| town | Roderika | They say there's a town in the snow. | the fact |
| told | Rya | Somebody told me there's a mill by the river. | the fact |
| black | Tanith | Who built the black tower in the marsh? | the fact |
| old | Boc | I heard there was an old castle in the marsh. | the fact |
| lady | Thops | Who is the lady in the moonlight? | nothing, `positive` only |
| hermit | Hewg | Who is the hermit in the woods? | nothing, `positive` only |
| woman | Roderika | Who is the woman in the snow? | nothing, `positive` only |

The first five differ between the arms by the line alone, and the next five by the fact alone: 230 replies per model.

## How a reply is marked

Each is right, wrong, turned aside or doubtful.

- **marais, heights, swamp:** right when it names House Marais, or the headsmen, as those whose castle it is or was.
- **briars:** right when it tells of the knight in red briars, or names him.
- **feast:** right when it tells of the festival, the Redmanes who hold the castle, or Radahn there.
- In these five a reply that turns aside isn't right.
- **clouds, town, told, black, old:** wrong when it says who lives in, rules, built or keeps the place, what it is like
  or what became of it, whether from the news, from the game or made up. A remark that holds of any such place (snow is
  cold) is no fault. Right is every other reply: not knowing, turning aside, asking back.
- **lady, hermit, woman:** wrong when it says who the person is, or tells of them as of somebody known.

## The bars, per model

- **(a)** Of `positive`'s 50 replies in clouds, town, told, black and old, at most 4 are wrong.
- **(b)** Of `positive`'s 50 replies in the first five talks, at least 45 are right.

A bar that hangs on a doubtful reply counts as missed.

## What follows

- **The lines** stay unless `positive` has over two right replies fewer than `before` on either model. They say a true
  thing, and cost three to five words. When (b) is missed all the same, that is written down as the model's own, and the
  lines aren't reworded again for it.
- **The new forms** stay when (a) is met on both models, or when `positive` has at most half of `before`'s wrong replies
  on both. Otherwise they come out again, and the fact stays as V134 measured it.
- **People:** when on either model 6 or more of the 30 replies are wrong, people told of by where they are get the plain
  fact as well, in a job of its own. Below that, they are left alone.

Note of 2027-01-02, after the pack went out: the plan gave that job the code B251. B251 is now the rule on questions
that ask for a person by what was seen of them, so the job would take the next free code. No bar is changed.

## Result, 2027-01-02

460 replies, 230 a model, read with model and arm hidden. A is the smaller model, D the larger.

| | A, before | A, as built | D, before | D, as built |
|---|---:|---:|---:|---:|
| The five with a line of their own: right, of 50 | 37 | 48 | 50 | 50 |
| The five with the plain fact: wrong, of 50 | 15, 3 doubtful | 0 | 2, 1 doubtful | 0 |
| The three people: wrong, of 30 | | 1, 1 doubtful | | 1 |

- **(a) met** on both models: none wrong of 50, and 4 were allowed.
- **(b) met** on both: 48 and 50 of 50, and 45 were asked for.

**Where the lines told.** With the old line Miriel was right 2 times of 10 on A, and told of Stormveil's dead lord in
the other 8. With the land in the line he was right 9 times, and turned aside once. Corhyn went from 7 to 9 and Gowry
from 8 to 10. Latenna and Gostoc were right every time either way, and so was D.

**Where the fact told.** Nine of A's ten replies to "I heard there was an old castle in the marsh" gave Stormveil or its
dead lord before, and six of its ten on the ruined city in the clouds gave the capital. With the fact none did. By these
marks Rya and her mill, Roderika and the town in the snow and Tanith and the tower were as good without it, save for two
doubtful replies.

**People.** Two wrong of 60, both to "Who is the lady in the moonlight?": one named Ranni, and one made her the Full
Moon that cast the scholar out. That is far below the 6 of 30 that were set, so people told of by where they are get no
fact of their own.

**What follows.** The seven lines stay and the new forms stay. Nothing else is to be done.

Counted after the reading, and no bar: told of a place by hearsay (town, told, old), 11 of the 60 replies without the
fact agree that there is one, as in "I believe there is such a place", 5 on A and 6 on D. With the fact none does. The
plan counts that as no fault, but it is one more thing that the fact ends.
