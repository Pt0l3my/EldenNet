# B199: asking for the news as people type it (2026-12-27)

Quarry found (QY291.6) that B196's news of a land was missed by "any news kale", "any news my friend", "any news
please", "any news around here", "any news at all", "any news of late" and "got any news for me lol". A character who
is asked for news and holds none makes some up (V111), so a missed question costs more than an empty answer.

## What changed

1. **What may trail after a question** (`unit_select.cpp`): 56 words and short phrases in place of 12 words, the
   longest tried first, such as "my friend", "at all", "of late", "around here", "please", "lol".
2. **The name of whoever is spoken to**, with no comma before it: "any news kale". It is taken from the names that the
   talk hands over already (the Tarnished's, the speaker's, those near). A name that isn't there still asks for that
   person: "any news roderika".
3. **A phrase of an alias may end in a full stop too**, and then holds only where a sentence ends in it. A test has
   both kinds.
4. **Eight more ways of asking**, as one alias of "people talk about": anything new, any gossip, what have you heard,
   heard anything, (what's) going on, (what's) happening, (the) latest, (what) do people say.
5. In the seven lines of news "news." stands for "any news." and "the news.", and "what is new." has the free place. So
   "tell me some news" and "news?" are heard as well.

"Any news of the castle?" and "any news from the capital" ask for those places, as before.

## Checked

- Kalé, asked in 29 ways: 24 bring the news of Limgrave, and the four that name a castle, a person or the capital
  bring those. "hows things" brings nothing, and is small talk.
- The new ending rule alone changes none of 21,255 picks. With the new phrases 20 change, all of them by gaining
  the line of news and losing none: "Back again. Anything new?" and "Who brings you your news?"
- 100 plain questions to three speakers take 1.43 to 1.45 s with the old rule and 1.44 to 1.48 s with the new one.
- Full run of 2026-12-27: 136 of 136, 1,224 core cases, no lint error.
- Four test talks with seven questions, `tests/scenarios/talk/b199-*`.

The alias list has 253 rows now, the most that can be shipped.
