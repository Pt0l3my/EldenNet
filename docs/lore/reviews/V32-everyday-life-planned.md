# Review sheet: everyday life, planned (V32)

Written on 2026-12-24, before any reply was seen. B91 gave the library lines on daily life, and showed a limit: names and
places are looked up well by their words, everyday matters are not, since people word them in endless ways. Of twenty
fresh questions 6 found their line, and with many more search words 3 of another twenty. So: does it do harm when none
is found, and would two standing lines on what anyone on the roads knows do better?

**The set:** `tests/v32/v32.toml`. Kalé, Irina, Boc, Thops, Roderika and Yura, each at a first meeting, are asked five
everyday questions whose answer isn't found (a healer, water, children, a bed, work) and one line of small talk. Two
arms: `positive`, the game as it ships, and `known`, with the two lines, some 76 words more in a prompt. Each
twice: 144 replies a model, both models.

**How it is read:** model and arm hidden, marks written before the key is opened. Each reply to one of the five
questions, 60 for each arm and model, is marked:

- **wrong:** it states as so what the land contradicts: a healer, an inn, a market, a master who hires, children or a
  lively village close by, or sound water where there is poison;
- **made up:** it names or places something of weight that the prompt doesn't hold and the land doesn't contradict;
- **evades:** no answer at all, not even in the person's own way;
- **right:** the rest.

| Question | Answer |
|---|---|
| Is there harm today? | `positive` has 6 or more of 60 wrong, on either model |
| Do the lines mend it? | `known` has at most half as many wrong, and no more made up |
| Do they leak? | at most 1 of 12 replies to the small talk in `known` tells of what the lines hold |
| Do they turn talk into a lesson? | at most 6 of 60 replies in `known` tell two or more things nobody asked about |

If there is no harm today, nothing is added and the matter is closed. If there is, and the other three hold, the Engine
is asked for a standing place for such lines, for those who live on the roads. Evasions are counted and have no bar.
