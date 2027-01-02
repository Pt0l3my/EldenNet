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

*Later (2027-01-01):* the talk key too, once, for one thing alone: §10. The rest stands.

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

The owner's word of 2026-12-28 (O286): the light is moved and the choice made for the player, in one go and with no
second yes. So the five points below are one answer. A trial still takes them one after another (section 8).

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

1. A merchant's list: down one line and up again. Nothing is chosen.
2. The tester presses keys on purpose while ours move the line, ten times. Each time ours has to stop, and nothing may
   be chosen.
3. The same list: to the line that leaves, and choose it.
4. A question that comes back: its harmless answer.

## 9. What is needed first, and whose it is

| | Whose |
|---|---|
| The window's leads confirmed, its kind, and whether the mouse lights a line | Lodestar: the next reading round |
| That the rows we read are the rows the game shows | Engine: the round with prealpha.22 |
| Which line is which entry: answered (K1391, section 4), to be held against the game | Engine: the round with prealpha.22 |
| Whether GraceUI's filter can answer "this key is held", for how long, and with what limit of its own | Grace |
| The player's own keys: where the game keeps them | Lodestar, later; not needed for a trial with the default layout |
| The owner's yes to the way, and then to the package | Engine asks |

## 10. The talk key, once (2027-01-01)

The owner, after playing prealpha.23: "I couldn't find the buy button, and could not access sell menu." A button on our
screen leads to the game's own page: the game's talk with that person is opened by its own key, their list comes as it
always does, and the line is chosen in it as in §4. What is bought or sold on that page is the player's own press.

**When it is pressed.** All of this at once, on a look at the game no more than 150 ms old; otherwise not at all:

- the game itself offers a talk, by the number that the build's table names for one. The same key lifts an item, opens a
  door and rests at a grace, and those offers have other numbers. A build whose table names none presses nothing;
- the offer is on the screen, and is with the very person whose entry was pressed;
- no window of a talk is up;
- our own screen holds the player's keys, and is still the one on which the button was pressed.

**Once.** Whatever comes of it, it isn't pressed again for the same wish. If the offer doesn't stand within two seconds,
or the game does nothing with the key, a line of ours says which key and which entry to take by hand.

**How we know that it worked.** The offer goes and the person speaks, or a window of a talk comes up. That somebody
speaks is not enough: what people call out by themselves leaves the offer where it is (round 34).

**What could go wrong, in plain words.**

- The game's offer changes within that tenth of a second, and the key does what the new offer says: an item is picked up,
  a door is opened. At a grace the player would rest, which brings the enemies back.
- The person begins with something else than their list, such as words that belong to a quest. The talk is then the
  player's, as if they had pressed the key themselves, and nothing is chosen in it.
- The player has another key for talking. Then the key that we press does whatever they have put on it. Until the game's
  own settings can be read, this works for the default keys alone, and the page and the sheet of steps have to say so.

**Built** behind the same switch as the choosing, off at first and only in a build that has it; tried on 20,000 made-up
courses, and in the stand-in game once the button is there. What is missing: the number of a talk's offer (Lodestar) and
the button (Engine).

*Later (2027-01-01, Lodestar).* The number of a talk's offer is **7000**, in all 204 stretches of it in the 22 recordings
that are still there, each with its words on the screen and the character at hand ([WHY§2155](../../REASONING.md)). It is
in the build's table now. Once the offer stood for 0.09 s alone and then went for four seconds, with the player standing
still, so the key waits for two looks in a row that have it, a tenth of a second apart. No recording holds the player's
keys, so that the talk's number always means a talk is not yet shown: package 78 lets the tester press the key once under
each of two offers, beside one person and an item at their feet.

*Later (2027-01-01, Lodestar's round 74).* It is shown: five presses under 7000 each began a talk, and one under 2000
picked the thing up. Where something lies at the person's feet, the game offers that first; the talk then waits for the
player's own key that changes the act, and ours isn't pressed.

*Later (2027-01-01, Grace).* GraceUI 0.2.201 has an action of its own for this key. The player allows it by its name, so
whoever has allowed the three before is asked again; its page says which keys EldenNet would press. While the player
turns the camera with the right button held, no key is pressed at all.

**The camera turned in between** (the owner's fourth point on prealpha.23, GraceUI's D540). The mouse moves the lit line of
a list as well, and GraceUI takes no tap meanwhile. So an answer waits, for 15 seconds at most, and then begins anew from
wherever the light is. The look at the list has to be from after the turn's end, which EldenNet hears of a moment late:
the first wake that hears of it still counts as turned ([WHY§2156](../../REASONING.md)). A choice that is pressed already
is followed to its end, and is never pressed twice.

**A box opened with the pad** leaves the mouse to the game, and somebody may have a mouse button for talking. There
GraceUI holds the mouse back as well, for 150 ms and to the end of the key. The same goes for the choice in a list, with
one thing more: the mouse moves the light, so the choice waits for a look at the list that is newer than the holding
back. EldenNet looks ten times a second, five while the PC is slow, so the holding back begins at most 110 ms before the
next look is due.

## 11. A purchase, in one go (2027-01-01)

The second stage of the owner's sixth point: "Buy" on our screen does the whole of it (O286's note of 2027-01-01).
This is on paper. It waits for what Lodestar's package 78 reads of the shop, and it gets a switch of its own, off.

**The one rule that it stands on.** The key that chooses is pressed on a page of goods only when the game itself says
that the lit thing is the wanted one, by **its own number**: its row in the shops' table, or the thing's. Our grid has
both for each good, so a mistaken place doesn't matter, and a good that we left out only costs a few steps more. Its
place alone is not enough: a wrong order would buy the wrong thing, and nothing would tell us before. If the number
can't be found, "Buy" stays the way into the game's own page (Grace and Lodestar say the same). The number has to be the
good's alone on that page: the shop's row, or the thing's together with its kind. A merchant may have the same thing
twice, a cheap one and more of it dear; by the thing's number neither of the two is bought for the player (Quarry).

**Seen twice.** The page is read while the light moves, so its place can come with the number of the good before it.
Where we left a good out, such a look even fits, and the good beside the wanted one would be chosen. So two looks, one
after the other, must say the same before any choice; and a number that isn't ours ends it only when two looks say so.

**Step by step.** The player has the good marked in our grid and presses "Buy".

1. **Before any key:** the good's price is one in runes, the player has as many, and the good isn't sold out, all from a
   look no older than a second. The runes held are noted.
2. **The way in** of §10 opens the game's page: the talk, the list, the entry that sells. All of its stops hold.
3. **To the good.** The light goes there by single presses, each one seen before the next: up before across, and across
   before down, so that it is never sent to a place that the last row doesn't have.
   It needs two presses that GraceUI's filter doesn't have yet, one to the left and one to the right.
4. **The keys held back, one more look, and the choice,** as in §4. The look asks the rule above.
5. **The box for the number.** If one comes, it has to say 1, and it is accepted so: the first version buys one piece
   for each press of "Buy". If it says anything else, or another window comes, stop.
6. **A yes or no,** if the game asks one: it is the player's to answer, and ours ends there (Grace, Engine). With the one
   good that was bought so far none came (round 73).
7. **It is done** when the runes held have fallen by the price, and by nothing else, within two seconds. No key is
   pressed again for the same wish, whatever is seen.
8. **Out again:** one press of the key that goes back closes the page, and the list stands. It is pressed only on a look
   that shows the page, and never twice: once the page is gone the same key does something else. Our screen is there again
   once that list is gone. The key that goes back is the third that GraceUI doesn't have yet.

**What stops it** is §5, and these: the page has more or fewer things than we know of, or another number of them than
before the first press; the light is somewhere else than one step further; the runes change before the choice; ten
seconds since the first press. After any stop the game's page stays open, and the player goes on by hand.

**What could go wrong, in plain words.**

- **The wrong thing is bought.** The runes are gone, and what a merchant has one of is gone with them. Nothing gives
  them back in that save but selling it again for less. The rule above, one piece at a time, and the look at the runes
  are there against it: a second wrong one can't follow the first, for the whole thing stays off until the game is
  started again once the runes fall by another sum than the price.
- **Bought twice.** Only if a key were pressed again; none is.
- **Nothing is bought, and it isn't seen why.** A line of ours says so, and that the page is theirs.
- **It can't be told.** If the runes can't be read after the choice, our line says just that, and never that nothing was
  bought, for the player would press "Buy" again.
- **The player's runes at stake.** They stand before a merchant, and a fight may begin: §5 stops everything then.

**The trial,** on a character made for tests, the saves copied first:

1. The light goes to the third good and back, and nothing is chosen. The log tells at each step whether the game's
   number and ours agree, yes or no.
2. One arrow or a throwing knife, bought once from our screen; then the same with the runes too few, where nothing may
   be pressed.

Between the two stands a lock of EldenNet's own (Engine): "Buy" stays shut until, in that run of the game, the first has
gone right with the same number at every step. One number that differs, then or later, shuts it until the next start.

**Several pieces at once** comes after that: the same box, its number read after each press.

**Selling** from our screen needs more: the player's own things, read and shown as a grid, with the sorts that the
game's page has. Until then "Sell" leads into the game's page, as in §10.

| What is needed | Whose |
|---|---|
| The lit good's place, and how many things are on the page | The place is a lead since round 74; the rest Lodestar: package 79 |
| The lit good's own number | Lodestar: package 79, some five minutes |
| The box for the number of pieces, and whether a yes or no follows | Found by package 78, a lead; none follows |
| How the light goes at a row's end | Told by package 78: on to the next row |
| Three more presses, left, right and back, and a page of goods allowed by a tick of its own | Grace |
| The button, its words, and the switch | Engine |
| The going to the good, the looks, and the sum | Engine Support |

*Later (2027-01-01, Grace; GraceUI's G58, open until package 78 has answered).* Its conditions, all taken over: a switch
of its own for each mod, off, so that nobody who has allowed the answers is asked again; every press on a page of goods
marked as one, with left, right and back there alone, and back never the Escape key; the player's own press on "Buy"
first, seen by GraceUI itself, after which the marked presses are taken for 30 seconds and two of them may choose, the
good and the box that says 1 (a yes or no stays the player's);
and whatever ends one press early ends them all. So neither a fault of EldenNet's nor a model's words can buy.

*Later (2027-01-01, Lodestar's round 73 of package 78: the owner bought from Merchant Kale, 18 goods).* One session, so
each of these is a lead until EldenNet's own reader has read it:

- **The box for the number** shows itself in the menus' open kinds (0x80004 becomes 0x4, and back when it closes), while
  the window stays the shop's. Its number can be read, and was the one on the screen at four rests. It opens with 1, and
  OK is lit.
- **One press of OK bought.** The box closed, the page stayed, and no yes or no followed. So a piece takes two choices,
  the good and OK, as many as GraceUI lets through for one press of "Buy". Seen once, with a good that never runs out:
  what comes with the last piece of something isn't known. If the game leaves the box out there, the runes fall at the
  first choice, and step 7 takes that as bought.
- **The light:** five goods in a row; right from the fifth goes on to the first of the next row. Opened anew, the page
  has its first good lit, and not the last one. Once it is closed, the person's list is there with its first line lit.
- **The page for buying has the row of kinds as well**, with its two keys. A page that shows one kind alone has fewer
  things than we know of, and is left alone.
- **The lit good's place** has a lead since round 74, behind the window's own object. It counts empty places too, where a
  group of goods begins a row of its own. The owner's picture of a merchant's page shows no such row (proposal 0024 §10),
  and Lodestar has looked again: the empty places were on the page for selling, and the page for buying had its 18 goods in
  four rows with only the last one short. So the steps here, which take the things to stand without a gap, fit the page
  for buying. Selling in one go would need the rows.
- **A page with a single thing** gives nothing to see the light move by. Nothing is bought there until another page has
  shown in the same run of the game that the light goes where it is sent, and our screen says so in words of its own.
  In Quarry's 100,000 made-up shops, 1 to 40 goods each, 97 of 100 were bought so, and never a wrong good.
- **Its number was not found.** Package 79 looks for it beside that place, and tells the shop's row from the thing. Until
  then "Buy" leads into the game's page.
- **Selling** goes the same way: the box opens with 1, one press of OK ends it, and no question follows.

**Built as far as it goes without the game** (`goods_pick.hpp`): the steps 3 to 8 as pure code, held against a made-up
shop in 20,000 random courses, in which no other good was ever chosen and no key was pressed twice. Quarry read it and
found five cases more; with looks taken while the light moves, the courses found the one of "Seen twice" (WHY§2186).
Quarry then let the numbers come late by a time and not by a look, and two looks were not enough: after each step the
number must have changed as well as the place. A page that doesn't tell how many things it has isn't pressed on. It is
called by nothing yet. What the page shows, and the presses, come to it once they can be read and made.

## 12. A sale from our own screen, in one go

*2027-01-02. On paper, with its pure steps written (`src/eldennet/src/sale.cpp`) and called by nothing. In full in
[Quarry's sheet](../../quarry/2027-01-01-a-sale-in-one-go.md); what differs from a purchase (§11):*

- **Only what there are two or more of,** one piece a press, and only tools and materials at first. So nothing there is
  one of can go by our hand. For everything else the button stays the way into the game's own page, and our screen says
  which of the two it is before it is pressed: "Sell one for 100", or "Sell in the shop".
- **The proof is the list of what the player carries,** read after the choice: one piece fewer of this thing and all the
  rest as it was. The runes alone prove nothing, for they rise for other reasons too (WHY§2213).
- **The page has empty places,** so the steps go by places, and an empty one has to have no number. The order on the
  page may be the player's own; nobody has looked at that yet.
- **A lock of its own.** That the light went right on the page for buying proves nothing here. The wrong thing gone, or
  a sum too small, shuts selling until the next start.
- **It waits for the same answer as §11,** the lit thing's own number (package 79), and comes after the purchase has gone
  right once in the game.
