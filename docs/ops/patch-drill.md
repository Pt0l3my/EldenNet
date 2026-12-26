# The patch drill

What is done on the day the game is patched, written as steps with a time to each, so that it can be rehearsed before
it is needed (ARCH §6.10, §12.5; proposal 0005 §8). Nothing here is done to a running game but reading it, and nothing
of the game leaves the player's PC but numbers.

**What a player meets that day.** The new build is in no table, so EldenNet says so on its banner and reads nothing. The
game plays as it always did. This is so in every release and needs no work of ours (`launcher-eldennet-gate`).

## 1. The steps

Times are Lodestar's estimates from the rounds on 2.7.2.0, which lasted 3 to 32 minutes, most under 10. Nobody has done
this on a second build yet.

| # | Who | What | Out of it | Time |
|---|---|---|---|---|
| 1 | The owner, game closed | `eldennet-engine lodestar find <new exe> --gal gal --out find.json` | The new fingerprint, the slots the accessors load (not yet named), the characters' classes, the task groups' table | 5 min |
| 2 | We | A row for the build in `gal/builds.toml` from the report's fingerprint, and a layout that holds its head and `[task]` alone. `lint --gal`. A package with the managers' round (plan 0) | The package | 1 h |
| 3 | The owner, in game | The managers' round: the title, one saved character, back to the title, a second one | `lodestar-found.json`, and `lodestar-table.toml`: the draft of the new build's places, each witnessed | 10 min; allow for a second run, since the game's state is the hard one |
| 4 | We | `lodestar diff <old layout> <draft>`: every place must be found. `lodestar carry <old layout> <draft> --build <key> --out <new layout>`: the new places, and all else from the old build as leads. Set `[task]`'s index from step 1 and the record's name by hand. `lint --gal` | The new build's layout, all leads | 1 h |
| 5 | The owner, in game | The field rounds, as job files, which name fields by our labels and so run on any table: `p53-places`, `p54-names`, `p52-fight`, `p53-holds`, `p55-journey`, `p57-bag` | Each field seen to be what it is, or not | About 65 min over two or three days |
| 6 | We | Each field confirmed or searched again, by the reviewed reports. The self-tests, then the recorded walk played again and compared with its golden file | The layout as it ships | Half a day |
| 7 | We | If no code changed, a release of `gal/` alone: `tools/release/build.py tables --release <tag> --engine <that release's own eldennet-engine> --out <zip>`, whose reader says whether it can talk on the new tables. Else a new `eldennet.dll` | The release | 1 h |

- **The camera and the session have no job of their own.** Their fields are looked at in the round of step 5 that is
  nearest, and a job is written for them before this drill is run in earnest.
- **What no longer checks is refused, one by one.** A build that lacks an optional place runs without what needs it;
  one that lacks a required place stays at its banner. Required: characters, session, task hub, save data, game state.
  A player's `eldennet.log` then names each place that was not found, a `discovery_item` line each, by our label.
- **`task_add` is marked required in `ids.toml` and is not counted here**: it belongs to the task service, which v1
  does not run.
- **No function is in the table today**, so there is no digest to compare.
- **Three kinds of number change with any patch that adds rows**, and the tables' round measures them again: `rows` in
  `[param.NpcParam]` and in each `[place_rows.*]`, and `len` in `[param_list]`. None of them is copied from the last build.
- **`lodestar diff` keeps the count.** Its last line says how many values are still to be read. The table is done when
  none is.

## 2. How a drill is judged

`lodestar diff <shipped layout> <regenerated layout> --same-build` compares the two in every value. A drill passes when
it ends with 0: every place found where the shipped table has it, and every value the shipped table confirms the same.
A value that is a lead there is said and not counted. The recorded walk's events must match their golden file.

## 3. What has been rehearsed

- **The whole day, on the fake game** (`launcher-eldennet-read-new-build`, at every whole check since 2026-12-24). Of the
  build only its fingerprint is known. One read round names all thirteen managers and writes the draft; the last build's
  layout is carried over with it, compared and linted; the next start reads the game by it and stands in the world with
  the gate open. It passed at its first run. What it can't show is a game whose fields moved inside their objects.
- **The comparison, on the shipped layout** (`en_tools_cli`, and `test_table_diff.cpp`): a draft made of the shipped table
  is found the same; one byte's difference in one confirmed field is named.
- **The plan 0 round itself** was last run in the real game in the seventeenth round (2026-11-24).

## 4. The drill still to do: the Japanese build as the new one

It needs that build's executable, which nobody on the project has. ARCH §12.5 takes its rows out of `gal/` and asks for
them again; since `gal/` never had them, the first time is the real thing: the steps above from 1 to 6, timed, with a
tester who owns that build. Until then 2.7.2.0 may stand in for itself, by the owner's choice: a package with an empty
table for the build we know, steps 3 to 5 in game, and `--same-build` as the judge. It would take about an hour and a
half of the owner's time and would tell whether the rounds can be repeated by today's program.
