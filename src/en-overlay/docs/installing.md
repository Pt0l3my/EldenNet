# Installing, starting and updating

EldenNet is a program of its own. It has its place on your PC outside the game, finds your copies of the game, and puts
itself into the ones you choose. It needs no mod loader, changes no game file, and runs beside GraceUI, the menu and
on-screen layer it draws through.

## What is in the download

One folder, `EldenNet`. It holds one program and two folders, which EldenNet puts into the game's own folder itself:

- `EldenNet.exe`: the launcher, which starts the game offline and loads EldenNet into it.
- The `EldenNet` folder: everything else of EldenNet's.
- The `GraceUI` folder: the GraceUI release this version of EldenNet was built with.

In that inner `EldenNet` folder:

- `EldenNet/eldennet.dll`: EldenNet itself.
- `EldenNet/eldennet-dashboard.exe`: the menu in your browser while the game is closed.
- `EldenNet/eldennet-devkit.exe`: the reader of your own game's files. EldenNet starts it for the voices in your game,
  and that menu's Devkit page for its checks.
- `EldenNet/search.model`: a small neural net that finds which of a character's memories your line is about. It runs on
  your PC, on the processor alone, and sends nothing.
- `EldenNet/gal`: the game builds EldenNet knows, and how it reads each.
- The licence files: see [Licences and credits](doc:licences).

## Installing

1. Unpack the download where you like, outside the game's folder, and keep the folder it holds: it is where you start
   EldenNet from. `EldenNet.exe` and the folders `EldenNet` and `GraceUI` stay beside each other.
2. Start Steam, then run `EldenNet.exe`. Its window lists the copies of the game in your Steam libraries.
3. Press **Install EldenNet** on the card of each copy you want to play with it. EldenNet puts itself into that copy's
   folder, called `<game folder>` here.
4. Choose the copy to play now, and press **Launch**. EldenNet copies your saves, and starts the game. Launch stays
   grey for a copy EldenNet isn't in yet.

From then on `EldenNet.exe` also lies in `<game folder>`, beside `eldenring.exe`: you can start that copy from there
too.

You can also copy what lies in the download's folder into `<game folder>` by hand. In Steam, right-click the game,
choose Manage, then Browse local files, and open its `Game` folder.

EldenNet keeps your settings, keys, memories, logs and save backups in `%APPDATA%\EldenNet`, which it makes itself the
first time it runs. They stay there when you update EldenNet or remove the game.

### Coming from an earlier version

Versions before 0.1.0-prealpha.12 were unpacked into a folder of your own. Your settings and memories are not in that
folder, and EldenNet finds them again by itself, so you can delete it.

## Starting the game

Run `EldenNet.exe`. Steam must be running, and the game must not be. Its window shows:

- **Your copies of the game**, each with its folder, its version and whether EldenNet knows that version. The one you
  started last is chosen. **Search this PC** looks for more on this PC's drives, and only when you press it. **Add a
  folder…** takes one the search didn't reach.
- **The mods found in each copy**, by name, such as ReShade or ModEngine2. EldenNet knows them by the names of their
  files, and neither opens nor changes any of them. A GraceUI that lies there is named with its version, and with
  "older", "newer" or "another build" where it isn't the one that came with this download.
- **The button on a copy's card**: **Install EldenNet**, **Update**, **Repair** or **Remove**, whichever fits.
- **Start it with**: EldenNet, or a mod loader you already use and EldenNet. A mod that the game takes in by itself
  comes along in either case, and the window says so:
  [With a mod loader you already use](doc:installing#With a mod loader you already use).
- **Dashboard**, **Saves** and **Help** open the menu in your browser, the folder of your save copies and the note that
  came with the download.
- **Logs**: how much EldenNet's logs hold, their folder, and **Pack all logs**, which puts them into one file to send
  with the game closed: [Where to look first](doc:troubleshooting#Where to look first).
- **Next time, start this copy at once**: tick it to skip the window. Hold **Shift** as you run `EldenNet.exe` to see it
  again.
- **Launch**, or the **Enter** key: **Update and launch** where the copy holds an older EldenNet. The window goes when
  the game shows its own, and comes back should the game break off.

What it knows of your copies stays on this PC, in `launcher.toml`. After **Launch**, it:

1. puts this download's EldenNet and GraceUI into that copy where those there are older or damaged; newer ones stay;
2. shows its notices the first time (tick **Don't show again** once you have read them);
3. checks that it knows the game's build, and asks before it goes on if it does not;
4. checks that Steam runs, that Easy Anti-Cheat and the game do not, and that `eldennet.dll` is EldenNet's;
5. checks the `GraceUI` folder, file by file;
6. backs up your saves, keeping the newest 10 copies;
7. starts the game offline without Easy Anti-Cheat, and loads EldenNet into it;
8. stays in the background as the crash watcher until the game ends.

Neither the game nor EldenNet needs to run as administrator.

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

Start `EldenNet.exe` and press **Dashboard** in its window. The menu opens in your browser, at the address it has while
you play, and shows what EldenNet saved: your characters' memories, conversations and
journeys, your notes, your settings and these guides. On Journey, Named NPCs and the pages of History, choose in the
header whose you look at.

- What you change there applies the next time you play. What needs the running game is left out.
- A small program without a window, `eldennet-dashboard.exe`, serves it. That ends when you close EldenNet's window or
  start the game, or half a minute after you close the menu's last tab. Nothing of EldenNet runs after that.
- A tab left open from the game works again once you press Dashboard.
- It answers on this PC only, and calls a model only when you ask for it, with Try every job or for a profile draft. It
  asks your services and servers which models they have while AI › Models and servers is open.

With Developer views on (Settings › Developer), it also has EldenNet's tools for making and checking mods: Tools ›
Devkit checks that they can read your copy of the game, Tools › Game texts shows what it says under a number, Tools ›
Game map shows its whole map, Tools › Game pictures shows an item's icon by its number, and Tools › Game models shows
a character by name or number, in the game's own colours. They never change the game, and start only once you have
agreed to their safe use.

## With a mod loader you already use

EldenNet needs no loader. If you play with one, EldenNet can start it for you and join the game it begins:

1. In EldenNet's window, choose the copy you play with your loader.
2. Under **Start it with**, choose the loader. EldenNet finds the start files of ModEngine2 in that copy's folder and
   beside it. For any other, press **Other…** and pick the file you start it with today.
3. Press **Launch**. EldenNet copies your saves, runs that file as you would, and joins the game once it is there. It
   changes nothing of your loader's or your mods'.

The start file must leave Easy Anti-Cheat off, as those of mod loaders do. If no game comes, or another copy than the
one you chose, EldenNet says so: [E17](doc:troubleshooting#E17: your mod loader did not bring the game you chose).

Your loader can also load EldenNet by itself, whichever way you start it. Press **Install EldenNet** on the card of the
copy that the loader starts, and have the loader take `EldenNet\eldennet.dll` from that copy's `<game folder>`.
ModEngine2 loads what its configuration file lists under `external_dlls`: add the file in single quotes, after what is
there already:

```
external_dlls = ['<what you have there>', '<game folder>\EldenNet\eldennet.dll']
```

EldenNet then starts `EldenNet.exe` as its crash watcher, and backs up your saves as the game starts. With anti-cheat
running, it stays inactive.

Started so, System › Status › Compatibility reads "Started by another loader; EldenNet started its crash watch itself".

## Updating EldenNet

1. Close the game, run `EldenNet.exe` and open **Updates**, among the words at the top of its window.
2. The page says which version is on GitHub: the launcher looks once a day, as its window opens, and marks **Updates**
   with a dot when there is a new one. To look at once, press **Look for a new version**. **Open its page** opens
   GitHub in your browser, where you download the version's zip file.
3. Drop the zip file on the window, or press **Add file…** and choose it. EldenNet unpacks it beside `EldenNet.exe`,
   checks every file, and says whether it is newer than yours and whether it is the file published on GitHub.
4. Press **Update**. EldenNet closes, puts the new version in its place and opens again.
5. A copy of the game with an older EldenNet says so on its card: press **Update** there, or **Update and launch**.

With the version you have, the button says **Repair**: it mends damaged files. An older version isn't put over a newer
one: to go back to it, unpack it into a folder of its own.
Your settings, keys, memories, notes, overrides and backups are in `%APPDATA%\EldenNet`, which no download holds, so
they stay as they are.

By hand it goes too: close the game, delete the folder of the version before, unpack the new download, and run its
`EldenNet.exe`.

When the game is patched, EldenNet may not know the new build yet. The launcher asks before it starts the game, and
EldenNet then stays inactive until an update adds that build. The game itself runs as usual. Such an update may be new
tables alone, for the version of EldenNet you have: a download that holds one folder, `gal`. Close the game, delete the
folder `gal` in `<game folder>\EldenNet` and put the new one in its place.

## Updating GraceUI

GraceUI is a mod of its own, with its own releases, and each EldenNet release carries the GraceUI it was built with.
Updating EldenNet in a copy of the game updates an older GraceUI there too, and keeps its settings. A newer one stays.

To put another GraceUI in place yourself:

1. Close the game.
2. Copy the new `GraceUI` folder over the one in `<game folder>`, replacing the files there.
3. Start the game with the launcher. It checks every file GraceUI lists for itself before the game starts.

Keep the whole folder from one release, and never mix the files of two: a file that is missing, or one of another
size or content than GraceUI's list says, is reported as error E12. GraceUI keeps its own settings in a `user` folder
inside its folder. No release holds that folder, so copying a release over keeps them.

Another mod may bring a GraceUI too. If you unpack a mod's zip over the game's folder and an older GraceUI is in it,
that one takes the place of the newer one, and a mod that needs the newer one may not show. The launcher then says on
the copy's card which GraceUI was there and which is there now, until you start that copy. To bring the newer one back,
unpack the mod it came with again.

"Another build" is a GraceUI of the same version with other files, made by somebody else. It stays. If you want the one
that came with EldenNet, close the game, delete `graceui.dll` in `<game folder>\GraceUI` and start the game with the
launcher: it puts its own there and keeps the settings.

EldenNet needs a GraceUI at least as new as the one it names on System › Status › Compatibility. With an older
GraceUI, or none, EldenNet still runs, but shows nothing: no banner, no chat box and no menu, in game or in the
browser.

## Removing EldenNet

1. Close the game, and run `EldenNet.exe` in the folder you unpacked.
2. Press **Remove** on the copy's card, and once more when it asks. That takes `EldenNet.exe` and the `EldenNet` folder
   out of `<game folder>`, all but your plugins. The `GraceUI` folder stays, for another mod may use it: delete it if
   none does. By hand, deleting them does the same.
3. Delete the folder you unpacked, once no copy needs it.
4. `%APPDATA%\EldenNet` holds your settings, keys, memories, notes, logs, crash records and save backups. Copy out any
   save backup you want to keep, then delete it too to remove everything.

> **Note.** Removing the game leaves `%APPDATA%\EldenNet` as it is: whoever installs it again goes on where they were.

## See also

[Getting started](doc:getting-started) · [Troubleshooting](doc:troubleshooting) · [Privacy](doc:privacy)
