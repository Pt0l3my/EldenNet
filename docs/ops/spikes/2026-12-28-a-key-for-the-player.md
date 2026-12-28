# The game's own keys, pressed for the player: a plan on paper

Asked for by Engine (K1389), for proposal 0024 §7 and §9: when the player has answered a person in words, the game's
own list or question still waits for a key. **Nothing here is built, and nothing may be run.** The owner has said yes
to reading the choices (O285), not to this. The question is Engine's to put to them, with a package of its own.

## 1. What we can read by now

From round 66 (docs/ops/probes/2026-11-22-l5.md), leads until EldenNet's own reader has read them on another list and
another question:

- whether a window of a talk is up, how many lines it has, which one is lit, and the number of the entry that was
  chosen (all ones until one is);
- a list goes round at its ends, a question does not;
- not yet: which kind of window it is, by its class (the next reading round); and which line of the window is which
  entry of the talk's script. That is Engine's, from the player's own files, and it is held against the number of lines
  first.

So a press can be checked before and after it, and that is what this plan rests on.

## 2. Which key

Three actions and no other: one line up, one line down, choose. Never the key that goes back, never the talk key, and
nothing on a page of goods, where the key that chooses would buy.

It has to be the key as the player has set it. Where the game keeps the player's own keys is not found yet. Until it
is, a trial can only use the game's default layout, and its sheet asks the tester whether they have changed theirs.

## 3. How it reaches the game

| | Way | For | Against |
|---|---|---|---|
| k1 | **Through GraceUI's filter** | The game asks Windows which keys are held, frame by frame, and GraceUI already stands in that question: while its chat box is open, it answers "none". For a press it would answer "this one", for a few frames. No new hook. It sees the player's real keys and can hold them back, so the two never mix. Nothing reaches any other program | It needs a new entry in GraceUI, which is Grace's and the owner's to allow. A pad that the filter doesn't see isn't held back |
| k2 | `SendInput`, Windows' own way to press a key | No hook at all; the harness types so already | It goes to whatever window is in front at that moment, another program's too. The player's keys mix with ours. It can set off hotkeys, ours or another program's |
| k3 | Writing the lit line or the choice into the game's memory | | A write into the game's own window, past the code that belongs to a press. Not proposed |
| k4 | Calling the game's code | | A question of its own (O65). Not proposed |

**Recommended: k1.** With k2 a wrong answer can't be ruled out, for the player's own press can fall between our look
and our key.

Whether a talk's window takes its keys by a road on which GraceUI's filter stands: LIKELY yes. In round 66 the note
box, which holds the game's keys back as the chat box does, was open three times over a list or a question; each note
was ended with Enter, nothing was chosen, and the lit line didn't move in the two that were followed. Package 76 asks
it of the arrows and of the key that chooses. If they are held back too, the window has no other road for them.

By which of the filter's roads (the window's messages, DirectInput, a pad) it asks need not be known for a press: a
real key shows on all of them at once, and so must ours. If Grace wants to know, her filter can count, while EldenNet
says that a window of a talk is up, how often each road was asked, and nothing of what was answered. A road that is
never asked is out.

## 4. One answer, step by step

Before anything, the player has said it or clicked it, and three things hold together (Engine's K1391): the number of
rows that Engine reads from the script equals the window's number of lines or answers; the window is of the expected
kind by its class; and no row on the way there is unsure. If one of them fails, nothing is pressed. The rows stand in
the order in which the script puts them on the list, those alone that hold now. That the game shows them in that order
is LIKELY; the round with prealpha.22 holds the two against each other.

A question of which one answer is unsure is never answered by us, even where the wanted one is sure (K1393).

It comes in two steps, each asked of the owner by itself (O286). **(a) The line alone:** points 1 and 2 below. EldenNet
moves the light to the wanted line, and the player presses the key that chooses. Nothing can be chosen wrongly.
**(b) The choice too:** points 3 to 5 as well, for lists and questions that EldenNet reads whole, and only after a round
of (a) has gone well.

1. **Take hold.** The window is up, of the expected kind, and nothing is chosen. The player holds no key.
2. **Go to the line,** one press at a time, always the straight way and never round the end. A press is held for three
   frames. Then the lit line must be the next one within half a second. If it is any other, or hasn't moved: stop.
3. **Hold the player's keys back,** for this step and the next alone, 150 ms at the most.
4. **Look once more:** the same window, the same number of lines, the wanted line lit in three looks after the keys
   were held back. Then the key that chooses, once. If the mouse moves the lit line (the next reading round asks), the
   last look and the press belong in the same frame. This look also asks that the talk is still with the person whom the
   player answered (the talk record's speaker), since another's window may take the first one's place.
5. **Look afterwards.** The number of the chosen entry must be the wanted one within a second: the one that the script
   gave that entry, which Engine holds for each row. If it is, done. If nothing was chosen, give up: the choosing key is
   never pressed twice for one answer. If it is another number, the choice was wrong. That is seen at once but can't be
   undone: tell the player, write it in the log, and leave the whole thing off until the game is started again.

## 5. What stops it

| What | Then |
|---|---|
| The player presses any key or button, or moves the mouse | Ours is let go, nothing is chosen, and the window is theirs until it closes |
| The window closes, or another takes its place | Stop |
| The game's window is no longer in front | Stop |
| The player is struck, or a fight begins | Stop |
| Five seconds since the first press | Stop |
| EldenNet falls silent | The filter lets go by itself: a press that isn't renewed within 200 ms ends |
| In a trial, the End key | Stop, and no more presses in that run |

After any stop the game's own window stays as it is, and the player answers by hand.

## 6. When the player presses at the same time

- **Before the first press, or between two:** the filter sees their key first. Ours isn't sent, and we stop.
- **During one of our steps:** theirs goes through as soon as ours is let go, and we stop. The lit line may stand
  anywhere, but nothing has been chosen.
- **During the choice:** their keys are held back from before the last look until ours is let go. So nobody can move
  the line between the look and the press. A key they still hold afterwards counts only when it is pressed anew, or it
  could answer the next question.

With that a wrong answer is ruled out for the keyboard and for pads that the filter sees. Two gaps are left, and both
have to be looked at before a trial:

- **The mouse.** Resting on a line may light it, and the game may ask for the pointer's place by a road the filter
  doesn't stand in. The next reading round can show whether the mouse moves the lit line.
- **A pad through Steam's own input,** which may pass the filter by. If the lit line ever moves while the keys are held
  back, the choice is not made.

## 7. What could go wrong, in plain words

- The wrong line is chosen. In a quest that can't be undone in that save. §4 and §6 are there against it, and a trial
  uses only a list whose lines do no harm and a question that comes back.
- The key does nothing: the game's own window stays, and the player answers by hand.
- The player's keys stay held back. The limit of 200 ms is the filter's own and doesn't depend on EldenNet.
- A key stays pressed for the game: the same limit ends it.

## 8. The trial, when the owner allows one

A package of its own, offline, with a character made for tests, the saves copied first, a closed list of places, no
step above two minutes. Each part only if the one before went well:

First (a), the line alone (O286), a round of its own in which the choosing key is never pressed by us:

1. A merchant's list: down one line and up again.
2. The tester presses keys on purpose while ours move the line, ten times. Each time ours has to stop, and nothing may
   be chosen.

Then (b), the choice, with a yes of its own and only if (a) went well:

3. A merchant's list: to the line that leaves, and choose it.
4. A question that comes back: its harmless answer.
5. Point 2 again, with the choice at the end of the way.

## 9. What is needed first, and whose it is

| | Whose |
|---|---|
| The window's leads confirmed, its kind, and whether the mouse lights a line | Lodestar: the next reading round |
| That the rows we read are the rows the game shows | Engine: the round with prealpha.22 |
| Which line is which entry: answered (K1391, section 4), to be held against the game | Engine: the round with prealpha.22 |
| Whether GraceUI's filter can answer "this key is held", for how long, and with what limit of its own | Grace |
| The player's own keys: where the game keeps them | Lodestar, later; not needed for a trial with the default layout |
| The owner's yes to the way, and then to the package | Engine asks |
