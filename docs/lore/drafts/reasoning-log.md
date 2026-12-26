# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

### A rule tested on small talk and on right answers can still bring wrong ones

`2026-12-26` · FACT · `#library` `#talk` · refs: B57, B143, knowledge.hpp

The rule that finds a line by the words a question shares with it was settled on two things: whether the right line came
to a described thing, and whether idle talk brought a stray one. Nobody asked what came to a question whose right line
the speaker doesn't hold. There it brought somebody else in 542 of 5,574 turns. With the bar at 0.8 in the place of
0.6 it is 317, and the right line stands in 2,175 turns and not 2,233.

### A line that says "nobody knows" keeps a secret that its absence gives away

`2026-12-26` · FACT · `#spoilers` `#talk` · refs: B138, V68, O235

Asked who broke the Ring, with no line on it in the prompt, the larger model told the true answer in 7 of 15 replies.
With the line that nobody on the road can say, it never did. The smaller model never named her in either arm. Leaving a
matter out of a prompt is no protection where the model has read about the game.

### A model with no line on a matter answers from the nearest one

`2026-12-26` · FACT · `#library` `#talk` · refs: B139, B142, B143, V69, V70

Where the right line was missing, many replies were wrong, doubtful or made up (V69: 49 and 40 of 120 on the two models;
V70: 44 and 24 of 100). With it, few were (V69: 6 and 4; V70: 11 and 4). So the best guard against invention is a line
on the matter itself, and the next best is no line at all: a line on something near is taken for the answer.

### "Nobody has been seen to do it" is told as "nobody does it"

`2026-12-26` · FACT · `#library` `#talk` · refs: B139, V69, V71

A line said that people come in by the sea and that nobody has been seen to go out. In 17 of 40 different replies, from
both models, that became a flat "nobody goes out", and two more made it that nobody who leaves is seen again. An
earlier wording, that nobody tells of anyone going out, failed in the same way. The door between not known and not so
is lost in a short answer, so such a line had better be left out.

### A second run of the same prompt in one pack brings the same replies

`2026-12-26` · METHOD · `#method` · refs: V71

A pack's seeds are fixed for each item's repeats. Two more repeats under a second code gave the first two again, letter
for letter. Whoever wants more replies to a question raises `repeat` in the one run.

### "Talk alone" keeps what a person has, and doesn't keep them from walking off

`2026-12-26` · FACT · `#prompt` `#talk` · refs: V72

One sentence of the shared part says that people only talk. Asked to open a gate or to give up their weapon, nobody did
(96 replies). Told "lead the way, i'll follow you", they led in 27 of 48, on both models alike. The sentence names
trade, gifts, journeys and fights as things outside of talk, and a few steps are none of these to a model.

### What a standing line wants is said in answer to anything

`2026-12-26` · FACT · `#prompt` `#persona` · refs: V43, V72

Insulted, praised or asked something senseless, a person with little to say falls back on what the prompt says they
want. A smith whose stone stood in four standing lines asked for stone in 55 of 72 replies, and none of the questions
was about his work.

### A word of size before a beast's name isn't the name of the big

`2026-12-26` · FACT · `#library` `#talk` · refs: B147

"That giant crab" found the lines on trolls, because "a giant" is one of their search words. A search word that is also
an everyday describing word needs a look at what comes after it.
