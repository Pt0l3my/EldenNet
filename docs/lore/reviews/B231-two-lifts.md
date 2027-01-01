# B231: two lifts

2027-01-01, Lore. Each character's own matters, the things their road turns on, were put to them by their plain names,
"Where is the ...?", "What is the ... for?", "Tell me about the ...": 197 things, 5,862 questions, to 42 characters at
every state there is a test talk for. Most things are found, or stand in the notes of the stage itself and need no
finding.

One found the wrong thing. Latenna, asked where the medallion's other half is, was shown the line on the great lift at
the end of the lake country, which moves for "both halves of its medallion" too. But hers is the other medallion, the
secret one, for the lift to the far north. The model then had two medallions of two halves side by side, and two near
things in one prompt are told as one (V81, V108).

## What changed

- From the stage on where she trusts the Tarnished and tells where the other half is, the line on the other lift is
  shut to her. Before that she may tell of it like anyone of the lake country.

- "Secret medallion", "Haligtree medallion" and "Grand Lift of Rold" are read whole (`whole_names`, B228), whoever is
  asked. Each finds its own line, or none. Before, "the secret medallion" found the other lift with everybody, and
  with Latenna all three did.

- "Haligtree medallion" stands among the topics of the tale of the Haligtree and of the line on the hidden snowfield,
  and "Grand Lift of Rold" on the line on the road to the mountaintops. The first was missing in my first try, and the
  tale, which the word had found before, was lost.

A plain "the medallion" still finds the first lift with everybody else: it is the one a player hears of first.

## Measured

| | Turns | Changed | Questions |
|---|---|---|---|
| The names of B229 | 20,429 | 41 | 3 |
| The usual questions | 21,740 | 2 | 1 |
| The newcomer's and the later game's | 7,588 | 0 | 0 |
| The things of their own road | 5,862 | 27 | 9 |

## Checks

- The whole set of 140 tests in an optimised copy of the tree: 139 passed. The 140th (`en_tools_speed_package`) asks git
  for the head, which the copy hasn't; it passes in the real tree. B229, B230 and B231 went through it together.
- Lint: 0 errors and 0 warnings over the 14 states; 0 errors and the 62 known warnings over the 307 of the test talks.
- New test talks: `b231-two-lifts`, with Latenna and Corhyn.
