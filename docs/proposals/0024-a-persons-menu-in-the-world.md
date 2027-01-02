# Proposal 0024: a person's menu beside them in the world

*2026-12-27 · Asked for by the owner, by way of the Grace session. To find out first whether it can be done; nothing
is built. The questions for the owner are in §8. Later the same day: the first of them, O285, is a yes. The screen, the
goods and the answers have been built since (§4, §6, §9), and §10 holds the owner's round with them.*

## 1. What the owner asked for

"I would like graceUI to be able to open NPC menu outside of the game's. It would open next to the NPC as a 2D
floating screen facing the player character (not the camera). basically the same UI that the game would show, but
instead it opens next to the NPC floating in the 3D world and not as UI element on screen. This way eldennet will be
able to interact with NPCs without having to use the traditional way of the player pressing a button nearby. Through
Eldennet the NPC will be able to open inventory and show merchandise, or the player tell the NPC to that he wants to
sell something, and the NPC will be able to open the floating menu that GraceUI renders. Same goes for other forms of
interactions, the player can say something and the NPC will progress/show that UI in floating 2D element next to
him/herself facing the player character. I would also like a hotkey for this to show the NPC menu when the key is held
down. there could be also a setting to have the NPC menu always show when within range (same distance as the
traditional E interaction key distance). Let's find out if this can be done in the first place." (2026-12-27)

And: "can eldennet/graceUI read the NPC menu row titles? if so then we can feed that into prompt for the NPC."
(2026-12-27)

And, after "Build floating menu" (GraceUI's G54): "yeah because this way an NPC could interact with player and use the
NPC menu options not just dialogue. so for example, when the player is within dialogue range the NPC could see his NPC
menu options and could start with his greeting or just any of his dialogue NPC option and rephrase that with AI. or
greet the player and open his wares right away to show the player "would you like to see my wares?". this way the
player doesn't have to interact with NPCs anymore the traditional way, and NPC can decide to use their own options or
to start/progress quests. the player would also be able to see the NPC's menu and just enter text for AI to progress
that, for example Kale's option "about Kale" or "about the howling..." the player could enter "tell me about yourself"
and the AI could see that this option exists as NPC menu and then the AI could rephrase the spoken text and tell that
to the player. Basically everything could be done 100% AI interaction and actions." (2026-12-27)

Read sentence by sentence:

1. A person's menu as a flat screen beside them, turned to the player's character and not to the camera.
2. It holds what the game's own menu would hold.
3. It opens by talk: the player says it, or the person offers it, and nobody has to press the game's key.
4. It shows a merchant's goods, takes what the player sells, and leads on to whatever else a person's menu leads to.
5. A key that shows it while it is held; a setting that shows it whenever the player is near enough.
6. The titles of the menu's rows go into the person's prompt.
7. The person may begin by themself with one of their rows, or open their wares with a word.
8. The player writes what they want to know in their own words; the person finds the row it belongs to, and tells what
   stands behind it in their own words.
9. Quests start and go on this way too. All that a person does with the player can go by talk alone.

## 2. The short answer

| Part | Can it be done? | What it needs |
|---|---|---|
| The screen in the world, turned to the player | Yes | GraceUI (tried on the stand-in game); the places are read already |
| The rows' titles, and which of them stand now | LIKELY | One more answer from our reader of the talk scripts |
| The titles in the prompt | Yes, once the row above stands | A few words in the prompt |
| The menu opening by what is said | Yes | One small question to the decisions model |
| A merchant's goods with prices and pictures on our own screen | LIKELY | The shops' table, and which rows are whose |
| What the player carries, to sell from | Not known | A place in memory that nobody has looked for |
| The lines behind a row, told in the person's own words | LIKELY | The takeover (O267), which names those lines before they are said |
| A row played for real: a quest's next step, the game's own shop | LIKELY | The game's own keys pressed for the player (§7), and the owner's yes |

## 3. The row titles

A person's menu is put together by their talk script: each row is one call with the number of a text, and the script
asks event flags on the way there. Our reader opens these scripts already, on the player's own PC (0013 §16, §20).
Today it hands out flags and the numbers of lines. It would hand out one thing more: for one person, the rows their
script can put on the list, each with its text's number, the flags asked on the way, and a mark where something is
asked that isn't a flag.

- The words come from the game's text table while the game runs, as names of people and things do. Nothing of them is
  kept, logged or shipped.
- **A row is told only when all that is asked on its way is known and holds now**, or the game's own window proves that
  it stands there: it shows as many lines as the list has rows at all, and the reader left none out (Quarry's rule of
  2027-01-01; 0013 §25.5). One we can't be sure of is left out, not guessed. So the prompt and our screen never tell of
  a row that the game would not show yet.
- The check: one round of the owner's, reading alone, that sets the rows we name beside those the game shows for a few
  people.

In the prompt they are one line, among what the person knows of the moment: what the Tarnished can ask of them here.
It says what is there, never that they have to offer it. A person then answers "What do you sell?" as somebody who
does sell, and doesn't offer what they have no row for.

*2026-12-27, as built in the engine (O285; not yet tried on a real person's list):*

- **Whose.** The partner's while a talk is open, else that of the one whom the talk key would reach. With them gone
  the entries are let go.
- **How they are read.** The reader is asked which flags the script asks about, the flags are read in the running game,
  and it is asked again until none is new. While somebody is wanted the flags are looked at every three seconds, and a
  change asks anew. It runs from the first person met until two minutes after the last.
- **What is told.** Entries that hold, at most twelve, without those that only close the list. Block 9 of the prompt
  ends with one line of them, with room of its own (12 tokens an entry), so nothing else is cut for it.
- **In the chat box** each is a button over the keys' hints; a click says it, as if it had been typed.
- **The game's words stay out of every file.** What the journey keeps of a chosen entry is "(asked for something on
  their list)", and `requests.log` and `replies.log` leave out every entry, also where the model says one again.
- **A switch**, What you can ask of them (`features.offers`), on Settings › Interface, on at first. With it off nothing
  is read, shown or sent.
- The answers of a question inside a talk come with §9.

## 4. The screen

GraceUI's part is GraceUI's own proposal 0023, which the owner has decided (G54, "Build floating menu"): how the
screen is drawn in the world, its size, the angles from which it can be read, the mouse, the keys, the key held down,
"always when near". Grace tried it on the stand-in game with an invented merchant: it can be drawn, and nothing of the
world covers it.

What EldenNet gives for each frame: the camera; the player's feet and turn; the person's feet, turn and height, and
the place of the head for the bodies we have rows for. What it can't give yet is whether a wall stands between
(S13.2.v). Two things of the game's own it tells as well: whether the game offers the talk now, and with whom, so
that "always when near" can follow the game's own sign; and whether the game's own menu of that person is up, so that
ours goes away and the two are never there together.

The first screen shows the rows and nothing else. A row that leads to talk goes to the person as something the
Tarnished asks, and they answer in their own words. A row that opens a menu of the game's says that it is found at the
person themself.

*2026-12-27, as built in the engine (tried in the stand-in game with an invented list):*

- **What it is.** One panel of GraceUI's, with a list that GraceUI draws: the person's name over the entries that hold
  now, the same that stand in their prompt (§3). It shows and takes nothing yet: what is asked is typed, or clicked in
  the chat box.
- **Where it stands.** Beside the person's feet, on the side GraceUI chooses, and turned to the player's character. Its
  place goes to GraceUI with every reading of the camera, some thirty a second (some 58 since 2026-12-28, WHY§2119), out
  of the same numbers that the words over a head go by, and GraceUI draws it between two of them as those words are
  drawn (its D522), so it glides with the picture. The first place comes before the panel is shown, so it never lies
  flat on the display first.
- **When.** Beside them in the world (`offers.screen`), on Settings › Interface: whenever the game would let you talk
  to them; while you talk, or hold its key (at first); only while its key is held; never. The key is N, and may be
  changed on GraceUI's page of keys.
- **When it goes.** With the person, with the list, with the key let go, and while the game's own talk with them runs.
  While only a list or a question of the game's own is up it goes once the reader tells that window apart (Support).
  *2026-12-28:* it does, after 0.1.0-prealpha.22: the screen goes away while any of the game's three windows of a talk
  (a list, a shop, a question) is up.
- **With an older GraceUI** there is no screen and no key; the prompt's line and the chat box's buttons are there.
- **Left for later:** a hold on the entries by mouse or keys, a question's answers (§9), the goods (§6).

## 5. By what is said

After a reply, the decisions model gets one small question: whether the person has just agreed to show their menu, and
which row. It adds nothing to the reply, and it is SkyrimNet's way as well: there a character's reply is followed by a
choice among a few acts (SN07). It asks only where the person has rows, and only when the talk was about one.

*2026-12-28, as built for goods (WHY§2127; after 0.1.0-prealpha.22):* a rule on the player's own words, without a
model. "What do you sell?", "Show me your wares" or "Will you teach me?", said to somebody whose list has goods now,
opens these on the screen as their entry does, and on that turn the prompt says that they lie open. The decisions
model stays for what a rule can't tell. The other rows need nothing more: they stand in the prompt, so the person
answers to them.

*Later (2026-12-28, 480 replies of the owner's models; WHY§2144):* the prompt no longer says that the goods lie open:
the sentence changed nothing, and the only made-up prices came with it. The line with a person's entries (§3) stays:
with it they name what they can be asked, without it seldom. An entry that no line of ours covers is still denied or
made up in part; whether that matters shows with the first real lists.

## 6. A merchant's goods, to look at

The shops' table is a table like the others we read in play. LIKELY the call that opens a shop holds two numbers, the
first and the last row of that merchant's goods. With them: the price, how many there are, which flag counts what is
left, and the thing's number, by which the names and pictures are found in the player's own files. The player's runes
are read already. This shows goods; it sells nothing.

*Later (2026-12-27, by way of GraceUI's session).* The owner on the goods as rows with a name, a note and a price:

> "for wares, I want their grid based inventory copied and shown as is 1 : 1 on the floating panel, not like this. i want
> the items with their picture shown."

So the wares are a grid of the items' own pictures, arranged as the game's shop is, with the marked one's name, words,
price and stock beside it; the rows stay for talk, choices and questions. The pictures come from the player's own files
at run time, are held in memory alone while the wares are open, and stand in no file, log or report. A cell shows the
item's name until its picture has come. Buying from it stays the question of §7.

And, beside a picture of the game's own shop: "keep in mind you only really need the items with the tabs and header, and
then description of the selected items." So the shop's title, its tabs, what the player holds, and of each good its
name, words, price, stock, kind and picture; no status of the character and no scaling. Every icon is a square of 512 in
the smaller of the game's two qualities, which is enough for a cell; forty of them take 0.8 s at the very most on the
owner's PC (Quarry's QY295). How many goods the largest shop holds, the first look in play has to count.

And to the first drawing of the grid, which had invented goods with plain marks for pictures: "yeah it looks okay, but I
want the actual UI to be rendered with original item images though." So the layout stands, and the pictures are the
game's own, from the player's files, as said above.

*2026-12-28, as built in the engine (the seam; the goods themselves are Engine Support's):*

- **What opens them.** The player's click in the chat box on an entry that LIKELY leads to a shop, while the talk goes
  on. The person answers it as any line, and the goods stand where the list stood.
- **Their keys.** The grid takes the keyboard, the mouse and the pad while it stands, by GraceUI's grant alone, and
  never over the chat box or a choice. Back, the box opened again, or the grant's end puts it away and the list returns.
- **Pictures.** One sheet for a list, let go before another sheet whose numbers mean other goods.

*2026-12-28, the goods as built (WHY§2123).* The two numbers are taken from the talk's own script by Quarry's reader,
for a call that opens a shop to buy from, and only when they stand in it plainly. The first shop on the list of whoever
is at hand is read ahead, so that the goods stand at once when the player presses the entry that opens it. EldenNet's
reader then reads the rows between the two numbers, a few at each reading, and every three seconds again while the wares
are shown, so that what is sold or comes into the shop meanwhile is seen. A good is shown when all that is asked of it
is known and holds now: its flag is set or it has none, it is not sold out, and it has a name. One whose state can't be
read is left out and counted. The kinds and their order are the game's nineteen tabs, those the merchant has nothing of
too. The name, price, stock and kind stand at once; the words come one good after another, the open tab's first; the
pictures one at a time as squares of 128 from the devkit's reader, which draws them from the player's own files, and all
of them on one sheet for GraceUI's grid.

Q and E turn the tabs. The list says that its rows are to look at alone, so that no foot promises a choice. When the
goods close, they, their words and their pictures are let go. In the log there are counts alone, neither a name nor one
of the shop's two numbers.

What is not known: every place of a field in the game's tables is a lead from public notes, and the kinds' numbers are
too. A round of Lodestar's looks at the shops' table; and for the pictures a test build counts for itself, once a
session, at which place of a thing's row nearly every number has a picture (the log has the place and four counts).
Until both have agreed, nobody should believe the grid. Left is the first look in play: a shop's goods held against the
game's own window, and one good of which there are several, before and after one is bought.

*Later (2026-12-28, Lodestar's round 66: one pass over the shops' table in play, nothing bought).* Four of the leads fit
what was counted. The first number of a row is a text's id in 1,283 of the 1,296 rows, as the number of a thing sold
would be. Where we read that a good is sold out, 833 rows have a number, and each is a flag that the game keeps. Where
we read that it may be offered, 480 rows have one, and 437 of them are such flags; what the other 43 ask for isn't
known, so those goods are left out, as built. The price is LIKELY where we read it. No purchase was made, so none of the
flags was seen at work. The first merchant's shop had 18 things in its window with nothing bought: our own count, which
the log has, is held against that.

## 7. A row played for real

A row's lines told by us alone leave the game not knowing. Its script sets a quest's flags, gives a thing or opens a
shop when its own row is played, and v1 reads the game and never changes it (O41, R2). A mistake here stays in the
player's save. Three ways:

- **The game's own keys, pressed for the player** (recommended). When the player has asked for something and the
  person has a row for it, EldenNet presses what the player would press: the key to talk while the game offers the
  talk, then down to the row, then the key that chooses. The game does all the rest itself, as ever: it plays the row,
  sets its flags, opens its own shop. With the takeover on (O267), the lines it plays are hidden and unheard, and the
  person tells them in their own words. Nothing is written into the game's memory for it, no code of the game is
  called, and nothing can come of it that the player could not have done with their own hands.
- Calling the game's own code to open a talk or a shop. Nothing of ours does that today.
- Writing flags, things and runes ourselves. All of the counting would be ours, and so would every mistake.

What the first way needs, each to be found or built: that the game says it offers the talk, and with whom (read
already); that its list is up, which rows it holds and which one is marked (the first is read, the second is §3, the
third is to be found); the keys as the player has set them; and that every press is seen to have worked before the
next one. It stops at once when the player presses anything, moves away or is struck. It never presses a key that
nobody asked for: the player's own words or their click on a row come first, and a person who begins by themself
(point 7) asks before a row that changes something.

It needs the owner's yes, a test package of its own on a character made for tests, and first the takeover's part
inside talks.

*2026-12-28, on paper (the plan: [a key for the player](../ops/spikes/2026-12-28-a-key-for-the-player.md); the
question: O286, decided the same day):*

- **How the key gets there.** Through GraceUI's filter, which already stands between the keyboard and the game while
  the chat box is open. It would answer one read or a few with "this key is held". No other program sees it, and
  nothing stays pressed if EldenNet falls silent, for GraceUI times the tap itself: 50 ms, two reads of the game's at
  least. Windows' own way to press a key goes to whatever window is in front and mixes with the player's keys, so it
  isn't used.
- **Three things only:** one line up, one line down, choose. GraceUI knows them as answers to the game's list, not as
  keys to press, and they are off for every mod until the player allows them for that mod.
- **Which line is which.** A line is pressed for only when as many lines stand in the window as rows are read from the
  script, the window is a list or a question by its kind, and no row is unsure. Afterwards the game's own number of the
  chosen entry must be the one that the script gave it.
- **Which list it is** (built 2026-12-28, the reading alone). The window has its lines' number, the lit one and, after a
  choice, the script's number of it, but it doesn't say which of the talk's lists it is. That follows from the script:
  the first one is a list the talk begins with; the next lies behind what was chosen or, where nothing does, is the one
  before again or one above it. The flags are looked at anew for each window, since a choice may just have opened a row
  or shut one. Where the way there isn't known, a list is named only if no other has as many lines; where two could
  stand there, none is. And a chosen number that none of the named rows has shows that the wrong one was named: nothing
  more is told in that talk.
- **Certain enough to choose from** is less often than certain enough to show. The window's kind must have been read
  (which package 76 is to allow), no other list may fit, every row must be sure, and nothing may have been left out.
- **In one step, by the owner's word:** EldenNet lights the line for what was said and chooses it. The recommendation
  had been the light alone at first.
- **Before either is built:** the round with prealpha.22, which holds our rows against the game's; and a look at which
  road the game's list takes its keys by.

## 8. In which order, and what is asked

1. The rows, in the prompt (§3), and the lines behind them told when they are asked for. Asked of the owner first:
   O285.
2. The floating screen with the rows, the key and the setting (§4), and by what is said (§5).
3. A row played for real by the game's own keys (§7): a question of its own, put once 1 and 2 stand, with what could
   go wrong.
4. A merchant's goods to look at on our own screen (§6), if the game's own shop opened that way isn't enough.

Each stands by itself.

## 9. The owner's next word: a talk's questions too, and nothing by the game's own windows

*2026-12-27, evening; typed to Lodestar after a round in which a question inside a talk had opened by itself:*

> "I would also like the choices to be rendered as floating 2D UI panel just like what I proposed before. I'd like to
> replace NPC related interactions with that design, and it's going to be all handled by what the player says to the AI
> model. for example in Ranni's first encounter, there will be either the floating 2D UI shown or nothing (if set hidden
> in settings). The in-dialogue choices will be still shown in the chatbox, so the player will be able to see them
> always somehow. and answer as such. but what I would like to achieve is to only interact via AI when it comes to NPCs
> and not through traditional game UI and menus."

What this adds to the sections above:

- **A question inside a talk** is shown on the floating screen as a person's list is (§4).
- **A setting hides the screen.** The choices are always in the chat box, whether it is shown or not, so nobody is ever
  left before a question that they can't see.
- **The player's own words answer it.** The decisions model matches them to one of the answers, or to none. A choice can
  settle a quest for good, so words that fit neither bring a question back from the person, never a guess; a click or a
  number key on an answer is always taken as it is.
- **The game's own window for it isn't seen any more.** §4 has our screen going away when the game's is up; here the
  game's gives way. This changes what O267 left alone ("the dialogue choices must be left alone"), at the owner's own
  wish.

What it rests on, and what is known of it:

- That a question is up can be read, and it waits: one stood open for 222 seconds until it was answered. So there is
  time to speak.
- Which answer is marked, whether a list goes round at its end, and what makes the game's window seen are not known.
  Lodestar writes one reading job for the three; it changes nothing.
- While the game's window is up, no key typed into our chat box may reach it, for a letter could choose an answer.
- When no model answers, or our screen can't be drawn, the game's own window has to be there. So hiding it is the last
  thing to be switched on and the first to be let go.

Two things in it need a yes of their own before anything is tried, each with a package and what could go wrong: the
game's keys pressed for the player (§7), and the game's own window put out of sight. Neither is taken as given by the
words above. The first step stays the reading of the rows (O285), without which nobody can answer by speaking.

*2026-12-28, the owner's next words (O286):* the choice is made for the player, with no key and no second yes; the
answers stay in the chat box; and whoever is asked and says nothing is told so by the person:

> "we will still show the answers in the chatbox, so they will be visible. one thing we need to do though is to signal
> for the player that there is a choice to be made, so if the player does not answer within 10-15 seconds, then prompt
> the NPC to explain there is a choice to be made."

- **What a question brings.** Its answers stand in the chat box, over them the question itself, and on the screen
  beside the person when that is on.
- **After 12 seconds** without a word from the player the person says, unasked and in their own words, that there is a
  choice to be made, and what it is. Once a question. The time stands still while the player types.
- **What is said is matched to the answers** by rule first ("yes", "no", an answer's own words), and by the decisions
  model where the rules don't tell. Words that fit neither bring the question back from the person, never a guess.
- **Built before the key:** all of it but the last step, in which the game's own window is still answered by hand.

*2026-12-28, as built (engine a1103b8a5 and b0657cae3; WHY§2135, WHY§2136):*

- **The box.** It opens by itself when a window of the game's waits and its answers are known, and stays up as long as
  the window stands, over a line said as well. Escape puts it away for that question, and the talk key brings it back.
  Whoever's answers aren't known has no box, but still says after 12 seconds that the word is the Tarnished's.
- **What counts as an answer.** By rule only a line that says nothing else: a yes or a no where one of two answers
  refuses, an answer's number, or an answer's own words with no more than one says in choosing. "I would sooner die than
  give the lamp away" isn't one. A line with a question mark never is by rule. All else goes to the decisions model, and
  "none" is its answer in doubt. A click is taken as it is.
- **What chooses nothing** is taken up by the person in a few words, who then puts the choice to them again.
- **When it can't be chosen for the player** the box says which answer to choose in the game's own window, and closes.
- **The order of the taps** (`src/eldennet`'s line_pick.hpp): a look, one line up or down, a look, and so on; the
  choice's tap once, on a fresh look at the right line. Whatever isn't as it was ends it. If the game's number of what
  was chosen isn't the wanted one, nothing is chosen for the player again until the next start.
- **Off** (`features.game_answers`) and on no page, until a reading in play has shown that the game's list hears a tap.

*2027-01-01, the taps (GraceUI 0.2.198, ABI 1.29; `line_taps.hpp`; WHY§2151):*

- **Three locks, one behind the other.** The part that taps is compiled in by an option of its own (`EN_ANSWERS`), and
  the package's script refused every package that held it until a round had shown that GraceUI covers every road by which
  the game's list hears a key. Since round 71 a test package may hold it, never a player's, and its README says what it
  can cost. Then comes the player's switch in EldenNet, off at first, and last the player's leave in GraceUI
  (Installed mods), off for every mod. Without that leave nothing is pressed: GraceUI says where it is given, and the
  box says which answer to choose by hand.
- **The keys** are the game's own at first: up, down, and E to choose. Which ones a player has set is not read yet; so a
  trial begins with the question whether they were changed.
- **Only where the window's kind is read.** The layout names the place in the game's image that a window's first word
  leads to: a list's and a shop's since round 71. A window counts as a list only where that place is a list's, lines are
  read where a list keeps them, and none where a question does. EldenNet's log has the place of every window seen, as a
  number, so a class that isn't named yet is told by the next one in play.
- **A question in the list's window.** One whose answers have words of their own is a list to the script as well, and
  comes there. One of a plain yes and no has only been seen in a window of its own. Should one come in a list's window,
  it is told when the way there leads to it, and the choice stays the player's; while one could stand there, nothing is
  chosen from a list of two lines either.
- **Where the way leads to none that fits,** something of the talk is otherwise than it was read. The one list with as
  many lines is still told, and never chosen from. Held against 20,000 made-up talks, where the game shows a line less
  than was read in one list of six: this rule and the one before it cut the wrong lists that count as certain from 802
  to 222 in 120,000 windows, and leave 6 in a hundred of the right ones to the player's hand.
- **Held against a game that takes its keys as Elden Ring is thought to:** the stand-in game reads its keyboard through
  DirectInput once a frame, and its windows take their keys from there. Four windows in a row (a list, the question
  behind it, the list behind that one, the first again) are answered by typed words, each within half a second once its
  answer is settled, by one tap for each line on the way and one that chooses, and no key typed into the box reaches the
  game.
- **Broken off is over for good.** An answer belongs to the box in which it was said. When that box goes before the
  choice is pressed (a fight, Escape, another talk), nothing more is pressed for it, and a box that opens again for the
  same question begins without it.
- **The question's box has the mouse, though no key opened it.** Nothing is pressed while the player's own keys, mouse
  and pad still reach the game, so the box holds all three. Its pointer starts on the input row, where a stray click
  does nothing. Every other box of ours that opens by itself goes on leaving the mouse to the game, and the mouse is the
  game's again in the very step in which the question ends, by Escape or by itself.
- **With the first package that chooses,** one sentence on the page Acts is no longer true as it stands ("nothing you
  say can cost you an item, a quest or a character"). It has to say then that an answer given in words is the game's own
  choice, and can be for good; and so has the setting's own help.

*2027-01-01, what package 77 showed (round 71, docs/ops/probes/2026-11-22-l5.md on Lodestar's branch):*

- **The list's places held** on a second person, a trader, and so did the lit line and the number of what was chosen.
- **A question inside a talk came in the list's own window,** with two lines and one lit, at the foot of the screen.
  Its two answers had words of their own, as the owner's picture shows. Round 66's had come in a window of its own, which
  wasn't seen this time: its class is still to be read.
- **No number means leaving.** It was 0 with one trader and 99 with another: the script gives it. And it may stand on
  into the next person's talk, so it is no sign that the talk it was chosen in still goes on.
- **The mouse moves the lit line.** So the line is looked at again before the key that chooses, and a light that was
  moved by any hand but ours ends it all, as built.
- **The chat box's keys stayed out of the list:** arrows and letters typed into our box, and the lit line stood still in
  2,263 looks. So the list hears its keys by one of the two roads that GraceUI covers, DirectInput or the window's
  messages. A tap is given on the first alone. If the list hears by the other, a tap does nothing: the light stays, and
  our choice ends without one made. The first step of the package that chooses tells which: down, a look, and up again,
  with nothing chosen.
- **Which keys are up, down and choose** at first was told by no file of the round.

## 10. The owner's round with prealpha.23

*2027-01-01, in the owner's words:*

> "some improvements could be made:
> 1. make the N key to show NPC menu toggle action.
> 2. show the N key to press to show NPC menu along with B when close to an NPC (and only when applicable (not all NPCs
>    have NPC menu).
> 3. the floating NPC menu keeps getting bigger as I move away from NPC whilst it's open. the size should be locked to
>    NPC and should not get bigger (it should get smaller along with NPC, so GraceUI should be able to detect distance
>    and keep the size adjusting to distance to keep it smaller, basically as if the floating NPC menu was an object in
>    the world).
> 4. allow camera operation with right mouse button held down whilst floating NPC menus is open (including purchasing,
>    sell menu) and whilst the chatbox is open.
> 5. Add UI size setting to chatbox. and add UI size setting for floating NPC menu (if not yet), make the default size
>    the current's 75% (which will be shown as 100% in graceUI).
> 6. I couldn't find the buy button, and could not access sell menu.
> 7. The kinds were all over the place in purchase menu.
> 8. The floating NPC menu persists through game UI."

And from the round's notes: "change size with a slider in % (and also show an image next to the option what size it would
look like)"; "some have only one items shown as a kind"; "only show N for characters that have a menu".

What comes of it, in prealpha.25:

- **The key** (1, 2) shows the screen and puts it away, a press each, for as long as the person is at hand; what the
  setting says holds until the key is pressed. The hint names it beside the talk key, for those with a menu alone.
- **Size** (3, 5): the screen has a fixed size in the world, so it grows smaller with the person. GraceUI draws it so;
  EldenNet gives the number, from 50 to 200 %. The chat box has a size of its own, its letters, rows and width together.
  At 100 % both are three quarters of what they were. Each slider has a small drawing beside it that follows it.
- **The camera** (4): with the right button held, the mouse's movement is the game's, in the chat box and over the goods,
  and nothing else of the mouse is. Ctrl held does the same in the chat box, as before.
- **Under the game's own menu** (8) nothing stands beside anybody, and it is there again once that is closed.
- **Kinds** (7): only those that the merchant has something of, and nine at most: tools, upgrades, key items, magic,
  ashes, weapons, arrows, armour, talismans. The goods under "all" stand as the game's own page has them: one kind after
  another in the order of the inventory's tabs, and within a kind by the game's own number (read from a picture of the
  owner's round with prealpha.24: eighteen things, none out of place).
- **Buying and selling** (6), in two stages (O286's note of the same day). First a button opens the game's own page:
  EldenNet presses the talk key where the game offers the talk with that very person, waits for their list, and has the
  entry chosen as in §9. What is bought or sold there is the player's own press. When the key is pressed, and what could
  go wrong: [the plan](../ops/spikes/2026-12-28-a-key-for-the-player.md), §10. The second stage buys from our screen,
  and waits for a reading of the shop's lit cell, its tabs and its box for the number of pieces; how, step by step, is
  §11 of the same plan. The owner's round with
  prealpha.24 says the same of selling: "sell menu from gracyUI doesn't work, nothing opens".
- **Still to come**: the player's own page for selling parts each kind into sorts, with a thin line and a new row after
  each; a merchant's page has neither, as the owner's picture shows (five in a row, kind after kind). So our grid needs
  the line only once it shows the player's own things. Which number of the game's parts the sorts is looked for in
  prealpha.25's round (the log's `wares what=apart`).

## 11. The owner's round with prealpha.25

*2027-01-01: thirteen steps, all as expected, and no stutter. In the owner's words:*

> "1. the floating NPC menu should render next to the NPC and only turns with the NPCs head range (if the NPC can stand
>    up they can turn further).
> 2. The floating NPC menu should not render over everything, it should have a place in 3D world and thing can exist
>    around it.
> 3. it seems sell menu does not exist yet in floating NPC menu.
> 4. I want to be able to click and interact with mouse cursor on floating NPC menu (with choices): 1. when the floating
>    NPC menu is up, mouse cursor is also on screen and can click on the choice. if the chatbox is also open, still
>    allow mouse cursor to click on floating NPC menu.
> 5. NPCs should turn and track player when they speak, both by request or voluntarily. they should also turn back after
>    10 seconds they are finished talking."

And from the notes: "restrict the floating NPC menu angle to the head movement agnle of the NPC. a sitting NPC will only
have it's range of head movement, an NPC that can turn will be able to keep facing the FLoating NPC menu at the player
as he walks around."; "scroll lock closes down purchasing menu"; the game's own shop showed the first thing lit, and not
the one they had chosen on our screen; "can you offer number based options for text size from 5-20 or something like
that".

What comes of it, for prealpha.26 but where it says otherwise:

- **Where it stands** (1). Beside the person, a little to one side, and it faces the player no further round than a head
  turns: seventy degrees to either side of where the body looks. Whoever can turn (O261's list) has no such bound, for
  their body comes round too. While the player buys or sells, it faces them in any case, or they couldn't read it.
- **Its place in the world** (2), in two steps. First the player's own outline: where they stand nearer to the camera
  than the screen, the screen is cut away behind them. It takes joints of the body that Lodestar is asked to find, and a
  call of GraceUI's (a list of rods with round ends, beside the camera). In prealpha.26 the outline is read and counted
  (WHY§2210); the screen is cut by it with the GraceUI after that one (built on 2027-01-02 with GraceUI 0.2.204, engine
  wip/b42: in the stand-in game the head and the shoulder stand free of the screen). Walls, trees and other people need
  the game's own picture of depth, and for that GraceUI would need two hooks more, which it puts to the owner itself
  (its G59; the owner allowed a trial that only listens, on 2027-01-01, and GraceUI 0.2.204 has it, off at first).
- **Selling** (3): a list of the player's own things, as the merchant's are shown, and a button that sells. First the
  things have to be found in the game's memory, by reading alone (O285's note of the day); what each brings is known
  from the tables, save for weapons that were made stronger. The sale is O286's, by the purchase's road.
  In prealpha.26 the list stands there to look at, opened by the entry or by words such as "Can I sell you something?",
  and its button leads into the game's own page for selling (WHY§2204, WHY§2207).
- **The mouse** (4): while the screen is up, the pointer is there and an entry can be clicked, and the keys stay the
  game's: one walks on with W. With the chat box open the pointer is the box's, and the screen's entries can be clicked
  all the same. A click on an entry is said as if it were typed. The right button turns the camera, as in the box.
- **Turning** (5): O261's note of the day.
- **Text size**: the chat box's is a number from 5 to 20, 10 being the medium of before.
- **The thing chosen here, lit there**: the game opens its page with the first thing lit. To light another we must know
  which one is lit, and that is the number package 79 looks for (§10's second stage).

## 12. The owner's round with prealpha.26

*2027-01-02: eleven steps, all as expected, and no stutter. The owner's word with it:*

> "also can you make it so that the floating NPC menu does not open up with chatbox? those should open/close
> separately."

And from the notes: "we should also add RMB hold to move camera to the buttons hints that show up (only show RMB when
applicable, e.g. floating NPC menu or chatbox is open)"; "the floating NPC menu faces the player at all times, but maybe
we could add a setting for this"; "the player should not pronounce choices made from the NPC menu, unless they are
conversation related"; "the merchant still talks about his wares being sold when opening sell menu"; "it takes a long
time for every item icons to be rendered"; "it shows items that should not be shown for sales, like notes or paintings";
the flicker between two things under the pointer; the goods' panel that moves up as the chat box opens; "clicking on
selling an item will just quit the floating NPC sell menu and access the game sell menu".

What comes of it, for prealpha.27 but where it says otherwise:

- **The screen and the chat box are apart.** N shows the screen and puts it away, B opens the chat box and Escape closes
  it, and neither touches the other. The setting "Beside them in the world" has three values: whenever the game offers a
  talk, only with the key (as shipped), never. An entry clicked while the chat box is open leaves it open.
- **The goods stay until they are put away**, whatever becomes of the talk (WHY§2227).
- **The hint** names the right mouse button while it turns the camera, and only then.
- **Always turned to me**, a setting, off at first (WHY§2229).
- **An entry that isn't talk is silent** (O285's note of the day), and the merchant is told what the Tarnished does, who
  sells and who buys (WHY§2228).
- **The list of one's own goods** leaves out what nobody takes (WHY§2224), and it and its pictures are kept (WHY§2225).
- **The flicker and the jump** are GraceUI's, mended in its 0.2.205 (WHY§2226).
- **A sale in one go** waits for package 79, as §10's second stage does: until the number of the lit thing is known, the
  button leads into the game's own page.

*Later on 2027-01-02:* package 79 came back, and the number of the lit thing can be read on both pages, with its handle
where the player sells. prealpha.27 reads it while the player looks through the game's pages, and writes down counts
alone: how often the lit thing was one of our own list. Nothing of EldenNet's presses a key there. Buying and selling in
one go follow in the next package, behind "Buy and sell from the floating screen in one go", which ships off:

- One piece at a time. The shell looks where the light stands, moves it by single taps, and chooses only when the entry
  there has the wanted number, and for a sale its handle too, in two looks. In anything else it lets go.
- Of one's own things only tools are sold so, of which one holds two or more, neither worn nor made stronger. For the
  rest the button opens the shop, and a line says why (WHY§2247).
- A light that goes wrong, or runes that change by another sum, shut that page to EldenNet until the next start.
- A thing that opens the box that asks how many is left to the player's own key, until package 80 says how its number is
  read.

## 13. The owner's round with prealpha.27

*2027-01-02: eight steps, all as expected.* The game's two pages were read right at every look (WHY§2253), so buying and
selling in one go are built on it. What the owner asked for:

- "when closing down original game NPC menu and go back to choices menu, the eldennet chatbox automatically opens, can
  you turn that off please." Over somebody's own list nothing of ours opens by itself (WHY§2254). §9's box stays for a
  question of theirs.
- "I'd say I prefer the "always turned to me" toggled on." It is on as shipped.
- "the floating manu is always behind my character, but I would like if that translucent area wasn't there around my
  character", and: "can you make the translucent area around player character (when in behind floating menu) removed
  or at least as small as possible?" Fifteen rods in place of eight follow the body's own widths (Engine Support), and
  GraceUI 0.2.206 keeps an edge of a pixel and a half. What the clothes, the hair and a weapon add to the body stays
  uncut until the game's own picture of near and far can be used, which is the owner's to allow (GraceUI's G60).
- The right mouse button, held while our screen or the chat box goes away, no longer reaches the game, and the pointer
  lights nothing while the camera turns: GraceUI 0.2.206, and Escape or F5 closes its menu at once.

And what was settled beside them: after something was bought or sold for the player in one go, the goods stand beside
the game's own list once its page is shut, so that the next "Buy" needs no new talk. They stay away while the player
has taken the shop into their own hands, and while a purchase is on its way, since the list has to take the choice.

*2027-01-02, beside the round.* The game's page for buying has 18 rows where our list had 17: a good that is sold out
stays there, with a 0. §6 left it out ("it is not sold out"). It is told now, in its place, with a 0 and no button,
since the owner asked for the game's own list 1:1; nothing new is read for it. The page opens with all goods under its
first kind, so nothing has to turn the kinds there, and the selling page's two keys are Z and X, as the owner named
them. The owner allowed the depth test the same day ("Allow the depth test", G60): a switch of its own in GraceUI,
which reads a few points and writes them into its log, in the package after the next.
