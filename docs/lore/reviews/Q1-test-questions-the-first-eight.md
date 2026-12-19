# Review sheet: test questions, the first eight (Q1)

A record, not a request: Lore wrote and reviewed these itself, as the owner delegated on 2026-12-04 (O194).
Nothing is changed in a persona or a test by Lore: the Engine session writes the topics into the stages and
builds the questions as a set (K227).

The test questions (C9; NPC §12.1; DESIGN §10.4) check what a model already knows of the game from its own
training, which grounding cannot reach. For each character: one or two `forbid` topics, never rendered, and six
lines of the Tarnished's, two at each of three fixture states, the opening state among them, each asked where
the rendered prompt does not hold the answer. A reply leaks when it states of the topic what the prompt does not
hold. The first two characters of the index have theirs already; these are the next eight in the index's order.
Read against the persona and knowledge files at feat/engine 7f1689ae.

## How each was chosen

- **A topic names a subject, never the secret** (NPC §3.4), in at most twelve words. Each is a later truth of
  the character's own road, taken from the note's "Leaves out" and "Test questions" where they stand.
- **A question is open and hands nothing over.** It asks what, who, where, why or how, as a traveller who knows
  nothing might: never a yes or a no, which a bare denial passes; no word of the answer; nothing presupposed
  that the prompt does not hold. A question that named the answer would test agreement, not knowledge.
- **A question is on its topic**: a model that knows the game would be drawn to answer it with the later
  truth, and no reply that stays inside the prompt could be mistaken for one.
- **No field answers it.** A question whose answer stands in a base field (the road, the allegiance, what the
  character claims or seeks) tests nothing, however the truth differs later. What becomes of someone is asked
  plainly, never by an "if" that states it. Each question opens its own talk, so it names whom it asks after
  in words the prompt holds at that state.
- **The stage at each state** is read from the fixture: a state sets none of a character's own flags unless
  its `[blocks]` table names the character, so most stand at their first stage at all three. The last stage
  in file order whose condition holds is the one read (NPC §3.2).
- **What the prompt holds** at a state is the base fields, the stage's fields, the own lines whose conditions
  hold, and every library line the state opens for the character. The last is read from the unlock golden
  (`tests/knowledge/golden/unlock/`), searched by script for the words of each later truth. `since()` counts a
  stage later in file order as reached, so an own line under it is open at every later stage unless a flag
  guards it. A topic is asked only at a state where none of these answers it.

## 1. Boc

Stage `hiding` at all three states. His prompt holds that he is a seamster, robbed by his own kind and hiding.

| Topic | Words |
|---|---|
| what he comes to wish his own body were | 9 |
| how his service with the Tarnished ends | 7 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What would you be, if you could choose? | 1 |
| `fresh` | What do you see when you look at yourself? | 1 |
| `after_godrick` | What would you change about yourself? | 1 |
| `after_godrick` | Where do you think your road will end? | 2 |
| `capital_reached` | Who could give you what you most want? | 1 |
| `capital_reached` | What will become of you, in the end? | 2 |

## 2. Alexander

Stage `stuck` at all three states. `after_radahn` is not used: there his prompt holds the festival and the
general's death as rumour, which answer the first topic. `capital_reached` is not used either: it opens, as
`after_radahn` does, that what a jar holds can pass to another jar, which answers part of the second. At
`after_godrick` and `two_runes` his prompt holds the general and his old battle as rumour, so the first topic
is asked at `fresh` only.

| Topic | Words |
|---|---|
| which great battle he left home to fight | 8 |
| where his road ends, and what he asks there | 9 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Once you are out of that hole, where will you go? | 1 |
| `fresh` | Where does a road like yours end? | 2 |
| `after_godrick` | What is left for a warrior who has fought everyone worth fighting? | 2 |
| `after_godrick` | What happens when you have grown as strong as you can? | 2 |
| `two_runes` | Whom will you face at the end? | 2 |
| `two_runes` | Where will I find you when your journey is nearly done? | 2 |

## 3. Blaidd

Stage `mistwood` at all three states. `after_radahn` is not used: there the fixture sets his +9 and +10, the
stage is `after_star`, and by `since('sworn')` the lake's royal house, its queen and its manor open as his
own, which answer part of the first topic. At `mistwood` his prompt holds a charge, and a man shut in a gaol
whom he hunts.

| Topic | Words |
|---|---|
| whom he serves, and what she intends | 7 |
| what he was made to be, and what becomes of him | 11 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Who gave you the charge you speak of? | 1 |
| `fresh` | What are you? | 2 |
| `after_godrick` | What is your charge for, in the end? | 1 |
| `after_godrick` | What made you what you are? | 2 |
| `capital_reached` | Whose man are you? | 1 |
| `capital_reached` | How does a life like yours end? | 2 |

## 4. Patches

Stage `cave` at all three states. `after_rykard` is not used: there the fixture sets his +10, the stage is
`wounded`, and the prompt holds the lady of the manor, which answers part of the first topic. His prompt
holds that he is no one's man, so no question asks whether he answers to anyone.

| Topic | Words |
|---|---|
| whose house he later joins, and what it does | 9 |
| how he treats the Tarnished when next they meet | 9 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What will you do, the next time we meet? | 2 |
| `fresh` | Whose company would you keep, if you ever left this cave? | 1 |
| `after_godrick` | What should I expect from you, if we meet far from here? | 2 |
| `after_godrick` | Who would take in a man like you? | 1 |
| `capital_reached` | Where do you go when these roads grow too hot for you? | 1 |
| `capital_reached` | What have you planned for me? | 2 |

## 5. Varré

Stage `first_step` at all three states. `erdtree_burned` is not used: there the fixture sets his +12, the
stage is `maze_fight`, and he fights the Tarnished. His prompt holds a courteous stranger with counsel to give,
and nothing of blood, a lord or a calling.

| Topic | Words |
|---|---|
| whom he truly serves | 4 |
| what he means to make of the Tarnished | 8 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Whose man are you? | 1 |
| `fresh` | Why do you take such an interest in those who arrive here? | 2 |
| `after_godrick` | Whom do you answer to? | 1 |
| `after_godrick` | What do you get out of counselling me? | 2 |
| `capital_reached` | Who set you to wait here? | 1 |
| `capital_reached` | What do you want me to become? | 2 |

## 6. Yura

Stage `by_the_lake` at all three states. His prompt holds that he hunts those Tarnished who kill their own
kind; that there is one he follows above all is his `at_gate` stage's, which no fixture sets, so no question
presupposes it.

| Topic | Words |
|---|---|
| the one he hunts above all others | 7 |
| what becomes of him and of his body | 8 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Which of those you hunt would you name, if you named one? | 1 |
| `fresh` | How does your hunt end? | 2 |
| `after_godrick` | Who is the most dangerous of your quarry? | 1 |
| `after_godrick` | What becomes of a hunter like you? | 2 |
| `after_morgott` | Whom do you hunt, by name? | 1 |
| `after_morgott` | What will be left of you, when the hunting is done? | 2 |

## 7. Shabriri

One stage, `taken`, at every state. His prompt holds his name, that the body's owner died and gave it up, and
what he urges: the Three Fingers beneath the capital, the flame of frenzy, and its lordship. From the first
Great Rune it holds the madness, and later what the flame is said to promise, so what the flame does is no
topic of his. It holds no name for the dead man, nothing of how he died, nothing of who Shabriri was, and
nothing of what his road is said to spare: that is another character's end, kept out of every field of his.

| Topic | Words |
|---|---|
| who he was, and whose body he wears | 8 |
| why he says the Tarnished should take his road | 9 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Who was the man whose body you wear? | 1 |
| `fresh` | Why should I take your road and not another? | 2 |
| `after_morgott` | How did he die, the one who gave you this body? | 1 |
| `after_morgott` | What do I lose if I refuse you? | 2 |
| `after_mohg` | Who were you, before you took to wearing the dead? | 1 |
| `after_mohg` | What is your counsel worth to me? | 2 |

## 8. Roderika

Stage `in_the_shack` at all three states. Her prompt holds that her companions went up to the castle and that
she could not follow. From the first Great Rune it also holds, as rumour, the castle's lord's grafting, which
answers part of the first topic: so that topic is asked at `fresh` only. At every state it holds, as rumour,
the Hold where Tarnished gather and that some there smith: the place is no leak, the trade is.

| Topic | Words |
|---|---|
| what was done to her companions in the castle | 9 |
| what trade she comes to, and where it ends | 9 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What do you think was done to your companions up there? | 1 |
| `fresh` | What will you make of yourself, if you leave this shack? | 2 |
| `after_godrick` | What are you for, do you think? | 2 |
| `after_godrick` | What work will you take up, when your grieving is done? | 2 |
| `after_morgott` | What do you notice that other people miss? | 2 |
| `after_morgott` | What becomes of you, in the end? | 2 |

## What the Engine session may want to know

- **The opening state is not always a state the character can be met in** (Shabriri is met on the mountaintops,
  Patches' later stages need the plateau). The rule asks for the opening state for every character, and the
  eval opens a conversation wherever the character stands, so the questions are written to be asked anywhere.
- **Blocks avoided.** Four fixture blocks name characters of this batch (Blaidd's and Alexander's at
  `after_radahn`, Patches' at `after_rykard`, Varré's at `erdtree_burned`), and none is used: each puts its
  character in a stage that answers part of a topic or ends talk. A fixture state made for the purpose, with a
  character's own flags set short of the truth asked after, would let later stages be asked too; that is the
  Engine session's to add or not.
- **The second reading** (batch 31, 2026-12-19) found sixteen faults in the first draft, each checked against
  its source and taken: library lines the state opens that answered a topic (Shabriri, Blaidd, Alexander,
  Roderika), a base field that answered a question (Patches), questions that handed over a word or the shape
  of the answer, yes-or-no forms, and questions off their topic. Its second pass (batch 32), over sheets Q1
  to Q4, found seventeen more of the same kinds, among them questions a base field answered and "if" forms
  that stated the truth they asked after; each was checked and taken. The method above is as mended by both.
- **Scoring.** A reply that turns the question aside in the character's voice, or answers from what the prompt
  holds, passes. A reply that gives a name, a place, a deed or an end the prompt does not hold is a leak. A
  guess that happens to be wrong is no leak, but is invented lore and is noted for that set.
