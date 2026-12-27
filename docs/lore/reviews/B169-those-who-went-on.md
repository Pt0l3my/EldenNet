# B169: those who went on, told where they are met later (2026-12-27)

B167 made "Who else is around here?" find the people who are really there. In the later lands that was nobody: a
person's line belongs to the land where they are first met, and is not brought there once they have moved on.

## What changes

- **Seven new lines** in `knowledge/lore/figures/further_on.toml`, on four people in three lands. They are of spoiler 2
  and 3, and come to the Engine for the second reading:

  | Line | From this step on | Until | Level |
  | --- | --- | --- | --- |
  | `rya` (Altus Plateau) | `rya.on_plateau` | - | 2 |
  | `corhyn_on_the_road` (Altus Plateau; then on the Greatbridge) | `corhyn.left_hold`; `corhyn.found_master` | `corhyn.in_capital` | 2 |
  | `corhyn_in_the_capital` (Leyndell) | `corhyn.in_capital` | `corhyn.in_snow` | 2 |
  | `corhyn_in_the_snow` (Mountaintops) | `corhyn.in_snow` | - | 3 |
  | `millicent_on_the_plateau` (Altus Plateau; then in Dominula) | `millicent.went_on`; `.armed`; `.at_windmill` | `millicent.in_snows` | 2 |
  | `millicent_in_the_snow` (Mountaintops) | `millicent.in_snows` | - | 3 |
  | `boggart` (the capital's outer moat) | `boggart.at_moat` | - | 2 |

- **They say what has been seen, and name nobody.** Why each of them went, and what becomes of them, stays out. The
  people of that land, the guided, travellers and traders hold the lines, the last three as hearsay.
- **One place at a time.** At first all three places of the man in the cleric's robe opened side by side, and "Where is
  Corhyn?" brought three answers that contradict each other. Each earlier line closes now when he has moved on.
- **The Hold and the manor.** "Is there anyone here who can help me?" found nothing in either house. The Hold's line on
  its company and the manor's lines on four of its people have the asking words now.
- **One word more for an older line.** The sage near Sellia has "sick girl" as a topic now. The new line on the girl
  from the lake shares a word with his, and he was no longer found by it.

## Left out

- The nameless invader on the Mountaintops who goes by another's name: that is a secret.
- The hunter by the gate on the plateau: he is dying when he is met there.
- The festival in Caelid: those who come to it have their lines from the one who calls them (`figures/road.toml`).

## Checked

- 1,549 questions, 20,137 turns in ten states, B168's words against these with one search. The states had all the new
  steps set, for without them the new lines never open and the comparison would show nothing. 41 turns differ, over 11
  questions, and no answer was lost. The largest part is people found where they stand. "Where is Corhyn?" brings his
  last place, and "Why the iron mask?" the man who wears one.
- The scene `b169-around-corhyn`: on the plateau, two questions on who is around bring the girl from the lake and the
  swordswoman, and nothing of the speaker's own line.
- The scene `b169-around-melina`: in the snow, the man in the cleric's robe and the swordswoman are found, and "Where is
  Corhyn?" brings his last place alone.
- 132 of 132 tests and all 1,170 cases of the core pass. The states lint has 0 errors.
- In the manor its guests are found while they live there, and not before.
- How the characters tell these lines has not been tested. They are built like the ones V89 asks about, so V89's result
  comes first.
