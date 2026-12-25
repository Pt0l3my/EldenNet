# Installing, starting and updating

EldenNet is a mod of its own with its own launcher. It needs no mod loader, changes no game file, and runs beside
GraceUI, the menu and on-screen layer it draws through.

## What is in the download

One program and two folders, which all go into the game's own folder:

- `EldenNet.exe`: the launcher, which starts the game offline and loads EldenNet into it.
- The `EldenNet` folder: everything else of EldenNet's, and later your own settings and memories.
- The `GraceUI` folder: the GraceUI release this version of EldenNet was built with.

In the `EldenNet` folder:

- `EldenNet/eldennet.dll`: EldenNet itself.
- `EldenNet/eldennet-dashboard.exe`: the menu in your browser while the game is closed.
- `EldenNet/eldennet-devkit.exe`: the devkit's reader of your own game's files, which that menu's Devkit page starts.
- `EldenNet/gal`: the game builds EldenNet knows, and how it reads each.
- The licence files: see [Licences and credits](doc:licences).

## Installing

1. Open the game's folder, the one that holds `eldenring.exe`, called `<game folder>` here. In Steam, right-click the
   game, choose Manage, then Browse local files, and open its `Game` folder.
2. Unpack the download into it, so that `EldenNet.exe` and the folders `EldenNet` and `GraceUI` lie beside
   `eldenring.exe`.
3. That is all. EldenNet keeps your settings, keys, memories and save backups in `<game folder>\EldenNet\user`, and its
   logs in `<game folder>\EldenNet\logs`. It makes both the first time it runs, and puts nothing anywhere else.

If the launcher says that it isn't in the game's folder, it names the right one. Windows' own **Extract all** often
makes a folder named like the download: move what is in it one level up.

### Coming from an earlier version

Versions before 0.1.0-prealpha.12 kept your files in `%APPDATA%\EldenNet`. At the first start, the launcher asks whether
to move them. It copies them, checks each one, and removes the old folder only once all of them are in place. If
something goes wrong, the old folder stays as it was. You can delete the folder you had unpacked EldenNet into.

## Starting the game

Run `EldenNet.exe`. Steam must be running, and the game must not be. The launcher has no window of its own: it
asks its questions and reports problems in small dialogs. In order, it:

1. checks that it lies in the game's folder and may write into its own;
2. shows its notices the first time (tick **Don't show again** once you have read them);
3. checks that it knows the game's build, and asks before it goes on if it does not;
4. checks that Steam runs, that Easy Anti-Cheat and the game do not, and that `eldennet.dll` is EldenNet's;
5. checks the `GraceUI` folder, file by file;
6. backs up your saves, keeping the newest 10 copies;
7. starts the game offline without Easy Anti-Cheat, and loads EldenNet into it;
8. stays in the background as the crash watcher until the game ends.

> **Note.** Windows may stop the first start with "Windows protected your PC". It says so of any program that carries
> no bought certificate, and EldenNet has none. Go on only with a download from EldenNet's own page on GitHub: choose
> **More info**, then **Run anyway**.

To start offline without Easy Anti-Cheat, the launcher tells the game its Steam number as it starts it. Should the game
end at once all the same, the launcher tries once more with a small file, `steam_appid.txt`, beside the game, which it
removes as soon as the game's window shows. If you play with others online again, start the game from Steam as usual.

> **Note.** The game started this way cannot reach FromSoftware's servers. Never take a save you played with mods
> into online play. EldenNet's backups are copies of your saves, not a separate save.

Each problem the launcher reports has its own code, such as E05:
[Troubleshooting](doc:troubleshooting#The launcher's messages) lists them. The launcher's options are under
[Command-line tools](doc:troubleshooting#Command-line tools).

## The menu with the game closed

Run `eldennet-dashboard.exe` in the `EldenNet` folder while the game is closed. It opens the menu in your browser, at
the address it has while you play, and shows what EldenNet saved: your characters' memories, conversations and
journeys, your notes, your settings and these guides. On Journey, Named NPCs and the pages of History, choose in the
header whose you look at.

- What you change there applies the next time you play. What needs the running game is left out.
- It has no window of its own. It ends ten minutes after you close its last tab, or at once when you start the game.
- If the menu was open in your browser when you stopped playing, the launcher starts it for you, so that the tab goes on
  working.
- It answers on this PC only, and calls a model only when you ask for it, with Try every job or for a profile draft. It
  asks your services and servers which models they have while AI › Models and servers is open.

With Developer views on (Settings › Developer), it also has EldenNet's tools for making and checking mods: Tools ›
Devkit checks that they can read your copy of the game, Tools › Game texts shows what it says under a number, Tools ›
Game map shows its whole map, and Tools › Game pictures shows an item's icon by its number. They never change the game,
and start only once you have agreed to their safe use.

## With a mod loader you already use

EldenNet needs no loader, but you may load `eldennet.dll` from one you already use. Then:

- start the game offline without Easy Anti-Cheat yourself: with anti-cheat running, EldenNet stays inactive;
- unpack the whole download into `<game folder>` as above, and have your loader load `EldenNet\eldennet.dll` from there:
  EldenNet starts `EldenNet.exe` as its crash watcher, and reads the `gal` folder beside itself;
- back up your saves yourself before you play, with `EldenNet.exe --backup-only`;
- coming from an earlier version, start the game once with `EldenNet.exe`, which moves your files.

System › Status › Compatibility then reads "Started by another loader; EldenNet started its crash watch itself".

## Updating EldenNet

Close the game, then unpack the new download into `<game folder>`, replacing the files there. Your settings, keys,
memories, notes, overrides and backups are in `EldenNet\user`, which no download holds, so they stay as they are.

When the game is patched, EldenNet may not know the new build yet. The launcher asks before it starts the game, and
EldenNet then stays inactive until an update adds that build. The game itself runs as usual. Such an update may be new
tables alone, for the version of EldenNet you have: a download that holds one folder, `gal`. Close the game, delete the
folder `gal` in `<game folder>\EldenNet` and put the new one in its place.

## Updating GraceUI

GraceUI is a mod of its own, with its own releases, and each EldenNet release carries the GraceUI it was built with, so
unpacking an EldenNet update brings both up to date.

To put another GraceUI in place yourself:

1. Close the game.
2. Copy the new `GraceUI` folder over the one in `<game folder>`, replacing the files there.
3. Start the game with the launcher. It checks every file GraceUI lists for itself before the game starts.

Keep the whole folder from one release, and never mix the files of two: a file that is missing, or one of another
size or content than GraceUI's list says, is reported as error E12. GraceUI keeps its own settings in a `user` folder
inside its folder. No release holds that folder, so copying a release over keeps them.

EldenNet needs a GraceUI at least as new as the one it names on System › Status › Compatibility. With an older
GraceUI, or none, EldenNet still runs, but shows nothing: no banner, no chat box and no menu, in game or in the
browser.

## Removing EldenNet

1. Close the game.
2. `EldenNet\user` in `<game folder>` holds your settings, keys, memories, notes and save backups. Copy out what you
   want to keep.
3. Delete `EldenNet.exe` and the `EldenNet` folder from `<game folder>`, and the `GraceUI` folder unless another mod
   uses it.

> **Note.** Whoever deletes the game's folder deletes `EldenNet\user` with it, memories and save backups too. Steam
> leaves files that are not its own when it removes or repairs a game, but keep a copy of that folder all the same.

## See also

[Getting started](doc:getting-started) · [Troubleshooting](doc:troubleshooting) · [Privacy](doc:privacy)
