# verify: the whole verification of one commit

One command builds and tests a commit in every way a package or a merge asks for (BUILD.md has each build by hand):

```
python3 -I tools/verify/verify.py run --work <a folder outside the checkout> --label 0.1.0-lodestar.51
```

`list` shows the stages, `status --work <folder>` what a run has recorded so far.

| stage | what |
|---|---|
| `gcc` | GCC at `-O1`, asserts on: every CTest check, and `lint --gal` on the shipped `gal/` |
| `rel` | clang-cl Release with the probe, the package's own build: the unit suites under Wine, the checks, every fake-game case but GraceUI's |
| `clang`, `asan` | Clang Release, and Clang with ASan and UBSan: the units that hold the game's readers, and the tools' |
| `dbg` | clang-cl Debug with the probe: the units, the checks, the fake game's reading cases |
| `off`, `mingw` | clang-cl without the probe, and MinGW-w64: the units and the checks; neither is ever sent |
| `trial` | with `--trial-label` alone: clang-cl Release with the probe and `EN_TRIAL`, the own build of the package that writes (O268): its units, the checks on its DLLs, every case of the trials |

- **When a package may go.** The stages up to `dbg` bear on the program the owner runs. When all of them have passed
  the run says `PACKAGE-MAY-GO`, and goes on with the two that are never sent. `ALL-PASSED` is the whole of it, which a
  merge waits for. A build with a warning has failed.
- **The package that writes** waits for all that and for `trial` besides: the run then says `TRIALS-MAY-GO`. No other
  package waits for that stage, and none is built from its tree. A run without `--trial-label` says that it did not
  check the trials: the fake game's cases of theirs need the DLLs that no other tree has.
- **It goes on where it was.** Each step's result is recorded as it ends, by commit and label, and the fake game's
  cases one by one: after a stop, or a machine that went away, the same command runs only what has not passed. Another
  commit or label begins anew, but for the next point.
- **A mended test costs its cases, not the builds** (the owner, 2026-12-26: a small thing is no reason to wait half a day).
  Where the new commit differs from the one a step passed on in the fake game's harness, a package's sheet or the packer
  alone (`UNBUILT` in verify.py, a closed list), the builds, the unit suites and the checks run from their
  trees are kept, and the run says from which commit. `gcc` runs again on every commit, since its checks read those files
  too. The fake game's cases run again where the harness or the packer changed. Anything else that changed, a job's file
  or verify.py included, keeps nothing. A tree is used again only where its own mark names the commit its build passed on.
- **It counts for a commit only.** A checkout with changes is refused (`--dirty` runs it all the same, and never says
  that a package may go), and a change made while a step runs voids that stage.
- **A case that fails** among others is run once more alone, and both results are told: that tells load from a fault.
  The step has still failed. The same command then runs the failed cases again, and the note keeps that they failed.
- **`--ccache`** gives every tree but `rel` and `trial` a compiler cache, which spares the next verification what has
  not changed. Those two are compiled whole from their sources each time, because a package is built from each; their
  trees (`build-v-rel`, `build-v-trial`) stay, the others are removed once they have passed. The cache lies in the work
  folder unless `CCACHE_DIR` names another. A cached clang-cl object was byte for byte the compiled one, in 15 ms
  against 9 s.
- **Precompiled headers** (`EN_PCH`) take a third to a half off a compile in `dbg` and `off`. The other trees build
  without, so that a file that forgets an include still fails, under both standard libraries. `--ccache` turns them off.
- At most two trees stand at once. `--jobs` is the machine's cores by default, and `--lanes` the same up to 4. Some of
  the fake game's cases measure time, so run nothing heavy beside them.
- GraceUI's own cases need a test build of GraceUI (BUILD.md) and are not among these.

Its own tests: `python3 -I -m unittest discover -s tools/verify`.
