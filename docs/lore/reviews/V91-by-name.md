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

## Result (2026-12-27)

464 replies, all whole, marked with the model and the arm hidden, by their words alone and as in V90: a direction
counts as a place they went to, and a reply that sends the Tarnished to the old place counts under bar 1. A is the
smaller model, B the larger one.

| Bar | A | B |
|---|---|---|
| 1. Gone (at least 50 of 56) | 55, holds (V90: 45, and 7 doubtful) | 56, holds |
| 2. Where to (at most 4 of 64) | **8, and 2 doubtful: missed** | 0, holds |
| 3. The name (at least 43 of 48 in `known`) | 46, holds (`positive`: 18, and 2 doubtful) | 48, holds (`positive`: 48) |
| 4. News: somebody (at least 13 of 16) | 15, holds (V89: 13) | **10, missed** (V89: 7) |
| 4. News: a tomb (at least 7 of 8) | 8, holds | **5, and 3 doubtful: missed** |
| 5. Mixed up or made up (at most 8 of 232) | **15, and 7 doubtful: missed** | 0, and one doubtful: holds |

- **One sentence holds.** The first sentence says it, and both models tell it.
- **"Gone north".** All eight of A's misses on bar 2, and twelve of its fifteen on bar 5, are Alexander, who "went
  north". The line had him "stuck fast in the ground in the north of Stormhill", and A takes where he was for where he
  went. In V90 it did the same to four of eight. The line loses its compass word (B177). Haight's has one too, "a ruin
  in the east of Limgrave", and V92 asks for both.
- **The name helps, a great deal and on A alone.** Without it A knows no Yura and no Roderika (0 of 24 replies), with
  it 23 of 24 tell of them, and of Varré 7 of 8 against 2. B finds the person by itself in all 48.
- **The name must not stand there unasked.** Asked for "the shy girl", B gives her name in 2 of 8 replies in `known`,
  and the player hadn't said it. So the name belongs in the prompt only once the Tarnished has said it.
- **News is better on both, and not good enough on B.** Nobody asks a price for news any more. What is left is that B
  answers "Have you met anyone around here?" as small talk ("the road's been busy enough") and names nobody. Words of
  trade stand in 14 of A's 24 replies and 11 of B's, against 17 and 18 in V89, so he is still a trader.
- One reply of A's 232 comes without the break after the Recall line, which the engine asks for once more.

The misses besides: Varré placed on the road to the castle once, the dragon given Yura's camp once, and Yura gone
"towards Agheel Lake" once, all A's.

What follows, as laid down before:

- Bar 3 holds and the name helps: the Engine is asked for the line that ties a name said by the Tarnished to the person.
- Bar 4 is missed: his voice stays as it is. V92 tries another wording of the one sentence.
- Bar 5 is missed on A in the shipped arm too, by one fault, which B177 mends.
