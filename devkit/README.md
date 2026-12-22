# The devkit

EldenNet's own read-only reader of the player's Elden Ring files, for EldenNet in the game, its launcher, DataPiler and,
later, plugin authors. The decisions are O73 to O75, O79 and O102; the plan is
[proposal 0002](../docs/proposals/0002-devkit-and-off-game.md), and the reader's design is proposal 0013.

## What is built

| Part | Where | What it does |
|---|---|---|
| `en_devkit` | `include/en/dk`, `src` | The reader: finds the archives' keys, looks a path up in them, decrypts a file, unpacks it with the player's own Oodle library and opens a binder. `install.hpp` is the way in |
| `en_devkit_trial` | `include/en/dk/trial.hpp`, `src/trial.cpp` | The key trial. Only the command links it |
| `en_devkit_cmd` | `cmd` | `eldennet-engine devkit keys`, the key check, and `eldennet-engine devkit check`, which compares what the reader gives with files that another tool unpacked. Their reports are of the kinds `devkit_keys` and `devkit_check` |

The key check passed on the owner's PC on 2026-12-22: the keys, the indexes and their layout are facts. How a path
becomes its hash, how a file is encrypted and what its digest covers are leads until `devkit check` has run there.

A look-up opens only the few blocks of an index it needs, and reading waits for the disk, so neither belongs on a
thread of the game's.

## The rules it keeps

- It reads files, never the game's memory: the link rules in `CMakeLists.txt` stop a build that would let it.
- A key is taken from the player's own game when used. It is never stored, printed or logged, nor is where it lies.
- Nothing of the game is in here: no file, text, key, path list or byte of its code. The tests invent all they read.
- Commands print counts, numbers and checks only.
- Every reader treats its input as hostile, and has a fuzz target (`fuzz/dk_*`).

## Tests

`ctest -R devkit` runs `en_devkit_tests`; in the Linux builds also `en_devkit_power` (the RSA operation against Python's
arithmetic) and `en_devkit_cli` (the commands on an invented game folder that Python writes). `en_devkit_reading` is the
second half of `en_devkit_tests`, so that the two run side by side. Under Wine, `cli_test.py` with `--wine`, `--game`
and `--oodle` also plays the part of `devkit check` that runs beside the game.

The package for the owner's PC is `python3 -I tools/spikepkg/build.py devkit`, from a clang-cl Release tree labelled
`0.1.0-devkit.N`.

## Safe use

The EldenNet devkit reads your own copy of the game on your own PC, so that you can make and check mods and study your
own install. It never changes the game's files, keeps no keys and shares nothing.

What we condemn: sharing the game's files, models, textures, text, sounds or keys; using the game's content
commercially; leaking unreleased content; cheating, or any use online or against other players; getting round
anti-cheat; using a copy of the game you do not own. The devkit is not built for any of these, and we will not help
with them.
