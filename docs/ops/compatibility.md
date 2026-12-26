# The compatibility matrix, row by row

ARCH §12.4 lists the machines, load paths and other mods EldenNet is to be tried with, and what must happen. This page
says for each row who tries it, how, and where it stands. A row is played in one of three ways:

- **Case**: a run of the fake game under Wine (`tests/fakegame/harness.py`; `ctest -R 'fakegame.<name>$'`), at every whole
  check. The names below are the cases' names.
- **Test**: a unit test, where the row is a rule and needs no game.
- **By hand**: only the real game on a real PC can show it. The steps are below. "Not tried" means nobody has yet.

Written 2026-12-24 (S15.1.b). When a row is tried by hand, its state here changes in the same commit as the record of it.

## 1. The game's build

| Row | Expected | How | State |
|---|---|---|---|
| 2.7.2.0 (worldwide) | Everything on | Every case plays a fake build with its own table; `-talk-as-table` and `gal-own-*` play it with the shipped table's shape. By hand: the owner's own play | Played by the owner since 2026-12-24 |
| 2.7.2.1 (Japan) | Everything on, once its table exists | [The patch drill](patch-drill.md) | Waits for that executable: nobody on the project has it |
| A build no table knows | A banner; no task registered and nothing read (C2) | `launcher-eldennet-gate`, `gal-group-shift` | Passes |

## 2. How it is loaded

| Row | Expected | How | State |
|---|---|---|---|
| EldenNet's launcher, before the game's first step | Ready at the title | `launcher-eldennet` | Passes; the owner's way of starting |
| Late, at the title | The same, a little later | `launcher-eldennet-late` | Passes |
| Very late, the player already in the world | Ready; the world read as it is; the gate opens after its hold | `launcher-eldennet-later` | Passes |
| By another loader, with no launcher | EldenNet starts its own watcher, and a crash is still recorded | `launcher-eldennet-watch` | Passes |
| By another loader, from EldenNet's folder in `Game`, with GraceUI beside it | GraceUI is found by its place; the watcher copies the saves as a start does (from prealpha.13) | `launcher-eldennet-graceui-loader`; by hand with ModEngine2's `external_dlls` | Passes; by hand not tried |
| Twice, by the launcher and by another loader | One works, the other idles and writes nothing | `launcher-eldennet-twice` | Passes |

A player's own me3 profile that lists `eldennet.dll` is the third row or the fourth, by the moment its loader comes.
EldenNet's project never runs me3 (O47), so that row is a player's report or nothing.

## 3. Playing with others, and anti-cheat

| Row | Expected | How | State |
|---|---|---|---|
| The game online | The gate closes: no request, no line | `launcher-eldennet-online`, `gal-online`, `gal-own-online` | Passes |
| A co-op mod loaded before EldenNet | The gate never opens, alone, with a partner or at the title (C4, O230) | `launcher-eldennet-coopmod` | Passes, by the module's name |
| A co-op mod loaded after it | Found before the gate's hold is over | `launcher-eldennet-coopmod-late` | Passes, by the module's name |
| Easy Anti-Cheat in the process | EldenNet reads nothing and says why; GraceUI shows its notice alone | `launcher-eldennet-anticheat`, `-graceui-anticheat` | Passes |

## 4. GraceUI

| Row | Expected | How | State |
|---|---|---|---|
| Another mod uses GraceUI too | Both work; a key the other holds stays its own | `launcher-eldennet-graceui-unbound` | Passes |
| GraceUI without EldenNet | GraceUI's demo works alone | GraceUI's own checks | GraceUI's |
| Two copies, EldenNet's asked first | The other idles, and is named once | `launcher-eldennet-graceui-second-copy` | Passes |
| Two copies, the other asked first | EldenNet finds the active one | `launcher-eldennet-graceui-second-copy-first` | Passes |
| GraceUI loaded before EldenNet | Found by its name | `launcher-eldennet-graceui-before` | Passes |
| An older one in the game's folder | Replaced by the one EldenNet carries, the player's settings kept | `launcher-eldennet-graceui-carried`; tests "carried GraceUI: …" (`test_graceui_install.cpp`) | Passes |
| Missing, half-copied, damaged, for another ABI | The launcher puts it right or says what is wrong (E12), before the game starts | Tests "GraceUI's pre-flight: …" (`test_graceui.cpp`), "carried GraceUI: …" | Passes |
| The connect is refused | EldenNet runs without pages and writes one line | Test "overlay: a failed connect leaves EldenNet headless, each answer named" (`test_overlay.cpp`) | Passes |
| Another mod's own hooking overlay beside GraceUI's | Named in the log, and documented as a pair that does not work (GraceUI D86) | By hand | Not tried |
| A second provider of the world's state | Danger from either closes the menu | GraceUI's own checks | GraceUI's |

## 5. Folders and names

| Row | Expected | How | State |
|---|---|---|---|
| A game folder and a Windows user with letters of other alphabets | Everything works, the dashboard with the game closed, the saves and the command-line tool too | `launcher-eldennet-graceui-letters` plays both at once (Czech, Japanese, Icelandic, Cyrillic, Chinese); with `FAKEGAME_LETTERS=1` any other launcher case does | Passes; two faults of the command-line tool and the tests mended on the way |
| No firewall question for the PC's own address; one, once, when the home network is switched on (G9) | As said | By hand, step 5 below | Not tried |

## 6. By hand, on a real PC

Each step takes the launcher's usual start, a character standing at a grace, and about two minutes. For each write one
line: it worked, or what was seen. Do the menu's part twice, closed and open, and look at the dashboard in the browser once.

| # | Do | Should happen | State |
|---|---|---|---|
| 1 | Steam's overlay: with the menu open press Shift+Tab, look, close it | The menu lets go of the mouse and keys, and takes them again after | The overlay loaded beside ours gave no trouble (WHY§549); Shift+Tab not tried |
| 2 | HDR on in the game's own options, on an HDR screen: the title, the menu, a line of talk | Colours as without; the menu's back is opaque; text easy on the eyes. GraceUI's page Menu, section Screen, has **HDR**: Off where it looks faded or washed out, On where it glares | GraceUI alone: its menu, in HDR10, by the owner on 2026-12-26 (GraceUI 0.2.176); EldenNet's chat box and subtitles not yet |
| 3 | Chat overlays, the Xbox Game Bar, the graphics driver's app: open each over the menu | The key press goes to one of them, never both | Not tried |
| 4 | Frame generation, by a mod or by the driver | The menu stays; it never flickers or goes black | GraceUI alone, beside ERSS 6.3.0 with frame generation: on every frame but the first few, F5 opened the menu, no crash (the owner, 2026-12-26; GraceUI's D485). EldenNet beside ERSS 6.4.1 the same day: the menu on every frame but three for a minute, no crash; the launcher's steps panel was gone once F5 had been pressed (WHY§1958). The rest waits for the Beta (O272) |
| 5 | Switch **the home network** on in the dashboard's settings | Windows asks once. It never asked before that | Not tried |
| 6 | A post-process injector or a frame counter beside EldenNet | Both draw; the menu's keys reach the menu alone | GraceUI alone, beside ReShade 6.8.0 and a frame counter: both drew (the owner, 2026-12-26). EldenNet's menu beside them the same day too; the rest waits for the Beta (O272) |
| 7 | A mod that changes the game's params (Reforged, Convergence, a randomizer) | The self-tests pass, or EldenNet names the part it left out; nobody is called by a wrong name | Not tried |
| 8 | Windows 10 | As on Windows 11 | Not tried |
| 9 | Proton, on a Steam Deck or desktop Linux; the menu by the pad, the Steam keyboard in a box; the dashboard in desktop mode | As on Windows, with the pad's own labels | Not tried; the cases run under Wine, which is its base, and that is no proof |

Rows 1, 2, 3 and 5 can be done by anyone with the game. Rows 4 and 6 to 9 need that mod or that machine, and wait for
testers. None of them stops a build from being played: each is asked for before v0.6 is called done (DESIGN §16.3).
