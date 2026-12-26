# Proposal 0019: everything in the game's own folder

*2026-12-25 · Decided by the owner (O269); this is the plan for it. The same evening the owner put the player's own files
back to `%APPDATA%\EldenNet`: §6 says what that changes, and goes before anything above it.*

## 1. What the owner asked for

"can we make eldenNet to install inside the Elden Ring "Game" directory from now on? Game/EldenNet Game/GraceUI I don't
want files outside of those folders except for 1 executable that launches EldenNet (and every other elements such as
GraceUI and other plugins) with the game. so plan the structure that way."

Until now the player unpacked EldenNet anywhere, the launcher put GraceUI into the game's folder, and settings, memories
and logs lay in the Windows user's AppData. That made three places.

## 2. The structure

```text
ELDEN RING\Game\
  eldenring.exe               the game's, never changed
  EldenNet.exe                the one program: starts the game with everything below
  EldenNet\
    eldennet.dll              EldenNet in the game
    eldennet-dashboard.exe    the menu in the browser while the game is closed
    eldennet-devkit.exe       reads the player's own game files, once allowed
    gal\                      the game builds it knows
    plugins\                  from 1.1: each plugin in a folder of its own (O65 to O69)
    README.txt, SHA256SUMS, licences\
    steps.toml                in test packages: what to try
    user\                     the player's own, never in a package:
      config\                 settings, providers, keys
      saves\                  memories, one file for each playthrough
      save-backups\           copies of the game's saves
      voices\  profiles\  overrides\
      logs\  crashes\  reports\  steps\
  GraceUI\                    the menu's own mod, with its own user\ folder
```

- **To install:** unpack the package into `Game`. It holds `EldenNet.exe`, `EldenNet\` and `GraceUI\`, and nothing else.
- **To update:** unpack the newer one over it. No package ever has a `user` folder, so settings, memories and logs stay.
- **To remove:** delete those three. Nothing is left behind anywhere.
- **`EldenNet.exe` is today's launcher** under a plain name. It stands beside the game, so it needs no search for it. It
  loads EldenNet, which loads GraceUI, and later the plugins; it watches for a crash until the game ends, as before.

## 3. What has to change

1. **Where EldenNet's own files go.** One rule in one place for the launcher, the DLL and the dashboard: `user` beside
   `eldennet.dll`. The tests' `--appdata` and `ELDENNET_APPDATA` go on standing for another place.
2. **The launcher finds its parts** in `EldenNet\` below itself, or beside itself as in a build's folder. Outside the
   game's folder it says so, names the folder to unpack into, and starts nothing.
3. **The move.** At the first start it finds the old files in AppData and asks once: move them, or start afresh. Moving
   copies all of them, checks each copy against its original, and only then removes the old folder. If one copy fails, the
   old files stay, the half-made ones go, and it says what happened.
4. **No Steam number file beside the game.** For the first seconds of a start the launcher writes `steam_appid.txt` into
   `Game` and removes it again. The same number can go into the started game's environment, which writes nothing: LIKELY,
   since Steam does the same for the games it starts, but not yet tried on the real game. If the game ends at once without
   a window, that start falls back to the file, and the log says so.
5. **GraceUI comes straight from the package.** The launcher's own installing of it (a carried copy, an exchange of
   folders) goes away with the second copy. Its check before each start stays: every file present and whole, and no older
   than EldenNet needs. A damaged or old one is told with one remedy: unpack the package again. One case gets worse: an
   older package unpacked over a newer GraceUI that another mod brought puts the older one back. That mod's own check
   names it; until GraceUI opens to other mods (1.1) there is none.
6. **A folder that can't be written to** is an error of its own, before the game starts, with what to do. EldenNet never
   goes to another place without a word.
7. **Words:** the guides on installing, privacy and troubleshooting, the README, the pages that name a folder, the test
   sheets, and the tools that look for logs.

## 4. What it brings with it

- **Memories live and die with the game's folder.** Steam leaves files that aren't its own when it removes or repairs a
  game, but whoever deletes `Game` by hand deletes the memories too. The installing guide says: keep `EldenNet\user`.
- **The keys lie where people make copies.** `user\config\secrets.toml` holds the keys for the AI services in plain
  words, and a mod's folder is easily zipped and shared. So the keys are to be locked to the Windows user by Windows'
  own means (DPAPI): in a copied folder they are worth nothing. A key in the old form is taken over at the first start.
- **The game's folder may be one that Windows guards.** Steam gives its own folders to every user of the PC; a library
  made by hand may not be writable. That is what item 6 is for.
- **Another mod loader** still works: it loads `EldenNet\eldennet.dll` from there, and the files go to the same `user`.

- **Libraries of other mods lie beside the game** under Windows' own names (`version.dll`, `dxgi.dll`), and Windows looks
  in a program's own folder first. So `EldenNet.exe` takes Windows' libraries from Windows' folder alone: by the linker's
  `/DEPENDENTLOADFLAG` for those it is linked to, and by its first call for those that come later. The packer refuses a
  program without it. (Added on 2026-12-25; found by Quarry.)
- **Research packages stay apart.** Lodestar's packages, which only read, are unpacked into a folder of their own, anywhere,
  never into `Game`: there they would put an older `eldennet.dll` over the player's. Their files go to a `user` folder
  beside their own DLL. (Added on 2026-12-25.)

## 5. Order of work

| Step | What | In |
|---|---|---|
| 1 | The one rule for the place, the launcher's new name and place, the move, the write check | the next test package |
| 2 | The Steam number in the environment, the file as the way back | the next test package |
| 3 | The package in its new form, its README and sheet, the guides and pages | the next test package |
| 4 | The keys locked to the Windows user | the one after |
| 5 | The old way of installing GraceUI taken out of the launcher | once step 1 to 3 have worked on the owner's PC |

Tests: the launcher's own on Linux and under Wine (each way a move can fail, a folder without write access, a launcher in
the wrong place); the packed cases in a stand-in `Game` folder, with a check after each that nothing was written outside
the two folders; an update over an older version with memories in it.

## 6. The player's own files stay in AppData (the owner, 2026-12-25)

"actually maybe it was better to have logs in user\logs, since people may uninstall/delete their Elden Ring, and that
would mean a loss of EldenNet's database"; "let's have it in ...\AppData\Roaming\EldenNet. we can go back to that".

- **`Game` holds the program:** `EldenNet.exe`, `EldenNet\` without its `user\`, and `GraceUI\`. **`%APPDATA%\EldenNet`
  holds the player's own**, all of it, as every version so far had it: settings, keys, memories, voices, overrides,
  reports, recordings, copies of the game's saves, logs and crash records.
- **Dropped with it:** the move at the first start (§3 item 3), the write check (item 6), and the keys locked to the
  Windows user (§4, step 4): they were for a folder that is easily deleted, shared or guarded, and this one is none of
  these. The keys' file keeps its own access rule, as before.
- **Research packages** write there too, as before.
- **To remove EldenNet:** delete the three in `Game`; for everything, `%APPDATA%\EldenNet` as well.
- **As planned:** the launcher's place and its E15, no Steam number file beside the game (item 4), GraceUI straight from
  the package (item 5), Windows' libraries from Windows' folder, and the order of work's steps 1 to 3 and 5.

*Later (2026-12-26, O271; proposal [0020](0020-the-launchers-window.md)):* the launcher gets a window, may start another
copy than the one it lies in, and puts EldenNet there. Step 5 is dropped: what puts GraceUI in place serves both.

Later (2026-12-26, O271's notes): the download is unpacked anywhere outside the game and holds one folder, `EldenNet`,
with `EldenNet.exe`, `EldenNet\` and `GraceUI\` in it; its window puts them into each copy the player picks.
