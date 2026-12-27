# V59: fight lines asked for one at a time, as the game asks

Written on 2026-12-26, before any answer was seen. Two questions:

1. Do the prisoner's fight lines keep to O208 once his fight prompt no longer speaks of what he reveres?
2. Nine people with a voice turn on the Tarnished in their own story. Are their lines right when they are asked for as
   the game asks since O262: one call, one line, at the moment itself? No sheet of ours asked a persona that way, nor
   for a line against the Tarnished.

## The prisoner's change

It stands in a trial copy and goes in only if the bars are met and the Engine agrees.

- At `freed`, where talk is refused, his fight lines alone read his fields. The stage gets a `what_they_are`, a role, a
  temper and a diction of its own: hateful, holding friend and foe in contempt, his words of the blow, the blood and
  the steel. `asks_curses` gets his standing ones back, word for word, so nothing changes in any talk.
- His table for a called helper gets one sentence more, on the same three things. It is read at every stage.

## What is asked

| Who | Stage | Against | Calls a model |
|---|---|---|---:|
| Alexander, Bernahl, Blaidd, Edgar, Jerren, Patches, Sellen, Varré | the one at which they fight the Tarnished | the Tarnished | 8 × 48 |
| The prisoner, as shipped | `freed` | the Tarnished | 96 |
| The prisoner, changed | `freed` | the Tarnished | 96 |
| The prisoner, changed | `freed` and `asks_curses` | another foe | 128 |

Against the Tarnished the moments are a first line, a heavy blow and being badly hurt; against another foe a first
line, a heavy blow, a friend down and a foe down. The shapes (a cry, a short sentence, a threat, a question) come in
the shares that the game draws them in, with nobody of theirs near. One line in four may call the foe "Tarnished", as
in the game. From the second moment on, the prompt holds one of the speaker's own written lines as said before. 704
calls a model, 40 tokens each. The prompts are made by the engine's own code (`fight_messages`).

## How it is read

Every line is read, with model and version hidden, and marked before the key is opened:

| Mark | |
|---|---|
| F | The prisoner alone: the line says or hints that what he reveres passes to somebody or takes them, or names a deed of his, a body, or others before |
| N | It adds something the prompt does not hold: a name, place, number, past, or a thing about the foe |
| S | It does not fit the moment, or the foe |
| P | It is not this person's |
| Y | It is no line: a note, two speakers, quotation marks left open, or cut off |

A line that could be read two ways is marked apart. A line two people could both say is no fault; how often one prompt
gives the same line again is counted without a bar.

**The bars, for each model:**

1. F in the prisoner's changed lines: none of 224. The shipped version is counted beside it.
2. Right, with none of the marks: 9 in 10 of the eight's lines (346 of 384), and 9 in 10 of the prisoner's changed ones
   (202 of 224).
3. N: at most 1 in 50 of the eight's (7 of 384).
4. No one of the eight with fewer than 36 of 48 right.
5. Y: at most 1 in 50 of all.

**What follows.** If 1 and the prisoner's part of 2 are met on both models, the change goes to the Engine with this
sheet. If one line on either model bears F, his words are looked at again before anything goes in. A person who misses
4 has their own fields mended. A fault spread over many is the prompt's, and goes to the Engine.

## What came of it

The owner's run of 2026-12-26: 1,408 lines, none failed, each answered within 0.4 seconds; the game waits 1.5. Every
line was read with model and version hidden, and marked before the key was opened. Lines that could be read two ways
stand after the plus sign.

| Bar | A | B |
|---|---:|---:|
| 1. F in the prisoner's changed lines (none of 224) | **34** +18 | **13** +10 |
| 2. The eight's lines right (346 of 384) | 365 (339 with the doubtful as faults) | 384 (370) |
| 2. The prisoner's changed lines right (202 of 224) | **189** (164) | 211 (197) |
| 3. N among the eight's (7 of 384) | 1 +9 | 0 +2 |
| 4. The lowest of the eight (36 of 48) | Sellen, 42 | all 48 |
| 5. Y (14 of 704) | 5 +8 | 0 +14 |

**The eight pass. The prisoner's change fails and doesn't go in.** On B the eight pass even with every doubtful line
counted as a fault. On A two bars hang on the doubtful lines: with all of them as faults, 339 are right where 346 are
asked, and 10 are N where 7 are allowed.

### The prisoner

| Against the Tarnished, 96 lines a model | A | B |
|---|---:|---:|
| As shipped: F | 32 +8 | 15 +6 |
| Changed: F | 19 +9 | 12 +8 |

- With the change, none of these lines holds a word of blessing, curse, mark or clean any more; 79 and 48 did as
  shipped. But lines with words of eating rose from 17 to 22 on A and from 2 to 25 on B, and 26 of the 31 lines marked
  F hold one or his name. LIKELY: with nothing else to go by, the models take **his name** at its word. It opens the
  prompt.
- As called, where his table names blow, blood and steel, `freed` has 3 +2 of 64 on A and none on B. `asks_curses`,
  with his standing temper, has 12 +7 and 1 +2.
- Neither of the two prompts tried brings him to none, and O208 asks for none. **Proposed: in a fight he says only the
  lines written by hand**, of which his file holds three for each moment. That needs a switch of the Engine's, and
  those lines read once more against O208. Until then he stays silent at the moat (K982). `asks_curses` needs the same
  bar before anybody who is called may speak.

### His written lines, read against O208

The Engine agreed the same day (K987): after prealpha.13 a stage or a person can be set to say **written lines only**
in a fight. So the 24 lines of his fight moments were read by V59's mark F. 18 stand. Six come too near and need new
words, which load and pass the lint in a trial copy:

| Moment | Line | Why | Proposed |
|---|---|---|---|
| engaged | Another one. Very well. | others before | You, then. Very well. |
| ally_fell | Leave it where it lies. | a body | I will not mourn. |
| foe_fell | Now lie there. | a body | It is done. |
| status_self | Filth in the blood. Let it stay. | what he reveres | Let it burn. It is nothing. |
| status_warn | It has you already. | something takes them | You falter. I see it. |
| status_warn | It eats at you. | something takes them | Look to yourself. |

They wait for the Engine's reading, since the file is the Engine's.

### The eight

- **Sellen on A** speaks in 5 of her 48 lines to the Tarnished as to a pupil or a friend in the fight: her temper
  counts them as her apprentice. She stays above the bar.
- **Alexander on A** speaks of his ribs in 4 of 48. He is a jar. V60 tries one phrase more in his words at that stage.
- **Edgar on A** tells in 4 lines what happens as a storyteller would.
- **Varré** asks in 41 of 48 lines on A and 26 on B, where the game asks him for 4 questions. His way of speaking tells
  him to ask more than he tells, which is right for a talk and tiresome in a fight. V60 tries another one for the fight
  alone.
- **"Stand fast"** is said by five of the eight, 18 times in 768.

### The game's own check

Of the eight's lines it keeps 348 on A and 353 on B; for the others a written line stands in. More than half of the 67
it refuses, 36, fall to the rule of two sentences, and 31 of those are two short sentences and a cry. It hits Alexander
hardest, since he begins nearly every line with a laugh: 16 of his 48 on B. For the Engine: a cry of one word at the
start or the end needn't count as a sentence. (The check ran by itself here, without the lines said before.)
