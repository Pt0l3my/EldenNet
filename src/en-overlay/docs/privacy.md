# Privacy

EldenNet keeps what it needs on this PC, writes nothing personal into its logs and reports, and sends nothing anywhere
but the requests that [What is sent to your provider](doc:provider) describes, to a model and to your speech server, and
one to GitHub that looks for a new version, once a day at most unless you ask it to. You can turn that one off. One more
goes to huggingface.co, and only if you pick a bigger model to find memories with.

## What EldenNet keeps on this PC

Everything is in `%APPDATA%\EldenNet`, in these folders:

| Folder | What it holds |
|---|---|
| config | Your settings, your providers and your keys, and the launcher's own two files |
| overrides | Your own content, and your notes on characters and on yourself, if you write any |
| logs | EldenNet's and the launcher's logs: the newest of each, and one older |
| crashes | A record of each time the game ended badly: the newest 20 |
| save-backups | Copies of your saves: the newest 10 |
| recordings | Recordings of each session's numbers, only if you turn Record sessions on |
| voices | The recordings you gave characters, those taken from your game, and how you want names said |
| reports | The bug reports you saved from the menu in game, until you delete them |
| saves | Each character's memories: what the people you met saw, heard and remember, and your conversations |
| search | The bigger model that finds memories, only if you picked it: 137 MB, and nothing of yours |

Beside the folders, `pools.sqlite` holds the lines written for each kind of character: nothing you typed, and nothing
of your journey.

In `config`, `settings.toml` holds your settings, `providers.toml` your providers and each job's choices, and
`secrets.toml` your keys, which only your Windows user may read. The launcher's two files hold where the game is,
which of its notices you have read, how it tells the game its Steam number, whether it left a `steam_appid.txt`
beside the game, whether it looks for a new version by itself, the day it last looked and the version it found.

GraceUI keeps its own settings, such as the menu's size and your key bindings, in a `user` folder inside its folder in
the game's folder. Where the game does not start without it, the launcher leaves a small file, `steam_appid.txt`, beside
the game until its window shows.

## Looking for a new version

Once a day at most, as its window opens, the launcher asks GitHub, encrypted, for the list of EldenNet's published
versions. It asks also when you press **Look for a new version** on its Updates page. The request names EldenNet and
nothing else: not your version, nothing of this PC, and no account. Like any service on the internet, GitHub sees the
network address your connection comes from. Nothing is downloaded: what the launcher finds, it tells you.

To turn it off, open **Updates** in the launcher's window and take away the tick at **Look for a new version by itself,
once a day**. GitHub is then asked only when you press the button.

**Open its page** opens GitHub in your own browser, as if you had typed the address. The zip file you then give the
launcher is read on this PC alone.

## The bigger model that finds memories

To find the memories that fit what you say, EldenNet uses a small model of its own, inside its folder and on this PC
alone. With **How memories are found**, on Behaviour › Awareness, you can pick a bigger one. EldenNet then fetches its
file, 137 MB, from huggingface.co, where its author publishes it, encrypted. The request names EldenNet and the file and
nothing else: nothing of this PC, of your memories or of your journey, and no account. Like any service on the internet,
huggingface.co sees the network address your connection comes from. EldenNet checks that what came is that very file,
and throws anything else away.

It is asked for only when you pick it or press **Fetch**, never by itself. Once it is here it works on this PC alone, as
the small one does. Pick **EldenNet's own** again and press **Remove**, and it is gone from the disk.

## The logs

EldenNet's log holds only EldenNet's own words and numbers: never a path, your Windows user name, your character's
name, a key, what you typed or what a character said. Anything else that would reach the log is written as
`redacted`. A conversation is logged by its kinds of step and its counts alone. System › Logs shows the log of this
session, scrubbed again of anything shaped like a Steam account's number, and **Log detail** on Settings › Developer
chooses how much it writes. The launcher's log follows the same rules.

## Bug reports

A report on Tools › Bug report holds what its preview shows and nothing else: the words you type there, versions,
EldenNet's state, and, unless you switch them off, your settings, counts of the content you use and the newest lines of
the log. It never holds a key, what you or a character said, or your notes. In the words you type, your Windows user
name, this PC's name, your character's name, a key, a file path, an address and a Steam account's number are replaced,
which the preview shows. Before a report can be copied or saved, EldenNet looks over the whole text once more, and
refuses if it finds one of these. EldenNet sends a report nowhere: you copy it, or save it, and choose who gets it.

The words are kept in memory until the game closes. Read them once more before you share them: EldenNet cannot know
the name of a friend, or a street.

## Crash records

When the game ends badly, the launcher keeps a record: the kind of end, its codes, the places in the programs that led
to it (a program's name and a number), EldenNet's last status, the names of the program files loaded into the game, how
long the session lasted and the marks a tester made. A record holds no memory dump, no path, no user or account name and
no text of yours or the game's. It never leaves this PC, and the launcher explains the newest one at its next start.

## Recordings

**Record sessions** on Settings › Developer is off unless you turn it on. A recording holds numbers only, by its
design: no name, no text, no path. It never captures the menu. Recordings are for the developers' replay tools, and
they stay on this PC unless you choose to share one.

## What you type, and what characters say

Lines are shown on screen: in the chat box and as the character speaks, and afterwards on History › Conversations,
which reads them from your character's file in saves. No title, notice history or search holds them, and of the logs
only the two told of below. They go to your provider as
[What a conversation sends](doc:provider#What a conversation sends) says, a character's own also to your speech server
if you gave one, and nowhere else.

With Developer views on, Tools › Workshop, in the browser, also shows the newest request as it was sent and its reply
as the model wrote it, with your keys and your character's name left out. It keeps them in memory alone, until the
next request or until the game closes, and writes them nowhere.

Tools › Devkit, Game texts, Game map, Game pictures and Game models, in the browser while the game is closed and with
Developer views on, read your own game's files on this PC, once you have agreed to it there. What they read is shown to
you alone and sent to nobody. It is in this PC's memory while you look at it, and EldenNet and GraceUI write it to no
file.

AI › Payloads, in game and in the browser, shows each model call EldenNet keeps: the request exactly as it was sent,
your own words in it, and the model's whole answer as it came back, its reasoning and what EldenNet removed before a
line was shown included. It keeps the last 20 calls, or 200 with Developer views on, until the game closes. A key never
shows there: a mark stands in for its value, and for anything shaped like a file path, a local address or a SteamID.

EldenNet also writes every request and every answer to two files on this PC, so that you can look up afterwards why a
character said what it said: `requests.log` and `replies.log`, in `%APPDATA%\EldenNet\logs`. They hold what AI ›
Payloads shows, with the same marks in place of keys, paths, addresses and SteamIDs. The entries of a character's own
menu in the game are left out, and so are a question of the game's and its answers: EldenNet keeps the game's words in
memory alone, and so it does with the names, the words and the pictures of a trader's goods and of your own, which go
to no provider either. Your own words are in the two files, and what the characters answered. EldenNet sends them to
nobody and puts them in no bug report, so read one before you give it to anyone. Each time you play they begin anew,
and the last time's are kept beside them, as `requests.1.log` and `replies.1.log`. What the dashboard asks a model with
the game closed goes into files of its own there, whose names begin with `dashboard-`. **Pack all logs**, on System ›
Logs and under Logs in EldenNet's own window, puts them into one file with the other logs, on this PC and only when you
press it. A forget on History › Memories clears the page and deletes these files, and a packed one in the same folder.
A packed one your browser saved is yours to delete, and so is a copy you put elsewhere. The same goes for the file in
your Downloads folder that a test build makes of its tester's logs, notes and pictures, when they press F7 after its
list's last step.

## Voices

The recordings you put into the voices folder are yours: EldenNet reads them, and sends one to your own speech server
with what a character says, once you gave its address. It is sent under the character's name, and yours as
`Tarnished.wav`, never under your file's own name. No log, report or packed file holds a recording, a file's name, a
spoken sentence or your speech server's address; the log has counts and times alone. To clear a voice, delete its file.
Your server may have a copy of its own, under the character's name.
With a voice of your own, your lines are spoken too, and so is an entry you choose from a character's menu, where it is
something to say: its words go to your speech server as your line. One that opens a trader's goods, or another page of
the game's, is not spoken and doesn't go there.

**Voices from your game** reads the recordings of your own game on this PC, once you gave a speech server or open
Voice › Voice samples. It keeps the one in use for each character, with a list of who has recordings, in `voices\game`.
They go to your speech server and nowhere else. Turn it off, and the recordings are deleted.

**Custom voices** you add on Voice › Custom voice samples are read by a program beside the game. What is kept of them,
up to a minute of sound each, lies in `voices\custom` under the file's own name, which the pages show you. It is used as
the recordings above are, and goes nowhere else: your speech server isn't told that name, and no log or report holds it.
**Remove** on that page deletes it. A file you put into the folder by hand lies in the folder **taken** once it is used,
and stays until you delete it yourself, also after Remove. Add a voice only if it is yours, or if whoever speaks there
agreed.

Once you choose a voice for yourself, each line you send in the chat box goes to your speech server too, to be said
aloud. Without one, only what characters say goes there. The words you type under **Say it** go to that server as well,
and are kept nowhere.

## Your characters' memories

Each character's file in saves holds what the people you met remember of you, on this PC alone. History › Memories
lists it one memory at a time: press one to read it, **Edit** to give it other words, **Delete** to take it away. If
several rows tell of the same thing, delete each: from one that stays they may write it down again. The two Forget
buttons make one person, or everyone, forget the whole journey. A backup is taken before a Forget, and before the
first memory you change or delete each time you play: that backup keeps what is gone until three newer backups replace
it. After such a change they no longer have your last talk word for word, since it may tell the same thing. Your own
record of a talk, on History › Conversations, stays when a single memory goes, and so do AI › Payloads and its two
files. With **They remember you** off, under Behaviour › Awareness, nothing more is written to the file or read from
it, and it stays on this PC.

## Pictures of your journey

At certain moments, such as a great foe's fall or the end of a talk, EldenNet has a picture of the game taken for
**Characters › Journey**, without the menu or the chat box in it. Of a companion who later talks with you from nowhere
in sight, it has one taken when you meet, to show beside the chat box. GraceUI keeps the pictures on this PC, in
`pictures` inside its `user` folder. They go to no provider and into no log, report or recording. Making everyone forget
a journey also deletes its pictures. **Pictures per journey**, on Settings › Interface, says how many are kept, and
GraceUI › Installed mods turns them off.

## Your character's name

EldenNet reads your character's name from the game to tell one journey from another, keeps it in memory while the game
runs, and writes it nowhere: no log, no request to your provider, no page in this version. A recording keeps only its
length. If you type your name to a character yourself, they may remember it, as they may anything you tell them.

## Your keys

Keys are write-only. Once pasted, a key is never shown again, and no log, page, report or recording holds one.
[Your keys](doc:provider#Your keys) says where they are kept and where they go.

## The menu in your browser

- The browser view is served to this PC alone: by GraceUI while the game runs, and by `eldennet-dashboard.exe` while you
  use it with the game closed. The pages load nothing from outside this PC.
- Other devices of your home network can reach it only while the game runs and only if you switch that on, on GraceUI ›
  Browser view, and each one only after you pair it with a code shown in game. A paired device cannot add or remove a
  provider, set a key, change the developer settings, or save, reset or restore your notes on a character.
- The clipboard is used only when you click a copy button.
- GraceUI › Browser view also turns the browser view off.

## Model names a provider lists

The names of the models a provider lists stand on its row and in the pickers of AI › Models and servers, and go to no
log or report. A name that looks like a path on a PC is left out, since a server on a PC may give names that hold a
user name.

## See also

[What is sent to your provider](doc:provider) · [Spoilers: how EldenNet keeps them](doc:spoilers) ·
[Troubleshooting](doc:troubleshooting)
