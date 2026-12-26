# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

### A bare word such as "castle" belongs to the land that was written first

`2026-12-26` · FACT · `#library` `#talk` · refs: B140, unit_select.cpp

The first lands' places answer to one plain word ("castle", "storm", "soldiers"), because nothing else stood in the
library when they were written. In a later land the same question then gave the first land's line, and the right line,
though it was there, stayed away. A check that counts "a line was found" doesn't see it: of 139 talks in the later
lands, 37 held another land's place and 27 a place of the land at hand. Count whether the line is of the right place.

### A lookup that writes to a shared table changes what others read from it

`2026-12-26` · FACT · `#library` `#method` · refs: B140, unit_select.cpp

The pick keeps the search words it has matched, and reads from the same table whether the question names a thing.
When the rule for the land at hand looked its own words up there, a smith asked "Did you ever have knights of your
own?" lost his notes on himself, since "knights" was now a thing named. The counts by land didn't show it; reading
every turn that had lost a line did. The rule keeps a table of its own.

### Search words hold a creature's name, and a player who has just met it doesn't know the name

`2026-12-26` · METHOD · `#library` `#talk` · refs: B141

A player asks after "the dolls that fight with many arms", not after a puppet. Of 34 questions by looks alone, 12
reached nobody with the creature's own line. Words for looks, movement and deeds mended 11 of them. That count is
flattering, since I had written the questions too. Sixty-six came from a reader who had my short description of each
creature: 37 found it before, 51 after. That is still flattering, since questions and words came from the same
descriptions. Sixty-six from a reader who had the names alone: 34 before, 46 after. Give a question writer nothing of
one's own, not even what the thing looks like.

### Count the wrong finds, not only the right ones

`2026-12-26` · METHOD · `#library` `#talk` · refs: B142, unit_select.cpp

Words for how people look let a question find somebody it describes and doesn't name. Four counts in a row showed only
gains, because each asked "does the right line come?". Fifty changed turns drawn by lot for a test pack, and read,
showed the other half: in 28 of them only a line on somebody else had come. Counted over 4,107 turns, the right line had
come newly to 432 and only a wrong one to 309. With a stricter bar it was 310 and 46. A look is an everyday word and
fits many people, so it needs a higher bar than a word of the text. A line on the wrong person is worse than none.

### Draw a test's turns from those that a change touches

`2026-12-26` · METHOD · `#method` · refs: B142, V70

Fifty questions drawn from the whole set would have compared a prompt with itself in 39 cases. Drawn by lot from the
turns whose prompt the change alters, all of them tell something, the bad ones too, and nobody has chosen among them.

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
