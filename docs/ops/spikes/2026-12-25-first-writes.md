# Two spikes that would change something in the running game: a design on paper

*Lodestar, 2026-12-25, at Engine's K816, for O261 (the one spoken to turns to the Tarnished) and the second switch of
O256 (one person's subtitle hidden while they talk). Nothing of it is built. No package carries any of it before the
owner has seen the way and its risks. FACT, LIKELY and SPECULATION as in the reasoning log.*

Every round so far has only read. These two would be the first to write. So the paper says what we know, which places
would be written, what could keep the change, how it is undone, what a crash in the middle leaves, and which steps that
only read come first. The short version:

| | O261, turning to the player | O256's second switch, the subtitle |
|---|---|---|
| Way to try first | the place in the person's own speech part where the game asks, step by step, whom they look at: 8 bytes, found today on a tape we had | the text's number in the person's own rows of the game's talk sheet, 4 bytes a row, its place known |
| Hook needed | no | no |
| Can a save keep it | LIKELY not: it is the body's own state in memory | **to be proven first**: a save carries a packed copy of the game's sheets |
| A crash leaves | nothing on the disk, if that holds | the same |
| First step | a reading round, no write | a reading round, no write |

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
   What the write could have left is then looked for in the save itself (3.3) and by loading the character again.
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
- **A call doesn't turn him** (FACT, two cases, round 48). The same man called out twice with his back to the player, from
  8 m, and kept his heading.
- **Those who sit or are stuck don't turn** (FACT). A great pot stuck in the ground stayed 111° off through two talks at
  2.6 m. Nobody seated moved.
- **The game has two settings for it** (ER03 §3.1, a lead): the angle at which the movement of a talk begins and the one at
  which it ends. We have not read their values.

Three places in the speech part of a person, of which round 48's tape holds the first 256 bytes for the four nearest:

| Place | What it does | How sure |
|---|---|---|
| +0x28, our `spoken_to` | names the player for exactly as long as a line lasts, **in calls as in talks**: four calls of the pot, two of D, and two talks. D did not turn by it. So it follows the line and **is not what turns anybody** | FACT |
| **+0x30** | names the player, is emptied and names them again many times a second: filled in 87 of 363 looks through the pot's talks and in 39 of 143 looks between them, with the player at 2.6 m. In none of 534 looks through calls, from 7.9 m on. In none of the looks at the fighters of that tape and of the camp's | FACT for the counts; that it is **the game's own look-at, asked for afresh at each step** while the player is near, is LIKELY |
| +0x18, a few single bytes | the first is set while a line lasts. The second is set in a talk opened with the key and for a moment after it, and not in a call | FACT for this tape |

So the first way that K816 names, the look-at of the game's own talks, has a place now. Two things follow from how it
behaves. **A person who has a talk of the game's own, and whose player stands near, LIKELY looks at them already,** without
us. And a value written there lasts for a part of one step only, a quarter of it by the counts.

What we still don't know: what starts the turn of the body, since neither `spoken_to` nor a call does; whether +0x30 moves
the head alone; and where the game keeps the heading a person wants.

### 2.2 The ways

| | Way | What is written | For | Against |
|---|---|---|---|---|
| a | **The look-at at +0x30,** named again and again while our talk is open | 8 bytes on the person's own speech part | the game's own movement; it lets go by itself within one step, so that **nothing has to be put back**, even if EldenNet stops in the middle | ten writes a second are too few for a value that lives for some milliseconds: it takes about one write a millisecond for this one place, or a step in the game's own frame. LIKELY the head alone |
| b | What starts the turning step in a talk | unknown: perhaps the second byte at +0x18, with the look-at and the two angles | the whole turn, as in the game's own talks | must be found first. The game may think that a talk of its own is open, and that touches its talk key |
| c | The heading a person wants | unknown | works without a talk | must be found first. What keeps an idling person still may put it back |
| d | The body's heading itself | the body's rotation | certain to show | the feet slide, and the ground and the animation disagree: **not proposed** |

`spoken_to`, which looked like the way at first sight, is out: the calls show that nobody turns by it.

### 2.3 The steps

1. **A reading round, no write.** Three standing people, each spoken to from behind and then walked round while they
   speak. Their speech part and all their other parts are recorded through the turn. Today's program can do that from a
   job file alone (`near_parts`, as round 48's camp had it). Its tape gives up a word only after 24 changes on end, so a
   wanted heading that jumps as the turn begins is kept, where one that never rests is not. (That is why no tape has the
   player's own: I searched three for a direction that runs ahead of their turning, and there is none left in them.)
   The questions: is +0x30 filled for each of them, from which distance, and does the head follow it (pictures); which
   word changes before the body's first stride; does the turn come again when the player walks round. One of the three
   is somebody with nothing to say, if there is one: do they look as well?
2. **The spike for (a).** Somebody of no quest, at peace, whose +0x30 stays empty beside the player. The player stands to
   their side. It is named for ten seconds, left alone for ten, and named once more while the player walks past. Then a
   loading screen, and the person stands where and how they stood at first.
3. **The spike for (b),** only with a place that step 1 has shown, and on a paper of its own.

### 2.4 What the owner should know

- **The first way gives the look, not the turn.** Someone with their back to the player would turn the head as far as it
  goes, and no more. "Turn to player" needs (b), and (b) needs the reading round first.
- **They will not turn back by themselves,** if it goes as in the game's own talks. O261 says "and then go back to what
  they did". The game itself leaves them turned until the place is loaded again. My advice is to leave it so.
- They will often stand a little off, some 10° to 20°, as in the game's own talks.
- Those who sit, lie, lean or are stuck get the head at most.
- **Who may turn at all** starts from Lore's list by person and stage (docs/lore, reviews/A5, none of it read in the game).
  A surer source is in our table already: the number of the animation a body is in, where 700 to 799 is a rest in a pose
  (confirmed by round 50). Anybody in one gets the head at most, whatever the list says. D's turn and the pot's stillness
  agree with the list.
- Two of the people are blind. They may turn towards a voice, but nobody's gaze that follows the player should be theirs.

## 3. O256's second switch: one person's subtitle, and their voice

### 3.1 What we know

- **From a line to its text** (FACT, round 41): the line's number in the talk record is a row of the game's talk sheet,
  and the text's number stands at +0x4 of that row, in text table 1. (This answers Quarry's point 6 of 2026-12-25: that
  place needs no search.)
- **The same row has the voice's number** (Quarry; its place in the row is not proven by us) and, by the definitions, a
  second text and a second voice for a female Tarnished, the mouth's movement, a time limit, and a mark for lines shown
  even with the subtitles off (leads, ER03 §3.1).
- **One row of 10,309 has no text's number** (WHY§24). So the game LIKELY has a way through a line without a text.
- **The choices of a talk come from another table** (33), so nothing done to a line touches them (Quarry, 0013 §20.7).
- **We know who is about to speak before they do** (FACT, rounds 31 to 34): the offer to talk names the person at hand
  while it is on the screen, before the key is pressed.
- With the subtitles off, the talk record reads the same: the speaker, the lines and their numbers (FACT, rounds 31 to 34).

### 3.2 The ways, and what else passes there

| | Where the text is held back | What else passes there | Verdict |
|---|---|---|---|
| a1 | **The person's own rows of the talk sheet:** the text's number set to none, and back | nothing else, if a row belongs to one person | **first** |
| a2 | The text itself, in the game's store of texts: that number led to an empty one | every use of the same text | second |
| a3 | The menus' state that shows a talk's subtitle, emptied at each look | every talk; the game writes it too, so it would flicker; and our own reader uses it to know that the game is speaking | no |
| a4 | A hook on the game's own look-up of a text (O65) | **every text in the game:** menus, items, names, many times a frame | only if a1 and a2 fail |
| b | The game's subtitle option off for the talk | every subtitle; a save keeps it; lines marked as always shown still come | no |
| c | The player turns the option off | the same, by their own choice | always there |

**The voice** would go the same way as a1: the row's voice number set to none. It is a second step and never the first.
A line may end when its voice ends, and how long one without a voice stands is not known (ER03 §3.1). It could rush by or
hang. A line that hangs holds the player in a talk.

### 3.3 What could keep it

- **A save carries a copy of the game's sheets, packed and sealed** (research ER01, from one other project's tool: a lead).
  LIKELY it is the file as it came, and not the sheets in memory packed anew. That must be proven before a row is written
  on any character that matters: the save's copy before and after a run in which a row was changed and the game has
  saved, compared on the owner's PC. The report says "the same" or "not the same", and nothing else. Reading that part
  of the save file is something of a new kind, so the owner is asked for it.
- If it is not the same, a1 is dead, and a2 is looked at in the same way.
- Whether the game checks its sheets while it runs is not known. Offline we have seen no sign of it, but we have never
  changed one.

### 3.4 The steps

1. **A reading round, no write.** The places of the voice's number and of the second text and voice in the row, each
   shown by its own values, as the text's number was. Whose rows are whose: which numbers of rows one person has, with
   Quarry. That a row reads the same through a whole evening. This can ride on any round with talks.
2. **The save's copy** (3.3), with a row changed that nobody speaks: the row's old value goes back before the character
   is left.
3. **The spike for the text.** A person who has nothing new to say and repeats one line, so that no quest moves. Three
   talks: as it is, with that row's text at none, and as it is again. Seen by: the pictures (is the dark band behind the
   text gone too?), the record (does the line last as long?), the owner's ears.
4. **The spike for the voice,** alone, in the same three talks, with the way out ready: the row put back after six
   seconds whatever happens.
5. **Both, and a merchant's list** after them, to see that the choices are untouched.

### 3.5 What Engine must know before any of it

- **EldenNet's sign that the game is speaking would weaken.** It holds the talk record and the subtitle together (WHY§1748).
  Without a text the subtitle's state may never come. For a person whose lines are hidden the record alone would have to
  do, and the rule that no line of ours falls into the game's rests on it. Step 3 measures it.
- **The first step of O256 needs the text we would hide.** The rows' numbers are read before they are changed, and kept in
  memory only.
- A line that comes without an offer (a call, or a line in passing) isn't known in advance. It would still show, unless
  the rows are changed as soon as the person is near. My advice: only the talk itself, as O256 says.

## 4. What it costs, and the order

| Step | What the owner does | New for them to allow |
|---|---|---|
| The two reading rounds, as one | three standing people from behind, one round about each; some eight minutes | nothing |
| The save's copy | one short run on a test character | reading that part of the save file, on their PC |
| The look-at spike | some five minutes with one person | **the first write** |
| The subtitle spikes | three talks each with one person | **a write to the game's sheets in memory** |

I would do the reading round first and take the look-at before the subtitle: its place is one field on one body, it lies
in no sheet, the game uses it for the same thing, and it empties itself.

## 5. Open, for Engine

1. The end of a talk: leave them turned, as the game does (my advice), or look for a way back?
2. Is a look without a turn worth having in the meantime, for those who don't look by themselves?
3. Who writes in the finished product: a thread that writes about once a millisecond to one place while a talk is open, or
   a step in the game's own frame, which EldenNet does not have (R2, R12)? The spike would try the first, and count how
   many of the game's steps it reached.
4. R2 and R12 of the design would need a dated note before the first write is built, for the probe build alone.
