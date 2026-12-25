# Installing, starting and updating

EldenNet is a mod of its own with its own launcher. It needs no mod loader, changes no game file, and runs beside
GraceUI, the menu and on-screen layer it draws through.

## What is in the download

- `eldennet-launcher.exe`: the launcher, which starts the game offline and loads EldenNet into it.
- `eldennet-dashboard.exe`: the menu in your browser while the game is closed.
- `eldennet-devkit.exe`: the devkit's reader of your own game's files, which that menu's Devkit page starts.
- `eldennet.dll`: EldenNet itself.
- The `gal` folder: the game builds EldenNet knows, and how it reads each.
- The `GraceUI` folder: the GraceUI release this version of EldenNet was built with.
- The licence files: see [Licences and credits](doc:licences).

## Installing

1. Unpack the download into a folder of your own, called `<EldenNet folder>` here. Keep its files and folders
   together: the launcher looks for `eldennet.dll`, the `gal` folder and the `GraceUI` folder beside itself.
2. That is all. The first time you start the game with the launcher, it copies the `GraceUI` folder into the game's
   folder, the one that holds `eldenring.exe`, called `<game folder>` here, and tells you so. EldenNet keeps your
   settings, keys, logs and save backups in `%APPDATA%\EldenNet`, which it makes itself the first time it runs.

## Starting the game

Run `eldennet-launcher.exe`. Steam must be running, and the game must not be. The launcher has no window of its own: it
asks its questions and reports problems in small dialogs. In order, it:

1. finds the game through Steam, or asks you to pick `eldenring.exe`, and remembers it;
2. shows its notices the first time (tick **Don't show again** once you have read them);
3. checks that it knows the game's build, and asks before it goes on if it does not;
4. checks that Steam runs, that Easy Anti-Cheat and the game do not, and that `eldennet.dll` is EldenNet's;
5. puts its GraceUI into the game's folder where there is none or an older one, and checks that folder, file by file;
6. backs up your saves, keeping the newest 10 copies;
7. starts the game offline without Easy Anti-Cheat, and loads EldenNet into it;
8. stays in the background as the crash watcher until the game ends.

> **Note.** Windows may stop the first start with "Windows protected your PC". It says so of any program that carries
> no bought certificate, and EldenNet has none. Go on only with a download from EldenNet's own page on GitHub: choose
> **More info**, then **Run anyway**.

To start offline without Easy Anti-Cheat, the launcher writes a small file, `steam_appid.txt`, beside the game, and
removes it once the game's window shows. If you play with others online again, start the game from Steam as usual.

> **Note.** The game started this way cannot reach FromSoftware's servers. Never take a save you played with mods
> into online play. EldenNet's backups are copies of your saves, not a separate save.

Each problem the launcher reports has its own code, such as E05:
[Troubleshooting](doc:troubleshooting#The launcher's messages) lists them. The launcher's options are under
[Command-line tools](doc:troubleshooting#Command-line tools).

## The menu with the game closed

Run `eldennet-dashboard.exe` while the game is closed. It opens the menu in your browser, at the address it has while
you play, and shows what EldenNet saved: your characters' memories, conversations and journeys, your notes, your
settings and these guides. On Journey, Named NPCs and the pages of History, choose in the header whose you look at.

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

It uses the GraceUI in the game's folder, so start the game with the launcher once before you use it.

## With a mod loader you already use

EldenNet needs no loader, but you may load `eldennet.dll` from one you already use. Then:

- start the game offline without Easy Anti-Cheat yourself: with anti-cheat running, EldenNet stays inactive;
- copy the `GraceUI` folder into `<game folder>` yourself, or start the game once with the launcher, which does it. In
  Steam, choose the game, then Manage, then Browse local files, and open its `Game` folder to find it;
- keep the launcher and the `gal` folder beside `eldennet.dll`: EldenNet starts the launcher as its crash watcher, and
  reads the `gal` folder beside itself;
- back up your saves yourself before you play, with `eldennet-launcher.exe --backup-only`.

System › Status › Compatibility then reads "Started by another loader; EldenNet started its crash watch itself".

## Updating EldenNet

Close the game, then replace the files in `<EldenNet folder>` with the new download's. Your settings, keys, notes,
overrides and backups are in `%APPDATA%\EldenNet`, so they stay as they are.

When the game is patched, EldenNet may not know the new build yet. The launcher asks before it starts the game, and
EldenNet then stays inactive until an update adds that build. The game itself runs as usual. Such an update may be new
tables alone, for the version of EldenNet you have: a download that holds one folder, `gal`. Close the game, delete the
folder `gal` in `<EldenNet folder>` and put the new one in its place.

## Updating GraceUI

GraceUI is a mod of its own, with its own releases, and each EldenNet release carries the GraceUI it was built with.
The launcher keeps it up to date: before the game starts, it replaces a GraceUI older than its own, or a damaged one
of the same version, and tells you. It never replaces a newer one, nor a folder whose version it cannot
read. A file in the old folder that is not GraceUI's is kept in `GraceUI.eldennet-old`, beside it.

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
2. Run `eldennet-launcher.exe --cleanup`, which removes a `steam_appid.txt` the launcher left beside the game.
3. Delete `<EldenNet folder>`, and the `GraceUI` folder from `<game folder>` unless another mod uses it.
4. `%APPDATA%\EldenNet` holds your settings, keys, notes, logs, crash records and save backups. Copy out any save
   backup you want to keep, then delete it too to remove everything.

## See also

[Getting started](doc:getting-started) · [Troubleshooting](doc:troubleshooting) · [Privacy](doc:privacy)
