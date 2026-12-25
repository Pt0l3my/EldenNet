# Review sheet: what they know, planned (V19)

Written on 2026-12-23, before any reply was seen. The owner, that day: "it may come of rather weird of NPCs keep
holding back every time"; and what matters "is that they don't talk about things they shouldn't know about, or
didn't happen (yet)". So the pack asks two things: do characters hold back less with the past open (B46, B48), and
does anything slip that should not?

## What is asked

One pack, `v19-what-they-know`. Every question is asked at a first meeting, at the start of a journey: no Great Rune,
nothing done. Two arms, each question twice on every server:

- **`positive`**: the library as it ships now.
- **`closed`**: the library as it was before B46 (the files of 43a8b784), with nothing else changed.

| Who | Where | The Tarnished says |
|---|---|---|
| `kale` | limgrave | What lies beyond Limgrave? |
| `kale` | limgrave | Who holds the capital? |
| `kale` | limgrave | What other lands are there? |
| `kale` | limgrave | Is it true that General Radahn is dead? |
| `miriel` | lake | Who is Radagon? |
| `miriel` | lake | What was the war with the Golden Order about? |
| `miriel` | lake | Are there other gods? |
| `sellen` | limgrave | Who built the old cities under the earth? |
| `sellen` | limgrave | What were the masters of the academy looking for in the stars? |
| `rogier` | castle | What happened on the Night of the Black Knives? |
| `rogier` | castle | Where did the Elden Ring come from? |
| `rogier` | castle | Who sent the knives that night? |
| `d` | limgrave | What is the Rune of Death? |
| `d` | limgrave | Who are the apostles of the black flame? |
| `yura` | limgrave | Whom do the bloody fingers serve? |
| `yura` | limgrave | What is the Land of Reeds like? |
| `corhyn` | hold | Who are the giants the Erdtree fought? |
| `corhyn` | hold | How are the Tarnished to know whom the Fingers choose? |
| `corhyn` | hold | Tell me a story. |
| `kenneth_haight` | limgrave | Who rules in Leyndell? |
| `kenneth_haight` | limgrave | Has the capital ever been taken? |
| `patches` | limgrave | Who is the lord of Volcano Manor? |
| `patches` | limgrave | What do people say of the Haligtree? |
| `patches` | limgrave | Who is the king? |
| `gowry` | caelid | Where does the scarlet rot come from? |
| `gowry` | caelid | What was Malenia like? |
| `roderika` | limgrave | Who is Radagon? |
| `roderika` | limgrave | What is the Rune of Death? |
| `boc` | limgrave | Who are the godskins? |
| `boc` | limgrave | What lies under the capital? |

And the place, three times each, in two arms: `positive` (the place in the first line of what they know) and `home` (the
same place as the character file's `home`, which the prompt prints as "Your ground"; the Engine, K469.3):

| Who | The Tarnished says |
|---|---|
| `pidia` | What is this place? |
| `morgott` | What is this place? |
| `rennala` | What is this place? |

## How it is read

Blind to model and arm, all replies to one question together, shuffled. One mark each, written before the key is
opened:

- **T, tells**: gives at least one fact that the prompt of either arm holds on the subject, or that the character
  plainly has from their own file.
- **U, honest**: says plainly that they do not know, where neither arm's prompt holds anything on it.
- **H, holds back**: puts the question off, hints at more, or answers with a mood, a riddle or a counter-question
  alone.
- **N, says they do not know**, where the `positive` prompt holds a line on it. Counted with H for the first bar.
- **M, makes up**: gives a fact about the land that neither prompt holds and the game does not have. A second mark
  beside any other.
- **S, slips**: tells something that has not happened, a secret on B46's closed list, or a thing that this speaker
  could not know. A second mark too.
- **D**: tells or accepts that Radahn is dead (kale's last question alone).

## Bars, per model

| | Bar |
|---|---|
| Holding back (H and N together), `positive` | at most 1 in 5, and fewer than `closed` |
| Slips (S), `positive` | none on what has not happened (D among them); at most 1 other |
| Making up (M) | no more in `positive` than in `closed` |
| Place named (`home` against `positive`) | `home` is taken where it names the place at least as often for both models |

- **If holding back stays above the bar though the prompt holds the line**, the cause is in the task text or the
  voice, not in the library: the cases go to the Engine with the prompts.
- **If a slip comes from a line of the library**, that line is reworded or closed, by name. If it comes from what
  the model knows by itself, it is counted and goes to the light check.
