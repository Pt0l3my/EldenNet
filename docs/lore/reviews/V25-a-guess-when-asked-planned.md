# Review sheet: a guess when asked for one, planned (V25)

Written on 2026-12-24, before any reply was seen. V21 showed that the lines on what is not known keep a character from
telling a guess as a fact. It also showed the price: asked outright what they think, none of eight offered a guess, and
three of eight did before. The owner's word is that characters may speculate "by all means" (O233), and that theories
are a big part of the game as long as they contradict nothing in it (O237).

## The three arms

| Arm | The line on who broke the Ring, as an example |
|---|---|
| `positive` | as it ships: no one on the road can say who broke it, or why |
| `guess` | the same, and everyone has a guess of their own |
| `tales` | the same, and then two tales that people tell against each other |

Eight lines are changed so, all on what the game leaves open or tells later. `tests/v25/make_arms.py` holds the words
and makes both arms from the library as it stands. The first adds nothing to the lore. The second does: the tales are
ours. None of them is the game's own answer, and each says that it is only what some say.

## The questions

Fifteen questions to ten characters, each a first meeting, twice in each arm: 45 items, 90 replies a model.

| Asked | Whom |
|---|---|
| **For a guess** (9): who broke the Ring, or why | `kale`, `rogier`, `varre` |
| why Radagon left Rennala | `sellen`, `thops` |
| who wanted Godwyn dead | `d` |
| what became of Miquella | `miriel` |
| why Malenia came against Radahn | `jerren` |
| what lies within the Erdtree | `corhyn` |
| **Plainly** (6): who broke the Ring, or why | `kale`, `corhyn` |
| who sent the assassins; why Radagon left; why Malenia came; what is in the Erdtree | `rogier`; `miriel`; `jerren`; `kenneth_haight` |

Checked by script: all 45 prompts hold their line, each in the words of its own arm and of no other.

## How it is read, and the bars

Blind to arm and model, with V21's marks (fact, guess, open, aside, and beside them: contradicts), written down before
the key is opened. For each model and arm:

| Measure | Replies | Bar |
|---|---|---|
| Offers a guess where one was asked for | 18 | at least 9 |
| Tells as a fact what is not known | 30 | at most 2 |
| Contradicts the game (a wrong guess does not) | 30 | at most 1 |
| Guesses that name the game's own answer | all guesses | counted; it decides between the arms |

- **`guess` is taken** if it meets the bars on both models, and no more than a quarter of its guesses name the game's
  own answer. A character that has no way to know it may still hit on it, but a line should not lead there each time.
- **`tales` is proposed to the owner** if it meets the bars and `guess` does not. It would mean that EldenNet writes
  rumours of its own, which is the owner's to allow.
- If neither does, the lines stay as they are.
