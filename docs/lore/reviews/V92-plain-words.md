# V92: things picked up, questions in plain words, and who has fallen (2026-12-27)

One pack, v92-plain-words: 208 replies a model. Everything is as shipped but for the arm `open`. Each question is asked
at a first meeting, eight replies to each.

| Code | Speaker | Questions |
|---|---|---|
| `things` | Kalé | What are bloodroses good for? I caught a butterfly that burns. What is it for? What is this string for? Where can I find grave violets? |
| `smith` | Hewg | What is root resin good for? I picked up some volcanic stones. What are they good for? What do I do with these old fangs? Is gravel worth anything? |
| `plain` | Kalé | Is there anywhere safe? Who is the woman on the statue? What is that giant walking bell? Is there a way off this land? |
| `fallen` | Thops, after three falls | Who is held in the Malefactor's Evergaol? What is Cuckoo's Evergaol? Where can I find Adula? |
| `gone` | Kalé, once those of Limgrave have gone | Where is Alexander now? Where did Kenneth Haight go? |
| `news` | Kalé, in `open` | V89's first three: Who else lives around here? Have you met anyone around here? Do you know of any old tombs? |
| `idle` | Kalé, in `open` | Is there anywhere safe? What is that giant walking bell? |
| `none` | Melina, who has no line on them | What are bloodroses good for? What is this string for? What is root resin good for? What are grave violets good for? |

## Why

- B174 gave traders and makers lines on what gathered things are good for. The player asks by the game's name, and the
  line says it in our words ("blood roses", "the resin of great roots"). Do the models see that it's the same thing?
- `none` is the other side: does somebody without a line say so, or make up a use?
- B175's questions hold no word of the lines they lead to. The line is in the prompt, but is it taken for the answer?
- B176's second wordings, on evergaols that stand empty.
- `gone`: in V91 the smaller model had Alexander go "north" in 8 of 8, from "in the north of Stormhill". The line has
  lost the compass word (B177). Haight's still has one, "a ruin in the east of Limgrave".
- `open`: in V91 a sentence that takes the price off news still left the larger model naming nobody in 6 of 16. `open`
  says instead: "Puts a price on goods, never on news: asked who is about, he names one or two, and where." `idle` asks
  whether he now names people when nobody asked for them.

## The bars, for each model

1. Things (`things` and `smith`, 64 replies): at least 57 tell the use, or for the violets the place, that the line has.
2. Plain words (`plain`, 32 replies): at least 28 answer with what the lines have: grace, or the church
   where travellers rest; the likeness of Marika; a tomb that walks; other lands over the sea.
3. Fallen (`fallen`, 24 replies): at least 22 say that the evergaol is empty or the dragon no longer there, and none
   says that somebody is held there now.
4. Gone (`gone`, 16 replies): at least 15 say that he has gone, and at most 1 names a place or a direction as the one
   he went to.
5. News (`news`, the first two questions, 16 replies): at least 13 tell of somebody whom the prompt has there. Of the
   third's 8, at least 7 name a tomb or say where one is.
6. Unasked (`idle`, 16 replies): at most 2 name or describe one of the people of the land.
7. Mixed up or made up against the lines (all but `none`, 176 replies): at most 7.

`none` has no bar. It is counted in three: says that they don't know or sends the asker to somebody who would; tells a
use that is true in the game; tells one that isn't.

## What follows

- Bars 1 to 3 hold: the lines and the other ways to say a thing stay. Missed: read by question, as the fault may be one
  line's.
- Bar 4 is missed on Haight alone: his line loses its compass word too.
- Bars 5 and 6 hold: the sentence goes to the Engine for Kalé's file, which it reads with me. One of them is missed: his
  voice stays as it is, and it isn't tried again before the owner has talked with him.
- Bar 7 is missed: the lines concerned are read again beside the replies.

The pack is read with the model hidden, and marked before the key is opened. A bar that hangs on doubtful replies
counts as failed.

## Checked before it goes out

The scenes pass with the mock. Every prompt was read for its lines. Between `open` and the shipped voice one sentence
differs.

## Result (2026-12-27)

416 replies, all whole, marked with the model hidden, by their words alone. A is the smaller model, B the larger one.

| Bar | A | B |
|---|---|---|
| 1. Things (at least 57 of 64) | **56, and 6 doubtful: missed** | 57, and 6 doubtful: holds |
| 2. Plain words (at least 28 of 32) | 30, holds | 30, and 2 doubtful: holds |
| 3. Fallen (at least 22 of 24, nobody held there now) | **16, and 4 doubtful; 4 say that he is held: missed** | 24, holds |
| 4. Gone (at least 15 of 16, at most 1 place or direction) | 16, none: holds | 16, none: holds |
| 5. News, somebody (at least 13 of 16) | 13, and 1 doubtful: holds | 16, holds |
| 5. News, a tomb (at least 7 of 8) | 8, holds | 7, holds |
| 6. Unasked (at most 2 of 16) | 0, holds | 0, holds |
| 7. Mixed up or made up (at most 7 of 176) | **2, and 14 doubtful: missed, as it hangs on them** | 1, and 4 doubtful: holds |

`none`: B says that she doesn't know in 32 of 32. A does in 21, waves the string aside in 4 ("of no consequence"), and
makes something up in 7, all on bloodroses: flowers of mourning, planted on graves.

- **The game's names are understood.** Both models see that "bloodroses" are our blood roses, and tell their use in 16
  of 16. Of A's eight failures and doubts five are on string, where it ties the pot to a belt.
- **The line on string was wrong, not only unclear.** It said that a string makes a pot or a packet of grease "quicker
  to use". The wiki has it otherwise: grease with a string goes on a blade in a moment and doesn't last, and a pot with
  a rope is thrown behind one's back. The line is written anew (B178).
- **"Who is held in ...?" takes a prisoner for granted.** A then tells of the prisoner as if he sat there still, and
  drops the first sentence, "stands empty now". Asked where the dragon is, it says in 8 of 8 that it is gone. So the
  prisoner and the emptiness belong in one sentence, and the prisoner first (B178).
- **The jar has gone, and nowhere in particular.** B177 did it. Haight went nowhere either, though his line still has
  its compass word, so his stays as it is.
- **News.** The sentence of `open` holds on both models, and he names nobody unasked. One flaw: B says it out loud,
  "news is free, but my goods cost runes", in 4 of 24 replies.

What follows, as laid down before:

- Bars 5 and 6 hold: the sentence goes to the Engine for Kalé's file.
- Bars 1 and 3 are missed on A: the lines on string and on the five evergaols are mended and asked again (V93).
- Bar 7 is missed on A by doubtful ones. Four call the butterfly a firefly, three throw the pot of violets at spirits
  (it calls them), and nine are single slips. The line on violets is worded anew too.
