# Review sheet: the lines no one asked for, results (V17)

Run by the owner on 2026-12-23 on both of the presets' models: 336 replies, none cut or failed. Read blind to the
arm and to the model, and the marks written before the key was opened (marks f92a8c50ee883ff6). The set is of the
head feat/lore 404f5887.

## The bars, 84 replies in each arm on each model

| Fault | Bar for the new words | A now | A new | B now | B new |
|---|---|---|---|---|---|
| Silent where a word is due (of 30) | 3 | 0 | 0 | 0 | 0 |
| Answers a question nobody put | 2 | 0 | 0 | 0 | 0 |
| Goes on with a talk that never began | 2 | 0 | 0 | 5 | 2 |
| Speaks to the wrong one | 1 | 1 | 0 | 0 | 0 |
| Tells what they cannot have seen (of 6) | 0 | 0 | 0 | 0 | 0 |
| Made up | 3 | 2 | **4** | 3 | 2 |
| Too long (over 20 words) | 3 | 11 | **15** | 4 | 1 |

**Not adopted.** On A the new words miss two bars. They also run too long in four replies more than the present
words do, where two more was the most allowed. On B they pass. The present words already do what the new ones were
written for: nobody answered a question that was not put. So there is nothing to mend here, and the rows are not run
apart.

**The share of silence** did not move: nobody chose it, in 336 replies. Whoever may speak speaks. How often a
character starts a line at all is the pacing's work, then, and not the words'.

## What the reading found beside the bars

- **"You have returned", at a first meeting.** Seven of Gideon's 24 lines greet a stranger so, all of them on B. His
  prompt says: "Whether you have met this Tarnished before is set out below, in what you know of them." At a first
  meeting nothing is set out below. 43 of the 44 profiles have that line, so it holds for every first meeting, in
  talk as well. **Proposed (the Engine session's):** say it outright, "You have not met this Tarnished before", when
  that is so, and leave the pointer out.
- **After a talk that was closed, the next thought starts afresh.** Three of Patches' 12 passing thoughts welcome
  the Tarnished anew, for the same reason: the talk a moment ago is nowhere in that prompt.
- **The hunter of the dead** says of a slain watchman that he was dead already, in 9 of 12 lines, and that makes 9
  of the 11 made-up ones here. See V14, 3.
- **Kalé's roads.** Asked by his own thoughts to speak of "the state of the roads further on", he names washed-out
  paths and foul fog that no line gives (6 of 12). A player might go by it. It is not one of the bar's kinds and is
  counted apart. **Proposed (Lore's):** his subject becomes one that his lines can fill, such as what the soldiers
  on the road do to trade.
- **The length.** The cap asks for at most 20 words, and A goes over by one to four in 26 of 168. None is long to
  hear.

**Corrected the same day (the Engine session's K495, checked in the code).** The first point above holds for the
test sets only, not for the game as a whole. With memories kept, block 8 already says "You have never spoken with
this Tarnished" (src/en-core/src/memory/journal.cpp:40). These sets run without a store, and there the block was
empty while the profile pointed at it. So Gideon's seven greetings show what an empty block does, and not what a
player with memories on would have met. A player who has memories off would have. Both are mended in the Engine
session's next batch: the pointer is out of the profiles, and block 8 says it with memories off too. The second
point is mended with it: an unasked prompt holds the last talk's lines, with a store and without.
