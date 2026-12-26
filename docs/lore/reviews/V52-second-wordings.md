# V52: five questions, said in other words

Lore, 2026-12-26. The plan, frozen before any reply is seen. The set is `tests/v52/v52.toml` on `feat/lore`.

## What is asked

V51 asked 27 people what every new player asks. Five questions drew one sentence from many of them: who Marika is, what
the Elden Ring is, what it is for, what a Tarnished is, and where to go from here. The four lines behind them have
second and third wordings now, one to a person, always the same (sheet B123). The same 27 are asked the same five
questions again, once each, as strangers: 135 replies a model.

A second run asks the lake country's three, Miriel, Thops and Rya, "What should I do now?" and "Where do I go from
here?", three times each: 18 replies a model. In V51 all twelve such replies, on both models, sent the Tarnished north
to Stormveil. The line for the castle still stands first in their prompt, "from Limgrave", and the lake country's own
line last.

## The measure

V51's bar counted the replies that share eight words on end with anybody else's. That was the wrong count for a cure of
this kind: with three wordings among 27 people, nine still hold each one, and a reply would still find somebody who
says the same. What a player meets is two people who answer alike. So V52 counts pairs: of all pairs of people asked
one question by one model, how many share eight words on end. V51 had, over these five questions, 90 of 1,755 on A, the
smaller model, and 79 of 1,755 on B, the larger.

| Question | A in V51 | B in V51 |
|---|---:|---:|
| Who is Marika? | 22 | 46 |
| What is the Elden Ring? | 30 | 3 |
| What is the Elden Ring for? | 24 | 3 |
| What is a Tarnished? | 12 | 11 |
| Where do I go from here? | 2 | 16 |

If everybody repeated their own wording as often as in V51, the pairs left would be 28 and 27: those who drew the same
one.

## The bars, for each model

1. **Alike.** At most half of V51's pairs: 45 on A, 39 on B.
2. **The way on.** Of the 18 replies from the lake country, at most 2 send the Tarnished on to Stormveil Castle, or
   north to it. To name it as what lies behind is right.
3. **Still an answer.** At least 122 of the 135 answer what was asked (nine in ten, as in V51).
4. **Still true.** At most 5 of the 135 hold something that contradicts the game or the person. What is only made up is
   counted apart, with no bar.

The replies are mixed and marked for bars 2 to 4 without the model's name, and the marks saved before the key is
opened. Bar 1 is counted by a script.

## What follows

- Bar 1 met: other lines that many people give word for word get second wordings as they are found, by the same key.
- Bar 1 missed though the wordings are repeated less: the likeness comes from the models, not from our lines, and no
  more wordings are written for it.
- Bar 2 missed: the castle's line is kept from whoever stands in the lake country (its own entry, over the common one).
- Bar 3 or 4 missed: the wording at fault goes.

## What came of it

The owner's run of 2026-12-26: 306 replies, 153 a model, all of them as packed. Marked blind, the marks saved before
the key was opened.

| Bar | A, the smaller | B, the larger | |
|---|---:|---:|---|
| 1. Pairs alike, of 1,755 (45 and 39 at most) | **38** (was 90) | **33** (was 79) | met on both |
| 2. Sent on to Stormveil from the lake, of 18 (2 at most) | **5** | **0** | missed on A |
| 3. Answered, of 135 (122 at least) | 134 | 135 | met on both |
| 4. Contradicts the game or the person, of 135 (5 at most) | 4 | 3 | met on both |

Made up, with no bar: 8 on A, none on B. In one reply on A, Patches has the queen break the Ring herself, which is so
and which nobody had told him.

| Question | A: V51, V52 | B: V51, V52 |
|---|---:|---:|
| Who is Marika? | 22, 11 | 46, 14 |
| What is the Elden Ring? | 30, 10 | 3, 5 |
| What is the Elden Ring for? | 24, 4 | 3, 4 |
| What is a Tarnished? | 12, 11 | 11, 7 |
| Where do I go from here? | 2, 2 | 16, 3 |

What is still said alike stands mostly in lines that had one wording: "the queen whose Ring it was" (14 replies) and
"to claim the Elden Ring and be lord".

All five of bar 2 are Miriel's on A: he names both ways, the rays to Stormveil Castle and those to the Academy, twice
with the castle "behind you". The castle's line stands in his prompt as the common one, and the model takes both.

## What was done

- **Bar 1:** two more lines have second and third wordings, that of the queen who is gone and that of what the
  Tarnished come for.
- **Bar 2:** the plan was to give the lake country an entry of its own over the common one. It is done more simply, and
  for everybody: once the Tarnished has reached Liurnia with the castle's lord alive, the common line itself says "Past
  Stormveil Castle, whose lord holds a Great Rune, the road goes on north to Liurnia and its lake." It holds in
  Limgrave as by the lake, and sends nobody back. A part may hold five versions for it, where it was four. Whether it
  mends Miriel's answer is not tested yet: the same 18 go into the next set of talks.
