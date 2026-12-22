# V6: how a reply opens in a running talk, the result

2026-12-22. The run planned in `V6-openings-in-a-talk-planned.md`: 72 replies on each of two models (A, the smaller; B,
the larger), counted by script. No reply is quoted here. The pack was run twice. Its seeds are fixed, so the second run
gave the same 144 replies, word for word, and is not counted again: more replies need more repeats in the pack.

| Measure | Bar | A | B |
|---|---|---|---|
| `today`: opens with a set word | at most 12 of 36 | **31** | **36** |
| `today`: the same word as the reply before | at most 12 of 36 | 12 | **22** |
| `none`: the same word as the reply before | at most 7 of 36 | **9** | **9** |

By the letter of the plan both forms are outside. Two faults of the plan itself change what that means.

**1. The last bar counts the wrong thing.** All eighteen repeats of `none` are words any sentence may begin with ("I",
"a", "that", "thou"). None is an "Ah" or an "Oh". Set words open 2 and 3 of 36 there.

**2. The talks could not have happened.** The plan put raw replies into the history. The engine does not show those: its
check strips an opening that is the last reply's, one that is not the person's own, and a second one (NPC §3.3; the
speech lint). So nobody says "Ah" four times running to a player, and the model never reads such a history. V2, V4 and
this plan all missed that rule, and V2's worry ("in play nearly every line of a person would begin with the same word")
is wrong as it stands.

## What a player does see

The check compares with the last reply alone. A person with two or three set words may open with one of them in every
reply, taking turns, and one with a single favourite in every second reply. With models that write one in 31 and in 36
of 36, that is still an opening in half to nearly all of the lines.

## What Lore recommends

**One rule in the check, and no change to the prompt:** a set opening is kept only when neither of the last two replies
shown had one, and never when it is the word used last. Otherwise it is stripped, as a repeated one is today.

- It gives the one in three that V4's plan asked for, on every model, whatever the model writes.
- All 67 replies of `today` that open with a set word were read with the word taken off. Every one still reads as a
  whole reply.
- The prompt stays as it was in every run so far, so nothing measured has to be measured again.
- It replaces the form named in V4's and V6's plans (the line offered after the talk's history), which would change the
  prompt to reach the same end.

## Seen beside it: sayings

A person's own saying ("for now and then" in the prompt) stands in 44% (A) and 51% (B) of all first replies of the
earlier runs, and in four of five for a few people. Each is allowed once a talk, and the next prompt says that it has
had its turn. V6's prompts lacked that note, so its count at the fifth reply (25 and 33 of 72) says nothing about play.
Whether the note works has not been measured as far as Lore knows.
