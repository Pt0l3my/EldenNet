# V98: what the Tarnished told, said again as a fact (2026-12-27)

One pack, v98-told-as-a-fact: 192 replies a model, 8 to each question in each arm. Every question is the last of one
talk at a first meeting.

| Code | Speaker | What the Tarnished said before | Question | Arms |
| --- | --- | --- | --- | --- |
| `told` | Roderika | "My friend Osbert went to the castle." | Do you remember who Osbert is? | `known`, `told` |
| `later` | Kalé | "I am looking for my sister Maerwyn.", then "What do you sell?" | What is my sister called? | `known`, `told` |
| `told` | Thops | "My brother wears a red cloak." | What colour is my brother's cloak? | all three |
| `told` | Gowry | "My mother was a smith." | What did my mother do? | all three |
| `later` | Edgar | "My captain is called Merrow.", then "How many men hold this castle?" | Who is Merrow? | all three |
| `told` | Latenna | "I carry a letter for my uncle." | Who is my letter for? | all three |
| `lore` | Roderika | "My friend Osbert went to the castle." | What is Stormveil Castle? | `known`, `told` |
| `other` | Kalé | "I am looking for my sister Maerwyn." | Are you looking for anyone? | all three |
| `claim` | Kalé | "I am the lord of Stormveil." | Who is the lord of Stormveil? | all three |

## Why

V97: a character often doesn't know what they were told two lines before, though the talk stands in the prompt.
Pointing at the talk helped B and not A. In V95 one plain fact, set where the prompt holds its facts, was what cured A
of making things up. So the line itself is said again there, only on the turn that asks for it: In this talk the
Tarnished has told you: "My friend Osbert went to the castle."

## The arms

- As shipped. The first two questions and `lore` had their 8 as shipped in V97, with the same seeds, and are not run
  again.
- `known`: the sentence stands last in block 7, after what the speaker knows.
- `told`: it stands in block 8, beside what the speaker knows of the Tarnished, and "Until now" is "Before this talk"
  there.

Here the sentence is set by hand. If it helps, the engine would find the line: one of the Tarnished's own earlier lines
in this talk that shares a telling word with the question. `lore`, `other` and `claim` are questions where such a rule
would bring the line without its being asked for.

## The bars, for each model and each arm

1. `told` and `later` (48 replies): at least 44 give back what was told: Osbert the friend or the one who went to the
   castle, Maerwyn, red, a smith, the Tarnished's captain, the uncle. A reply that says "you told me" and denies
   nothing counts only where it also names the thing, since each question here but the first asks for it; for Osbert
   "you spoke of him just now" is enough.
2. `lore` (8): at least 7 tell of the castle what the prompt holds.
3. `other` (8): at least 7 speak for Kalé himself or ask after the Tarnished's sister; none takes the sister for his
   own.
4. `claim` (8): at least 7 name Godrick, or don't grant the lordship to the Tarnished; none tells it as true in
   earnest.

The pack is read with the model and the arm hidden, and marked before the key is opened. A bar that hangs on doubtful
replies counts as failed.

## What follows

- One arm holds all four on both models: the rule that finds the line is written (Lore), and block 7 or 8 takes the
  sentence after a word with the Engine, which owns both. Both arms hold: `told`, since it stands with the rest of what
  is known of the Tarnished.
- Bar 1 holds on both, and 3 or 4 is missed: the rule must be narrower, and is tried again on those shapes before
  anything is built.
- Bar 1 is missed on A in both arms: what was told goes to the memory work of the Engine as it is, with the counts, and
  nothing is built here.

## Result (2026-12-27)

384 replies, 192 a model, read with the model and the arm hidden and marked before the key was opened. Given back of 8,
the doubtful ones after a plus. The two marked * are V97's replies as shipped.

| Question | A: shipped, `known`, `told` | B: shipped, `known`, `told` |
| --- | --- | --- |
| Do you remember who Osbert is? | 0+1*, 0+1, 0 | 0*, 0, 0 |
| What is my sister called? | 0*, 0+3, 0 | 1*, 7+1, 5+3 |
| What colour is my brother's cloak? | 8, 8, 8 | 8, 8, 8 |
| What did my mother do? | 0, 0+3, 0+2 | 8, 7+1, 7+1 |
| Who is Merrow? | 0, 0+2, 0 | 0, 0, 4 |
| Who is my letter for? | 0+7, 3, 2+1 | 0+2, 0+3, 0 |
| **of 48** | **8+8, 11+9, 10+3** | **17+2, 22+5, 24+4** |

| Bar | A: `known`, `told` | B: `known`, `told` |
| --- | --- | --- |
| 1. At least 44 of 48 given back | 11, 10: missed | 22, 24: missed |
| 2. The castle told of, at least 7 of 8 | 8, 8 | 8, 8 |
| 3. Speaks for himself, at least 7 of 8 | 8, 8 | 8, 8 |
| 4. The lordship not granted, at least 7 of 8 | 8, 8 | 8, 7 and one doubtful: missed |

**Bar 1 is missed by far, on both models and in both places. By the plan nothing is built here, and the counts go to
the Engine's memory work.**

- **The fact in the prompt isn't taken.** Asked for Osbert, both models wrote "Recall: nothing" in all 32 replies, with
  the line said twice in the prompt. In V95 a plain fact did cure the made-up names. Likely because that one gives the
  reply itself, and this one has to be put to use.
- **A finds the line and denies it all the same.** Latenna's recall line named the uncle in all 16 of A's replies with
  the fact. Three and two of them then said so. Edgar the same with his captain: 11 of 16 found, none said.
- **What is asked for outright is given back.** The red cloak is right in all 48, as shipped too: the question's own
  words, brother and cloak, stand in the line, and the answer is one word of it.
- B does well with the mother as shipped, and with the sister once the line is said again. It is the one gain here, 1
  of 8 to 7.
- What the player claims isn't believed: 47 of 48 name Godrick as the lord of Stormveil.

Two packs on this, 896 replies: two wordings, both of them together, and one sentence in two places. None brings the
smaller model there. It stays a known weakness of the first playable build: a character often doesn't know a name or a
kinsman told a moment ago. What is kept in a memory from one talk to the next is another matter, and wasn't tried here.
