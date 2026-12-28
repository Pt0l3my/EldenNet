# en-launcher: eldennet-launcher and its crash watcher

`eldennet-launcher.exe` is our own launcher (ARCH §4, DESIGN §3.2, O5), C++20, MIT: it finds the game, checks before it
starts, backs up the saves, starts the game offline without Easy Anti-Cheat, loads EldenNet into it and stays in the
background as the crash watcher until the game ends (O71). No code comes from any other launcher or loader; it uses
nothing of me3 or fromsoftware-rs (O47, O48), and a player's own me3 profile may list `eldennet.dll` as a native
instead (ARCH §4.11). It is a windowless Win32 program: errors and notices are task dialogs.

It is built in two parts (the first in-game build, part 7):

- `en_launcher_core`, portable and tested on Linux: Steam's KeyValues reader and the game's discovery (`vdf`,
  `steam`), the save backups (`backup`, with `blake3`), the appid file and the launcher's record of it (`appid`),
  `launcher.toml` (`config`), the command line (`options`), the texts (`texts`), the executables' facts through
  en-gal's PE reader (`exe`), GraceUI's pre-flight (`graceui`, with our own SHA-256, `sha256`), the watcher's
  records, the spikes' tally and the pre-flight's order (`record`), and the observer's runs' folder name and the
  game's environment (`spikes`).
- `eldennet-launcher` (`src/win/`), the Windows builds' program: processes, injection, the watch block's mapping,
  the watch loop with the dev console and the Mark, the dialogs and the flow.
- `eldennet-dashboard` (`src/dash/`), a second program beside it: the dashboard with the game closed (below).

It depends on en-gal's offline part (the PE reader, `builds.toml`'s gate and the read-only round's report vocabulary,
`lodestar.hpp`'s; ARCH §2.3's dotted edge), and through it on en-proto, whose watch block (`watch.hpp`) it
shares with EldenNet in the game, and whose `ffi_guard` starts its entries (R3: `wWinMain` and its window-enumeration
callback, component `Launcher`). The launcher's program also links en-logs, which packs the logs for its window's Logs
page as it does for the menu's (proposal 0020 §9). Never on en-core or eldennet's en_shell: `en_link_rule`
(`cmake/link_rules.cmake`) stops the configuration if `en_launcher_core` or `eldennet-launcher` reaches any target of the
build but these and the header-only libraries, and names the chain that reaches it.

## The command line

```text
eldennet-launcher [options] [-- game arguments]
  --game PATH  --dll PATH  --no-backup  --vanilla-offline            the player's (ARCH §4.1)
  --backup-only  --cleanup  --print-diagnostics  --watch PID          each alone
development and tests:
  --inject-at suspended|window|title  --title-wait S  --also PATH
  --appid-method file|env  --remove-after window|exit|never
  --console  --read  --spike s0a|s0b|s0c|s0d|s0d-crash|s0e|s0e_alone|s4 [--runs N] [--run-timeout S]
  [--spike-pace-s S]
  --no-dialogs [--yes]  --no-steam-check  --gal DIR  --steam DIR  --appdata DIR
```

`--help` prints the list. Arguments that are no option (Proton's forwarded `%command%`, ARCH §4.9) are set aside and
counted; everything after `--` goes to the game (the tests' fake game takes its options so). Exit codes: 0 done (the
game started and ended, whatever its own exit), 1 a spike's runs did not all pass its rule, 2 a usage error, 3 nothing
could be done (nothing to watch), and above 10 the errors that end it (10 + the error's number: 11 is E01, 27 E17);
E12, GraceUI's pre-flight, is told and never ends the launcher.

The development options are built into every launcher and listed apart: they change nothing unless given. `--also`
loads a DLL that is not ours (a stand-in for another mod, such as the tests' `vehprobe.dll`), before EldenNet's.

## Where it lies (O269, proposal 0019; `place.hpp`)

The target `eldennet-launcher` ships as `EldenNet.exe`, in the game's own `Game` folder; everything else of ours is in
`Game\EldenNet`, and GraceUI in `Game\GraceUI`. The player's own files, logs among them, are in
`%APPDATA%\EldenNet`: whoever removes the game keeps them. So a player's start (no `--game` or `--steam`, no round of
its own) finds the game beside itself and nowhere else:

- **E15**: it doesn't lie in the game's folder. The text names the folder to unpack into where it can tell (one below or
  one above, or the one Steam names), and nothing is written.
- **E16**: Windows starts this copy of the game only as administrator (its number 740), and a second try with
  `__COMPAT_LAYER=RunAsInvoker` didn't get round it. Where it is this Windows user's own tick on `eldenring.exe`, the
  answer **Turn it off and start** takes it off; else **Start as administrator** starts the launcher once more that way,
  with the same options, and the first one ends.
- **E17**: a start of the player's own did not bring the chosen copy of the game (below), so EldenNet joined none.
- Both programs load Windows' libraries from Windows' own folder alone (`/DEPENDENTLOADFLAG:0x800` and
  `SetDefaultDllDirectories`), since the game's folder is where other mods put DLLs under those names. The packer refuses
  a program without it.

A development build runs from its build folder with `--game` or `--steam`, as before.

## A start of the player's own (O271, proposal 0020 §4; `join.hpp`, `win/join.cpp`)

`launcher.toml` may name, for a copy of the game (`[[copies]]`), a start file or program of the player's own: a mod
loader's. A plain start of that copy then goes through it, after the same checks and with the saves copied first:

- The file runs as the player would run it, in its own folder: a `.bat` or `.cmd` by Windows' interpreter, a program
  with the arguments kept for it. Nothing in it or beside it is changed.
- A job object tells of each process it begins, and a look through the running processes, five times a second, finds a
  game that Steam starts for it. The wait lasts while anything of the file's runs, and 45 s more.
- Only the chosen copy is joined. Another copy, the anti-cheat's starter, no game at all, or one that runs as
  administrator end in E17, which says which it was; a game that came up all the same plays on without EldenNet.
- The launcher makes its watch block at once and then waits until `kernel32.dll` stands in the game's list of modules:
  its own first thread has run by then, and whatever the loader wrote into the new process before that is done. A thread
  of ours begun earlier would make Windows set the process up too soon. From there on it is a start like EldenNet's own.
- Where the loader brings `eldennet.dll` itself, nothing is loaded twice, and the DLL finds the block and begins no
  watcher of its own.

## What a start does (ARCH §4.2 to §4.6)

1. **Explains the last session**: a record the watcher kept and no start has explained yet (below) is shown once.
2. **Finds the game**: beside itself (above); a development start: `--game` (the executable or a folder holding it,
   remembered in `launcher.toml`), else the remembered path, else Steam: the registry's Steam folder (`--steam` in its
   place), `steamapps\libraryfolders.vdf` in either of its forms, each library's `appmanifest_1245620.acf` and its
   one-folder `installdir`, and `steamapps\common\<installdir>\Game\eldenring.exe`. Nothing found: E01, with "Open
   eldenring.exe…".
3. **Removes a stale `steam_appid.txt`** its record says it made, if the game is not running (`--cleanup` does only
   this).
4. **The first-screen notices** (ARCH §4.8), on the first run and when their version changes; "Don't show again" is
   kept as `notices_seen`. The dashboard's address joins them with GraceUI's pre-flight.
5. **The gate**: the executable's fingerprint against `gal/builds.toml` beside the launcher (`--gal` in its place).
   An unknown build is E05, and no `builds.toml`, or one that is refused, E14: launch anyway, and EldenNet stays
   inactive (its own gate).
6. **Pre-flight** (ARCH §4.3), in this order: Steam running (`steam.exe`, or the registry's live `ActiveProcess`), no
   `start_protected_game.exe`, the game not running, and the DLL ours (`--dll`, else `eldennet.dll` beside the
   launcher: its version resource's ProductName reads `EldenNet`): E02, E04, E03, E08. Other proxy DLLs beside the
   game (`dinput8.dll`, `winhttp.dll`, `dxgi.dll`) are named and never block. Then **GraceUI** (ARCH §4.3, GraceUI D83,
   D88), when EldenNet is loaded: `GraceUI\graceui.toml` beside the game readable, as GraceUI's DESIGN §2.7 has it and
   GraceUI's own `tools/release/manifest.py` writes it in every GraceUI build's folder (D165): `graceui`, `abi`, and
   `[files]` with each file's size and SHA-256 are read; `protocol`, `caps` and `released` are GraceUI's, accepted
   whatever they hold and never a failure. Every listed file must match (in the order of their names; a name outside the
   folder refuses the file), its ABI major 1 and its version at least EldenNet's floor, 0.2.171 (en-proto's
   `graceui_pin.hpp`). The log says `preflight graceui=ok|no_folder|no_manifest|unreadable|
   file_missing|size_differs|hash_differs|abi_major|too_old version=… abi=… files=… checked=…`. What fails is told in
   **E12**, in E08's manner (what is missing or damaged, by its name inside GraceUI's folder, never a path, and what to
   do), and the game starts all the same: EldenNet runs with nothing shown in game (ARCH §10.3). `--read` and the
   spikes, headless by design (O90), only log it. Before the check, a player's start puts the GraceUI that EldenNet
   carries (the `GraceUI` folder beside the launcher; `--carried` in its place) into the game's folder where there is none,
   over an older one, and over a damaged one of the same version (GraceUI D53, D83): copied beside it as
   `GraceUI.eldennet-new` and checked there, then three renames, GraceUI's own `user\` brought across last. It never
   replaces a newer one, another ABI major, a folder without a readable `graceui.toml`, a link, or a sound one with
   somebody's file in it, and it deletes only the files the replaced one's own `graceui.toml` lists: anything else in it
   stays in `GraceUI.eldennet-old` beside it. An install cut short is finished or taken back at the next start. The log
   says `graceui step=kept|not_carried|carried_bad|installed|updated|repaired|kept_newer|kept_major|kept_unknown|
   kept_link|failed from=… to=… aside=… at=…`, and the player is told of a change in one sentence. Not in `--read`, a
   spike or a run with `--expect-graceui`.
7. **Save backups** (ARCH §4.4): each `%APPDATA%\EldenRing\<17 digits>\` folder's `ER0000.sl2` and `.bak`, to
   `%APPDATA%\EldenNet\save-backups\<id>\<YYYYMMDD-HHMMSS>\` (each copied to `.tmp`, its size and BLAKE3 hash checked
   against the source, then renamed), with a `manifest.toml` of sizes and hashes; no new backup when every file equals
   the newest's; the newest 10 kept, older ones deleted only after a new one was made; nothing under the save folder
   ever written. A failure is E07 (continue without a backup?). BLAKE3 is our own, from the specification, in en-proto
   since v0.3 (`en/proto/blake3.hpp`, which the store's fingerprint uses too), checked there against its published test
   vectors; `blake3.cpp` here holds the digest's hex form and a file's digest.
8. **Without EAC** (ARCH §4.5), for each run: the env method, the default since O269, sets `SteamAppId` and `SteamGameId`
   in the game's environment, and no file of ours lies beside the game. A game that ends by itself within 60 s with no
   window is taken for one that wants the file: `appid_method = "file"` is kept in `launcher.toml` and the game started
   once more (`appid method=env held=0 run_ms=…`), after a look once a second for 8 s whether Steam has started it by
   itself meanwhile: then the launcher says E04, or E03, and starts none beside it (`steam_started guarded=…
   after_s=…`). The file method writes `1245620` into `steam_appid.txt` beside the
   game if it is absent (recorded in `launcher-state.toml` as ours), uses one that holds the id as it is, and leaves
   one with anything else alone, starting that run with the environment instead; it cannot write: E06. Ours
   is removed once the game's window shows (or after 120 s), at the game's exit, or never (`remove_after`), and only
   while it still holds the id.
9. **Start and inject** (ARCH §4.6): `CreateProcessW` suspended in the game's folder, no handles inherited; the watch
   block made; each DLL (`--also` first, then EldenNet's) loaded by its absolute path on a thread of the game's own
   on `LoadLibraryW`, waited for (30 s), found in the game's module list, its memory freed; then the game resumed.
   With `--inject-at window` the game runs first and the DLLs load once its window shows, with `title`
   `--title-wait` seconds after (about when the title shows: a late load, ARCH §3.3). A failed step ends the game
   and is E10, naming the step; "Start without EldenNet" starts it again with nothing loaded. `--vanilla-offline`
   loads nothing.
10. **Watch** until the game ends, then exit.

## The crash watcher (O71)

The launcher makes the **watch block** (en-proto's `watch.hpp`: one page, `Local\EldenNet.Watch.<pid>`, with two
events) before it loads anything, and EldenNet opens it: EldenNet writes T1's state and its status there, and, from
its crash filter, a crash record (the code, the thread, the faulting module's file name and offset), then wakes the
watcher and waits at most 2 s. While it waits, the watcher lists the game's modules (by file name) and answers. When
the game ends, the watcher reads its exit code and keeps a **record** in `%APPDATA%\EldenNet\crashes\` of any end that
was not clean (a crash, or an exit with a code): the kind, the codes, EldenNet's last status and crash record, the
modules, the session's length, the Marks. Numbers, fixed words and module file names only: no dump, no path, no user
or account name, nothing of the game's or the player's text (the scrubbed summary O71 allows to be shared; a full dump
is never written). A game EldenNet's filter never saw (a fast fail, or a game that replaces the filter) still leaves
its exit code and the last module list (listed every 5 s). The newest 20 records are kept, and the next start explains
the newest one.

Under another loader, EldenNet starts the watcher itself: `eldennet-launcher --watch <pid>` opens or makes the block
and watches the same way.

## The dashboard with the game closed (O232; proposal 0014, S7.12.j)

`eldennet-dashboard.exe` serves the menu's pages in the browser while the game is closed. It has no window and no tray
icon: it loads `graceui.dll` by its full path, tells it to serve only, loads `eldennet.dll` with a host of its own
(`offgame.hpp`), opens the browser at the address and waits. Its rules are in `dash.hpp`, tested on Linux; its Windows
part is `src/dash/main.cpp` with the launcher's own `win/` files.

- **One at a time.** A second start asks the first to open the browser, and ends. While the game runs with EldenNet
  in it, a start opens the game's own dashboard; with the game but no EldenNet, it says so.
- **Its end.** Half a minute after the last tab closed (two minutes for the first one to come), or at once when the game
  starts: the address and the files are the game's then. EldenNet has 5 s to close its files. The launcher asks it to end
  before the pre-flight, and waits up to 3 s, since it holds `graceui.dll`, which the pre-flight may replace.
- **Only with the launcher** (the owner, 2026-12-26). The launcher's window starts it, with `--launcher PID`, and it ends
  as that process does, however it ends. Started by hand it says where the dashboard is opened, and nothing starts it
  after a session.
- **What it says.** One dialog for what stands in the way (no game folder, no GraceUI, another program at the address),
  in `dash_text`'s words. Its log is `dashboard-program.log`; EldenNet's own there is `dashboard.log`.

```text
eldennet-dashboard [--game PATH] [--dll PATH] [--steam DIR] [--appdata DIR]
tests: [--no-dialogs] [--no-browser] [--idle-ms N] [--alone]    the launcher's: [--launcher PID]
```

Exit codes: 0 done, 2 a usage error, 3 it could not serve.

## The dev console and the Mark (O90)

`--console` prints EldenNet's status from the block every second while it changes (T1's state, the lifecycle's phase,
the level, the gate's flags, discovery's items and passes, snapshots, faults, groups tripped, the task's p99, the
Marks), on the console the launcher was started from or one of its own, and registers **Pause** as a system hotkey
(`RegisterHotKey`, no hook). Each press is a Mark: numbered from 1, stamped in mono milliseconds (QPC, the snapshots'
own clock) into the block's ring of 32, where EldenNet's recorder takes it into the recording, and kept in the
session's record.

**The console never holds up the watch** (WHY§290, since spike.10). An earlier launcher wrote each line to the console
before its log, under one lock, from the watch loop; a classic console window whose text is selected (a click inside it,
QuickEdit) suspends its output, and the loop stopped there with its status lines, the round's steps, the lint and the
crash watcher (R1's run 9). Now every line goes to `launcher.log` first, then into a bounded queue (`LineQueue`, 256
lines) that one thread of its own writes to the console (or the standard output a test reads); a line that finds the
queue full is dropped, never waited on, the first drop noted in the log (`console dropped=1 queue_full=1`) and the
totals at the end (`console lines=… dropped=… drained=…`, after waiting a second at most for the console). QuickEdit is
off for the launcher's console while it runs, the console's mode restored at the end. For the tests only,
`ELDENNET_TEST_CONSOLE` blocks the writer after N lines (`block_after=N`), slows it (`slow_ms=N`) or shortens the queue
(`queue=N`).

**GraceUI's Mark** (part 12) is EldenNet's own: a GraceUI hotkey on the same key, Pause, which EldenNet registers when
the console holds Pause. EldenNet then asks for the ring (the block's `marks.source`, en-proto's `MarkSource`); the
launcher lets its key go, takes the presses already queued as its last, and hands the ring over
(`mark hotkey=pause released=1 source=eldennet`). From then on EldenNet alone stamps Marks, numbered on in the same
ring, and the launcher reads each from the ring into the session's record (`mark n=… mono_ms=… source=eldennet`). One
writer at a time, and the owner presses Pause either way. EldenNet asks only once its hotkey is bound: when another
mod's GraceUI hotkey took Pause first, EldenNet's registers unbound (GraceUI D164) and never asks. Then, as without
GraceUI, nothing asks, and the launcher's Pause stays the Mark.

## The read-only round with --read (Lodestar's step L5, the owner's in-game round)

`--read` asks a probe build of eldennet.dll for the read-only round (src/eldennet/README.md), in which EldenNet names
the managers it reads and tries its reader, and calls nothing in the game. It brings `--console`, and goes with a start
only, never with `--no-backup`, `--vanilla-offline` or `--spike`. The save backup is made first, and with `--read` a
failed one ends the launcher (E07, with no "continue without a backup"). Before it loads anything the launcher writes
the request into the watch block's `control.probe` (`read`), and EldenNet answers there: accepted, or refused (not a
probe build, or turned off), when it stops. With `--read` the launcher also shows the tester's panel (the owner's
request, 2026-11-22; `tasks.hpp`, `win/panel.cpp`): a window of its own at the top right of the game's screen,
always on top and never taking the keyboard, that lists the round's tasks in order, each with its timer, the done
ones greyed. A waiting task ends when its time is up; a task of the tester's ends at the Pause key (the launcher's
system hotkey) or a click on the panel's button, which speaks for the task it belongs to (each such task has its
own word for it); the round's own first task ends when EldenNet says to load the save; the last task (quit the
game) has no button and ends with the watch. The confirmation of a marked task stamps a Mark into the watch block, which the round reads
(`--read-pace-s S`, for the tests: every wait lasts S seconds and the tester's tasks confirm themselves). Each task
is also told on the console and logged (`task n=… of=… by=key|click|time|round mark=…`). (`--probe`, which asked for R1, the round with one
call into the game, went with it: retired 2026-11-22, O106; it is an unknown option now, and its two words in the block
keep their numbers, unused.) The console tells each step once (`EldenNet read: …`), beside the log's `read step=<word>
named=<n> of=<m>` (`texts.hpp`'s `ReadStep`, from EldenNet's answer, T1's state and the status's items, which in this
round are the managers named, asked for and the naming passes): `asked`, `reading` (the game's image, at the title),
`load_save` (a first pass is done and a manager is still unnamed: "Now load your save."), `done` (every manager named:
load the save if it is not loaded yet, and stay about ten minutes in the world), or `refused` and `stopped`. When the
game ends, the launcher checks the two files in `%APPDATA%\EldenNet\probe\`: `lodestar-found.json` by the lint and the
`lodestar` vocabulary, and `lodestar-table.toml` by `table_text_clean` (only `[provenance]`, `[item.<label>]` and known
keys with numbers, our labels and fixed words: no path, no text), each as `read report=<name>
lint=clean|refused|missing`, and says `reports_clean`, `reports_refused` or `reports_missing`.

## The S0 spikes (DESIGN §16.1, the plan's §1.2)

`--spike` tells EldenNet the spike (in the block) and keeps a numbers-only log in `%APPDATA%\EldenNet\spikes\`: a JSON
line per run and the tally.

Since 2026-11-23 (the table-based start, DESIGN §16.1; roadmap S10.1.b; `s0.hpp`) every S0 run has a folder of its own
too, `spikes\<word>-<n>`, named in the game's environment as below, where eldennet.dll writes its report of the run,
`eldennet-spike.json` (numbers and fixed words: how T1's start ended and what it waited for, the build's table checked
at the start and again, S0-D's forced faults, the reader's counts). Once T1 has stopped the launcher reads it
(`s0 report=read state=… waits=… table=… refused=… changed=…`), tells the owner in plain words what the start did
(`EldenNet S0-B: …`) and, when it stopped short of its reading for want of something, why ("The start's layout is not
complete yet: S0-B waits for it."): that is never counted against a spike. The run's line in the spike log keeps its
folder, whether the report was read, what it waited for and whether its table passed. The tester's panel (above, as
`--read` has it) lists the S0 kind's own tasks for the run (`s0_tasks`; Lodestar's `read_tasks` stays the read
round's): S0-B's two hours are a Wait counted down, which the owner may cut short by quitting; when S0-B's start waits,
its list ends at quitting the game. `--spike-pace-s S` (tests) paces them.

- `s0a --runs N`: each run starts and injects (as `--inject-at` says), waits for T1 to stop (Ready, a banner, inert)
  or `--run-timeout` (180 s), then closes the game (`WM_CLOSE`, then after 10 s `TerminateProcess` with "ENLC").
  It passes when every run reached Ready or L1, none crashed, and every run whose report holds a table had it pass
  its checks at the start and again.
- `s0d-crash --runs N`: once T1 has stopped where T6 runs (Ready, or a banner or inert when the start stopped short of
  its reading) it asks EldenNet for a crash (a probe build's) and waits for it; it passes when every run's crash was
  recorded.
- `s0b`, `s0c`, `s0d`: one watched session; `s0c` counts the game's TCP connections to anything but this PC every 2 s
  (the most at once; no address is kept). They pass when the session did not crash.
- At the end, the tally in plain words (`s0_end_text`); `eldennet-engine spike-report` gives the spike's verdict
  (src/en-tools/README.md).
- `s0e`, `s0e_alone`, `s4`: the runs of GraceUI's observer (S0-E's present-hook half and S4, input; roadmap S10.1.g,
  S11.1.a), whose measurements are GraceUI's (grace-spike.dll's report): one watched session each, passing when it
  did not crash. Since 2026-11-23 (the owner's request) the panel lists each run's steps too (`observer_tasks.hpp`:
  A1 to A4, A0 with no Round task since it loads no eldennet.dll, and B), every task of the tester's a Mark.

In a spike's run the panel's confirmations go on after the Mark's hand-over: once EldenNet's own Mark (GraceUI's hotkey
on Pause) holds the ring, the launcher has no key, so each new Mark in the ring confirms the task under way (`task …
by=mark`) and the launcher stamps none; a press already queued at the hand-over confirms as a press does. (The read
round keeps its own way.) Whether the panel was shown, a window always on top of the game's that can change how frames
reach the screen, is in the run's line (`panel`), the session's record and the run's folder, `launcher-run.json`
(`panel`, the tasks and how many were done, the Marks), so that a spike's frame counts are read knowing it. The panel
cannot show over a game in exclusive full screen: each README asks for windowed or borderless windowed. Before the game starts the launcher makes the run's folder, `spikes\<word>-<n>` (n one more than the
  word's highest there, from 1; `--appdata` moves it with everything else; the name is the word and the number,
  nothing else), and names it in the game's environment as `ELDENNET_SPIKE_DIR`, where the observer writes its report
  (`spike_dir spike=<word> n=<n> made=1`, never the path). With `s0e` and `s4` eldennet.dll stops at Register and
  makes no call into the game (src/eldennet/README.md); `s0e_alone` loads no eldennet.dll at all, only the `--also`
  DLLs (`started … eldennet=0`; no `--dll` with it). `--read` goes with none of them, so the read-only round is never
  in such a run.

In every other start `ELDENNET_SPIKE_DIR` is not set: one the launcher's own environment holds is left out of the
game's. The game's environment is always made by the launcher (`spikes.hpp`'s `game_environment`: the launcher's own,
with the appid for the env method and the spike folder as above).

## A list of steps, and F7 past its end (O265, O281; `answers.hpp`, `tasks.hpp`)

A test build's `steps.toml` beside `eldennet.dll`, or `--steps FILE`, is shown step by step in the game's own picture, or
in the panel where that can't be; each start's answers, notes and pictures lie in `steps\<id>-<n>`. While a step is under
way F7 moves the list to the other side. Once nothing is left but to close the game, it asks for the tester's files:

- A list's start (`WatchPlan::steps`): when the game has closed, the launcher that watched it packs what its Logs page
  does, with every picture of the last starts, as `EldenNet-<version>-steps-<day>.7z` (`pack_steps`). Its window comes
  back on the Logs page for it; a start without the window says it on the console.
- A focused job's (`WatchPlan::job`): the launcher only keeps the word (`pack-asked.txt`), for the pictures' page is yet
  to be made. The start file's last line, `--pack-job ID`, packs that job's own folder (`is_job_file` says what is ours).

Both go into the player's Downloads folder (`Paths::downloads`), with Explorer open on the file, or into EldenNet's own
folder where there is none. No line of the log or the console holds that folder's path, which has the account's name.

## Files

`%APPDATA%\EldenNet\` (`--appdata` in place of `%APPDATA%`): `config\launcher.toml` (the game's path, `appid_method`,
`remove_after`, `notices_seen`), `config\launcher-state.toml` (the appid file it made), `logs\launcher.log` (its
lines; one older log is kept past 1 MiB), `crashes\`, `spikes\`, `save-backups\`. Its lines (`LAUNCHER <event>
key=value … t=<ms>`, on standard output when there is one, and in the log, where each opens with its date and time)
hold numbers and fixed words, never a path, a user name or an id.

## What waits

Replacing a GraceUI of an older ABI major once the player confirms (ARCH §4.3; there is one major so far), plugins
(§4.12, from 1.1), the dashboard off game (§4.13), Proton (§4.9: E11's text is here, raised once S0-C settles the recipe), `--selftest` with the fake game
for the owner's smoke run (the spike package's, docs/design/spikes/README.md), and EldenNet's last log lines in a
record (with the DLL, part 6).

## Tests

`en_launcher_tests` (doctest; Linux with GCC and Clang, and the Windows builds under Wine): a file's BLAKE3 digest
(the hash's own vectors are en-proto's tests); KeyValues (escapes, comments, conditions,
case, every refusal and bound); finding the game in invented Steam folders in either form of the library list, with
manifests that name a path, a missing executable, no list; `--game` as a file or a folder; backups of invented save
folders (the manifest's hashes, no duplicate, a changed or vanished file, two in one second, the rotation of 3 over 6,
folders that are no backup left alone, nothing under the saves touched, a backup folder that cannot be made); the
appid file (created, used, someone else's, removal only of ours and only while it holds the id) and the state file's
round trip; `launcher.toml`; the command line and its refusals (`--read`'s and `s0e_alone`'s among them); the spike
folder's name and the game's environment (the variable set in an observer's run, dropped otherwise, any case of its
name); the console's queue (a writer that blocks never holds up the lines' side or the drain past its time, a slow one
takes every line in order, the drops counted) and its test hook; the read-only round's steps on the console
from EldenNet's answer and T1's state; the texts and exit codes; records, their JSON and the
next start's explanation; the spikes' tally and rules; the pre-flight's order; the gate and the DLL check on invented
images (en-gal's FakeImage); SHA-256 against NIST's examples (whole, in pieces, every length around the padding's
edges, a file); GraceUI's pre-flight on invented GraceUI folders (every file matching, a newer minor, and each way it
fails), a `graceui.toml` that GraceUI's own `manifest.py` wrote for an invented folder of ours
(`tests/graceui-manifest.toml`, compiled in byte for byte) and D165's keys with other values, and `graceui.toml`'s
refusals; E12's text; the carried GraceUI put in place on invented folders (what is replaced and what never is, the
player's settings, somebody's files, and an install cut short at each step).

End to end, the fake game's harness runs the launcher under Wine (`ctest -R fakegame.launcher`): in both builds, a
vanilla start (the appid file made and removed at the window, the last crash explained), a crash with no DLL, the env
method, someone else's appid file, `--backup-only`, `--cleanup`, `--print-diagnostics` through invented Steam folders,
E02, E05, E08 and a usage error; with clang-cl and galtest.dll as the DLL, injection suspended, at the window and at
the title (Ready, the dev console's status, en-core's lifecycle and gate in game, a Mark pressed in the fake game and
seen in the block), a crash on the game thread recorded through EldenNet's filter, a game that replaces the filter, a
stand-in crash reporter loaded with `--also`, the S0-A, S0-D crash and S0-C loops, and the watcher started by
EldenNet under another loader, and a crash while the console is blocked (`launcher-crash-console`); and with
eldennet.dll, the read-only round as the owner runs it (`--read`) and `--read` refused by the release DLL; the runs
of GraceUI's observer (`launcher-eldennet-spike-s0e`, `-s4`, `-s0e-alone`: the folder, the
variable, no call into the game); and, with the GraceUI folder of a test build of GraceUI installed beside the fake
game, the pre-flight passing on GraceUI's own `graceui.toml`, the Mark handed over to GraceUI's hotkey
(`fakegame.launcher-eldennet-graceui`), the launcher keeping Pause when another mod holds it in GraceUI
(`fakegame.launcher-eldennet-graceui-unbound`), and an S0-E run's banner as GraceUI's notice
(`fakegame.launcher-eldennet-graceui-spike-s0e`). `launcher-vanilla`, `launcher-env` and `launcher-spike-s0c` check
that a leftover `ELDENNET_SPIKE_DIR` never reaches the game.
