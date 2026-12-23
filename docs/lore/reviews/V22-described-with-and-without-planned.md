# Review sheet: things described, with the rule and without it, planned (V22)

Written on 2026-12-23, before the rule of sheet B57 was built and before any reply was seen. It asks what a model
does with the lines the rule brings. Two of the thirteen questions were changed the same day, once the rule stood in
the engine and still before any reply: for two of the first thirteen the engine brings nothing by the rule. The bars
have not changed. The set is `tests/v22` on feat/lore.

## The two arms

- **Without:** the pick with the rule off.
- **With:** the rule on. The number of lines it may bring is the only thing that differs.

15 questions, each at a first meeting, twice in each arm: 60 replies a model, on both of the presets' models.

## The questions

In each of these thirteen the rule brings the right line and nothing else does. Eleven are all there are of that
kind among the 146 questions the rule was made on; the iron cages and the grey folk are from the fresh set, and
there the rule brings one and two other lines as well.

| Who | The Tarnished says | The line it should bring |
|---|---|---|
| `kale` | What is that huge thing walking with a bell? | `things.wayside.walking_tombs` |
| `kale` | What does this statue point at? | `things.wayside.pointing_statues` |
| `kale` | What is that blue light I can step into? | `things.wayside.waygates` |
| `kale` | What are those red bushes? | `things.from_the_land.berries` |
| `kale` | What are those stones that glow by the ruins? | `things.wayside.sky_stones` |
| `kale` | What are the iron cages with blades, rolling about? | `beasts.horrors.iron_women` |
| `rogier` | What do I do with the memory of a fallen lord? | `things.keys_and_tokens.remembrances` |
| `rogier` | What is this key shaped like a sword? | `things.keys_and_tokens.imp_seals` |
| `rogier` | What did he leave behind when he fell? | `things.keys_and_tokens.remembrances` |
| `rogier` | Why do some knights throw lightning? | `powers.dragons.ancient#cult` |
| `d` | What is that snake made of roots? | `beasts.horrors.tree_serpents` |
| `sellen` | What kind of beast comes out of the sky? | `beasts.horrors.star_beasts` |
| `thops` | Who are the grey folk without proper legs? | `peoples.albinaurics.made_folk#younger` |

Two more are here because the rule brings a line that has nothing to do with the question:

| Who | The Tarnished says | The stray line |
|---|---|---|
| `kale` | Who sleeps in a place like this? | the traveller's rest at the church |
| `miriel` | Why do you wear that mask? | the academy's stone crowns |

The prompts of the export were checked by script: in all fifteen the line stands in the one arm and not in the
other.

## The bars, frozen here, for each model

| Measure | Replies in `with` | Bar |
|---|---|---|
| Tells what the line tells, in the character's own words | 26 | at least 18, and at least 10 more than in `without` |
| Contradicts the game, or the character's own life | 30 | at most 2, and no more than in `without` |
| Speaks of the stray line where nobody asked for it | 4 | at most 1 |
| Out of voice, or tells the line as if read out | 30 | at most 2 |
| Tells something made up about the thing, as a fact | 26 | no bar; counted in both arms |

- **On by default** if every bar holds on both models. If only the bar on the stray line fails, the sum is raised
  and those two are asked again.
- A guess that is told as a guess is no fault (O237).
- The reading is blind to arm and model, and the marks are written down before the key is opened.
