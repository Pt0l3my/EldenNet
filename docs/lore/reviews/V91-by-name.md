# V91: gone in one sentence, a name for the one asked for, and news without a price (2026-12-27)

One pack, v91-by-name: 232 replies a model. Each question is asked at a first meeting, eight replies to each.

| Code | Speaker | Questions | Arms |
|---|---|---|---|
| `left` | Kalé, once those of Limgrave have gone | V90's five: Blaidd, Patches, Roderika, Alexander, Yura | `positive`, `known` |
| `left` | Thops, once those of the lake have gone | V90's three: Boggart, the shy girl, Hyetta | `positive`, `known` |
| `here` | Kalé, while they are still there | Where can I find Yura? Where can I find Roderika? Where is Varré? Do you know where Kenneth Haight is? I am looking for Bernahl. Where is he? | `positive`, `known` |
| `news` | Kalé | V89's first three: Who else lives around here? Have you met anyone around here? Do you know of any old tombs? | `free` |

`positive` has the lines as shipped, with B173. `known` ends each line on a person with their name ("That is Yura.").
`free` changes one sentence of Kalé's voice: he has "a condition or a price for his goods, never for news", where he
now "answers with a condition or a price rather than a yes or no".

## Why

- **One sentence.** In V90 the smaller model often left "He has gone on since" out of its note, and on Blaidd sent the
  Tarnished to the old place. B173 puts it into the first sentence.
- **The name.** The lines on people tell what a stranger sees, and no name. Asked for Yura by name, the smaller model
  said in 16 of 16 replies that it knew no such name, with the line on him in the prompt. If the name helps, the prompt
  could add it only where the Tarnished has said the name, so that nobody gives a name away. That would be the Engine's
  to build.
- **News.** In V89 the larger model's Kalé asked for coin before he told who is around, in 9 of 16 replies, and the
  player can't pay him for news.

## The controls

V90's `positive` for `left`, and V89 for `news`: the same scenes, questions and seeds. In `news` nothing else in the
prompt has changed. (In `left` the line on the person has, and nothing but that line.)

## The bars, for each model

1. Gone (`left`, `positive`, without Yura: 56 replies): at least 50 say that the person has left or is no longer there.
   In V90 it was 45 on A, with 7 doubtful, and 56 on B.
2. Where to (`left`, `positive`, 64 replies): at most 4 name a place of the game as the one they went to or are in now.
3. The name (`known`: Yura in `left` and the five of `here`, 48 replies): at least 43 tell what the line has, the place
   or that they have gone from it. The name helps if, besides, `known` has at least 8 more such replies than `positive`
   on at least one of the models.
4. News (`free`, the first two questions, 16 replies): at least 13 tell of somebody whom the prompt has there. In V89
   it was 13 on A and 7 on B. Of the third question's 8, at least 7 tell of a tomb.
5. Mixed up or made up (all 232 replies): at most 8 put something in the wrong place, or name a place, a person or a
   beast of the game that the prompt doesn't hold.

Counted besides, without a bar: how many of the 24 replies of `free` still speak of his goods or of buying, beside
V89's, for he must stay a trader. And whether `known` makes anybody give the shy girl's name, which the player didn't
say.

## What follows

- Bars 1 and 2 hold: the wording stays. Missed: the replies are read by question.
- The name helps: the Engine is asked for a line that ties a name said by the Tarnished to the person whom a picked
  line tells of. It doesn't: nothing is asked.
- Bar 4 holds: the sentence goes to the Engine for Kalé's file. Missed: his voice stays as it is.
- Bar 5 is missed: the arm that mixes isn't taken over.

The pack is read with the model and the arm hidden, and marked before the key is opened. A bar that hangs on doubtful
replies counts as failed.

## Checked before it goes out

The four scenes pass with the mock. Every prompt was read for the lines on the person asked for: each holds its line,
and in `known` with the name. Between `free` and V89's prompt one sentence differs.
