# Two spikes that would change something in the running game: a design on paper

*Lodestar, 2026-12-25, at Engine's K816, for O261 (the one spoken to turns to the Tarnished) and the second switch of
O256 (one person's subtitle hidden while they talk). Since the evening of the same day that switch is part of a whole
feature (O267, proposal 0018): the game's talk runs, and neither its text nor its voice is seen or heard. Section 3 is
written anew for it, with what the tapes say about a line's length and its start. Nothing of it is built. No package carries any of it before the
owner has seen the way and its risks. FACT, LIKELY and SPECULATION as in the reasoning log.*

Every round so far has only read. These two would be the first to write. So the paper says what we know, which places
would be written, what could keep the change, how it is undone, what a crash in the middle leaves, and which steps that
only read come first. The short version:

| | O261, turning to the player | O267, a line's text and voice |
|---|---|---|
| Way to try first | the place in the person's own speech part where the game asks, step by step, whom they look at: 8 bytes, found today on a tape we had | the text's and the voice's number in the person's own rows of the game's talk sheet, 4 bytes each; the text's place is proven, the voice's likely |
| Hook needed | no | no |
| Can a save keep it | LIKELY not: it is the body's own state in memory | **to be proven first**: a save carries a packed copy of the game's sheets |
| A crash leaves | nothing on the disk, if that holds | the same |
| First step | a reading round, no write (package 62) | the save's copy (3.5) |

## 1. What holds for both

1. **Never in the player's build.** The code that writes is compiled into the probe build alone, in a file of its own,
   and the check of the finished programs refuses a release that holds it. The reader stays as it is.
2. **A closed list.** The code names each kind of place it may write, with its greatest size. It takes no address and no
   place from a job file, a setting or a message.
3. **Proven again at each write.** The body is found by its handle in the same step, carries that very handle, is alive,
   at peace, near and among the characters loaded; the row is the one whose number was asked for. In doubt, no write.
4. **Only over what we expect.** A place is written only if it holds its value at rest or our own. If the game has put
   anything else there, we let go at once and don't try again in that talk.
5. **A ledger.** Each place, its old value and ours stand in EldenNet's own memory until the old value is back. It goes
   back at the end of the talk, when the player goes out of reach, at a fight, at the game's own talk, at a filmed
   scene, at a loading screen, at the menu's page for quitting, when the reader stops, and after a minute without a
   reply. The report tells for each write how it ended.
6. **The save.** The spike is played on a character made for tests. The launcher already copies the saves before a round.
   What the write could have left is then looked for in the save itself (3.4) and by loading the character again.
7. **Single-player and offline only,** as every round.
8. **A stop for the owner.** One key puts everything back and ends the job.

One thing is unlike any reading. EldenNet reads from a thread of its own, some ten times a second. A write from that
thread lands anywhere in the game's own step. A single aligned value of 4 or 8 bytes is never seen half written, but the
game may put its own value back before anyone has used ours. Each spike therefore counts how often the place still held
our value at the next look, and what was seen of it in the game.

## 2. O261: the one spoken to turns to the player

### 2.1 What the tapes we have show

Read again today: the tapes of rounds 42, 43, 46, 48 and 49.

- **The game turns a person who stands** (FACT, one case, round 49). D stood with his back to the player, 165° off. The
  talk was opened with the key, at 2.2 m. 0.4 s after his first line began he started to turn, and 4.1 s later he stood
  11° off, having gone past the player by a little.
- **It is a fixed turning step of the animation** (LIKELY). His heading moved by 180.0°, in uneven strides. So the game
  picks a turn that comes near and doesn't fit it to the player.
- **He did not turn back** (FACT for what the tape holds). For 17 s after the talk, until the player travelled away, he
  stood as he had ended.
- **A call doesn't turn him** (FACT, two cases, round 48). The same man called out twice with his back to the player,
  from 8 m, and kept his heading.
- **Those who sit or are stuck don't turn** (FACT). A great pot stuck in the ground stayed 111° off through two talks at
  2.6 m. Nobody seated moved.
- **Being spoken to from behind turns nobody by itself** (FACT, round 52: one turn in six talks). Varre and Kenneth
  Haight kept their bodies still in both talks each, with the player behind them and walking round them. Their heads
  followed, to about 60° each side (seen by the owner), Kenneth's chest a little with it. D turned in his first talk and
  not in his second.
- **What turned D is an animation of his own** (FACT, round 52): 7.0 s long, begun in the look of the key press, with
  the half turn built in. It belongs to his first scene (LIKELY). So his turn is no general way of facing the player.
- **The game's talk scripts have an order for it** (a lead, from our own notes, ER01 and ER03): one that turns a
  character to face a target, with an animation; and one that sets whom a speaker looks at. Neither has been seen at
  work by us.
- **Few people have the first, nearly everybody the second** (Quarry's count over the game's 365 talk scripts, FACT as
  counts, the meanings leads): 28 orders to face a target, in 18 scripts; the look-at in 316 scripts under a condition
  and in 10 without one; an order "turn to face the player" in none. So the head that Varre and Kenneth turned is
  LIKELY the rule of the game's talks and the body the exception, told for each person by their script. Turning to the
  player would then be something that EldenNet adds for most people, not something that a talk of ours fails to start.
- **The game has two settings for it** (ER03 §3.1, a lead): the angle at which the movement of a talk begins and the one
  at which it ends. We have not read their values.
- **Whom the 28 orders name** (Quarry's list, FACT for the scripts): the same target each time, LIKELY the player. 17
  name no animation, 11 name one. Five of our people have them, Boc, Jar-Bairn, Miriel, Melina and Rennala, around
  services and menus (LIKELY), not in ordinary talk. **The order without an animation is the one general turn that the
  game has,** so it is the one to watch at work.
- **D's script chooses between two animations by an angle** (LIKELY; round notes, round 52, the later line).
- **The look-at that nearly everybody has names no target** (FACT for the scripts): it is switched on and off, as a
  pair, in every script that has it. So whom the head follows is LIKELY the game's own choice, the one who talks to
  them.

Three places in the speech part of a person, of which round 48's tape holds the first 256 bytes for the four nearest:

| Place | What it does | How sure |
|---|---|---|
| +0x28, our `spoken_to` | names the player for exactly as long as a line lasts, **in calls as in talks**: four calls of the pot, two of D, and two talks. D did not turn by it. So it follows the line and **is not what turns anybody** | FACT |
| **+0x30** | names the player, is emptied and names them again many times a second: filled in 87 of 363 looks through the pot's talks and in 39 of 143 looks between them, with the player at 2.6 m. In none of 534 looks through calls, from 7.9 m on. In none of the looks at the fighters of that tape and of the camp's | FACT for the counts; that it is **the game's own look-at, asked for afresh at each step** while the player is near, is LIKELY |
| +0x18, a few single bytes | the first is set while a line lasts. The second is set in a talk opened with the key and for a moment after it, and not in a call | FACT for this tape |

So the first way that K816 names, the look-at of the game's own talks, has a place now. Two things follow from how it
behaves. **A person who has a talk of the game's own, and whose player stands near, LIKELY looks at them already,**
without us. And a value written there lasts for a part of one step only, a quarter of it by the counts.

Round 52 on +0x30: for all three it names the player in talks opened with the key and next to never outside them (0 of
7,595 silent looks beside Varre and Kenneth). It stays for up to about a second and is empty for up to twelve, while the
head follows all along: **it asks for the look and does not hold it** (LIKELY). So these three do not look at the player
by themselves while silent (LIKELY). How long a write there would last is open again.

What we still don't know: how the order to face a target is carried out, and what it leaves on the body; whether +0x30
moves the head alone; and where the game keeps the heading a person wants (none was found in round 52).

### 2.2 The ways

| | Way | What is written | For | Against |
|---|---|---|---|---|
| a | **The look-at at +0x30,** named again and again while our talk is open | 8 bytes on the person's own speech part | the game's own movement; it lets go by itself within one step, so that **nothing has to be put back**, even if EldenNet stops in the middle | ten writes a second are too few for a value that lives for some milliseconds: it takes about one write a millisecond for this one place, or a step in the game's own frame. LIKELY the head alone |
| b | **The game's own order to face a target** (person, target, animation) | what the order leaves on the body for the game to carry out: unknown | the game's own turn, with feet that step, towards the player or anybody else | must be found first, on somebody whose script uses it. If it leaves nothing that can be written, the game's own function would have to be called in the game's frame: a new kind of step, a hook, the owner's approval (O65) |
| c | The heading a person wants | unknown | works without a talk | must be found first. What keeps an idling person still may put it back |
| d | The body's heading itself | the body's rotation | certain to show | the feet slide, and the ground and the animation disagree: **not proposed** |

`spoken_to`, which looked like the way at first sight, is out: the calls show that nobody turns by it.

### 2.3 The steps

1. **A reading round, no write.** Three standing people, each spoken to from behind and then walked round while they
   speak. Their speech part and all their other parts are recorded through the turn. Today's program can do that from a
   job file alone (`near_parts`, as round 48's camp had it). Its tape gives up a word only after 24 changes on end, so a
   wanted heading that jumps as the turn begins is kept, where one that never rests is not. (That is why no tape has the
   player's own: I searched three for a direction that runs ahead of their turning, and there is none left in them.) The
   questions: is +0x30 filled for each of them, from which distance, and does the head follow it (pictures); which word
   changes before the body's first stride; does the turn come again when the player walks round. One of the three is
   somebody with nothing to say, if there is one: do they look as well?
   *Done for the three who stand (round 52): see 2.1. What it could not show is a turn made by the general order.*
2. **The spike for (a).** Somebody of no quest, at peace, whose +0x30 stays empty beside the player. The player stands
   to their side. It is named for ten seconds, left alone for ten, and named once more while the player walks past. Then
   a loading screen, and the person stands where and how they stood at first.
3. **For (b), one more reading round.** The scripts are counted (2.1). Miriel at the Church of Vows and Rennala in the
   Grand Library both have the order without an animation and are easy to reach, and Boc too where he still lives. The
   player stands behind them or at their side when it is given; all their parts are recorded, no write. A spike for (b)
   comes only with a place found so, and on a paper of its own.
   *Package 65 is this round, a job for each of the three. By the counts of their scripts the order comes with an entry of
   Rennala's list and after the first entry of Boc's, so their steps open those entries and leave them again.*

### 2.4 What the owner should know

- **The first way gives the look, not the turn.** Someone with their back to the player would turn the head as far as it
  goes, and no more. "Turn to player" needs (b), and (b) needs one more reading round.
- **It would be more than the game does.** Of the three people read, two never turn their bodies to the player at all.
- **They will not turn back by themselves,** if it goes as D's own turn. O261 says "and then go back to what they did".
  The game itself leaves them turned until the place is loaded again. My advice is to leave it so.
- They will often stand a little off, some 10° to 20°, as in the game's own talks.
- Those who sit, lie, lean or are stuck get the head at most.
- **Who may turn at all** starts from Lore's list by person and stage (docs/lore, reviews/A5, none of it read in the
  game). A surer source is in our table already: the number of the animation a body is in, where 700 to 799 is a rest in
  a pose (confirmed by round 50). Anybody in one gets the head at most, whatever the list says. D's turn and the pot's
  stillness agree with the list.
- Two of the people are blind. They may turn towards a voice, but nobody's gaze that follows the player should be
  theirs.

## 3. O267: a line of the game's talk without its text and its voice

### 3.1 What we know

- **From a line to its text** (FACT, round 41): the line's number in the talk record is a row of the game's talk sheet,
  and the text's number stands at +0x4 of that row, in text table 1. (This answers Quarry's point 6 of 2026-12-25: that
  place needs no search.)
- **The voice's number LIKELY stands at +0x8,** right after the text's, and for a female Tarnished the text's at +0x28 and the
  voice's at +0x2C. Round 41's search of this sheet (10,309 rows of 96 bytes) found four fields that hold a number in
  nearly every row, in two pairs: +0x4 and +0x8 lack one in a single row each, +0x28 and +0x2C in eight rows each. In
  either pair the first is a text's number more often than the second (9,490 rows against 9,216, and 9,487 against
  9,215), and the second is numbered in much the same way. That is the order of the definitions (ER03 §3.1): text and
  voice, and further on text and voice for a female Tarnished. The spike proves it: with that number at none the store
  of recordings takes nothing in.
- **The rest of the row** by the definitions: the mouth's movement, a time limit, and a mark for lines shown even with the
  subtitles off (leads).
- **No line of the game but one is without a number for its voice** (FACT for the counts, if +0x8 is its place): one row
  of 10,309 has none at +0x4, and one has none at +0x8. If it is the same row, it is LIKELY an empty one. So it says
  nothing of how the game takes a line without a text or a voice, as I had thought before. Only the spike does.
- **The choices of a talk come from another table** (33), so nothing done to a line touches them (Quarry, 0013 §20.7).
- With the subtitles off, the talk record reads the same: the speaker, the lines and their numbers (FACT, rounds 31 to 34).

**Read today from the tapes of rounds 42, 43, 46, 48, 49 and 51** (the counts are in the round notes, 2026-12-25):

- **A line ends when its voice ends** (FACT). The game takes a voice's recording into a store of 128 blocks and gives the
  blocks back as it goes. In 124 of 145 lines the last block of that line's own recording went back within 0.14 s of
  the line's end, half of them one look before it (some 35 ms), short lines and long ones alike. Asked at 115 moments
  in the middle of a line, the same sign came once. In the other 21 it may be hidden behind another sound's blocks.
  Whether a recording ends in a silence of its own is not told by this.
- **The next line is the next row** (FACT, 102 of 102). Whatever the talk, each line that followed another without a gap
  was the very next row of the sheet, and 37 of 45 talks and calls began at a row whose number ends in 00.
- **There is no time after the key** (FACT, 12 of 12 talks opened with the key). The first line stands 0.00 to 0.08 s after
  the offer to talk is gone, and its voice is loading in that same look. Nor is there a gap between two lines.

### 3.2 What follows for proposal 0018

1. **The first line must be changed while the offer to talk is on the screen,** before the key. So the person's own version
   must be ready by then, or the first line is shown as it was made (its rule 1). If the player walks on without
   pressing, the row goes back.
2. **Every later line is changed while the one before it runs.** That is seconds, and which row it is stands beyond doubt.
3. **At most two rows are changed at a time,** the line that runs and the next one. Whether a row may go back as soon as its
   line has begun depends on whether the game reads it once, at the start. The spike asks.
4. **With no voice a line LIKELY has no length.** It is the voice that carries it. The talk may then run through all its lines
   in a moment, bring its choice at once, and do its bookkeeping before the person has said a word. Rule 5 of 0018 allows
   that ("whoever is faster waits for nobody"), but the player would mostly choose before they have heard what it is
   about. So the way to silence the voice matters more than the way to hide the text.

### 3.3 The ways

**The text**

| | Where it is held back | What else passes there | Verdict |
|---|---|---|---|
| a1 | **The person's own rows of the talk sheet:** the text's number set to none, and back | nothing else, if a row belongs to one person | **first** |
| a2 | The text itself, in the game's store of texts: that number led to an empty one | every use of the same text | second |
| a3 | The menus' state that shows a talk's subtitle, emptied at each look | every talk; the game writes it too, so it would flicker; and our own reader uses it to know that the game is speaking | no |
| a4 | A hook on the game's own look-up of a text (O65) | **every text in the game:** menus, items, names, many times a frame | only if a1 and a2 fail |
| b | The game's subtitle option off for the talk | every subtitle; a save keeps it; lines marked as always shown still come | no |

**The voice**

| | Way | For | Against | Verdict |
|---|---|---|---|---|
| v1 | **The row's voice number set to none,** and back | the same kind of write as a1, on the same row; touches nobody else | the line LIKELY loses its length (3.2, 4). It could also hang until its time limit, and a line that hangs holds the player | **measured first:** it is the smallest write. Kept if the line keeps its length |
| v2 | **The running loudness of voices** in the game's sound at nothing for the length of the talk, and back | **the line keeps its length to the look**, and the talk its choices at their time | it silences every voice for that while, which Engine finds all right (K869); its place is not known, nor whether there is one | not needed since v3 works |
| v3 | The row's voice number led to a recording that is silent and long enough | keeps a length; touches nobody else | the line stands as long as that recording, 5.0 s at most | **works (round 62, section 7)** |
| v4 | The loudness of this one person's voice, in the game's sound engine | the length stays, and nobody else is silenced | the place is not known, and it LIKELY needs a call into the game's sound engine or a hook (O65) | only if v1 to v3 fail |
| no | The game's own option for the loudness of voices | its place would be found easily | the game keeps its options on the disk. A game that closes or saves in the middle of a talk leaves the player's own setting at nothing | **out** (K869) |

One of v2 and v3 is built, not both. As the end state a talk that runs to its choice in a moment is not good enough (K869):
the choice would stand before the question was heard.

### 3.4 What could keep it

- **A save carries a copy of the game's sheets, packed and sealed** (research ER01, from one other project's tool: a lead).
  LIKELY it is the file as it came, and not the sheets in memory packed anew. That must be proven before a row is written
  on any character that matters: the save's copy before and after a run in which a row was changed and the game has
  saved, compared on the owner's PC. The report says "the same" or "not the same", and nothing else. Reading that part
  of the save file is something of a new kind, so the owner is asked for it.
  **Answered 2026-12-27 (round 61): the same.** One line's number stood changed while the game saved, and the save's
  sealed part was the one of the saves without the change, byte for byte.
- If it is not the same, a1 and v1 are dead, and a2 is looked at in the same way.
- Whether the game checks its sheets while it runs is not known. Offline we have seen no sign of it, but we have never
  changed one.
- **When it goes back:** at the end of the talk, when the player leaves, at a danger, a loading screen or a filmed scene, when
  the switch goes off, and when EldenNet's own process has not answered for two seconds. The part in the game does that by
  itself. If the game itself stops, a sheet in memory is gone with it.

### 3.5 The steps

1. **No reading round before the rows** (since the four places are known from round 41). Whose rows are whose comes from
   Quarry. Only if v1 fails is there one, for v2: the owner moves the slider for voices down and up twice in the game's
   options. The option's own place shows, and with it any other value that follows it, the running loudness among them.
2. **The save's copy** (3.4), with a row changed that nobody speaks: the row's old value goes back before the character
   is left.
3. **The spike for the text** (0018's P2). A person who has nothing new to say and repeats a talk of two lines or more, so
   that no quest moves. Three talks: as it is, with the text at none, and as it is again. Seen by: the pictures (is the
   dark band behind the text gone too?), the record (does each line last as long, to the look?), the owner's eyes.
4. **The spike for the voice** (P3), in the same three talks, v1 before the others. Whether a voice played needs nobody's ear: the
   store of recordings shows for each line if one was taken in and given back. With the way out ready: everything goes
   back after six seconds, whatever happens.
5. **Both, with a choice after them** (P5): the choice untouched, and when it comes, against the talk as it was made.

In steps 3 and 4 the row goes back in one of the talks as soon as its line has begun. If the line goes on as before, the
game reads a row once, and two rows at a time are enough.

### 3.6 What Engine must know before any of it

- **EldenNet's sign that the game is speaking would weaken** (P6). It holds the talk record and the subtitle together
  (WHY§1748). Without a text the subtitle's state may never come. The record alone would have to do for a person whose
  lines are hidden. In every talk on the tapes the speaker and the first line come in the same look, and an end held for
  a second bridges the short gaps in the name. Step 3 measures it with the text gone.
- **The next lines are known without a script once a talk has begun:** they are the rows that follow. The script is needed for
  the first row, and for where the talk stops or waits.
- **The first step of O256 needs the text we would hide.** The rows' numbers are read before they are changed, and kept in
  memory only.
- A line that comes without an offer (a call, or a line in passing) isn't known in advance. It stays as it is, as 0018 §2
  has it.

## 4. What it costs, and the order

| Step | What the owner does | New for them to allow |
|---|---|---|
| The reading round for the turn | three standing people from behind, one round about each; some eight minutes (package 62: **done**, round 52) | nothing |
| One more, for the order to face a target | two people whose scripts use it, from behind and from the side; some five minutes | nothing |
| The reading round for the voices' loudness, only if the row's way fails | two talks, and the slider for voices moved down and up twice; some four minutes | reading one more of the game's options (round 38 looked for another and did not find it) |
| The save's copy | one short run on a test character | reading that part of the save file, on their PC |
| The look-at spike | some five minutes with one person | **the first write** |
| The spikes for text and voice | three talks each with one person | **a write to the game's sheets in memory**, and for v2 **to the running loudness of voices** |

I would read package 62's files first and take the look-at before the text and the voice: its place is one field on one
body, it lies in no sheet, the game uses it for the same thing, and it empties itself.

## 5. Engine's answers, and what is open

Asked on 2026-12-25 and answered the same day (K855):

1. The end of a talk: leave them turned, as the game does.
2. A look without a turn is worth having only for those who don't look by themselves. The reading round for the turn
   comes first.
3. Who writes: one write about each millisecond only in the spike. Where a single write is enough, as for the rows of a
   talk, the reader's thread does it. A step in the game's own frame would need a hook and the owner's approval (O65).
4. The dated note to R2 and R12 is Engine's, once the owner has said yes to a spike.
5. A line without a voice (K869): measured first. If it has no length, v2 or v3, as 3.3 has it now.
   *Later, 2026-12-25 (K882.4):* our first sentence comes aloud 1.1 to 1.8 s after its text (WHY 1884). A talk that runs
   through in a moment would leave it far behind. So the way that keeps a line's length comes first, and v1 only as
   the quick look.
6. The loudness way may silence everybody for the length of a talk, but never by the game's option.
7. One question to the owner, for the look-at and the first row together, and not before package 62's files are read.
   *Later, 2026-12-25 (K882):* they are read, and Engine asks it as O268: the look for ten seconds on Varre or Kenneth
   Haight, the save's copy compared, and one talk without its text and voice. The turn is not in it.

## 6. How it is built (O268: the owner said yes on 2026-12-25)

The yes covers three changes and nothing beside them (K918): one standing person's head turned to the player for ten
seconds; the compare whether a save keeps the game's list of lines, answered with "the same" or "not the same" only; and
one talk already heard, with the subtitle and the voice of its lines gone, then put back. The compare comes before the
talk. All three go into a package of their own, whose texts Engine reads first.

1. **The code that writes is a file of its own, `eldennet-trial.dll`.** `eldennet.dll` holds none of it, in no build: neither
   the player's, nor the owner's plays, nor the packages that read. Only the package of the trials carries the file, and
   only a job whose start file says `--allow-write` loads it. The packers of every other package refuse it. This is
   stricter than section 1, point 1: the probe build alone would have brought the code into the plays too. The loading
   is as narrow (K935): only the `eldennet.dll` built with `EN_TRIAL` for this package knows the file's name. The other
   two builds' import lists and words are checked for it, and the packers refuse a DLL that holds it.
   The checks hold it there (K959). The source rules allow one call of WriteProcessMemory, in that file, on its own
   process, and refuse it anywhere else, on another process, or a second time. The file has an import list of its own,
   function by function; and EldenNet's own list fails its check if it ever names that call. The whole verification has a
   stage for this package alone (`tools/verify`, `--trial-label`): it goes to the owner after the line `TRIALS-MAY-GO`,
   and a run that did not look at it says so.
2. **It knows five places and no other:** the look on a person's speech part (8 bytes), and in a row of the game's list of
   lines the numbers of the text and of the voice, for either body (4 bytes each). A caller names the place's kind, never
   a size.
3. **Before each write it looks for itself:** the memory is the game's own data (private, writable, not the program's code),
   the number that says whose place it is still stands beside it (the person's handle; the row's own number in the
   list), and the place holds what it held at rest or what we wrote. Otherwise it writes nothing and gives the place up.
4. **It puts back by itself:** at the caller's word, when a place's time is over (12 s for the look, 110 s for a row),
   when the caller has not been heard for two seconds, and at the owner's key (End). A quick tap counts too: the key is
   looked at forty times a second, and a stroke between two looks is not lost. After the key it takes no order until the
   game is started anew.
5. **Two threads.** The rows are written once each. Only the look is written again and again, about once a millisecond,
   by the file's own thread.
6. **The compare is made by the launcher** while the game runs, from the game's save as it lies on the disk, on the
   owner's PC. It finds the sealed copy of the sheets by the bytes alone (the longest stretch in which every value
   comes equally often), and says one of three things: the same, not the same, not told.

**The order of the compare.** A changed row that is back before the save is looked at would prove nothing, and a copy that
is sealed anew at every save would look changed without us. So:

| Step | The row | What is compared |
|---|---|---|
| Rest at a grace: the game saves | as it is | kept as the first |
| Rest again | as it is | with the first: does it stay the same without us? |
| The number of the last row in the list is set to none | changed | |
| Rest again | changed | with the first: **the question** |
| The number goes back; rest again | as it is | with the first |

It is the last row of the list, a line that nobody near the grace speaks. If the second save already differs from the
first, or the game wrote none, the compare can tell nothing this way: the two after it are "not told", and the talk is not
tried until another way is found. The same where the sealed copy begins at another place in the file (K952). The play
time, the place and all else that changes by itself lie outside the copy, so no noise has to be taken out; and none could
be, since in a sealed copy one bit changes all that follows it.

A save written while nothing was changed is the same as well, and proves nothing. So the launcher doesn't take the step's
word for the change: `eldennet.dll` tells it at each look whether the changed number really stands in the game, and the
third compare counts only where it stood from a second before the save was seen until two seconds after it, or to the
press. If the tester pressed End, if the row's time was over or if it never took, the word is "not told". (Found
2026-12-26, before the package went out: the stand-in's run with End said "the same" there, which would have let the talk
begin with nothing shown.)

**The talk learns its own rows.** The owner opens a talk that the person repeats, once as it is. The program keeps in memory
which rows were spoken, and no number of them goes anywhere. Then the same talk with the text at none, with the voice at
none, with both, and once more as it is. If other rows come than the ones learned, it stays as it is and the report says so.
Two rows are open at a time, the one that is spoken and the one after it. The first is opened with the step, before the
talk begins, and each is back a fifth of a second into the next line at the latest, the last a second after the talk.

**How long each line stands** (K952) is counted in all five hearings, at each of the reader's steps: a row a line in the
report, by the press before it, 1, 2, 3, its place in the talk learned, when it began after the first, and its
milliseconds. No number of a line is in it. So we see whether a line without a voice holds its time, takes a fixed
one or none; the takeover (section 3.3) rests on that.

**On the stand-in game (2026-12-26)** all three jobs run from their own start files. Its lines read their row from the
list as they begin, so the game itself says which line had a text and which had a voice: with both changed, neither of
the two learned lines had either, and every line before and after had both. Its saves come in three kinds: one that does
not keep the list (the same four times), one that keeps it (not the same while the row is changed, the same after), and one
that is sealed anew every time (the second save already says that this way tells nothing). With End a second into the
change the number was back before the rest: the word is then "not told". None of this says what Elden Ring does: it says
that the package would tell us.

**Later (2026-12-27): the ledger is a module of its own, `src/en-ledger`,** for the takeover of a talk (O267) writes by the
same rules as the trials do, and one tested ledger serves both. Who makes it gives it its rules once:

- **The trials' (`kTrialRules`)** are points 2 to 4 above, unchanged, and so are their tests.
- **A talk's taken over (`kTalkRules`):** a line's four numbers alone, a text to none, a voice to one of the silent
  sounds that were given and to nothing else. Everything goes back a second after the caller was last heard, and after
  half an hour in any case. Ended places are free again, for a session has many talks.
- **`HeldRows`:** a row is held whole or not at all, up to 32 at one time. When the game takes one of its numbers back,
  the others go back in the same step. The other silent sound can take the place of the one that stands there in one
  write, so that the row's own voice never shows between the two.

The one call that writes now stands in `src/en-ledger/win/hands.cpp`. The source rules and the DLL checks watch it there
as before, and `eldennet.dll`, its probe build and the launcher may not reach it. Today `eldennet-trial.dll` alone links
it. A file that hides lines in play is Engine Support's to write, and goes into a package only with the owner's yes to
that package.

## 7. The voice's next way: a silent sound of the game's own (v3; 2026-12-27)

**The owner said yes to this package on 2026-12-27** ("Allow silent sound"), for White Mask Varre's own lines, put
back afterwards, and for nothing beside it. It is the write they have allowed twice (a line's voice number, in one
person's own rows, put back), with another number in it.

**Where the voice stands.** With the voice's number at none the game skips the line (round 58). A number that no sound
has is no better: twice the talk ended at once, and one such number played an effect in the voice's place (round 59).
So the number has to lead to a sound that exists and is silent. The owner allowed the count of them, and Quarry has
made it from the player's own files: 72, of which 69 last under 3 s, one 3 to 5 s and two 5 to 15 s. One of the two
long ones lies in the bank that goes by no number, LIKELY always loaded. Nobody has tried one in the game.

**The questions,** in this order:

1. Does a line whose voice leads there stand unheard, or is it passed over at once?
2. How long does it stand: as long as the silent sound, as long as its own voice would have, or a fixed time?
3. The same with the text gone too: is the line then neither seen nor heard, and does the talk still end by itself?

**The way**

1. The program learns the person's rows from the talk as it is, as before.
2. It asks the reader of the player's own files (`eldennet-devkit.exe`, a process of its own, over its pipe) with one
   voice's number of theirs. The answer is up to eight numbers, the longest sound first, each with its length and
   whether it lies in a bank of that person's voices or in the common one; or none (proposal 0013, §21.13). Kept are the
   first of them and the first after it that lasts half as long at most.
3. The number stays in memory: it is in no report, log, message or file. The report says own, common or none, the
   length, and how long each line then stood.
4. `eldennet-trial.dll` takes such numbers once, two at most, before the first row is open, and none after that. It
   writes a voice's number only to one of these, to none, or to one of the soundless kind. All else stays as in
   section 6: the guards, the look before each write, the times, the End key, everything put back at every way out.
5. The reader's process is started as soon as the sheet of lines is proved, so that it has the game's files open before
   anybody speaks. It is asked while the person speaks for the first time, and it goes with its answer. A row of twenty
   quiet seconds lies between that and the first change. A step that begins before the answer is there waits for it. If
   the person speaks before that, or if there is no such sound, the step changes nothing, and the report says so.

**How a line that passes at once is to be read.** A bank holds only the sum of a sound's name, and the reader undoes it: the
number it tells has the right sum, and nothing says that a line of the game ever had that number. If the game picks the
bank to load by the number's first digits, such a number leads to no bank, and the line passes although the sound is
there. So "passed over, with a sound of the common bank" says "not heard this way" and no more. The second change, with
another sound, is the second try.

**The job,** about 6 minutes beside White Mask Varre, with the test character: his repeated words as they are; led to
the long silent sound; led to the shorter one; the long one with the text gone as well; and as they are once more. The
panel asks after each change what was seen and heard. The save's compare (section 6) is to be played first, on the
same character.

**What can go wrong:** what could in round 59, and no more: the talk ends at once, a wrong sound plays, or a line
hangs, which the talk key or End ends. The number goes back in any case, 110 s after it was written at the latest. The
worst expected is a crash, as in every package that writes. A talk of many lines may see his voice come back near its
end: three lines of 15 s fit into the 110, eight may not. The sheet says so.

**In the stand-in game** (2026-12-27, before the whole check): the reader's process opens an invented game's files and
answers from inside the round, one start, half a second each; the three changes stand as planned, for both bodies; all
16 places go back, and the talk after them is as at first. With no such program beside the DLL nothing is changed, and
the report says why. The trials' older cases pass as before.

**Played 2026-12-27 (round 62): it works.** The three questions, in their order: the line stands unheard; it stands as
long as the silent sound, 5.0 s and 1.0 s, whatever its own length; and with the text gone too it is neither seen nor
heard, while the talk ends by itself and the person moves as ever. Both sounds lie in the common bank. The running
loudness (v2) is not needed.

**If it works,** the takeover has its way for the voice for everybody at once, with no write of a new kind, and nobody
else falls silent. How long EldenNet's own line may then last hangs on question 2. **If it doesn't,** what is left is
the running loudness (v2), which needs a yes of its own.

## 8. What the game does after hidden lines: a list, then a choice (P5; 2026-12-27)

**A list first (package 71).** The owner's yes of 2026-12-27 names one person more, Merchant Kalé at the Church of
Elleh, with the change of section 7 and none beside it: the repeatable list with his wares in it. A choice inside a talk
is not covered by it. Round 34 found that such a list opens only once the lines before it are over, so it should open
when the silent sounds have run out (LIKELY). The job hears his repeated words twice, in one step, for each such step
begins its list of lines anew. Then no voice and no subtitle, twice: for the words that open the list, and for those
that the entry Talk starts in it. The menus' number for a person's list (`npc_menu`, a lead) and the HUD's state tell
when it is up. A run opens 64 places in all, and a line with both gone takes four: so two changes, of eight lines each
at the most.

**What it showed (round 63, 2026-12-27).** The list opened by itself both times after words that were neither heard nor
seen, and worked as ever. His last words, after the list was closed, were heard and seen: the program had let go after a
second without a line, while the list was open. So for the takeover: hold a person's lines hidden for as long as the
menus' number for a person's list is not 0, and count the silence only from there, two seconds of it, for his last words
came up to 1.1 s after the list had gone. That number LIKELY also says which entry was chosen. *(Later the same day, round 64:
"not 0" is not enough, see the end of this section.)* The second change was not
played as planned, for the entry it named was gone after one use; the player talked to him anew, which was a second
proof of the same.

**A choice inside a talk (package 72; proposed by the owner and allowed by them, both on 2026-12-27).** They named two
scenes for a new test character: the guide's first offer at a grace, and after it the witch's first meeting at the
ruined church. Round 45 read both. Engine's advice (K1281), and the plan: the witch alone. The takeover leaves the guide
at a grace alone as things are, for her one placed body has no talk number, so her lines can't be told ahead (QY224).
Her offer is taken as ever, for the witch comes only after the steed's gift. The yes covers her alone, on a test
character, with the change of section 7, her lines before the question, and everything put back. What is different from
section 7:

- **A first meeting is spoken once,** and the program changes only lines that it has heard. The first plan was to answer
  no and to talk to her again. It is dropped: by Quarry's reading of the scripts (their 77) a talk after a no takes a
  road of its own, LIKELY with other lines, as the wiki has it. The way taken: nothing that is set by the time the
  question is up tells her talk that its first lines were heard, and what a talk remembers by itself is gone after a
  loading. So the player opens the menu while she asks, goes back to the title in the same run of the game, loads the
  same character and talks to her again. She LIKELY begins anew, as long as 1042369407 and 408 are both clear. In round
  45, which had a yes, 408 was never set, so it belongs to the no or to leaving her.
- **Lines learned stay over the title and a loading,** until the next learning step. The stand-in's case has just that:
  four lines learned, the title, the world anew, and the same four hidden there.
- **If she doesn't begin anew,** the lines are others, the program lets go by itself, and the report says so. Then a
  second test character is the way: one hears her, the other has her hidden, in one run of the game.
- **Lines after the choice.** The change ends when nobody has spoken for a second, and an open choice is just that. So
  what follows the answer is heard as ever. That will do for the first try: the question is whether the choice opens,
  at the right moment, and whether the answer counts (the bell, 60110, with 1042369407).

**What it showed (round 64, 2026-12-27).** The question opened by itself after six silent lines and one that was heard,
the answer counted, and her gift came. The one heard line is the player's early leaving of the first talk, not a fault
of the change; no repeat is asked for, for a list straight after a silent line has been seen twice in round 63 and the
question is the same kind of window. She did begin anew after the title and a loading, and the learned lines stood.
**For the takeover, the end of a talk is told so:** the talk goes on while the window of a list or a question is up (the
menus' kinds, 0x80004), or while `npc_menu` is neither 0 nor all ones; from there on, two seconds without a line end it.
"Not 0" alone would hold for ever after a question inside a talk, because the number stays at all ones there.

## 9. A person turned to the player (the owner's "Try turning people", 2026-12-27)

The yes (Engine's K1326, at O261 and O268): reading for what turns a standing body, then one package on a test character
in which one standing person at peace is turned to the Tarnished for moments and turned back, within O268's bounds. Not in
it: a call of the game's own code, a hook, anybody seated, lying or in a fight, and the turn in EldenNet itself.

### 9.1 Which way is left

- **(b), the scripts' plain order, turns nobody it was watched on** (FACT, round 56): Boc, Miriel and Rennala through the
  very choices that give it, their heading the same to the last digit from the first look to the last.
- **(c), a wanted heading, was not found** (rounds 52 and 56).
- **So (d), the body's heading itself.** Section 2.2 did not propose it, because the feet will slide. The owner now judges
  that by eye.

### 9.2 Where the heading stands

From the recordings of rounds 52 to 60, read again on 2026-12-27:

| Place | What it holds | How sure |
|---|---|---|
| motion part, +0x50 | the heading as an upright quaternion (0, y, 0, w), 16 bytes. A character walks the way of its heading turned by 180°: 0 looks along the negative third axis (in 792 of 874 strides of players and others; most of the rest are two who were moved another way) | FACT |
| motion part, +0x60 | the same. While somebody turns, it is that of the same look or lies behind it, three times as often as ahead | FACT for the counts; that it follows +0x50 is LIKELY |
| the part at slot 24, +0x3A0 and +0x3B0 | two copies more. The first is nearly always +0x50's of the same look, the second about half the time | FACT for the counts; that they follow is LIKELY |

What no recording can tell: whether the game works +0x50 out anew from something else at each step. Then a write there is
undone within a frame. The trial counts that.

### 9.3 The trial

- **Two ways in one package,** so that a second round isn't needed for the second: first +0x50 alone; then all four
  copies together. The walk round the person and the talk use the second, which has the better chance.
- **The movement.** It starts and ends softly: at most 120° a second, gained and lost at 240° a second each second, the
  shorter way round. A half turn takes two seconds. The person is turned again only when the player has got more than 30°
  off, as they walk.
- **The file that writes does the steps itself,** about a thousand a second, each at most 3° from the one before. It is
  told whose heading, where it stands and which way to face, and nothing more often than ten times a second.
- **What it looks at before each write:** the person's handle on the body, the word that leads to each part, plain memory,
  and that what stands there is an upright heading within 5° of ours, or the one that stood there at rest. Anything else
  is the game's own turn, or somebody else's memory: it lets go.
- **How it ends.** At the step's end the person turns back as softly, and the 16 bytes that stood there go back to the
  last bit. At once, in one write: the End key, a danger, the person hurt, a loading screen, the page for quitting, our
  own silence for two seconds, 60 seconds in all, and the person moved by more than 30 cm.
- **Whom:** the one the game offers a talk with, or who speaks as the step begins (the offer goes when a talk opens),
  alive, at peace, and in no pose of rest (the number of their animation not 700 to 799). Varre at The First Step, with
  a test character. How far off they are is measured from where the two stand: the list's own number is none while a
  talk is offered or held, and it ended round 57's looks too soon.

### 9.4 What it shows

| Question | Told by |
|---|---|
| Does the heading stay where it is put? | the counts of each copy: found as ours, as at rest, as something else |
| Do the copies follow by themselves? | the first way, from the tape: the other three copies while +0x50 alone is written |
| Does it show, and how does it look: the feet, the head, the robe? | the owner's eye, and the steady pictures |
| Does it go on while they speak, and does the talk stay as it is? | the turn within a talk already heard |
| Is anything left of it? | the heading at the end and after a loading screen, on the tape |

If neither way stays, the heading is worked out elsewhere. Then the ways left are a call of the game's own code, or an
animation of the game's with the turn in it, asked for by a number. Both are new questions to the owner.

### 9.5 What round 67 showed (package 74, 2026-12-28)

- **FACT: +0x50 of the motion part leads.** Written alone, it turned all of Varre, feet, robe and head, 158.3° round to
  the player, in under two seconds; he stood so for ten, and turned back. Four pictures and the tester's own words say
  the same.

- **FACT: the game leaves it alone.** Of 8,967 looks at the place, all found our heading, none the game's own and none
  another. It writes nothing there while somebody stands at rest. We wrote in 2,937 of them, while he moved; to hold him
  needs no write.

- **FACT: +0x60 follows by itself,** a few hundredths of a second behind. It need not be written.

- **FACT: nothing is left of it.** What stood there stood there again to the last bit, no other word of his that the
  tape holds changed with it, and after a travel by the map he stood as at first.

- **Refused by our own look: the three changes that lead all four places** (No::Unknown, nothing written). The part at
  slot 24 holds noughts at +0x3A0 and +0x3B0 for Varre (model 0) and for the other person near (model 1000); the two
  beasts near (models 4600 and 6060) have their heading there. Section 9.2 took the two copies for everybody's. The
  stand-in game gave them to everybody too, so its cases passed: the tapes of the rounds before could have shown it.

- **Not shown yet:** the turn after a player who walks, and within a talk. Neither needs the four places. A job of its
  own asks for both by +0x50 alone (p74-walk; package 74 V2, the same programs).

- **For EldenNet itself**, once the owner has said yes to it there: one place of 16 bytes, written only while the person
  moves, the same looks before each write, and `turn_all` is not needed. Bodies that keep the copies (beasts, and
  whoever else) are a question for later: whether theirs follow is not known.

### 9.6 What round 68 showed (package 74 V2, 2026-12-28)

- **FACT: he can be turned after a player who walks,** all the way round and more than once, by +0x50 alone: 22.9 s, 24
  aims. He stayed about 40° behind. That is our plan's doing, not the game's: it aims anew only when the player is 30°
  off, and it looks four or five times a second.

- **FACT: he can be turned while he speaks,** and the game writes nothing at the place then either (703 looks). Within
  two seconds he faced the player and stayed so, and the talk took as long as it always does.

- **Not shown: a whole talk.** Our program let go after 3.1 s, for a fault of its own: one look that missed him (LIKELY;
  the probe's log of the round says how that is known). Whether a new line or the talk's end moves the heading is open.
  It is no reason for a round of its own: it can ride with the next package that writes beside a person, with the
  owner's yes to that package.

- **His feet slide** (seen by the owner). The place holds a heading and nothing of the legs, so no pace of ours makes him
  step. The one turn with steps that we know, D's, is an animation of his own with the half turn built in (2.1). To have
  one played is a call of the game's code, a question of its own (O65).

- **To have less of it** (a proposal): the head follows by itself to about 60° each side while he is spoken to. So the
  body need turn only when the player leaves that reach, and only as far as brings them back into it, not after each 30°
  as in this trial. While nobody talks to him, not at all.

- **For EldenNet itself:** a reading in which the person is missing must not end the turn. Its snapshot keeps somebody
  for 300 ms; whoever holds a turn needs at least two of its own readings.

### 9.7 Real steps (the owner, 2026-12-28, about 08:12 UTC: "Look for real steps")

Asked after round 68: little sliding, or a search for real steps. The yes is for a search by reading only. Anything
that would try a way in the game is a new question to them. (Turning in EldenNet itself, as it slides now, was allowed
on the same morning: "Add turning people", asked by Engine, K1404.)

**What the tapes we hold say** (seven of them, by the animation's number and the heading at every look):

- **The game has a general set of turns on the spot** (FACT for the bodies seen): 5010 and 5011, about a quarter round,
  one each way (median 67 and 76 degrees, 1.5 s both); 5012 and 5013, about a half (132 and 118 degrees, 2.0 and
  2.1 s). 79 starts in eleven kinds of body, foes and beasts: 4050, 4060, 4070, 4100, 4352, 4361, 4362, 4600, 4630,
  6010, 6060. Bodies that go on four or two feet have the same numbers, so they are LIKELY the game's own numbering for
  all. (Told to Engine, Quarry and the owner at first as 76 and ten: the reader had kept an old number where a slot had
  gone to somebody else.)
- **Of people built like the Tarnished none was seen to turn** on these tapes. Whether they have the four is not
  known.
- **An attack has a wish of its own, a turn has none that we hold.** Part 16's +0xF4 is empty (all ones), takes an
  animation's number for a moment, and that animation begins up to 0.55 s later: 27 seen, 15 of them followed by it,
  all attacks. None of the 134 starts of a turn (5000 to 5021) came through it (LIKELY: the place holds a foe's next
  attack).
- **No wanted heading either**: over 57 turns no word of any part stood out as the new heading, or the angle still to
  go, before the body went there (the best fitted in 3 turns of 4 or 5). The tape leaves out words that never rest.
- A script's own animations (sitting, lying, D's half turn) weren't seen in any word before they began. A wish that
  stands for one frame falls between two looks 40 to 130 ms apart, so this rules out little.

**Who stands free can't be told by the animation's number** (Engine's K1405, after the owner's "though NPCs that are
sitting or leaning against something should be left alone, unless they have a good reason to turn"). Kale sits at 0. The
people who aren't at 0 rest in a number of their own, of nine digits, none in 700 to 799, whether they stand (Varre, D,
Kenneth Haight) or not. Proposed in 494: a list by row, given by hand, with those three at first; beside it the head's
height over the feet for the common body (round 57: 1.43 to 1.54 m standing, 0.82 crouched, 0.65 seated), which catches
one who sits but not one who leans.

**What the game's files say** (Quarry's job en-0129, 87 and 88; the owner's "Allow turning steps", 2026-12-28; FACT for
the files):

- **The human body, model 0, has none of 5010 to 5013**, in its first set or in the ten sets of our people. That is 75
  of our named people, Varre among them. It has 5000, 5001 and 5002, half a second each, and no 5003. On other bodies
  5000 to 5002 were seen while a body turned, so what they are here is open.
- **Six bodies of our people have the four**: 2010 (Blaidd), 3200 (Kale and the other merchants), 3670, 3950, 4110 (Boc)
  and 4490 (Alexander); a quarter in 1.0 to 1.7 s and a half in 1.5 to 2.0 s, 3670 far slower.
- **The maps' scripts turn a human body in 33 steps.** 26 are helpers at a great fight. Seven turn somebody to the
  player while a movement of that person's own plays, all out of a pose of rest, LIKELY as they get up. No step of a
  turn is named in any.

**And the wider look** (en-0130, Quarry 92; the owner's "Allow wider look", the same day; read from the files, with
2010 and 3200, whose steps were known, as its check): **the human body has steps for a turn after all, under numbers of
its own.**

| Number | Turn, on the spot | Length |
| --- | --- | --- |
| 26001, 26011 | a quarter, to one side and to the other | 0.67 s |
| 26021, 26031 | a half, to one side and to the other | 0.73 s |
| 26250 | a half | 1.3 s |

- LIKELY the first four are the Tarnished's own quick turns, since people share that body. Which side each goes to isn't
  known. For less than a quarter nothing was found, on any body read. The human body holds 7,953 movements, and how many
  of them couldn't be read isn't known yet, so there may be more.
- **How they look on somebody who rests in a pose of their own isn't known**, nor whether that person finds back to it.
- What a talk names when it has somebody turn holds no turn, so there the game LIKELY turns the body by its own program,
  as our first version does.
- In nine recordings searched for these numbers (rounds 49, 51, 52, 63 and 64) nobody near was ever in one of them,
  nor the player in the eight that hold the player's own number.

**How the game has a movement begin** (the same recordings; round 52's didn't read this place). The place that asks for
a foe's next attack (part 16, +0xF4, empty at rest) asked 104 times, on eight kinds of body. In 65 of them the body's
own number became the one asked for within a second, in 57 within half a second. Beside attacks it asked for steps aside
(6002, 6003) and others (9910, 9920, 20020, 20021, 90010). On people it is there and was empty in every look, 35 minutes
in all, the helpers at Radahn's fight included: **no human body was seen to ask by it.** So whether it moves a person is
open.

**What is left to read**, with a later reading package and no round of its own:

1. The player's own quick turn: which of the numbers shows, and to which side. It also shows the owner the very steps.
2. A human foe or helper in a fight, at every look and never given up: the heading, the number, and whether +0xF4 asks.

**Then a trial, if the owner wants it:** one number written once into that place, on one person of a character made for
tests. That is a question of its own (O261), put with what could go wrong: they may stay in the plain stance until they
are loaded anew. Until then the turn stays a turn of the body with as little sliding as can be (9.6).

**What round 71 showed (package 77, 2027-01-01).** The player's own turns go the whole way within one look, in the
number of standing, walking or running: none of the human body's turning steps came up in 93 turns. A helper of the
common body (Yura) turned only while an attack, a step aside or a run played, for 62 s. The invader was hardly ever in
the near list, so how an invader turns was not known (round 72: in the same way). So no number is known that could be
written to have a person turn with real steps, and nothing is proposed. The heading stays the way, with sliding feet.

## 10. The compass put away for ten seconds (the owner's "Allow compass test", 2026-12-28)

The yes, at O280 ("Allow compass changes") and typed to Lodestar for this package: the switch of the game's compass is
turned off for ten seconds and put back, offline, on a test character, with the saves copied first and End as the way
out. They were told what could go wrong: the game may switch it straight back on, so that nothing is seen; the compass
may stay hidden; at worst a crash. Not in it: moving the compass, any other part of the HUD, a call or a hook, a file, and
the switch in EldenNet itself.

### 10.1 What is written, and what is known of it

One byte: the HUD's object +0x1070, from 1 to 0 and back to 1. Round 65 (FACT): 1 while the compass is drawn; 0 with HUD
Off, on the map and on the System page. Round 38 (FACT for the reading): 0 in a great foe's fight as well, while the bars
of the player and of the foe are up. So the byte is the compass's and not the whole HUD's, and the test needs no fight.
Beside it, +0x1068 reads 1 while a menu is open and 0 in the world (round 65; one round, so it serves as a caution alone).

Not known: whether the game works the byte out anew at each frame, or only when something changes. The test tells.

### 10.2 The two ways, in one package

- **Once** (`switch_off`): one write of 0, then only looks, a thousand a second. If the game writes over it, the count
  says after how long, and the change is over.
- **Held** (`switch_hold`): the same, and 0 is written again whenever the game has put 1 there, at most once a
  millisecond. It shows whether holding is enough to keep the compass away, or whether it flickers.

If the first stays, a setting needs one write. If only the second works, it needs a write at each frame, before the HUD is
drawn: a frame step is a question of its own (O65).

### 10.3 What it looks at before each write

- The HUD's static still leads to the same object, and that object's first word is still its class's.
- The memory is the game's plain data, and the byte holds 1, or our 0.
- No menu is open, by +0x1068. **Under a menu nothing is written, neither ours nor the way back:** there the byte is the
  game's to set. It goes back the moment the menu is closed, unless the game has put 1 there by itself.
- What can't be told apart: a 0 of ours and one of the game's own. Should a great foe's fight begin in those ten seconds,
  the way back shows the compass until the game sets the byte again. Nothing else hangs on it.

### 10.4 How it ends

At the step's end; at once for the End key, a danger, the player hurt, a loading screen, the page for quitting and our own
silence for two seconds; and after 12 s in any case. The byte is part of what is drawn and stands in no save. If the
compass stays away after all: open the map and close it, or load the character again.

### 10.5 The steps (package 75, `p75-compass`; about four minutes, no fight)

1. The First Step, a few steps off the grace, on the test character; then the game's HUD to On, so that the bars stand too.
2. Thirty seconds of standing still: the search of 10.7, which only reads.
3. Change 1, once: ten seconds. Does the compass go? Do the bars and the runes stay? F9 keeps a picture.
4. As ever. Is the compass back?
5. Change 2, held: the same ten seconds. Does it go, does it flicker?
6. As ever, then change 3, held once more, with the map opened and closed within it: does the compass come back by itself
   afterwards?
7. The HUD as the player had it; F7.

### 10.6 What it shows

| Question | Told by |
|---|---|
| Does the game write the byte at each frame? | the first way: how many looks found ours, and when it was 1 again |
| Does the compass go by this byte alone? | the owner's eye and the pictures, in both ways |
| Does anything else of the HUD go with it? | the same, with the HUD at On |
| Is it enough to hold it from outside? | the second way: how often it had to be written, and whether it flickers |
| Does the game set it right by itself after a menu? | the map's step |

### 10.7 The search for the compass's place, in the same job (read-only; Engine's K1367)

The compass's own place is known in the picture (round 65): 7 px left of the middle and 435 px above it, on 1,920 by
1,080; in twentieths -140 and -8,700. The search walks once from the HUD's and the menus' objects and looks in the
first 4 KB of each object for those two numbers within 64 bytes of each other, in either order: as pixels or as
twentieths, in single or double precision, the twentieths as whole numbers too. A pair side by side is one case of it;
two rows of four, 16 bytes apart, are another.

Told, by our labels: how many objects were met and whether the room for 1,048,576 of them ran out; of at most 64
holders the way from the known object, the two places within the object and the kind of number; and the numbers that
rest in a holder's first 512 bytes, 0.05 to 100,000 either way, once after the walk and again two seconds after each
later press, to show which of them go with the switch. No address, no text and no other byte; of all other objects
counts alone. The numbers stay in the file on the owner's PC and in the scratch folder.

If a holder is found, its place can be tried in a package of its own, which is a new question to the owner. If none
is, the place is not kept as those two numbers behind these objects, and the setting may need another way.

With the owner's yes in hand and Engine's reading of the texts, it goes out as part of the next whole check.

### 10.8 Played once (round 69, 2026-12-28): nothing was written

The End key was taken for struck before the first change, so all three were refused, and nothing told the tester. The
questions of 10.6 are all still open. The search of 10.7 met its room's end with one object in five looked into: no
holder among those says nothing of the others. The round's record is in `docs/ops/probes/2026-11-22-l5.md`. The same
package may be played again under the same yes.

### 10.9 Played again (round 70, 2026-12-28): the switch can't be held from outside

| Question of 10.6 | Answer |
|---|---|
| Does the game write the byte at each frame? | yes: 598 times in 9.97 s; the first came 9.7 to 16.7 ms after ours |
| Does the compass go by this byte alone? | not told: it never went. What draws it LIKELY takes the byte in the same turn in which the game writes it |
| Is it enough to hold it from outside? | no: held for nine tenths of the time, it changed nothing in the picture |
| Does anything else go with it? Does a menu set it right? | not told, and no longer needed |

This closes the first road of the owner's wish. The next is reading alone: the drawn object behind the compass, and the
functions that write and read the switch. Any further write, and any hook, is a new question to the owner.

*Later, 2027-01-01:* the owner wrote "actually don't ask for permission for anything". A package that writes is no
longer put as a question first: its message and its sheet say what it changes and what can go wrong, and they choose
whether to play it. The bounds of O280 and of §2 stand as they are.

## 11. The compass moved by what is drawn (a plan, 2027-01-01; closed by round 71, see 11.6)

What O280 covers is the compass's place and whether it shows. The switch is closed to us from outside (10.9), so both are
to come from one thing: the numbers that say where the compass is drawn. Moved by X and Y, it stands elsewhere; moved
far out of the picture, it is away.

### 11.1 Which numbers, and when one counts as a target

Package 77's second job tells which objects go with the compass being shown and away, four times over, and round 65's
file tells which go with its heading. A number is tried only when all of this holds:

1. Its object is reached from the HUD's static by a way that was the same in two rounds at least.
2. It rests while nothing moves, and the game does not set it in every frame (or the trial's count says how often).
3. It is a place, not an outline worked out from one: the four outlines of round 65 follow what is drawn, so a write
   there would move nothing. LIKELY, not proven.
4. Its object belongs to the compass alone: its first word and its way are not shared with another part of the HUD.

If no number passes, there is no trial. Then what is left is a hook at the function that sets the switch (O65, a spike
of its own) or a compass of our own drawn by GraceUI with the game's own left as it is, which needs the HUD at Off.

### 11.2 How it is written (`src/en-ledger`, shift.hpp; built and tested on 2027-01-01, in no package)

- One or two numbers, each by a step, in a write each. Before every write the whole way is looked at again, pointer by
  pointer, with the object's class at its end; where one leads elsewhere, nothing more is written.
- The game's own number set again gets the step again and is counted; ours moved on by the game stays; at the end the
  game's own number stands there, never one that was remembered from before it moved.
- It goes back at the step's end, for the End key, a danger, a loading screen, our own silence for two seconds, and
  after 12 s in any case. The object is part of what is drawn and stands in no save.

### 11.3 The trial's steps (about four minutes, no fight, a test character, the saves copied first)

1. At The First Step, HUD at On. Then 200 to the right and 100 down for ten seconds: does the compass move, whole, with
   its marks? Does anything else move with it?
2. As ever: is it back at its place?
3. The same once more while the view is turned: do the marks still point the right way?
4. Far out of the picture for ten seconds: is it away? Then the map, opened and closed within it.
5. As ever; F7.

### 11.4 What can go wrong

The compass may not move, or only a part of it; another part of the HUD may move with it; it may stand wrong until the
map is opened or the character is loaded again; at worst the game crashes. Nothing of it can reach a save.

### 11.5 What it gives EldenNet

If the game sets the number once, EldenNet writes it once after each loading and each menu, and X and Y of GraceUI's page
are the step. If the game sets it in every frame before it draws, a write from outside comes too late, as with the
switch; then it is 11.1's last paragraph. The writing in EldenNet itself is Engine's (K1212).

### 11.6 What round 71 showed: no target, so no such trial (2027-01-01)

What draws the compass was found (a node with its place, its strengths and its outlines), but no way to it is the same
in rounds 65 and 71, so 11.1's first rule isn't met. To search for it anew at each start would take a budget of its own
and could hit a second node with the same content, which was there too. The plan of 11.2 to 11.5 is not played. The
ledger's shifter stays, unused.

What is left is 11.1's last paragraph, and both halves of it are useful:

1. **Away and back: a hook at the function that sets the switch in each frame** (section 12; O65: a spike first, and a
   hook is Engine's and the owner's to decide). That function isn't known yet.
2. **X and Y: a compass drawn by GraceUI** from the heading at HUD +0x1074, which is a proven reading, with the game's
   own away by 1. What it still needs is the marks: LIKELY from +0x10B8 on, a flag and an angle in degrees each, 0x48
   apart; to be read in a package that only reads. Grace's and Engine's to say whether they want it so.

## 12. The compass's switch, set in the game's own frame (a plan, 2027-01-01; nothing of it is built)

**Put off by Engine (K1431, 2027-01-01): stages 2 and 3 are not to be built now.** A hook is a bound that the owner set
(O65), and their word that we needn't ask for permission doesn't move it (O288). Stage 1's two questions to the survey
may be asked, as places, lengths and counts, in a package that goes out anyway. A compass of GraceUI's own beside the
game's would show two, so that isn't built now either.

Why: the game writes the switch in every frame, and a 0 from another thread comes too late (10.9). A 0 written by the
game's own thread, right after the game's own write, can't come late, if the drawing reads the switch after it.

1. **Find the function, by reading only.** The survey of round 71 looked for the offset 0x1070 and found no writer. Two
   more questions to the same survey: which function the piece at 0x7779DB (the heading's write) belongs to, and which
   functions write one byte at 0x38 of an object whose address is taken at +0x1038 of the HUD's. Both are places,
   lengths and counts, as K1415 allows; whether the second is a step too far is asked of Engine.
2. **Watch only.** A hook at that function which calls the game's own and writes nothing: how often in a frame it runs, on
   which thread, and what the switch is before and after it. This tells whether the switch is set inside it. It changes
   the first bytes of one function in the running game's memory; no file and no save.
3. **Then the 0**, for ten seconds, by the trial's rules: own 0 after the game's write, the game's own again at the end, at
   the End key, in danger, at a loading screen and when our own side falls silent.

**What can go wrong**: the game can crash at the moment the hook goes in or comes out, or later in that frame's work; the
compass may still be drawn, if the drawing reads the switch inside that same function. The hook is never put on one
that GraceUI hooks, and isn't taken out while the game's thread may stand in it: it is switched to doing nothing, and
stays so until the game ends. Stages 2 and 3 go into packages of their own, each told in its message and on its sheet.

**What decides it**: if stage 1 finds no function, or stage 2 shows the switch set elsewhere, this way is closed, and what
is left is a compass of GraceUI's own (11.6, 2).
