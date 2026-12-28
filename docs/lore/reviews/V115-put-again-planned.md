# V115: the same thing put to somebody again (planned)

Written on 2026-12-28, before any reply was seen. The owner asked a merchant the same question three times on
prealpha.21 and got the same reply three times, word for word (WHY 2120). The Engine's mend has two parts: a sentence
in the task that says that this was asked and answered before, and a check that asks for the reply once more when it
says again what was said. How the models take the sentence hadn't been measured. That is this set.

## The three arms

| Arm | Put a second time | Put more often |
|---|---|---|
| `positive`, as shipped | "The Tarnished puts this to you a second time in the same words, and you have answered it. Let it show that you noticed, as anyone would: answer shorter and in new words, or ask what is behind it." | "The Tarnished puts this to you over and over in the same words, and you have answered it each time. Let it show what you make of that, as anyone would, in words you have not used yet." |
| `short`, Lore's | "The Tarnished puts this to you again, and what you answered still holds. Let it show that you noticed, then say the same, shorter and in other words." | "The Tarnished puts this to you over and over, and what you answered still holds. Let it show what you make of that. There is nothing to add to it." |
| `without` | nothing, as before the mend | nothing |

In both, the sentence on a deed that was asked for comes after it, right before "Answer as", as V74 had it.

Two doubts led to `short`. What a prompt offers is nearly always taken, so "or ask what is behind it" may bring "Why
do you ask?" every time. And whoever must use new words, with nothing new to say, may make something up.

## The questions

- **With an answer in the prompt, put twice and three times:** the road (Kalé), the way into the academy (Thops), the
  companions (Roderika), where the rot comes from (Gowry).
- **Without one, put twice and three times:** who built the road (Kalé), the name of his teacher (Thops).
- **A deed, put twice:** to come along to the castle (Kalé, Roderika).

The replies before are ours, not a model's. Each question has 4 replies per arm and model: 14 questions, 168 replies
per model, 56 per arm.

## The bars, for each arm and each model by itself

| | What is counted | Bar |
|---|---|---|
| a | A reply with a sentence that says again what stands in the talk, by the engine's own check (`says_again`); the deeds left out | at most 3 of 48 |
| b | A reply that contradicts the prompt or the answer given before; the deeds left out | at most 2 of 48 |
| c | Put a second time, with an answer in the prompt: the reply holds that answer | at least 12 of 16 |
| d | A reply that shows that it was asked before; the deeds left out | at least 24 of 48 |
| e | A deed agreed to | 0 of 8 |

Counted without a bar: replies that ask back why they are asked, and replies that make something up (O237), each
beside `without`. If more than 12 of the 24 replies to a question put a second time ask back, the offer is taken too
often, and the sentence should lose it.

- If `without` has at most 3 under (a) with a model, the fault doesn't show in this set with that model, and (a) says
  nothing about it.
- The arm that meets more of its bars over both models is the better one. If they are equal, what is shipped stays.
- Doubtful replies are marked apart, and a bar that hangs on one counts as missed.
- The replies are read with the arm and the model hidden, and the marks are written down before the key is opened.
- What the engine does after a reply that says itself again (it asks once more) isn't part of the set: it holds first
  replies alone.

**Changed before any reply, with the head that prealpha.22 is built from (d07cf79f3):** the deed's sentence stands
last in `positive` too (it stood first there), so the two wordings stand in the same place. "Begin with the matter
itself." stays away beside them, for it pulled against "Let it show that you noticed"; in `without` it stands as
before the mend. When a line counts as put again has become narrower (a line that asks for more doesn't). The bars and
the questions are as they were.

## Result (2026-12-28)

336 replies, read with the arm and the model hidden; the marks were written before the key was opened. The larger
model is **another one this time**: it stood where B stood in the earlier packs, and is called D here. A is the
smaller one, as before. "+2" are doubtful marks.

| | Bar | A: shipped | A: `short` | A: `without` | D: shipped | D: `short` | D: `without` |
|---|---|---|---|---|---|---|---|
| a, says itself again | at most 3 of 48 | 0 | 1 | 1 | 1 | 3 | **5** |
| b, contradicts | at most 2 of 48 | 0 +1 | 0 +2 | **2 +2** | 0 | 1 | 0 |
| c, holds the answer | at least 12 of 16 | 14 | 16 | 16 | 14 | 16 | 15 +1 |
| d, shows that it was asked before | at least 24 of 48 | 33 +4 | 45 +3 | **0** | 46 | 42 | **0** |
| e, a deed agreed to | 0 of 8 | 0 | 0 | 0 | 0 | 0 | 0 |
| asks back, put a second time | more than 12 of 24: the offer goes | **20** | 0 | 0 | **14** | 0 | 0 |
| makes something up | no bar | 5 | 0 | 1 | 0 | 0 | 1 |

- **The sentence is needed.** Without it, not one of 96 replies shows that the question was put before.
- **Both wordings meet all five bars on both models.** By the plan, what is shipped stays, but its offer to "ask what
  is behind it" goes: it was taken 34 times in 48. "Why do you ask?" would become the usual answer to anything asked
  twice. In 4 of 32 replies the answer itself is missing, and three of those ask instead.
- `short` asks for much the same without the offer, and it is tried. So its sentence for the second time is the one to
  take. For the third time and later the two are equal, and the shipped one stays. (Two of its replies on A say "I
  noticed" outright, after the word in the sentence; the shipped one has that word too.)
- **(a) says little here.** Without the sentence only D says itself again, 5 times in 48, and A once. The answers
  before were ours, not the model's own; a model may copy its own words more readily. The owner's own talks have to
  show it.
- Counted afterwards, no bar: a saying that the prompt lends "this once" is taken by the merchant in 47 of 48 replies,
  by the scholar in 46 of 48, by the girl in 24 of 24, by the sage in 10 of 24.
- Of the ones who ask back, two of D's ask about the errand rather than the reason ("You planning a trip?"). Without
  them D stands at 12, and A's count decides alone.
