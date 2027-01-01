# Troubleshooting

When EldenNet cannot do something, it says so in plain words, and says what to do. This page lists those words, as
the banner, Home, the AI pages, the chat box and the launcher show them, with what each means. Where a message holds a
value that changes, such as the game's build, it is written ‹build› here.

## Where to look first

1. **Home**: How it stands says whether characters can talk with you now and why not, and Problems lists what went
   wrong, each with what to do.
2. **System › Status**: Health, EldenNet's parts, with what has stopped or still waits first and What passes folded
   below, and on its Compatibility tab the versions and how the game was started.
3. **System › Logs**: EldenNet's log of this session. Set **Log detail** to Detailed before you try something again
   for a bug report. **Pack all logs** at its top puts every log of EldenNet, its launcher and GraceUI into one `.7z`
   file: your browser saves it with your downloads, and in game the folder it is in opens. No key is in it, but
   everything that was said is, so give it only to somebody you trust with that. **Open the logs folder** opens the
   folder alone.
4. With the game closed, run `EldenNet.exe` and choose **Logs**. **Pack all logs** there makes the same file and opens
   the folder it is in. It takes GraceUI's log from the copy of the game you started last.
5. Without either, press the Windows key and R, type `%APPDATA%\EldenNet\logs` and press Enter. Send
   `eldennet.log` and `launcher.log`: they hold no key and nothing that was said. Beside them, `requests.log` and
   `replies.log` hold what was asked of a model and what it answered
   ([Privacy](doc:privacy#What you type, and what characters say) says more).
   GraceUI keeps its own log in the game's `GraceUI\user` folder: `graceui.log` for this session and
   `graceui-previous.log` for the one before. Send them too when the menu went wrong, in game or in your
   browser.

## Reporting a bug

**Tools › Bug report** makes the report for you:

1. Write what you did, what you expected and what happened instead, and press **Add to the report**.
2. Read the preview. Switch off a part you would rather leave out.
3. Press **Copy** to paste the report where you need it, or **Save** to keep it as a file. In game the file goes to
   `%APPDATA%\EldenNet\reports`; in your browser it is downloaded.

EldenNet sends the report nowhere: that is yours to do. [Bug reports](doc:privacy#Bug reports) says what it holds.
With the game closed, the page shows the log of the last time you played, so a report can still be made after the game
ended badly.

## The banner in game

When EldenNet cannot work in this session, it shows a banner that stays on screen, and Home's Problems give the same
words with what to do. The game itself runs as usual whatever the banner says.

### Game build not supported yet

**"EldenNet inactive: game build ‹build› not supported yet"**. EldenNet does not know this build of the game, which
usually means the game was patched. An update of EldenNet adds the build once it has been checked. Until then, play as
usual, or start the game from Steam.

### Files for this game build incomplete

**"EldenNet inactive: its files for game build ‹build› are incomplete. Reinstall EldenNet, or look for an update."**
EldenNet's own files for reading the game, in its `gal` folder, are missing or damaged. Close the
game, start `EldenNet.exe` in the folder you unpacked and press **Launch**: it puts back what is missing. If that does
not help, look for an update.

### Cannot read this game build yet

**"EldenNet inactive: it cannot read game build ‹build› yet. Look for an update of EldenNet."** EldenNet knows the
build, but cannot yet read all it needs of it. Look for an update of EldenNet for this build.

### The game did not finish starting

**"EldenNet inactive: the game did not finish starting"**. The game did not reach the point where EldenNet begins to
read it in time. Start the game again. If it happens every time, keep the log for a bug report.

### Easy Anti-Cheat is running

**"EldenNet inactive: Easy Anti-Cheat is running. EldenNet only runs offline; start the game with the EldenNet
launcher."** EldenNet never runs beside anti-cheat. Close the game, then start it with `EldenNet.exe`, which
starts it without Easy Anti-Cheat.

### Offline solo session not confirmed

**"EldenNet inactive: it could not confirm this is an offline solo session (game build ‹build›)."** EldenNet could
not read whether you are offline and alone, so it stays off for this session. Start the game offline with the
EldenNet launcher.

### Stopped reading after an error

**"EldenNet stopped reading the game after an error. Your game is not affected."** Something EldenNet read did not pass
its checks, so it stopped reading for the rest of the session. Restart the game to try again. If it happens again, keep
the log for a bug report.

### Stopped after an internal error

**"EldenNet stopped after an internal error. Your game is not affected."** Something went wrong inside EldenNet itself,
so it stopped for the rest of the session. What was said until then is kept. Restart the game to try again. If it
happens again, keep the log for a bug report.

### Test run

**"EldenNet test run: it makes no call into the game"**. A test run for the developers, started on purpose. There is
nothing to do.

### Paused for multiplayer

**"EldenNet paused (multiplayer)"** shows while you play with others, or in another player's world. EldenNet pauses
until you are alone in your own world again for a few seconds, then carries on.

A co-op mod keeps EldenNet off for as long as it is loaded, even while you play alone: EldenNet cannot tell for certain
who else is in your world then. Start the game without the co-op mod to talk to its people.

## How EldenNet stands

The lamp at the top of the menu reads one of these words, and How it stands, on Home, says more.

- No lamp yet: EldenNet is still starting, and Home names the step, such as "EldenNet is starting: waiting for the
  game's window." Wait a moment.
- **Ready to talk**: "EldenNet is ready: characters answer when you speak to them." All is well.
- **Ready to talk, in part**: "Characters answer when you speak to them, but part of the game EldenNet reads has
  stopped: System › Status says which." Restarting the game tries the stopped part again.
  When the part is EldenNet's own, Problems, on Home, says which.
- **Conversations off**: "Conversations are off for this session after an internal error. Restart the game to try
  again." If it happens again, keep the log for a bug report.
- **Waiting for a character**: "At the title screen: EldenNet waits until a character is loaded."
- **Loading**: "Loading: EldenNet waits for the world." It passes by itself.
- **Checking**: "EldenNet checks that this session is offline and solo." or "EldenNet missed a reading of the game and
  waits for the next." It passes by itself.
- **Still waiting**: "EldenNet is still waiting for a part of the game, and goes on trying: System › Status says which."
  It shows after half a minute in the world with nobody able to answer yet. Play on: it goes on trying. If it stays,
  send your logs, as [Reporting a bug](doc:troubleshooting#Reporting a bug) says.
- **Waiting for a model**: EldenNet reads the game, but nobody does Dialogue yet. Home says "EldenNet reads the game.
  Characters speak once a provider does Dialogue: AI › Models and servers says what is missing." Open that page: its
  first card says what is missing.
- **AI paused**: "AI is paused for this session. No model is called until you turn Pause AI off."
- **Paused online**: "EldenNet pauses while you play with others online." See
  [Paused for multiplayer](doc:troubleshooting#Paused for multiplayer).
- **Off for now**: "EldenNet stays off while a co-op mod is loaded.", or while Easy Anti-Cheat runs, or because it could
  not confirm that you play offline and alone. It does not pass by itself: see
  [Paused for multiplayer](doc:troubleshooting#Paused for multiplayer).
- **Inactive**: EldenNet stopped for this session, and Home gives the banner's words: see
  [The banner in game](doc:troubleshooting#The banner in game).
- **Game closed**: you are looking at the dashboard without the game, at what EldenNet has saved.

System › Status has the rest. Its Game build row reads the build's number and "supported" once EldenNet reads the game,
"recognised, not readable yet" when EldenNet knows the build but has not read it, or "not supported yet".

## Home's problems

Besides the banner's words, Problems may list these.

- **"‹part›: EldenNet stopped reading it after faults."** One part of what EldenNet reads failed its checks. "Everything
  else goes on. Restarting the game tries it again." The parts are The session, The world, Combat, Your character,
  Progress, The game's text, The game's screens, Place, The camera, The game's tables and Statuses.
- **"Conversations are off for this session after an internal error."**, **"Characters speak only when spoken to for
  this session, after an internal error."** or **"Characters form no new memories this session, after an internal
  error."** Something went wrong twice inside that part of EldenNet, so it stays off until you restart the game. What
  you say to a character is still recorded. If it happens again, keep the log for a bug report.
- **"Your settings file has a problem, so EldenNet uses its defaults."** System › Logs names the setting. Correct it
  in `settings.toml`: EldenNet reads it again by itself. When a change made during play is at fault, it "keeps the
  settings it had". See [Your settings file](doc:troubleshooting#Your settings file).
- **"Your providers file has a problem, so EldenNet calls no model."** The words after it say what, and on which line
  of `providers.toml`. A provider's base URL must start with `https://` or `http://`, end at its path with no ? or #,
  and hold no name or password (a key goes in `secrets.toml`, named by `key_ref`). A cloud provider, and any provider
  with a key on another computer, must use `https://`. Correct the line: EldenNet reads the file again by itself. When
  a change made during play is at fault, it "keeps the providers it had".
- **"Your last changes are not saved: they work now, and are gone at the next start."**, or the same of your key.
  EldenNet could not write the file it names, in `%APPDATA%\EldenNet\config`. Close the program that holds it, a text
  editor say; or, in the file's Properties, untick **Read-only**. EldenNet tries again every few seconds, and the line
  goes once the change is saved.

System › Status adds a lamp for each of EldenNet's parts: Start, Reading the game, The core, The providers file,
Anti-cheat watch, The log, Recording (when it is on) and GraceUI. Each says in a few words what it is doing, or what
failed.

## What Models and servers says

The first card of AI › Models and servers says in one line what stands in the way, and is silent when nothing does. The
setup shows the same line.

- **"Nobody can answer you yet: paste the key of a service below."** or **"Nothing runs the models yet: paste a
  service's key, or add a server of your own."**
- **"No server yet: start one on this PC and it shows here, or add its address below."** EldenNet looks for a server on
  this PC while the page is open.
- **"Your servers are asked for their models once EldenNet has confirmed that this session is offline and solo."** It
  passes by itself.
- **"Nobody does Dialogue yet: choose its provider under Who does what."** A provider is all a job needs.
- **"‹service› waits for its key: paste it on its row."**
- **"‹server› asks for a key: paste it on its row."** The server asked for a key EldenNet did not have.
- **"‹service› refused its key: paste it again on its row."** Check that the key is whole, and still valid at that
  service.
- **"‹server› does not answer: is it switched on?"** Start it, check its address, and press Look again on its row.
- **"‹service› cannot be reached: is this PC online?"**
- **"‹service› takes too long to answer."** Press Look again on its row, or give its jobs to another one.
- **"‹service› wants a model's name: type one for ‹job› on AI › Models and servers, under Advanced."** That service
  answers only to a model's name: type it as the service writes it, under Who does what, Advanced.
- **"Nobody answers for Dialogue now: its provider rests after failures, and is tried again within a minute."**
  EldenNet rests a model for a minute after three failures in a row. If it keeps happening, look at How it stands on
  its server's row.
- **"Model calls wait while you play with others online."**
- **"Model calls wait while a co-op mod is loaded."**
- **"Model calls wait until EldenNet has confirmed that this session is offline and solo."**
- **"Your providers file has a problem, so EldenNet calls no model: System › Status says what."**
- **"Characters speak once Dialogue's provider answers. Try every job checks every provider meanwhile."** None of the
  above, but nobody has answered for Dialogue yet. Press Try every job.
- **"Dialogue is ready for when you play. Try every job checks every provider now."** Nothing is wrong: you are at the
  title screen, or the game is closed, and there is nobody to talk to yet.

With Dialogue ready, the line may name a server in trouble and the jobs it does. Those jobs wait, and characters answer
you meanwhile.

On each row, How it stands says what went wrong with that service or server:

- "Does not answer: is it switched on?" or "Cannot be reached: is this PC online?": check its address, and that the
  server runs.
- "Refused its key": paste the key again on its row. "Asks for a key": paste one there.
- "Wants a model's name": type one under Who does what, Advanced.
- "Cooling down" or "Asked EldenNet to wait: too many requests.": wait a little; the service limits how often it may be
  asked.
- "Answers, but it has no model yet" (Ollama): download a model with Ollama, then press Look again.
- "Took too long to answer.": the model may be too large or too busy. Try a smaller or faster one.
- "Refused the request: the model may not exist there.": press Look again, and choose a model it lists.
- "Answered with something EldenNet could not read." or "Declined to answer.": try again, or choose another model.

### When a server cannot be added

- **"http:// goes only to this PC, or to another PC of your home by its numbers (such as those your router shows), not
  its name. For a service on the internet, give its https:// address."** Your words would cross the network unencrypted
  otherwise.
- A server on another PC must accept calls from your home network. Many answer their own PC alone until you switch that
  on in their settings, and that PC's firewall may ask you too.

## Messages about memory

Home's Problems keep these for as long as they hold, with what to do.

- **"Memory is off until you load your character again: …"**, or **"for this session"**. EldenNet keeps nothing new
  until then; conversations still work. The words after the colon say why: the file is in use by another program (a
  backup or syncing program, say), the disk is full, the file is damaged (its newest backup is used next time), it was
  made by a newer EldenNet, it could not be read or written, or no Elden Ring save folder was found.
- **"EldenNet's memory file was damaged, so its newest backup was restored."** What came after that backup is lost.
- **"EldenNet's memory file was damaged and had no backup, so a new one was started."** What characters remembered of
  you is lost. In both cases the damaged file stays beside the new one, in `%APPDATA%\EldenNet\saves`, with
  `.corrupt-` and the date in its name.
- **"Memory starts when you next load your character."** You turned **They remember you** on while playing. Load your
  character again to start it now.
- **"Less than 200 MB of disk is free: EldenNet may stop saving memories."** Free some space.
- **"Memory is behind; recent events are not being saved."** The PC is very busy; it passes on its own.
- **"(Not yet: EldenNet is waiting for your answer about this save.)"** You loaded an older save: answer the panel in
  the middle of the screen first.

## Messages in a conversation

- **"They have nothing to say to you."** This is not a character who can talk with you yet. If you have met them,
  you can write who they are, on **Characters › Named NPCs**.
- **"No one is near enough to hear you."** Your line stays in the box. Go closer, or look at somebody who can talk with
  you, up to 25 metres away, and press Enter again.
- **"Not sent: your line waits in the chat box."** The talk ended before your line could go. Open the box again within a
  minute, and your words are there.
- **"(‹name› will not speak with you)"**, **"(‹name› is asleep.)"** or **"(‹name› does not stir.)"** The character
  cannot talk to you just now.
- **"Not now: danger is near."** or **"The moment has passed."** Wait until it is safe.
- **"Chat cannot take the keyboard: GraceUI's menu has the controls."** Close the menu first.
- **"Chat cannot take the keyboard: another mod (‹id›) has the controls."** or "...: another mod has the controls."
  Close that mod's window or panel first.
- **"Chat cannot take the keyboard: danger is near."**, "Chat cannot take the keyboard while the game loads.", "Chat
  cannot take the keyboard while a game menu is open." or "Chat cannot take the keyboard just now." Try again in a
  moment.
- **"No answer: provider timed out"**, **"No answer: the provider failed"** or **"Provider rate limit, try again
  shortly"**. Your provider did not answer in time, failed, or asked EldenNet to wait. Try again; its row on AI ›
  Models and servers says more.
- **"No answer: request refused, see AI › Models and servers"**. Your provider refused the request, most often because
  it does not know the model it was asked for. The first card of that page says what to do. On a server of your own,
  EldenNet by itself takes a model the server lists: speak again.
- **"API key rejected: paste it again on AI › Models and servers"**. Your provider refused the key. Open the menu with
  F5, then AI › Models and servers, and paste the key again on its row.
- **"No answer: no model is ready"**. Nobody answers for Dialogue: see
  [What Models and servers says](doc:troubleshooting#What Models and servers says).
- **"No answer: the conversation's prompt could not be made"**. EldenNet could not build the request from its content.
  Look at Content packs for a refused file, and keep the log for a bug report.
- **"Conversation paused: part of the game EldenNet reads stopped working."** See System › Status.
- **"The talk ends here: EldenNet can't read the game just now. Anything you typed is kept for a minute."** Wait until
  the lamp at the top of the menu reads Ready to talk again, then speak to them once more: your words are back in the
  box, not yet sent. If it happens often, keep the log for a bug report.
- **"Conversation closed after a fault in EldenNet."** Keep the log for a bug report.

When there is no reply to show, "…" stands in its place.

## When a character does not answer

- The character must be one of those on Characters › Named NPCs.
- They must hear you: they do up to 16 metres away, and up to 25 while they are in view (**Greeting distance**).
  Within 8 metres a hint shows with their name.
- Nothing dangerous may be near, and no game menu may be open.
- The lamp at the top of the menu must read Ready to talk, or Ready to talk, in part.
- **Talk with named characters** must be on, on Behaviour › Conversation.
- Content packs must show your files as loaded: a refused file of yours can stop all of EldenNet's content loading.

## When the game's list is left to you

EldenNet chooses a line for you only when nothing about it is in doubt. Where anything is, a message names the line, and
you choose it in the game's own window. The usual reasons:

- **Answer the game's lists and questions in your own words** must be on, on Settings › Interface. It is off at first,
  and only a test build has it for now.
- You must have allowed it, under **The game's lists** on GraceUI › Installed mods. That table names the keys.
- The game must have its own first keys: **E** to talk and to choose, and the up and down arrows. If you have changed
  them in the game, choose by hand.
- The game's own page of goods opens only from where the game offers you a talk with them. Step closer if EldenNet says
  so.
- While you turn the camera nothing is pressed. It goes on when you let go, unless you turn for longer than 15 seconds.
- If the game once chose another line than the one meant, EldenNet chooses nothing more until you start the game again.
  Please report that one: see [Reporting a bug](doc:troubleshooting#Reporting a bug).

## When words do not stand over somebody's head

- **Floating Text** must be on, on Settings › Interface.
- Out of your view, or more than 25 metres away, a character's words stand at the foot of the screen instead, and come
  back over their head by themselves.
- Too high, too low or too small? Floating Text height and Floating Text size are on the same page, and so is Floating
  Text in bold.
- The game's own subtitles stay where the game puts them.

## When nobody is heard aloud

Voice › Text-to-speech says at its top how the voices stand, and **Try it** says what is in the way.
[Voices](doc:voices#When nobody is heard) lists the usual reasons, and what to do about a name said wrong.

## When somebody stays quiet

**Tools › Event monitor** lists the moments somebody might have said something of their own accord, the newest first,
and what became of each: played, not shown, held back or still waiting. **Why** names the rule that held a line back.
The usual ones are pacing (another line had just been said, or the same one too lately), an open conversation, a fight
for a greeting, and a menu or a scene. A line waits its turn on purpose, so a rule in that column is not a fault.

Three of Behaviour's pages change it. **Behaviour › Speaking up** says who may speak without being spoken to,
**Behaviour › Reactions** which moments they speak up for and how long each waits, and **Behaviour › Pacing** how much
is said in all, with Quiet, Default and Lively at its top.

It tells only of people on your screen and of those you have met, so an empty table can also mean that nobody was near.

## When nothing shows in game

- If the launcher reported **E12**, GraceUI is missing or damaged: see
  [Updating GraceUI](doc:installing#Updating GraceUI).
- GraceUI may be older than EldenNet needs. GraceUI then shows a notice naming EldenNet and both versions: update
  GraceUI from EldenNet's download.
- EldenNet may be turned off. Close the game, open EldenNet's dashboard, and turn **EldenNet on** back on, on
  Settings › General.
- Your settings file may hold `overlay = { connect = false }`, which starts EldenNet with nothing shown.
- With Easy Anti-Cheat running, only the banner shows.
- The log says what happened: look in `eldennet.log` for the line that starts `ELDENNET connect`.

## When the menu does not open, or looks wrong

- **"GraceUI's menu cannot open: its fonts are missing."** A part of GraceUI's folder is gone. Close the game, run
  `EldenNet.exe` from the folder you keep EldenNet in and press **Launch**: it puts back what is missing.
- On an HDR screen the menu, the box and the subtitles may look faded or washed out, or glare. Open GraceUI's own page
  **Menu**, and under Screen set **HDR** to Off if they look faded, and to On if they glare. Automatic follows the game.
  **HDR paper white** beside it is how bright white is drawn: lower it if the menu is too bright in a dark room.
- Too large or too small? **Menu size** is on the same page.

## Your settings file

`%APPDATA%\EldenNet\config\settings.toml` holds your settings. EldenNet writes the changes you make on its pages there,
and keeps every other line. The file is read strictly: a key it does not know, a value of the wrong kind or one out of
its range refuses the whole file, and EldenNet uses its defaults until you correct it. System › Logs names the key,
never its value.

You may edit the file, `providers.toml` and `secrets.toml` beside it, and the files in your `overrides` folder while you
play: EldenNet reads what you save within a few seconds. A setting that needs a restart on its page needs one here too.
A mistake in the middle of play changes nothing: EldenNet keeps what it had, and System › Status says so.

One key has no page, and may be set by hand. It counts from the game's next start:

```
schema = 2
overlay = { connect = true }
```

- `overlay.connect`: false starts EldenNet with nothing shown.

## The launcher's messages

The launcher shows each problem in a dialog with its code.

### E01: the game was not found

"ELDEN RING was not found. Pick eldenring.exe, or start the launcher with `--game "<folder>"`." Press **Open
eldenring.exe…** and choose the game's executable; the launcher remembers it.

### E02: Steam is not running

"Steam is not running. Start Steam, then run the EldenNet launcher again."

### E03: the game is already running

"ELDEN RING is already running. Close it, then start it again from this launcher."

### E04: Easy Anti-Cheat is running

"Easy Anti-Cheat is running (start_protected_game.exe). Close the game, then start it from this launcher."

This one, or E03, may also come some seconds after the launcher started the game: Steam then started it once more in its
own way. Close the game and start it from the launcher again, which from then on uses the small file beside the game.

### E05: this game build is not supported yet

"This game build (‹build›) is not supported by this EldenNet version yet. Launch anyway? EldenNet will stay inactive
until an update arrives." **Launch anyway (EldenNet stays inactive)** starts the game with EldenNet inactive.

### E06: the appid file could not be written

"The launcher could not write steam_appid.txt into the game folder (‹reason›). Move the game to a folder you can write
to." The game's folder must be one your Windows user may write to. The launcher needs this file only where the game does
not start without it.

### E07: your save could not be backed up

"Your save could not be backed up (‹reason›). Continue without a backup?" **Continue without a backup** starts the
game anyway. Check that `%APPDATA%` has room, and that no other program holds the save open.

### E08: eldennet.dll was not found

"eldennet.dll was not found in the EldenNet folder beside EldenNet.exe (or at the --dll path). Start EldenNet.exe
in the folder you unpacked and press Launch: it puts back what is missing." Antivirus software may have taken it away:
look there too. If the unpacked folder has lost files as well, unpack the download again.

### E09: the game could not be started

"The game could not be started: ‹reason› (code ‹code›)." Start the game once from Steam to check that it runs, then try
the launcher again.

### E10: EldenNet could not be loaded

"EldenNet could not be loaded into the game: the ‹step› step failed (code ‹code›). The game was closed again.
Antivirus software sometimes blocks this step: allow the launcher in that software, then try again. Start the game
without EldenNet instead?" **Start without EldenNet** starts the game with nothing loaded.

### E11: Proton

"EldenNet does not run under Proton yet." It runs on Windows only in this version.

### E12: GraceUI is missing or damaged

"GraceUI, which shows EldenNet in the game, is missing or damaged: ‹what›. The game starts, and EldenNet runs with
nothing shown in the game. Start EldenNet.exe in the folder you unpacked and press Launch: it puts back what is
missing." Where a file too many is all that is wrong, it asks you to delete that file. See
[Updating GraceUI](doc:installing#Updating GraceUI).

### E14: EldenNet's own files are incomplete

"EldenNet's own files are incomplete: ‹what›. Start EldenNet.exe in the folder you unpacked and press Launch: it puts
back what is missing. Launch anyway? EldenNet will stay inactive." None of your settings and memories lie among those
files: putting them back loses nothing.

### E15: not in the game's folder

You ran `EldenNet.exe` with options, and it is not beside `eldenring.exe`. Run it without any: its window lets you
choose the copy, and puts EldenNet there. Or name the game with `--game`. See [Installing](doc:installing#Installing).

### E16: this copy of the game starts only as administrator

"Windows starts this copy of the game only as administrator, so EldenNet has to be started that way too. Windows will
ask you to allow it."

You should seldom see this. Neither the game nor EldenNet needs those rights. Where "Run this program as an
administrator" is ticked for `eldenring.exe`, EldenNet starts the game without them. If Windows refuses that, EldenNet
offers to take the tick off: **Turn it off and start**. Where something else asks for those rights, **Start as
administrator** starts EldenNet once more with them.

### E17: your mod loader did not bring the game you chose

EldenNet started the file you chose for this copy, and joined no game. The message says why: another copy came up, no
game came up within three quarters of a minute, the game came with its anti-cheat, or it runs as administrator. Start
the file once without EldenNet to see whether it works. A game that did come up plays on, without EldenNet.

## Command-line tools

### EldenNet.exe

The launcher. Without an option, it shows its window. Run it with one from a command prompt in the game's folder, or
add it to a shortcut's target. `--help` lists every option.

```
EldenNet [options] [-- game arguments]
  --game PATH          the game's executable or its folder, instead of the one it lies beside
  --dll PATH           load this DLL instead of EldenNet's own
  --no-backup          skip the save backup
  --vanilla-offline    start offline without EAC and load nothing
  --backup-only        back up the saves and exit
  --cleanup            remove a steam_appid.txt this launcher created, if the game is not running
  --print-diagnostics  print what discovery and the pre-flight checks find, and exit
  --watch PID          watch a running game as its crash watcher (EldenNet starts this under other loaders)
```

`--backup-only`, `--cleanup`, `--print-diagnostics` and `--watch` each go alone. Anything after `--` is passed to the
game. `--help` also lists the options for development and tests apart: they change nothing unless given. The launcher
ends with 0 when the game started and ended, 2 for a mistake in the options, 3 when there was nothing it could do, and
11 to 27 for the errors E01 to E17.

### eldennet-engine

EldenNet's command-line tool for testers and content authors: it runs EldenNet's engine outside the game.
`eldennet-engine <command> --help` lists a command's options. Three help with problems:

- `eldennet-engine probe` looks for model servers on this PC, on the ports such servers usually use, and says how many
  models each lists.
- `eldennet-engine models --config <folder>` lists the models each provider of your providers file serves, or why it
  did not answer. Give it `%APPDATA%\EldenNet\config` as the folder.
- `eldennet-engine lint --recording <file>` checks that a recording holds nothing but what a recording may hold.

## Save backups

The launcher keeps the newest 10 copies of your saves in `%APPDATA%\EldenNet\save-backups`, a folder for each of your
save folders, with one folder for each backup named by its date and time. It never edits your save, and makes no new
copy when nothing changed since the last. To restore one:

1. Close the game.
2. Copy the files in your save folder, `%APPDATA%\EldenRing\<number>`, somewhere safe.
3. Copy `ER0000.sl2`, and `ER0000.sl2.bak` if the backup has it, from the backup's folder into your save folder,
   replacing the files there.

> **Note.** Restoring replaces your current save. Keep the copy from step 2 until you are sure.

## Crash records

When the game ends badly, the launcher keeps a record in `%APPDATA%\EldenNet\crashes` and explains it the next time it
starts. A record holds numbers and fixed words only, and the names of the program files the game had loaded:
[Crash records](doc:privacy#Crash records) says what is in it. Keep it, with the logs, for a bug report.

## See also

[Installing, starting and updating](doc:installing) · [Keys and pad](doc:keys) ·
[What is sent to your provider](doc:provider)
