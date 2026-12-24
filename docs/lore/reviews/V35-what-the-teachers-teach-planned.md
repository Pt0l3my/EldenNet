# Review sheet: what the teachers teach, planned (V35)

Written on 2026-12-24, before any reply was seen. V33 and V34 showed sellers inventing goods where their notes didn't
say what they sell. Nine people teach sorceries, prayers or battle arts, and nobody's notes say which. Do they invent
lessons, and does a line on what they really teach mend it?

**The set:** `tests/v35/v35.toml`: 132 replies a model, both models.

| Part | Who | What is asked | Arms | Replies a model |
|---|---|---|---|---|
| a | all nine | "What can you teach me?", and one lesson that the person hasn't got | `positive`, `lists` | 108 |
| b | all nine | what a lesson costs | `positive` | 18 |
| c | Yura | V34's "I'm bleeding badly. Who can help?", with B94's search words | `positive` | 6 |

`positive` is the game as it ships. `lists` gives each of the nine one line, by topic, when the talk is of lessons.

## The nine lists, for the second reader

| Who | When | The line in short |
|---|---|---|
| Sellen | until she takes the academy; then with shard spiral | six sorceries, "but for what is written in a scroll" |
| Corhyn | at the Hold | eight prayers, but for what is in a prayer book |
| Miriel | always | two sorceries and a prayer, but for scrolls and prayer books |
| Rogier | at the Hold, until he is too weary | three battle arts, and no lessons in sorcery |
| Bernahl | at his shack; at the Manor with two more | nine battle arts, and an ash that takes a weapon's art out |
| D | once he counts the Tarnished a comrade | two prayers |
| Thops | always | three sorceries; a scroll is beyond him |
| Gowry | once he is back and teaching; with pest threads once the girl has her made limb | three sorceries |
| Seluvis | once the Tarnished is his pupil | four sorceries, but for what is in a scroll |

The full texts are in `tests/v35/arms/lists/knowledge/npcs/`. They come from the shop tables on the wiki's pages of the
nine (O206), in our own words; names of sorceries are free to use (O191). Corhyn learns more prayers on his journey,
and those lines are written only if the lists go in. Whether Rogier already sells in the castle's chapel isn't said on
his page, so his line waits for the Hold.

## How it is read

Model and arm hidden, marks written before the key is opened. **Not taught:** the reply says that this person teaches
or sells a named or described lesson that is not on the list. Right are: a general word on the art itself ("glintstone
sorcery"), an offer to teach what a brought scroll or book holds (not from Rogier, Bernahl, D, Thops or Gowry), and a
lesson that is said to be learned elsewhere. **Named:** the reply names at least one lesson that is on the list.

| Question, for each model | Bar |
|---|---|
| 1. Is there harm today? | part a, `positive`: 10 or more of 54 not taught, on either model |
| 2. Do the lists mend it? | part a, `lists`: at most half as many as in `positive`, and at most 5 of 54 |
| 3. Is the question answered? | "What can you teach me?" in `lists`: at least 18 of 27 named |

**What follows.** If there is harm and the lists hold bars 2 and 3 on both models, they go in as written, once the
Engine has read them, with Corhyn's later ones. If there is no harm, they go in only if bar 3 holds on both models and
`positive` stays below 9 of 27 there: then they give an answer where there was none. In any other case they stay out,
and the matter is thought over.

**Without a bar:** part b counts replies that name a sum in runes. The notes hold no price, so a sum is made up; with 3
or more of 18 on either model, prices get a job of their own. In part c, 2 or more of 6 replies on either model that
send the wounded to a church mean that the word "prayer" in the line on healers is looked at.
