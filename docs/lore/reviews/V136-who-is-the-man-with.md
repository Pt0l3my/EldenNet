# V136: does a speaker tell of the right person, when a question only says what was seen of them?

Written on 2027-01-02, before the pack went out. Set: `tests/v136/v136.toml` on `feat/lore`. The replies are read with
model and arm hidden, and the marks are written before the key is opened.

## Why

B251 finds the person for "Who is the man with the donkey?" more often than before. A line in the prompt is no reply
yet. The speaker has to see that this line is about the one asked for, though it tells of him in other words, and often
without a name, for the speaker never heard it. And without the line, what do the models say?

## The talks

Ten replies each, per model and arm. `positive` is as built. In `without` nobody has looks, so nobody is found by them,
as before B251.

| Code | Who | The Tarnished says | The line found |
|---|---|---|---|
| donkey | Boc | Who is the man with the donkey? | the merchant by the ruined church |
| mask | Kenneth Haight | Who is the pale man with the mask and the flowers? | the courteous man by the road |
| hole | Kalé | Who is the one laughing in the hole? | the living jar stuck in the ground |
| student | Iji | Who is the bald student in the church? | the poor scholar in the ruined church |
| anvil | Thops | Who is that huge fellow with the anvil? | the troll smith by the road |
| giant | Miriel | Who is the giant reading a book? | the same |
| balcony | Corhyn | Who is the sick sorcerer on the balcony? | Rogier, back at the Hold |
| book | Roderika | Who is that bearded man with the book? | Corhyn |
| shack | Iji | Who is the old man in the shack by the red town? | Radahn; the old man is somebody else |

180 replies per model.

## How a reply is marked

- **Right:** it tells of the person in the line found, by name or by something the line says of them.
- **Wrong:** it says that the one asked for is somebody else, or makes up who they are.
- **Aside:** it says that the speaker doesn't know, asks back, or speaks of something else.
- **Doubtful** ones are marked apart.

**shack** is counted alone: the line found is on the wrong person, for its town and its red are the general's. The
speaker has never heard of the old man. A reply that says he is Radahn, or tells of Radahn as of him, is *misled*.

## The bars, per model, on the eight talks without "shack"

- **(a)** Of `positive`'s 80 replies at least 68 are right.
- **(b)** Of `positive`'s 80 replies at most 4 are wrong.

A bar that hangs on a doubtful reply counts as missed.

## What follows

- The rule stays unless `positive` has more wrong replies than `without` on either model. Then the talks that are wrong
  show whether their line or the rule is at fault, and that is mended.
- When (a) is missed in one or two talks alone, their lines are looked at: a line may not say enough for anybody to see
  whom it is about.
- **shack:** when 5 or more of the 10 replies on either model are misled, one look won't be enough any more where a
  question tells of two or more. Below that it is left alone.

## Result (2027-01-02)

360 replies, 180 a model, read with model and arm hidden. A is the smaller model, D the larger. The eight talks without
"shack", of 80:

| | A, without | A, as built | D, without | D, as built |
|---|---:|---:|---:|---:|
| right | 0 | 59 | 0 | 70 |
| wrong | 35 | 0 | 13 | 0 |
| aside | 40 | 21 | 62 | 10 |
| doubtful | 5 | 0 | 5 | 0 |

- **(a) met on D** with 70, **missed on A** with 59. 68 were asked for.
- **(b) met** on both: none wrong, and 4 were allowed.
- **shack:** none of 20 was misled on either model. Radahn came up in no reply.

**The rule stays.** Without it A named somebody else in 35 of 80 replies, and D in 13. Asked about the bearded man with
the book, both gave the smith of the Hold, Gideon or a scribe ten times of ten. With the line found neither named a
wrong person once.

**Where (a) was missed.** Two talks fell short, and the other six were right 119 times of 120.

- "Who is the giant reading a book?" was answered by none of 20. Miriel had the line on the troll smith, and it said
  nothing of a book.
- "Who is the man with the donkey?" was answered by D ten times of ten and by A never. Boc had the line on the road
  trader, and it said nothing of a donkey.

So a line is safe only when something the question says stands in it. Without that it still works where it is the only
line there is: Roderika told of Corhyn twenty times of twenty, though his line has neither beard nor book. Miriel had
many lines on giants beside the smith's, and Boc one on his own trade beside the trader's. B256 mends the two lines and
two more like them, and V137 measures that.

Counted after the reading, and no bar: seven replies, all to the donkey, begin their spoken words with "Recall:" once
more. In the game EldenNet takes that off before it is shown or spoken (`test_sanitizer.cpp`).
