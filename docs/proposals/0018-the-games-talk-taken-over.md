# Proposal 0018: The game's own talk, taken over by EldenNet

**Status: draft of 2026-12-25 for O267. What the player gets is the owner's decision, in their words. How it is done is
ours to prove: nothing here changes the running game before its spike has passed and the owner has said yes to the first
package that does.** A bare §n is a section of this proposal. The passage, its place in the prompt and what counts as
told are proposal 0017's and stay as they are.

## 1. What the player gets

The player walks up to somebody and presses the game's own talk key, as always. The game's talk runs, but it is not seen
or heard: its subtitle and the band behind it are gone, and so is the recorded voice. In its place the person says the
same lines in their own words, on EldenNet's subtitles and with EldenNet's voice. They may add to them, but what the line
is about and what it wants is always there.

When the game asks the player to choose, its choices appear as they always do, and the player chooses there.

It is one switch, off at first. The chat box stays what it is: a talk of its own, for whatever the player wants to say.

## 2. What is taken, and what is left alone

| The game's | With the switch on |
|---|---|
| A line's subtitle, and the band behind it | hidden, for a person EldenNet speaks for |
| The recorded voice of that line | silent, for the same person |
| The choices in a talk, a merchant's list, "Leave" | **untouched**: seen, heard and chosen as ever |
| The talk itself: its order, its flags, what it gives | **untouched**: the game goes through its own lines and does its own bookkeeping, so a quest moves on as it always did |
| Filmed scenes, a foe's words in a fight, voices from afar, a line called out in passing | **untouched** |
| Somebody EldenNet has no profile for | **untouched** |

So the game keeps moving its quests by itself. EldenNet presses no key and writes no flag, and O256's second step (how the
game's talk is moved on with the chat) has its answer: it is the game's own talk that runs.

## 3. The rules

1. **Nothing is held back before the person's own version is there.** If the model is slow, fails, or the reader doesn't
   know the next lines, the game's line is seen and heard as it was made. The player never stands before a silent person.
2. **All or nothing for one line.** Its text and its voice go together, never one without the other.
3. **It is made ready beforehand.** The next lines are known before the key is pressed (0013 §20: to the point where the
   script waits), and so is who will speak (the offer to talk names them). So the first passage is asked for when the
   Tarnished comes near and stands ready when the key is pressed.
4. **A passage at a time**, as in 0017 §4: the lines up to the next wait, at most four and 400 bytes. The next one is
   asked for while the first is spoken.
5. **Whoever is faster waits for nobody.** The game's hidden lines may end before ours do: ours are spoken to their end.
   The choices appear when the game brings them, over our words. As soon as the player has chosen, ours ends with its
   sentence and the next passage follows.
6. **The game's own key for the next line** passes ours on too: the player who hurries is not held up.
7. **Everything is put back** when the talk ends, the player walks away, the switch goes off, a danger comes, the world is
   left, or our own process stops answering. The number that was there is kept, and is written back at once.
8. **Told once is told.** The marks of 0017 §5 hold for this road too: what was told here, the chat doesn't tell again,
   and the other way round.

*Later the same day, from what Lodestar measured in the owner's talks (LIKELY where not said):*

- The next line of a talk is the very next row of the talk sheet, in 102 of 102 (FACT). The script is needed for the
  first row alone, and for where the talk stops or waits.
- The first line stands within 0.08 s of the offer's going, in 12 of 12 (FACT). So it has to be changed while the offer
  is on the screen, before the key is pressed; by then rule 1 must hold for it.
- A line ends when its voice ends (124 of 145). With the voice's number at none a line would have no length and the talk
  would rush by. The second way is the game's own loudness of voices, at nothing for the talk and put back after it.
- Silencing everybody for the length of a talk is all right, but only at the running loudness: a number that the game's
  options hold could be kept by a save. The number's way is measured first; one of the two is built, not both.
- Whether a voice played shows in the game's store of sounds; the speaker and the first line come in the same look (P6).

## 4. The prompt

SkyrimNet has this feature, its Universal Translator, and the owner pointed to it (2026-12-25). It takes each stock line as
the game is about to play it and has a model say it again, by a speech pattern written for a person, a people or a group.
What it does, read from its prompt and its settings, and what we make of it:

| SkyrimNet | Ours |
|---|---|
| The line is what the person **needs to say**, not an answer to the talk; the talk so far only helps with how | The same. It is the main thing the prompt has to say |
| The meaning and the intent stay, the length is about the same | The same, but a little may be added: the owner wants it so |
| Only the line comes back, with nothing around it | The same, and our own check of a reply stands behind it |
| A line that is told in parts gets what was **already said** before it, so that the next part flows on | The same: the passage before stands there as the person's own last words |
| The first sentence at most ten words, more than one sentence for a long line: the voice can start sooner | The same, as a wish in the prompt |
| The person's profile and manner first, shared with the dialogue prompt, so that a server reads them once | The same: blocks 1 to 3 are the dialogue's own |
| Only the last five events, and nothing about what else the person may know | The last talk's lines, the place, the state of the quest; no knowledge lines, which would only pull them off the line |
| "If it fits already, leave it as it is" | **Left out:** with it a model hands back the game's words |
| One line at a time, when it plays | A passage, asked for before the key is pressed (§3, 3): Elden Ring cuts one thought into several lines |
| A model of its own may be set for it | Later, if a small one does it well: it is a simple job. Until then the dialogue's |

Our words, in the place of the task:

> Now you say this to the Tarnished, as you have it in mind: "…" Say it in your own words. Whatever it tells, asks or
> offers must be in there, with its names and places. You may add a little of your own. It is not an answer to anything:
> they have only come up to you. Begin with a short sentence.

After a choice, its last sentence but one becomes: "They have just answered: …". For a passage that goes on, what the
person said just before stands above it, and "Go straight on from there" takes the place of the opening.

## 5. What must be proven first, and by whom

| | Question | Whose |
|---|---|---|
| P1 | The next lines from a talk's script with the flags as the talk began, with nothing told wrong in an evening of play (0013 §20.4) | Quarry |
| P2 | The person's own row of the talk sheet with its text's number at none: is the text gone, and the band, and does the line last as long? (first-writes §3.4, step 3) | Lodestar |
| P3 | The same with the voice's number: is it silent, and does the line run on, neither rushing by nor hanging? (step 4) | Lodestar |
| P4 | That a save keeps nothing of a changed row (step 2) | Lodestar |
| P5 | Does the choice appear untouched, and at its time, when all lines before it are hidden? (step 5) | Lodestar |
| P6 | Our own sign that the game is speaking, without the subtitle: the talk's record alone (first-writes §3.5) | Engine Support |
| P7 | The person's own version: is it true to the line and no copy of it (tests/told), and is it there in time? | Engine Support |

*Later (2026-12-26, the owner's trial, WHY§2023):* with a line's text and voice both at none before the talk begins, the
line lasts no time at all, so the two numbers together are out. The game's own loudness of voices at nothing and its
subtitles off keep every line's length, within 0.05 s in three lines heard twice, and the talk goes on as ever; the band
goes with the text. But that is everybody's voice, and the owner wants single people silenced and no setting touched
(O267, note). So the order is: the row's text at none alone, and its voice led to a silent recording that is long
enough, both not measured yet; then the running loudness. P4 stays open with the rows: the trial's compare gave no
answer.

*Later the same day (the trial's second run, WHY§2029):* the text at none alone works for one person: no subtitle, the
voice heard, the lines' lengths kept. The voice at none alone makes the game skip the line, so a line's length comes
from its voice. For the voice there remain, in this order: a number that no recording has, a silent recording that is
long enough, the running loudness while that person speaks. All lines of a talk are changed before it begins.

*Later (2026-12-27, O268's note):* P4 is answered for the text. One line's text number stood at none for 71 seconds
while the game saved, and that part of the save was the same in all four copies: a save keeps nothing of it. For a
voice's number the same is LIKELY, not read.

*Later the same day (package 67, WHY§2053):* a number that no recording has makes the game skip the line as none does. A
line lives exactly as long as the sound its number leads to, so the silent sound comes first: whether the game has one,
long enough and in the speaker's own bank, is counted in the player's own files. The running loudness is one number for
all voices; it is left alone unless there is no silent sound and the owner wants it all the same.

*Later the same day (package 69, O279, WHY§2095):* P3 is answered, and the running loudness is out. Three lines of one
person led to a silent sound of the game's own were not heard, none was skipped and none hung, and each stood as long as
that sound, whatever its own length: 5.0 seconds with the longest one found, 1.0 with another. With the text at none as
well the line is neither seen nor heard and keeps that length. So EldenNet picks how long the game's talk stands on each
line, up to five seconds, and a talk is a run of them. What comes after hidden lines, a list or a choice, is the next to
be tried (P5), a list first, beside another person.

*Later the same day (packages 71 and 72, WHY§2095):* P5 is answered: a list opens by itself after hidden lines and works,
and so does a choice inside a talk. A line is hidden only once it has been heard, or known beforehand, so a line met for
the first time still comes as made. The talk is over once no list's or choice's window is up, the menus' number for a
list is 0 or all ones, and two seconds have passed in silence, on more than one look.

*Later (2026-12-28, Lodestar's round 66, WHY§2133; still a lead):* the window that a talk opens has the choice by itself,
for a question inside a talk too: all ones while it waits, then the script's own number of the answer. With it the
passage behind an answer can be asked for as soon as the player has chosen; today that waits for the first line behind
it. So far both numbers are only counted, against what the script has on offer at that moment. The takeover uses the
window's once the log of real talks has shown that it is the script's.

If P2 fails, the text's own entry comes next, and a hook of ours on the look-up of texts last (O65), each with a spike of
its own. If P3 alone fails, the owner decides whether they want the text without the voice.

## 6. What leaves the PC

As 0017 §6, by the owner's answer to O264: the passage goes to the model the player uses for dialogue, and the switch says
so. It is in none of our files or logs, and not in the log download. With a voice switched on, the person's own words go
to the player's speech server; the game's lines never do.

## 7. The switches

On Voice › Text and subtitles, under one heading:

| Switch | At first | What it says |
|---|---|---|
| EldenNet speaks the game's talks | off | "When you talk to someone with the game's own key, they say their lines in their own words, with EldenNet's subtitles and voice. The game's choices stay. The words of those lines go to the AI model you use for dialogue." |
| Hide the game's subtitles and voice for these lines | on with the first | "Off: you hear and read the game's line, and theirs after it." |

The second one is the owner's of the same day (O256's Later). With it off, the person's own version comes after the
game's line and not over it. Neither is shown before it works.

*Later (2026-12-25, engine 208de15f):* the first is `features.game_talks`, off at first, on Settings › Interface until Voice ›
Text and subtitles is built, as Floating Text is. A build that does nothing with the game's own talk shows it on no page;
one that only tries says so in the switch's own words, and that the lines go to the player's model all the same.

## 8. The order of work

1. Voices (O260), for the person's own version is to be heard: under way.
2. P1, on Quarry's reader; P2 to P5, after the reading round that is with the owner now.
3. The engine's side on the stand-in game: a talk of its own with a script, lines, a choice; the rules of §3, each with a
   test; then a package with the reader alone, which hides nothing and says in the log what it would have done.
   *2026-12-25:* all of it, P6 and P7 included, is Engine Support's.
   *Later (2026-12-25, engine 208de15f, WHY§1920):* built and tested on the stand-in game, with nothing hidden: the rules
   of §3 with a test each, the prompt of §4, the reader's process beside the game, the words and the flags read there.
   Four ways, `debug.game_talk`, or a test build's own by `EN_GAME_TALK`: `off`; `dry`, which makes the versions, shows
   nothing and says in the log what would have been ready in time; `after`, their own words after the game's line;
   `over`, for the packages that hide. Whatever the way, nothing is done without the player's switch (§7), in a test build
   too. The first package is `dry`. It waits for the reader: its answer is built (P1), and in the owner's count of
   2026-12-25 it reached a line in none of the game's 365 scripts yet. P6 is built on the talk's record; P7's first
   run is read (WHY§1921): the wording stays, and a version is ready within a second.
4. The first package that hides, for a person of no quest, with the owner's yes.

## 9. How the lines are hidden (2026-12-27; written, not in any package)

What the trials allow is three parts, so that the one that writes has as little to decide as can be.

1. **The core names the lines, and how long each is to stand.** It knows the passage, its own words' length and where
   the talk is. Our words' length is the voice's, from its samples, else the time the subtitle needs to be read. The
   game has two silent sounds, some 1 s and some 5 s long; their lengths are read from the player's own game each time,
   and neither number is in our code. A passage's lines get the short one first and the long one last, so that together
   they stand about as long as our words. What we need beyond that stays with the next passage's lines.
2. **A keeper in EldenNet's DLL gives the orders,** a row at a time: held with a sound, given another sound, let go. A row
   that anybody says at that moment is left alone, since the game has read it. A row that is refused is tried again after
   half a second. When the core has named nothing for a second, all rows go back; when another player is in this world,
   or the place is no place for EldenNet (the gate), at once.
3. **The hand is a file of its own** (`eldennet-hand.dll`), beside EldenNet's DLL, and the one file that may ever write
   into the game: these lines, and the compass once O280 is built. It is loaded for a switch that is on and not
   otherwise. It knows four numbers of a row, writes nothing but none and the two sounds there, checks what stands there
   first, keeps what stood there, and puts it back by itself when nobody has called it for a second.

   *2026-12-28 (O261's yes to turning people):* the file has a source for each kind of change now, one for these lines and
   one for the turn, and a kind that the build doesn't name isn't compiled into it. So the file that turns people can go
   into a package while the one that hides lines can't: the build refuses that kind for a package, and the package's
   builder reads in the finished file which kinds it has. Each kind has its own switch and its own table of calls. What
   they share is the export, the lock, the thread that looks, and the word that puts everything back.

   *2027-01-01 (what the first package that turns people told, WHY§2161):* no call of the hand's waits any more, these
   lines' included. The keeper leaves an order for a row and takes a copy of how it stands with it: asked for, held, or
   gone. The hand's own thread alone looks at the game's memory and writes there, one order at a time, under no lock, and
   asks the system about the list's stretch of memory four times a second and not at every look. So a row counts as
   hidden a little after it was asked for, once all of it is written. A line that the game begins before we know of that
   is the game's: nobody can tell whether it read the row before or after, so the order is taken back (rule 2).

What follows from it for the rules of §3:

- **Rule 1.** A line is hidden only once our own words for its passage are ready. Without a silent sound, or without the
  hand, nothing is hidden and everything is as before.
- **Rule 2.** A line counts as ours only if its row was held before the game began it. If one row of a passage was not,
  the whole passage is the game's, seen and heard as it was made. Should the game after all say a line itself while ours
  is being spoken, ours ends at once, and what the passage has behind that line is asked for anew: a person has one mouth.
- **Rule 5.** The core sees the game's hidden line pass on, and knows which passage it is at. A list or a choice that the
  game brings ends nothing: our words are spoken to the end of the sentence.
- **Rule 6.** A hidden line that ends well before its silent sound was passed on by the player's key. That passes our
  own sentence on, or ends our words if it was the last line.
- **The end of a talk** is two seconds without a line and without a window of the talk's (a list, or a question inside
  it), and without the number of an entry that the player chose from a list, which stands through a shop and through the
  words behind that entry. An offer to talk, back on the screen, ends it at once. A line is over once it has been gone for
  longer than one look.

What could go wrong, for the question to the owner before the first package that hides:

| What | What the player would see | What stands against it |
|---|---|---|
| Our own words fail after the line was hidden | A silent person for one line, at most five seconds | Hidden only with the words ready; the row is let go at once, and the next line is the game's |
| EldenNet stops in the middle of a talk | Up to one second more of hidden lines, then the game's | The hand puts back by itself |
| The game itself is ended by force | Nothing: the rows live in memory alone | A save keeps nothing of a text's number (P4); of a voice's, LIKELY |
| Another person says the same row at that moment | Nothing: the row is left alone | Checked at each look |
| The writes cost the game's frame time, as they did when somebody was turned in prealpha.24 | A tenth of the frames, LIKELY more with several rows | No call of the hand's waits: the looks and the writes are a thread's of their own, and the log tells what each step on the game's thread cost |
| Another player comes into the world | Nothing of ours: the lines go on as the game has them | The same gate that silences EldenNet lets every row go, whatever the core names |
| A game of another version | Nothing is hidden | The places are found and checked at each start; one doubt, and no row is given to the hand |
