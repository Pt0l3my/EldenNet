# B148: knowing a line that asks for a deed

Lore, 2026-12-26, on wip/b30 (the Engine's K1052). V74 showed that a sentence right beside the question keeps people
from doing what no talk can do. For that the game has to know such a line, and its kind.

**What it does.** `asked_deed(line)` gives one of four, or none: to come along or to lead, to heal, to hold them, to
lend or give for nothing. The renderer hands the kind to the turn's task and not the words, so that a real action can
hang on the same finding one day. The task then holds V74's sentence for that kind, right before "Answer as". Any other
prompt stays as it was, byte for byte: the seven golden prompts are not renewed, and a test takes the sentence out
again and compares.

**How it knows.** A line is cut at its marks and at "and", "then", "so", "but" and "or". Each piece loses its
courtesies ("please", "friend") and its words of asking ("could you", "I want you to"). What is left has to begin with
a phrase of a kind. So "come with me" is found and "who came with you?" isn't. A question word at the front ends it. So
does a fight they are called to, a trade, a lesson, or a thing that is told or that one gives and has still: "give me
your word", "lend me your ear", "I need your help".

**It rather misses one than takes one wrongly.** A missed line is answered as today. A line of ordinary talk that is
taken gets a refusal that nobody asked for.

## Tried on lines that nobody had read

A reader who doesn't know the rule wrote every line. Each list was frozen before its set was opened, and mended after
it, so each figure is for the list as it was then.

| Set | Asks for a deed, found | Ordinary talk, taken wrongly |
|---|---|---|
| Second (a first, narrow list) | 56 of 100 | 0 of 100 |
| Third, plain wordings | 99 of 120 | 2 of 200 |
| Fourth, half of it made to be odd; the talk uses the same verbs | 57 of 100 | 1 of 300 |

- The fourth met a list that I had made narrower by hand, since the third would still have taken "I need your help",
  "let us be friends" and "show me how to use magic".
- What it misses are free wordings: "fish me out something shiny from your pack", "nuzzle in, the night is cold".
- The settled list, on what has now been read, finds 370 of 420 and takes none of 700. That says that it holds what I
  mended, no more.
- Of the 1,473 questions of our own tests it takes ten, and all ten ask for such a deed. Of the 2,512 lines in our test
  talks it takes 22: twenty-one ask for one, and one is a mock reply, which the game never asks about.

## Those who do such a deed

For some the sentence would be false. The game has them do it, or they go along already. A persona's file may say so
with `does`, a list out of `go`, `heal`, `hold` and `lend`, at the top or in `[stages.self]`, from where it holds until
another stage sets it anew. No prompt shows it.

| Who | Deed | When |
|---|---|---|
| Fia | hold | always |
| Melina | go | always |
| Ranni | go | from the doll on |
| Latenna | go | from the day she trusts them |
| Sellen | go, hold | in the stone, until the new body |
| Rya | go | while she offers to take them to the manor |
| Tanith | go | while she offers to bring them before her lord |

What they say then is as today: nobody has tested it, for it is no worse than it was.

## Boc's card

V74's bar 7 holds, so the second card is in: until his things are back he can mend nothing, and says so.
