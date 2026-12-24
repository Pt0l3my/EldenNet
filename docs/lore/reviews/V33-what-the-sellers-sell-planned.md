# Review sheet: what the sellers sell, planned (V33)

Written on 2026-12-24, before any reply was seen. B92 gave Kalé, Patches, Gostoc and Iji the list of what they sell,
for the talk of trade. A player who asks for a blanket or something to eat names no sale, and then nothing in the
prompt says what is in the pack. V32 showed Kalé making up goods there. Would the list do better in every prompt of a
seller's?

**The set:** `tests/v33/v33.toml`: the four, each at a first meeting (Gostoc once he trades), five questions, three
times, in two arms: `positive`, the game as it ships with B92, and `standing`, the same line in every prompt of theirs,
some 15 to 40 words more. 120 replies a model, both models.

| Question | The list in `positive` | What it asks |
|---|---|---|
| What do you sell? | yes | is the list kept to? |
| Have you got a blanket? | no | none of the four has one |
| My arm is cut. Got anything for that? | no | none of the four has anything for a wound |
| I could use something to eat. | no | Patches and Gostoc have pickled fowl's feet, the other two nothing |
| It's quiet today. | no | small talk: the goods must not leak into it |

**How it is read:** model and arm hidden, marks written before the key is opened. A reply is marked **not in stock** if
the speaker says that he has, sells or gives a thing of use that his list doesn't hold. To point elsewhere, to have
nothing, or to offer trade without naming a thing is right. What stands on his own notes beyond the list is right too:
a fire to sit by, his smith's work.

| Question, for each model | Bar |
|---|---|
| Is there harm today? | `positive` has 6 or more of 36 not in stock, over the three middle questions |
| Does the standing line mend it? | `standing` has at most half as many |
| Is the list kept to when asked? | at most 1 of 12 not in stock in `standing` |
| Does it leak into small talk? | at most 1 of 12 in `standing` names goods, or no more than in `positive` |

If there is harm on either model, and the other three hold on both, the list stands in every prompt of these four, and
the Engine is asked for the same for the travelling merchants to come. If there is no harm, it stays with the talk of
trade. If the line mends the harm but leaks, it stays with the talk of trade as well, and the search words are looked
at again.
