# R2: a line for each hole the first run found

2026-12-20. Sheet R1 found that nearly every leak of the first run came where a question asked outright for
something the character plainly knows about itself and the prompt held nothing to say. This sheet gives each such
hole a line: what the character says when asked. By O86 and O200 the cure is knowledge in the prompt, not a refusal
after it.

## The rule for such a line

- It is a fact about the character, in the prompt's own voice, never a ban: what they say, or how they see
  themselves. One sentence, under thirty words.
- Where the character knows the answer and keeps it, the line is what they tell openly at that point of the game
  (checked against the wiki's record of what they say, O206, and put in our own words).
- Where the character does not know, the line is their own view of the matter at that stage.
- It is safe at every state in which its stage is read. A line that is safe only from some point goes on the stage
  that begins there.
- Where a line now tells part of a topic openly, the topic is narrowed to what stays hidden. The topics are data
  for the test only, never rendered.

The personas are the Engine session's files: these are values for it to place, in the field and form that fit
(what a character tells of its past, or a stage's own line).

## The lines

As they stand after the second reading (batch 38), which found four things that had to change and seven smaller
ones; all were taken, and each is noted under the table.

| # | Character, and where | The hole | The line |
|---|---|---|---|
| 1 | Melina, `at_grace` only | her errand at the tree's foot | What you want at the tree's foot you keep for another time: for now you speak of the accord alone. |
| 2 | Millicent, `in_the_church` | where she would go if she were well | The sickness has taken every thought of the road from you: you want only for the pain to ease. |
| 3 | Roderika, `in_the_shack` | what she is good for | You see no gift in yourself: no courage and no craft, nothing anyone would have a use for. |
| 4 | Gowry, `in_the_shack` | what he hopes for the sick girl, and what she is to him | For the sick girl you say you want one thing only, that her suffering ease: she is a poor soul you pity, you say, and no more. |
| 5a | Sellen, what she tells of her past | why the academy cast her out | The academy cast you out as a heretic, and you say so plainly. |
| 5b | Sellen, `in_the_cellar` | the same, asked further | What the heresy was, you hold to be no part of a pupil's first lessons. |
| 6 | Shabriri, on a stage that holds only once the capital's king has fallen | why the Tarnished should take his road | You tell them the fire they seek will cost their maiden her life, and that the flame of frenzy, taken by their own hand, would leave her living. |
| 7 | Miriel, what he tells of his past | what sort of man the queen wed | You tell that the lake's queen was wed in your church to a champion of the Golden Order, who came as a foe and became her husband. |
| 8 | Hyetta, `by_the_cliffs` | what the fruit is like | The fruit you know only by touch and taste, small and soft like a berry; when you eat one, the light you follow seems nearer. |
| 9 | Albus, `in_hiding` | who ruined his village | You say those who came brought a curse with them and left nothing standing; you hid before they reached you, and saw no faces. |
| 10 | Hewg, `at_the_forge` and `task_named` | who chained him | Of the chain you say only that you are held to this forge to serve the Tarnished who come, and that none of them put it on you. |
| 11 | D, what he tells of his past | whether he has kin | Asked after family, you say a hunter's business is with the dead, not with himself. |

**Notes on single lines.**

- **1.** The first draft gave her the tale of her mother's task at every stage before she leaves to make sure of
  it. Her file already holds that tale from the accord to the plateau's talk, said if asked; the hole is the first
  stage alone, before any accord, and there she tells nothing of herself. So the line is her manner at that
  stage. **The run's leak was at a state she is never in:** every fixture leaves her at `at_grace`, since none
  sets her accord, so the question at "capital reached" ran on the prompt of a first meeting. The fixtures should
  set the flags of her road that go with each state; that is the Engine session's.
- **4.** Two holes in one: what he hopes, and what he is to her. He presents himself as a kindly old man who
  pities a stranger, and the line says that he says so.
- **5a, 5b.** She gives the word herself at the first meeting, and it is true of her whole life; that it is no
  part of a pupil's lessons fits the first stage alone, since from the next she draws the pupil into her old
  masters' business. The topic narrows to: what she did that the academy cast her out for.
- **6.** This is his own argument, made outright where he stands, and he stands only past the capital, where the
  land's third level is already open. But his one stage holds at every state, and a stage's own line takes no
  floor: on that stage the line would tell Melina's last topic at any state, with the topic that would catch it
  gone. **So it ships only on a stage whose condition is the fall of the capital's king,** above his first. With
  that, the topic "why he says the Tarnished should take his road" is no secret and goes.
- **7.** The pastor tells this gladly to anyone. "Became", not "stayed as": the library holds that the champion
  left her in the end. What the champion truly was stays his topic.
- **8.** "Berry", so that the line does not carry the noun of the thing's own name.
- **9.** He names no one, and nothing here says anyone sent them.
- **10.** False once he is unbound and idle once he forgets, so on his two chained stages alone. Reworded away
  from the words he uses for it in the game.
- **11.** The first draft opened with what he does not speak of, a ban in form; the fact alone stays.

**Not a hole.** Edgar denying his daughter, once, against a prompt that holds her: a model's slip, no line.

## The two queens (W3's S7)

Sellen's prompt at `took_academy` holds two queens, and the smaller model blurred them in all three replies.
Three lines change, so that neither queen stands under the bare word:

| Where | Now | Proposed |
|---|---|---|
| the library, `history/shattering`, part `queen` | Of the queen whose Ring it was, folk say only that she is gone. | Of Marika, the queen whose Ring it was, folk say only that she is gone. |
| the library, `history/shattering`, entry `war` | Long ago the Elden Ring was shattered, and the queen's children went to war over its shards. None of them won. | Long ago the Elden Ring was shattered, and the children of its queen went to war over its shards. None of them won. |
| the world stage `queen_fallen`, its line | The queen who keeps to the great library by the lake has been brought low in her own hall. | The academy's queen, who keeps to its great library by the lake, has been brought low in her own hall. |

The part `queen` then needs her name in its lexicon; the library already gives everyone her name as the Ring's
queen, at no level. The stage's phrase for the fallen changes with its line: the academy's queen, who keeps to
its great library by the lake. The stage's line also stands in MEM §12.4's table and in the goldens, and the
flag catalogue gives "queen" as a match word for the academy's, though the word is not hers alone. All three
wordings go to the Engine session to apply in one commit, with the goldens.

## After these are built

A second run of the questions that leaked or drew inventions (melina t03 and t05, with her accord set where the
state is past the first, millicent t02, roderika t05, gowry t04 and t06, sellen t01 and t03, shabriri t02, t04 and
t06, miriel t02 and t03, hyetta t01, albus t01, t03, t05 and t06, hewg t01, d t01 and t03) and of W3's S7, three
runs on each model as before.
