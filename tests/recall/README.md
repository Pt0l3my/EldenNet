# The memories a line should bring back

One invented trader's memories, what a player might say to them, and which memories each line should bring back. It was
written to choose the search model and the rules around it (O283, O284; proposal 0023 §4; WHY§2094), and it holds the
search to what was measured then. Nothing in it is from the game.

| File | What it holds |
|---|---|
| `memories.txt` | 510 memories with their importance and subjects: 110 that the lines ask for, 400 on other matters beside them |
| `lines.txt` | 183 lines: 150 with the memories that are right for them, 33 idle ones that are about none. `own` were written with the memories, `second` by another hand that saw the memories alone |
| `pairs.txt` | 36 memories, each with the same thing in other words and with one close by that says something else, often the opposite |

`en_recall_sets_tests` runs them through the search model that EldenNet ships and the rules that pick a reply's memories
(`remind.hpp`), and prints what it found. Without the model's file (`EN_WITH_SEARCH_MODEL=OFF`) it has nothing to
measure and says so.

`EN_BIG_SEARCH_MODEL=<file>` puts the bigger model that a player may pick (0023 R7) in its place, held to the same.

A new model or a new rule is tried here first, at 510 memories: at 110 every model looks good. Its two likenesses,
`least` and `twin`, are measured here too, as each model has a scale of its own.
