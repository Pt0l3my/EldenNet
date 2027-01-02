# B265: what was said stands for the turn after

2027-01-02, on `feat/lore`. Code: `goes_on` and the end of `turn_asked` in `unit_select.cpp`; `presses_on` and
`DeedAsked` in `asked_deed.hpp`, read by `renderer.cpp`.

## Why

V139: two sentences of the prompt read the newest line alone, and a bare line after it lost them. Of 200 replies 60 then
told another thing as the answer, and of 100 replies 24 did or promised the deed just refused. With the sentences kept
it was 10 and 1.

## The rules

- **What the speaker knows nothing of** stays said while the next line goes on about it: it points at it ("Who rules
  there?", "I was born there."), or asks whether they are sure or who would know. It ends with a line that names
  something, asks about the speaker, or doesn't point. Where the answer named something else ("I know only Stormveil."),
  a line that points may mean that, and nothing is kept.
- **A deed** stays asked while the next line may press for it. There are too many ways to press to list them, so that is
  every line that neither lets go of it ("Fine, I'll go alone.") nor asks for something else. A new deed takes its
  place, and a deed that the game itself has the person do is still none.

## Measured

A batch of 280 was written by a writer who knew nothing of the rules: a question or a request, an answer, and the line
after it, each marked as going on or not.

| | Goes on, and kept | Turns away, and kept all the same |
|---|---|---|
| Not known, first try, rows not read before | 11 of 38 | 3 of 36 |
| Not known, as it is now, the half not tuned on | 20 of 30 | 2 of 30 |
| Deed, first try, all rows | 41 of 80 | 6 of 80 |
| Deed, turned round, the half not tuned on | 36 of 40 | 16 of 40 |
| Deed, as it is now, the same half, its misses read | 37 of 40 | 9 of 40 |

The last row is no fair number: words were added with those misses in sight. Most of the nine are remarks on the refusal
itself ("wow ok. rude"). V140 asks what such a remark gets with the sentence beside it.

On 974 whole talks (about 4,500 turns) the fact is kept in two more turns, both rightly. A deed is kept 26 times there,
in four wordings: two press for it ("why not? it isn't far"), and two come from talks that ask for one thing after
another.

## Seen beside it

The batch's first lines name 120 made-up things, and the program sees 46 of them. Most of the rest are a name one or two
letters off one that we hold, or everyday words with capitals ("the Singing Stone"). Both are left out on purpose: a
name that is only misspelled must never count as unknown. The second kind may be worth a look.
