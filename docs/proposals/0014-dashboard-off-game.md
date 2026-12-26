# Proposal 0014: the dashboard with the game closed

**Status: built, 2026-12-23, and folded into the designs on 2026-12-24 (roadmap S7.12.c to j; O76 to O79, O232, GraceUI's
G29): how it runs is ARCH §4.13, its pages PAGES §4.14, a saved character read MEM §8.8. Those hold where they and this
differ: §7's table is from before O239 took two pages out. Step 6 (§11), the devkit's tools, goes on one by one
(S7.12.k).** Drafted by Engine on 2026-12-22.
A bare §n is a section of this proposal. Proposal 0002 §3 holds what was decided first; this one says how it is built.

## 1. In short

- EldenNet's dashboard opens in the browser while Elden Ring is closed. It shows what EldenNet saved, for the character
  the player picks, and it changes the settings, which apply the next time the game starts.
- It is the same code as in the game: `eldennet.dll` and `graceui.dll`, loaded by a small program of our own instead of
  the game. EldenNet's engine runs with no game to read, and GraceUI serves its pages with nothing to draw on.
- One dashboard at a time, at one address. When the game starts, the program lets the address go and ends.

## 2. What it is good for

- **Setting EldenNet up before the first start**: First light, the provider's key and the self-test need no game.
- **Looking back**: the journeys, the conversations, the memories and the news of the land, read at leisure.
- **Settings by mouse and keyboard**, on a full screen, without a character standing in the rain.
- **A bug report after a crash**: Tools › Report a problem works when the game no longer does.
- **Writing**: a character's profile and the notes on NPC types are long texts, better typed at a desk (§7).

## 3. How the player opens and closes it (O232)

Recommended:

- **A program of its own**, `eldennet-dashboard.exe`, beside the launcher. Started, it opens the player's browser at the
  dashboard's address. It has no window and no icon by the clock.
- **It ends by itself**: ten minutes after the last browser tab on it closed, and at once when the game starts. Nothing
  of EldenNet stays in the background without a reason.
- **After playing**: if a tab showed the dashboard when the game ended, the launcher starts the program so that the tab
  goes on, and it ends by the same rule. With no tab open, nothing starts.
- **Started while the game runs with EldenNet**: it only opens the browser, since the game serves the dashboard then.
  While the game runs without EldenNet, it says so in a dialog and ends.

## 4. How it runs

| Part | In the game | Off game |
|---|---|---|
| The process | `eldenring.exe` | `eldennet-dashboard.exe`, 64-bit, windowless, built from `en_launcher_core` |
| `eldennet.dll` | injected; T1 to T11 (ARCH §1.2) | loaded; T1 takes the off-game path (below); T6 (the core), T7 and T8 (the model client), T9 (the store), T10 (the files' watch) and T11 (the log); no T2 |
| `graceui.dll` | the overlay and the server | the server alone (§9) |
| The pages | EldenNet's space over GraceUI's ABI | the same space over the same ABI |

- **Why the DLL and not a second program.** What fills the pages is `eldennet.dll`'s own shell: the settings' and the
  keys' one writer, the self-test, the profile editor, the store's reads, the log. A program with a shell of its own
  would be that code twice, and the two would part. The launcher's rule stands: neither it nor the dashboard's program
  links the engine (ARCH §2.3), since the DLL is loaded, not linked. It is a process of its own so that a fault in it
  can never take the crash watcher down (O71).
- **How the DLL knows.** The program exports `eldennet_off_game`, which T1 looks for in the process's own executable at
  Pin. The game exports no such name, so the path cannot be taken there by mistake.
- **T1 off game.** Pin and the log (a file of its own, `logs\dashboard.log`, so that the last session's log stays as the
  game left it), then Settings, the threads, the AI's files and the content as in the game, then
  Connect. Gate, Discover, the reader and the crash filter are left out: nothing of a game is there to read. An
  anti-cheat module or parent still ends it at Safety.
- **The core off game.** One new input, `OffGame`, at the start: the state is "off game", the gate stays closed, and no
  line, quick line, pool batch or memory job is ever asked for. The model client answers the self-test and the list of
  models alone.
- **`enabled = false`** (EldenNet turned off) does not end the dashboard: turning it on again is what the player is here
  for.

## 5. One address

The address is GraceUI's `dashboard.port`, in the game and out of it. GraceUI in the game tries it once a session, so
the program must have let go before that:

1. The launcher, asked to start the game, first asks the program to end (a named event), and waits for it at most 3 s.
2. Under another loader, the program sees the game by itself: it looks for `eldenring.exe` every second, and ends when
   it is there. GraceUI connects only after the game's window shows, seconds later.
3. Ending means, in this order: the store closed, the server stopped, the process gone. The game opens a character's
   file only once a save is loaded, so the two never hold one file together.

A tab left open shows GraceUI's "Reconnecting" for those seconds, then the game's dashboard, once GraceUI's page asks
for a new session by itself (§9).

*As built (2026-12-23, engine 2f650c6d):* `eldennet-dashboard.exe` loads `graceui.dll` from the game's folder by its
full path, asks it to serve alone (`GraceUI_ServeOnly`), then loads `eldennet.dll`, which connects as in the game.
EldenNet tells the program the port and the open tabs once a second. The program ends ten minutes after the last tab
closed, when the game's process is there, or when the launcher asks; `eldennet.dll` writes what is unsaved, closes the
store and stops the server first. The launcher asks it to end before it looks at the game's files too, since no file in
use can be replaced (WHY§1632).

*Changed on 2026-12-26 by the owner (O232's note):* the program runs only while the launcher is open or the game runs.
The launcher's window starts it (`--launcher PID`), and it ends as the launcher does; the ten minutes after the last
tab are half a minute; nothing starts it after a session, and started by hand it says where the dashboard is opened.

## 6. Which character

- **The list** is made from the store's files for the account EldenNet picks (MEM §8.2): one row for each live file,
  with its save slot, its journey, its play time and when it was last played. The character's name is not in the store,
  only its hash (MEM §8.3), so no row has one: "Save slot 3 · Journey 2 · 41 h · played on 20 December".
- **The one played last is open** from the start. Home lists them all, with why one does not open. Another is picked in
  the header of every page that shows a character's data, where GraceUI's scope stands (the chooser of a journey in the
  game): there it offers the open character's journeys first, then each other character that opens. Archived files are
  not listed.
- **Looking never changes a file.** A new store request, `Browse`, opens it for reading: no backup, no check for an
  older save, no new epoch, no migration. A file from an older version, which would need one, is listed as "Opens after
  you next play it". Every request that writes is refused by the store while it browses, whatever asked.
- The chooser's words are short, "Slot 3 · Journey 2", since the header is as wide as the longest of them. How old what
  it shows is stands in the panel of the status lamp, which every page has ("Slot 3, last played 20 December 2026,
  21:40"), and in Home's list.

## 7. The pages

A page whose whole matter is the running game is absent off game, in the menu and in the search. A part of a page that
is live is left out, never greyed (GraceUI's invariant 2).

| Page | Off game |
|---|---|
| Home | Status ("Elden Ring is closed. This is what EldenNet saved."), Setup, Problems; Nearby, Happening now, Lines, Recent events and Model calls left out |
| System › Status | EldenNet's and GraceUI's versions, the last build of the game seen; the reader's health left out |
| System › Performance, Traces | Absent |
| System › Logs | The dashboard's own log |
| Interface, First light, Developer | As in the game; what First light says of "this game" left out |
| AI › Providers, Models, Self-test | As in the game; "Prepare lines now" left out |
| AI › Requests, Payloads | Shown for the self-test's own calls: the game's are kept in memory alone and are gone |
| Characters › Journey, Playthrough | The character picked; "Has heard of" left out, read from the running game |
| Characters › Named NPCs, NPC types | As in the game, the editor included (O232 part 2) |
| History › Events, Conversations, Memories | The character picked; every Forget left out |
| History › World | Absent: what it tells is read from the running game |
| Content packs | As in the game |
| Behaviour, all six pages | As in the game |
| Tools › Event monitor | Absent |
| Tools › Report a problem | As in the game, with the last session's log and the build it ran on |
| Tools › Workshop | Absent at first: its record is the running game's |
| Docs | As in the game |

The mark is one list, `src/en-overlay/pages/off_game.toml`, by page, tab, card and block, with the sentences that read
otherwise here. `tools/pages/build.py` makes a second set of page data from the game's own and this list, so the pages
keep one source (GraceUI's invariant 12). A line of the list that no longer fits the pages stops the build, and the
browser check draws the off-game set as well. Pause AI is left out too: with no game running there is nothing to pause.

**The devkit's tools** (O78, O79) come to the same dashboard, under Tools, behind Developer mode, each in its own step
with Quarry. They need the game's files, not the game. They are off game alone, where the dashboard is on loopback alone
(§9, 3): in the game, `dashboard.lan` may open it to other devices, and nothing of the game may leave the PC. Settled
with Quarry on 2026-12-22 (QY51, K437):

- **The reader is a process of its own**, a child started when a tool is opened and ended when it is closed, which
  answers over a pipe with numbers, a text or a tile's pixels, as DataPiler's helper does. It parses the game's files,
  loads the player's Oodle, holds the archives' keys and may need hundreds of megabytes: none of that shares a process
  with the dashboard, its open store and the providers' keys. `eldennet.dll` links no devkit code. The child ends by
  itself when the pipe closes, and is given the game's path alone: no key, no address, no player's file. The child and
  the pipe's messages are Quarry's, designed before either side builds; the pages and the DLL's side are EldenNet's.
- **In this order**, each its own piece: the install's self-test (the version, which archives open, whether Oodle was
  found); the map, on GraceUI's map block, its tiles from the space and in memory only, cut to the map (O231); a text by
  its table and number; a content plugin against the game's ids (O66), once there are content plugins; pictures; models
  last, new work for GraceUI too.
- **No viewer lists the game's files or takes a path** (O102): one is opened by a number or from a map.
- **What a tool shows goes nowhere else**: not into the log, the store, AI › Payloads or Report a problem. There is no
  download or copy button, the answers are marked not to be kept by the browser, and the disclosure stands at the foot
  of each, with O78's line on viewers from the first viewer on.
- The map and the texts say in one sentence that they show places and lines the player may not have met: these tools
  read the game, not the playthrough, and nothing tells them what is a spoiler.

## 8. Settings (O77)

- Every setting EldenNet has changes off game. None of ours needs the live game: each is a value in `settings.toml`,
  checked by the same validator and written by the same T11. The short list O77 allows is GraceUI's alone: the hotkeys'
  bindings (its D211), and other devices at home with their pairing (G9), which stay in the game.
- Each page with settings says once, "Changes apply the next time you play." Those of the AI pages apply to the
  self-test at once.
- A key stays write-only (GraceUI's invariant 5), written to `secrets.toml` as in the game.

## 9. What GraceUI gives (put to its session)

`graceui.dll` starts on the first `GraceUI_RequestApi`, waits up to two minutes for the game's window, gives up without
one, and then serves the browser view all the same. A trial under Wine shows this today (§10). So little is asked:

1. **A way to say "serve only"** before the first request, for a process that is not the game: no wait for a window, no
   hooks, no Steam, no notices drawn; `connect` answers with what is there, and `has_cap` says no to the rest.
2. **GraceUI's folder by path**, since the program does not lie in the game's folder.
3. **Loopback alone**, whatever `dashboard.lan` says (G29); GraceUI's own pages without Hotkeys' bindings and without
   the devices.
4. **A stop**: the server closed and the port free when the call returns.
5. **A tab across the change**: the page asks for a new session by itself when the server behind the address is another.
6. **Its settings file held by one process at a time**, or read again when the game starts.

*Answered on 2026-12-22 (GR75): all of it.* 1 is a new export, called before the first request, which refuses in a
process with the game's executable name or after a first request, so that no mod can turn the menu off for everybody;
the anti-cheat check still runs, and on a hit nothing is served. 2: GraceUI finds its files beside its own DLL, so its
full path is enough. 4 holds for the listener, but Windows may keep the port for a moment after an open connection, so
what makes the change-over safe is another try by the side that finds the port taken, every few seconds. 5: the page
loads itself again, unless something is being typed there. 6: the serving process writes no more after its stop, and in
the game the file is read again when the server takes the address. Beside these: how many tabs are open (two at most)
and how long ago the last one left, which §3's end by itself needs. 5 and the second try come first; the rest follows
O232.

G29 speaks of a library; the DLL is that library in the form the player already has, one copy, with the web files it
serves beside it. A second copy of the server linked into our program would be another version to keep in step.

## 10. Checks

- **Tried on 2026-12-22** (Wine; GraceUI 0.2.147's test build): a small program with no
  window loaded `graceui.dll` from a folder beside it, connected as EldenNet, registered EldenNet's own pages for the
  browser view, and waited. GraceUI gave the window up after its two minutes, then served the page on loopback: 200,
  with the session cookie set.
- Each step's tests: the store's `Browse` changes no byte of a file; the off-game core asks for nothing over an hour of
  ticks; the list of §7 names only pages there are; the off-game page set in the preview and the browser check.
- Fake-game cases: the program alone, serving and ending by itself; the game started by the launcher while it serves;
  the game started by another loader while it serves; the program started while the game serves.

## 11. Steps

1. The off-game path in `eldennet.dll` and the core's `OffGame`, with a test program under Wine.
2. The store's list of characters and `Browse`, and the core's look at one.
3. The pages: the off-game list, the character picker, the words of §6 to §8.
4. `eldennet-dashboard.exe`, its end by itself, and the launcher's part (§3, §5), after O232 and GraceUI's §9.
5. The fake-game cases, the player's help, and the package.
6. The devkit's tools in the browser, with Quarry.

## 12. The question for the owner

*Decided on 2026-12-23, (a) for both parts ([O232](../DECISIONS.md#o232)).*

### O232: How does the dashboard open and close with the game shut, and may profiles be edited there?

**Part 1.** (a) **Recommended.** A program of its own that opens the browser and ends by itself (§3). (b) The launcher
opens a small window first, with Play and Open the dashboard: one program, and one more click before every game. (c) An
icon by the clock that stays until it is closed: always at hand, and always running.

**Part 2.** O76 and O77 speak of the saved pages, read-only, and of the settings. (a) **Recommended.** The profile
editor and the notes on NPC types work too: they are the player's own files, checked and written as in the game, and
read when the game starts. (b) They are shown, and changed only in the game.
