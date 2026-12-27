# Proposal 0020: a window that finds the game, lets the player pick a copy, and starts it

*2026-12-26 · Decided by the owner (O271); this is the plan for it. It narrows 0019 §3's rule that `EldenNet.exe`
starts the game it lies beside and no other.*

## 1. What the owner asked for

"which makes me think, perhaps eldenNet requires a proper launcher that detect Elden Ring installs and allows the user
to set which elden ring he wants to run and then press launch. make it look neat."

What stands behind it: many players have two copies, a clean one and one that a mod loader starts with other mods.
Today `EldenNet.exe` starts the copy it lies beside, alone. Whoever wants both edits the loader's configuration by
hand, and then has neither the steps panel of a test package nor the launcher's checks (WHY§1951).

## 2. What the player sees

One window, in GraceUI's Grace theme: the name and version; the list of copies; Launch.

- **A copy** shows its folder, the game's version and whether EldenNet knows it, and what EldenNet it holds: "Ready",
  "EldenNet isn't in this copy yet", "EldenNet here is older", "EldenNet doesn't know this version of the game yet".
- **Under the chosen copy, "Start it with":** EldenNet alone; or the player's own mod loader and EldenNet, named by
  the file that starts it; or another file, picked by hand. What was chosen is remembered for each copy.
- **At the foot:** whether Steam is running; that the saves are copied before every start; a tick, "Next time, start
  this copy at once"; and **Launch**. While it starts, the same place says step by step what is happening, with
  Cancel.
- **At the top:** Dashboard, Saves, Logs, Help: four things a player looks for in folders today.

The window goes when the game shows its own, and `EldenNet.exe` stays as the crash watcher (O71). It comes back after
a crash, to say what is known of it. With "start this copy at once" ticked, there is no window; holding Shift during
the start, or a start that can't go on, brings it back.

## 3. How the copies are found

In this order, each folder once, in the background with the window already open:

1. the copy `EldenNet.exe` lies in, and those the player added before;
2. every library of Steam's (today the first that has the game ends the search), and in each library's `common` folder
   every folder with `Game\eldenring.exe`, for a copy made beside the first;
3. **Search this PC**, only when pressed: the fixed drives, four folders deep, without Windows' own folders;
4. **Add a folder**, by hand.

A folder is a copy when `eldenring.exe` lies in it. The list keeps nothing but the folders and what was chosen for
each, in `launcher.toml`, on this PC. No path goes into a log: the log says how many were found, and how.

## 4. A copy that a mod loader starts

- **What counts as one.** In the copy's `Game` folder, the one above it and their folders one level down: a start file
  (`.bat`, `.cmd`) that names ModEngine2's launcher for this game; else ModEngine2's launcher itself with a
  configuration beside it. Anything else is the player's to pick: any `.exe`, `.bat` or `.cmd` that ends in the game
  being started.
- **EldenNet starts that file as the player would**, in its own folder, and changes nothing in it or beside it: no
  line in somebody's configuration.
- **Then it joins the game.** The game that comes up is watched for from the first moment (a Windows job object tells
  of each process the start file begins). Once Windows has made it ready, EldenNet's DLL is loaded into it, the same
  way as in a start of its own, and everything goes on as there: checks, crash watcher, steps panel, pictures.
- **Too early would harm the loader**: it changes the new process before its first instruction, and a thread of ours
  would start the process off before it is done. So EldenNet waits until the game's own first thread has run. It must
  still be early enough for GraceUI to see the game's swap chain made (its G52).
- **When the loader already loads EldenNet** (the way of WHY§1951), nothing is loaded twice: the launcher finds it
  there.
- **When another copy comes up** than the chosen one, as a loader that looks for the game itself may do, EldenNet
  stays out, and the window says which copy it was.
- Never the anti-cheat's own starter, and never a file the window hasn't shown by name.
- **No administrator rights** (the owner, 2026-12-26; O271's note). Where Windows would start this copy only as
  administrator, EldenNet starts it with the player's ordinary rights. If Windows refuses, it says why and offers to
  take the player's own tick off the game's file; asking for the rights comes last, and only at the player's word. All of EldenNet's own gates stand: beside a co-op mod it stays off (O230).

## 5. EldenNet put into a copy

EldenNet still lives in `Game\EldenNet` and `Game\GraceUI` of the copy it plays in (O269). When the chosen copy has
none or an older one, Launch puts it there first, from the copy `EldenNet.exe` was started from: into a new folder
beside, each file checked against `SHA256SUMS`, then the names exchanged; a start cut short is finished or taken back
at the next. A newer one is never replaced. That is how the launcher has put GraceUI in place since v0.1, so that part
stays and serves both; 0019's step 5, taking it out, is dropped.

With this, `EldenNet.exe` may be started from wherever it was unpacked: E15, "this isn't the game's folder", goes, and
the window is the installer. Unpacking into `Game` stays as good as before.

Later (2026-12-26, GraceUI's D486), **an older GraceUI where a newer one was**. The launcher never does that, but a mod's
zip unpacked by hand over the `Game` folder may. So `launcher.toml` keeps, for each copy, the newest GraceUI that lay
there when the launcher looked: as its window opens, and at each start.

- Where the one that will stand there after Launch is older, the copy's card says so, with both versions: another mod
  may need the newer one, and unpacking that mod again brings it back. A start without the window says it once.
- Nothing more is done about it. EldenNet's own goes in where it is the newer of the two, as before, and never over a
  newer one.
- Launch is the player's word that it may stay so: from then on the one that lies there counts, and nothing is said
  again. In the game GraceUI itself names a mod that finds it too old.
- It is kept for each copy by itself. What a mod brought into one copy is nothing to the others, and no copy's GraceUI
  is taken from another copy or changed for its sake.
- An update from the Updates page follows the same rule where `EldenNet.exe` lies in the game's own folder: GraceUI is
  the game's there, and a newer one stays (0021 §8 has the launcher's own folder, where the one that came goes in).

**The same version, but another build.** Two are of one build when their `graceui.toml` name the same files with the same
sizes and SHA-256. One that is whole by its own list and of the same version stays, whoever built it: a mod's or a
player's own build may be there for a reason, and two launchers that each put back their own would never come to rest.
The card says "GraceUI 0.2.184, another build", and the log says so too. To have the one that came with EldenNet, delete
`graceui.dll` in that `GraceUI` folder and press Launch: a damaged one is replaced, and its settings stay.

## 6. How it is made

- Windows' own Direct2D and DirectWrite: sharp at every scale, no new dependency, nothing to install. No web view: it
  may be missing. The colours are the tokens of GraceUI's theme and the fonts are read from the package's
  `GraceUI\fonts`; if they are missing, Windows' own are used.
- Everything works by the keyboard: Tab and the arrows, Space, Enter, Escape; the focus is always visible.
- What is found, chosen, checked and said is portable code with tests of its own; the window only draws it.

## 7. Order of work

| Step | What | Checked by |
|---|---|---|
| 1 | Finding copies, reading what each holds, the start files; `launcher.toml` schema 3 | tests with invented folders, on Linux and under Wine |
| 2 | Joining a game that another program starts | the stand-in game with a stand-in loader: a start file, a changed process, a loader that loads EldenNet itself, another copy |
| 3 | EldenNet put into a copy | tests for each way it can be cut short; a packed case from a folder outside the game |
| 4 | The window | pictures under Wine at three scales; the keyboard; a case that presses Launch |
| 5 | The guides, README, sheet; the old answers for a wrong folder | the docs' checks |

The packages that only read, and every start with an option on the command line, never show the window.

## 8. A program of its own, and the mods in each copy (the owner's word, 2026-12-26)

O271's later note: EldenNet has its place outside the game, and its window installs it into the copies the player picks.
What §5 says of putting it there stays; this is what comes to it.

- **A button on each copy's card**: "Install EldenNet" where there is none, "Update" over an older one, "Repair" over a
  damaged one, "Remove" where it is in order. Install takes the GraceUI of the download along. Remove asks once more on
  the button itself, takes out the files EldenNet's own list names and `EldenNet.exe`, and leaves the player's plugins,
  anybody else's files and GraceUI, which other mods may use. Nothing is done while the game runs. The copy that
  `EldenNet.exe` was itself started from has no "Remove": a program can't take itself away.
- **The mods found in it**, by name, under its folder. They are told by the names of files alone; nothing of theirs is
  opened, run or changed:

| Mod | Told by | Loads by itself |
|---|---|---|
| ERSS | `ERSS.dll`, or `ERSS-FG.dll` of its older form, in `Game` or `Game\mods` | yes |
| ReShade | `reshade64.dll`; or `ReShade.ini` or `reshade-shaders` beside a `dxgi.dll` or `d3d12.dll` | yes |
| ModEngine2 | `modengine2_launcher.exe`, or a start file that runs it (§4) | no |
| ModEngine3 | a `.me3` profile in the copy, beside it or a folder further down (not Windows' record of a program for such files: it named a copy without one, 2026-12-26) | no |
| Elden Mod Loader | `dinput8.dll` with `mod_loader_config.ini`, or with a library in `Game\mods` | yes |
| Seamless Co-op | `ersc_launcher.exe`, or `SeamlessCoop\ersc.dll` | no |
| any other | a library of one of eight Windows names in `Game` that none of the above explains, shown by its file's name | yes |

- **"Start it with" says what is true.** A mod that the game takes in by itself comes along whoever starts it, so
  "EldenNet alone, none of your other mods" is only said where there is none. Otherwise it reads "The game and
  EldenNet", with the names of what comes along. Beside Seamless Co-op it says that EldenNet stays off (O230).
- **The log** has a line for each copy: its place in the list, what of EldenNet's it holds, and our own words for its
  mods; never a path.

FACT for ERSS and ReShade's `reshade64.dll` and for the names beside them, from the owner's own copy (WHY§1951 on);
LIKELY for the others' file names, from their pages and guides, until each is seen in a real copy with the Beta (O272).

Later (2026-12-26, O271's note): **Launch is grey for a copy EldenNet isn't in**, and **Install EldenNet** is the gold
button there; over an older or damaged one it reads **Update and launch** or **Repair and launch**. §5's "Launch puts it
there first" holds for those two alone. A copy ticked to start at once, from which EldenNet was taken out since, brings
the window. The card names the GraceUI that lies in the copy, "older" or "newer" where it isn't this download's. The
download holds one folder, `EldenNet`, and that folder is what EldenNet is started from.

## 9. The logs, packed with the game closed (2026-12-26)

The menu's **Pack all logs** (O258) needs the game, or the dashboard in the browser. Whoever has closed the game was left
with a folder to pack by hand, as the owner was after a test. So **Logs** in the window's head opens a page, as Updates
does, and no longer the folder alone:

- **On this PC**: how many files there are and how large they are together, and **Open the logs folder**.
- **To send them**: what the button does, that EldenNet sends the file to nobody, and that everything said is in it.
- **Pack all logs**, the gold button: one `.7z` in the logs folder, which opens with the file chosen. The one packed
  before goes, as with the menu's. While it packs, the window shows how far it is, and Cancel leaves nothing behind.
- **What goes in is the menu's list, from the same code** (`src/en-logs`, ARCH §2.2): the logs of EldenNet and the
  launcher, the crash records, a test's answers, notes and pictures, and GraceUI's own logs, taken from the copy of the
  game started last, or the chosen one where none was. The files of the keys, settings, memories and saves are none of
  them. The page speaks of keys and saves alone: a prompt in `requests.log` may quote what a character remembers.
- **A forget meanwhile**, in the menu in the browser: the archive holds what was said, so it comes to nothing. The two
  are different programs, so the launcher looks at the end whether each log that it packed is still there: the file
  itself, not its name alone, for the next call to a model makes a new log by the same name (WHY§2061).
- **The launcher's log** has counts, sizes and times, and neither a name nor a path.

*Since 2026-12-27 (O281): F7 past a test list's last step.* The owner's wish: one key at the end of a test, and one file to
send. While steps are left, F7 moves the list to the other side as before; once the last one is done it reads "Pack your
files for sending: F7". The file is made when the game has closed, for the logs are whole only then: the window comes
back by itself, on this page, packs, and opens the Downloads folder with the file chosen.

- **What goes in** is this page's list, but every picture of the last starts, not the newest 44 MB of them. Of a list's
  folder only what the launcher wrote there goes in, by its names: a file that the tester put beside them stays out.
- **Its name** says what it is and the day: `EldenNet-<version>-steps-<day>.7z`. A second one of the day has `-2` behind
  it; neither replaces a file or removes one.
- **Where**: the folder that Windows calls Downloads, wherever the player has moved it, and the logs folder where there is
  none. Neither the log nor the window names its path, which holds the account's name: "your Downloads folder".
- **A forget** can't reach the Downloads folder: the guide says that this file is the tester's to delete. One that stands
  in the logs folder goes with the logs, whatever its name.
