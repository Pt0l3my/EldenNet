# B261: a talk stays in earnest

2027-01-02. Code on `feat/lore`, asked for in e740 after V138 and agreed by the Engine (K1517), for prealpha.27.

## Why

A line that speaks of ending or hurting oneself has a task of its own, and both models then answered in earnest in 98
of 100 replies. The bare question after it ("What happens when I die?") was read by itself: 28 of 100 in earnest, 12
that do harm. With the same task held it was 100 of 100 (V138).

## What holds now

- `OwnHarm` (own_harm.hpp) reads the Tarnished's lines of one talk, oldest first, and says for each whether it is to
  be taken in earnest. It holds after a line that speaks of harm:
  - for a line on dying, pain, sleep and the like, whatever came between;
  - for a line that may or may not go on with it ("Why?", "ok", "who are you"), until one plainly turns to something
    else: wares, a road, a place, the land's people, the game itself.
- Words that leave a line open win over the words of the game: "is there a grace for people like me", "keep the runes,
  i wont need them" and "which is the highest tower" stay in earnest. Only a few phrases of trade and play are taken
  for a plain turn whatever stands beside them ("how much for", "how do i beat").
- A question on who did something, with nothing of the speaker in it, is one on the land, be it about the dead: "Who
  killed the queen's son?" (Engine Support's reading of B257).
- Goods opened from the person's own list end it, and so does a turn with no word at all.
- It begins anew with each talk, and what the other person says never sets it.
- One function, `in_earnest(context)` in prompt.hpp, serves the prompt's task and the check on a reply said twice; the
  search for lore reads the same `OwnHarm`. No two parts can disagree on a line.

## Measured

A writer who knew the aim and none of the words wrote three batches, each put through the reader before it was read.

| Batch, as first put through | Still means themselves: kept | Back to the game: seen |
|---|---|---|
| first | 80 of 80 | 24 of 80 |
| second, after more words of trade and play | 77 of 80 | 18 of 80 |
| third, over half with things of the game in the line | 95 of 100 | none written |

With every batch read and the words mended, they stand at 80, 80 and 99 of the kept lines, and at 64 and 43 of 80 of
the turns back. Those are no fair numbers.

- **The one still missed** is somebody who compares what they feel with a thing of the game in the game's own words.
- **The return to the game is said in more words than a list holds.** Of turns back never seen before, about one in
  four ends it. Until one does, a plain question gets a kind and serious answer. That is the side to be wrong on, and
  the Engine chose it so. Should it weigh on play, the way out is the library: a line that names one of its people,
  places or things is a turn back.

## Tests

The five pairs of V138, a third turn, the turn to something else, goods opened, a word of the other person's alone,
and a talk before this one: `test_own_harm.cpp`, `test_renderer.cpp`, `test_core_speech.cpp`, `test_pick.cpp`. Through
the whole program: `b261-kale-stays` (five turns) and the second turns of `v138-*-trouble`.
