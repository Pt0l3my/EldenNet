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
