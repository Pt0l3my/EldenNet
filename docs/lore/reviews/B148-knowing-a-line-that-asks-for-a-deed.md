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

## Read again by Quarry, and mended (B150, 2026-12-26)

Quarry ran the signs over 1,610 lines that the Tarnished says in our tests (34 taken, and all 34 ask for that deed) and
over some 290 of its own, made to trip them. It named 13 lines of ordinary talk that were taken, three askings that got
the wrong deed, and six that went through. It also found that the file did not compile for Windows.

I then wrote 54 sayings and 24 askings of the same kinds before touching the list: 26 of the 54 were taken, and 10 of
the 24 found. So the list was mended by cause and not by line:

| Cause | Mend |
|---|---|
| "Take", "get", "look" with any part of the body was *heal* ("Take my hand", "Get off my back") | Those verbs want a wound; "look at my arm" stands by itself; "take my hand" is *hold* |
| "Why don't you", "How about you" could never match, for the piece was dropped as a question first | Both open the piece now, and so do "Do you want to", "Are you willing to", "Why not", "How about" |
| What is the Tarnished's own is asked back ("Give me my sword") | No lending |
| What one gives of oneself ("your silence", "your best", "Spare me your lies") | A list of its own, right after "your" |
| Sayings that begin as an asking does ("Bring me up to speed", "Hold your head high", "Let me sleep on it") | A short list for each kind |
| "I have your ring" was a wish to keep it | Only after "if" or "I would like to" |

"Watch my back" is the thirteenth. It stays an asking to come along, for that is what it asks.

| | Before | After |
|---|---|---|
| Quarry's lines: askings right, of 9 | 0 | 9 |
| Quarry's lines: ordinary talk taken, of 12 | 12 | 0 |
| My askings right, of 24 | 10 | 24 |
| My sayings taken, of 54 | 26 | 0 |
| The four earlier sets: found, of 420 | 370 | 370 |
| The four earlier sets: ordinary talk taken, of 700 | 0 | 0 |

**These lines had all been read when the list was mended,** so the last column says that nothing broke, and not how
well it does on new ones. For that Quarry is asked to try it once more with lines I have not seen.

## Read a third time by Quarry, and widened (B152, 2026-12-26)

Quarry wrote 45 lines of ordinary talk and 22 askings that I had not seen, and only then ran them. Of the talk one was
taken ("Take me back to the beginning"), of the askings 6 were found, and none under a wrong deed. So the list takes
hardly anything it should not, and misses much of what is put as an offer or behind one more phrase.

Among the missed stood the one that matters most: the hurt told in one piece and the help asked in the next. "I'm
wounded, can you help me?" was not known, and it is what a player says who needs healing. The first four sets had held
two such lines ("help me, im hurt"), both missed, and I had passed over them as two of fifty.

| Cause | Mend |
|---|---|
| "I'm hurt. Can you help me?" | Who says that they are hurt, wherever in the line, and asks for help or to have "it" mended, asks to be healed |
| An offer ("Shall we head up to the castle together?", "Shall we dance?", "tag along to") | Signs of their own |
| One more phrase in front ("Any chance", "Could I ask you to", "Is there anything you can", "Would it be all right if") | Taken off like the other words of asking |
| "to spare", "keep that map for a while", "off your hands" | *Lend* |
| "Take me back to the beginning", "back to where we were" | A turn of the talk and no road |

"I'd feel safer if you came with me" and "There's room for one more" stay as they are, as Quarry advised, and so does
"show me where the cellar is", which one can answer by telling.

| | Before | After |
|---|---|---|
| Quarry's askings that were missed: found, of 16 | 0 | 13 |
| Quarry's ordinary line that was taken | 1 | 0 |
| My askings, written before the mend: right, of 21 | 0 | 21 |
| My ordinary lines, written before the mend: taken, of 45 | 0 | 0 |
| The four earlier sets: found, of 420 | 370 | 372 |
| The four earlier sets: ordinary talk taken, of 700 | 0 | 0 |

Then I wrote 44 more ordinary lines to trip the new signs. Eight were taken at first. After the mend it is three: two
that do ask to go along ("Shall we go north or south?"), and one that is odd ("I'm bleeding runes at this merchant. Can
you help?"). Among 2,782 questions and lines of the test talks the new list takes one more than the old, and rightly.

**All of these are read now too.** What the list does on unread lines, Quarry's next reading says.

## The fourth reading, and an end to it (2026-12-26)

Quarry wrote 60 new lines of ordinary talk and 15 askings: 0 taken wrongly, 5 found. It mended seven gaps by cause (a
pain without a part of the body, "you'd", leaning on somebody, "any chance of a hug" and others), and then wrote 24
lines and 12 askings more, for which nothing was changed. Of those askings 2 are found, with the mend as without it. Of
the 24 lines two were taken by the list as it stood and one more by the mend. The mend is in, and those three are
mended too.

**So this is where the list stays.** Over the three blind readings it took 3 of 129 lines of ordinary talk, and found
13 of 49 askings that were worded to slip past it. More signs find what they were written for and hardly anything else.
A missed asking costs little: the person answers as they did before there was a list. The next signs come from what
players really type.
